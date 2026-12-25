/**
 * This is open-source software licensed under the terms of the MIT License.
 *
 * Copyright (c) 2026 Petr Červinka - FortSoft <cervinka@fortsoft.eu>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 **
 * Last modified for version 1.0.0.0
 */

#include "ResponseFilter.h"
#include "Localization.h"
#include "SettingsStorage.h"
#include "NetworkLog.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

using namespace winrt::Windows::Data::Json;

static constexpr wchar_t RequestPattern[] = L"{\"urlPattern\":\"http*\",\"requestStage\":\"Request\"},";
static constexpr wchar_t TextRequestPattern[] =
    L"{\"urlPattern\":\"http*\",\"requestStage\":\"Request\",\"resourceType\":\"Document\"},";
static constexpr wchar_t TextHeaders[] = LR"JSON([
    {"name":"Content-Type","value":"text/html; charset=utf-8"},
    {"name":"Cache-Control","value":"no-store"},
    {"name":"Content-Security-Policy",
     "value":"default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; form-action http: https:"}
])JSON";
static constexpr wchar_t ResponsePattern[] = L"{\"urlPattern\":\"http*\",\"requestStage\":\"Response\"}";
static constexpr wchar_t DocumentResponsePattern[] =
    L"{\"urlPattern\":\"http*\",\"requestStage\":\"Response\",\"resourceType\":\"Document\"}";

/// Maps the response resource type to the content blocker request type.
static std::wstring ResponseResourceType(const std::wstring& type, bool mainFrame) {
    if (type == L"Document") {
        if (mainFrame) {
            return L"main_frame";
        }
        return L"sub_frame";
    }
    if (type == L"Script") {
        return L"script";
    }
    if (type == L"Stylesheet") {
        return L"stylesheet";
    }
    if (type == L"XHR" || type == L"Fetch") {
        return L"xmlhttprequest";
    }
    if (type == L"Image") {
        return L"image";
    }
    if (type == L"Font") {
        return L"font";
    }
    if (type == L"Media") {
        return L"media";
    }
    return L"other";
}

/// Starts filtering the paused response in its DevTools session.
HRESULT ResponseFilter::ResponseRequest::Start(ICoreWebView2_11* webView, ContentPolicy* contentPolicy,
        const std::wstring& targetSession, const std::wstring& json, const std::wstring& document,
        bool mainFrame) {
    browser = webView;
    policy = contentPolicy;
    session = targetSession;
    page = document;
    try {
        event = JsonObject::Parse(json);
        identifier = event.GetNamedString(L"requestId");
        if (!event.HasKey(L"responseStatusCode")) {
            Continue();
            return S_OK;
        }
        JsonObject networkRequest = event.GetNamedObject(L"request");
        address = networkRequest.GetNamedString(L"url");
        request.SetNamedValue(L"url", JsonValue::CreateStringValue(address));
        request.SetNamedValue(L"page", JsonValue::CreateStringValue(page));
        request.SetNamedValue(L"method", networkRequest.GetNamedValue(L"method"));
        request.SetNamedValue(L"status", event.GetNamedValue(L"responseStatusCode"));
        JsonArray emptyHeaders;
        request.SetNamedValue(L"headers", event.GetNamedArray(L"responseHeaders", emptyHeaders));
        std::wstring type(event.GetNamedString(L"resourceType", L"Other"));
        request.SetNamedValue(L"type", JsonValue::CreateStringValue(ResponseResourceType(type, mainFrame)));
        HRESULT result = Execute();
        if (FAILED(result)) {
            Fail(result);
        }
    } catch (const winrt::hresult_error& error) {
        Fail(error.code());
    }
    return S_OK;
}

/// Submits the response details to the content blocker.
HRESULT ResponseFilter::ResponseRequest::Execute() {
    return policy->ExecuteResponse(std::wstring(request.Stringify()), this);
}

/// Sends a DevTools command in the session for the paused response.
HRESULT ResponseFilter::ResponseRequest::Call(const wchar_t* method, const JsonObject& arguments) {
    return browser->CallDevToolsProtocolMethodForSession(session.c_str(), method,
        arguments.Stringify().c_str(), this);
}

/// Releases the paused response for normal processing.
void ResponseFilter::ResponseRequest::Continue() {
    step = ResponseRequestStep::Finished;
    JsonObject arguments;
    arguments.SetNamedValue(L"requestId", JsonValue::CreateStringValue(identifier));
    HRESULT result = Call(L"Fetch.continueRequest", arguments);
    if (FAILED(result)) {
        Fail(result);
    }
}

/// Reports the filtering error and completes the paused response.
void ResponseFilter::ResponseRequest::Fail(HRESULT result) {
    std::wstring message = L"Response filtering failed: " + address + L" ("
        + std::to_wstring(static_cast<unsigned long>(result)) + L")";
    LogNetworkDiagnostic(message);
    if (!identifier.empty()) {
        JsonObject arguments;
        arguments.SetNamedValue(L"requestId", JsonValue::CreateStringValue(identifier));
        arguments.SetNamedValue(L"errorReason", JsonValue::CreateStringValue(L"BlockedByClient"));
        browser->CallDevToolsProtocolMethodForSession(session.c_str(), L"Fetch.failRequest",
            arguments.Stringify().c_str(), nullptr);
    }
    step = ResponseRequestStep::Finished;
}

/// Handles a response filtering or DevTools callback for this request.
HRESULT STDMETHODCALLTYPE ResponseFilter::ResponseRequest::Invoke(HRESULT result, LPCWSTR json) {
    if (FAILED(result)) {
        Fail(result);
        return S_OK;
    }
    if (step == ResponseRequestStep::Finished) {
        return S_OK;
    }
    try {
        JsonObject output = JsonObject::Parse(json);
        if (step == ResponseRequestStep::Body) {
            request.SetNamedValue(L"body", output.GetNamedValue(L"body"));
            request.SetNamedValue(L"base64Encoded", output.GetNamedValue(L"base64Encoded"));
            step = ResponseRequestStep::FilteredBody;
            result = Execute();
        } else if (output.GetNamedBoolean(L"blocked", false)) {
            RecordBlockedRequest(page, address, T(TXT_UBLOCK_ORIGIN_RESPONSE));
            Fail(E_ACCESSDENIED);
        } else if (step == ResponseRequestStep::Headers && output.GetNamedBoolean(L"bodyNeeded", false)) {
            step = ResponseRequestStep::Body;
            JsonObject arguments;
            arguments.SetNamedValue(L"requestId", JsonValue::CreateStringValue(identifier));
            result = Call(L"Fetch.getResponseBody", arguments);
        } else if (output.HasKey(L"body")) {
            step = ResponseRequestStep::Finished;
            JsonObject arguments;
            arguments.SetNamedValue(L"requestId", JsonValue::CreateStringValue(identifier));
            arguments.SetNamedValue(L"responseCode", event.GetNamedValue(L"responseStatusCode"));
            arguments.SetNamedValue(L"responseHeaders", output.GetNamedValue(L"headers"));
            arguments.SetNamedValue(L"body", output.GetNamedValue(L"body"));
            result = Call(L"Fetch.fulfillRequest", arguments);
        } else if (output.GetNamedBoolean(L"headersChanged", false)) {
            step = ResponseRequestStep::Finished;
            JsonObject arguments;
            arguments.SetNamedValue(L"requestId", JsonValue::CreateStringValue(identifier));
            arguments.SetNamedValue(L"responseCode", event.GetNamedValue(L"responseStatusCode"));
            arguments.SetNamedValue(L"responseHeaders", output.GetNamedValue(L"headers"));
            result = Call(L"Fetch.continueResponse", arguments);
        } else {
            Continue();
        }
        if (FAILED(result)) {
            Fail(result);
        }
    } catch (const winrt::hresult_error& error) {
        Fail(error.code());
    }
    return S_OK;
}

/// Subscribes to DevTools events for intercepted responses and attached targets.
HRESULT ResponseFilter::Initialize(ICoreWebView2* webView, ContentPolicy* contentPolicy) {
    policy = contentPolicy;
    HRESULT result = webView->QueryInterface(IID_PPV_ARGS(&browser));
    if (SUCCEEDED(result)) {
        result = browser->GetDevToolsProtocolEventReceiver(L"Fetch.requestPaused", &requests);
    }
    if (SUCCEEDED(result)) {
        result = requests->add_DevToolsProtocolEventReceived(this, &requestToken);
    }
    if (SUCCEEDED(result)) {
        result = browser->GetDevToolsProtocolEventReceiver(L"Target.attachedToTarget", &targets);
    }
    if (SUCCEEDED(result)) {
        result = targets->add_DevToolsProtocolEventReceived(this, &targetToken);
    }
    if (SUCCEEDED(result)) {
        result = browser->GetDevToolsProtocolEventReceiver(L"Target.detachedFromTarget", &detached);
    }
    if (SUCCEEDED(result)) {
        result = detached->add_DevToolsProtocolEventReceived(this, &detachToken);
    }
    if (SUCCEEDED(result)) {
        result = RefreshMainFrame();
    }
    return result;
}

/// Sets the page address associated with the response filter.
void ResponseFilter::SetPage(const std::wstring& address, bool direct, bool redirected) {
    if (direct) {
        navigationSource.clear();
    } else if (!redirected) {
        navigationSource = page;
    }
    page = address;
}

/// Refreshes the main-frame identifier used to classify intercepted responses.
HRESULT ResponseFilter::RefreshMainFrame() {
    rootFrame.clear();
    return browser->CallDevToolsProtocolMethod(L"Page.getFrameTree", L"{}", this);
}

/// Builds the DevTools interception patterns for the current request policy.
std::wstring ResponseFilter::Patterns() const {
    std::wstring patterns = L"{\"patterns\":[";
    if (targetReferer) {
        patterns += RequestPattern;
    } else if (textOnly) {
        patterns += TextRequestPattern;
    }
    patterns += filterAll ? ResponsePattern : DocumentResponsePattern;
    return patterns + L"]}";
}

/// Enables or updates response interception for the active content rules.
HRESULT ResponseFilter::Apply(ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* callback) {
    bool all = policy->FiltersResponses();
    bool replace = GetBrowserSettings().refererMode == RefererMode::TargetRoot;
    bool text = GetBrowserSettings().textOnly;
    if (enabled && all == filterAll && replace == targetReferer && text == textOnly) {
        callback->Invoke(S_OK, L"{}");
        return S_OK;
    }
    HRESULT result = S_OK;
    if (!enabled) {
        result = browser->CallDevToolsProtocolMethod(L"Target.setAutoAttach",
            L"{\"autoAttach\":true,\"waitForDebuggerOnStart\":false,\"flatten\":true}", this);
    }
    enabled = true;
    filterAll = all;
    targetReferer = replace;
    textOnly = text;
    for (const std::wstring& session : sessions) {
        if (FAILED(result)) {
            break;
        }
        result = Attach(session);
    }
    if (SUCCEEDED(result)) {
        result = browser->CallDevToolsProtocolMethod(L"Fetch.enable", Patterns().c_str(), callback);
    }
    return result;
}

/// Applies response interception to a newly attached DevTools session.
HRESULT ResponseFilter::Attach(const std::wstring& session) {
    return browser->CallDevToolsProtocolMethodForSession(session.c_str(), L"Fetch.enable",
        Patterns().c_str(), this);
}

/// Extracts the destination scheme and authority with a trailing slash.
static std::wstring DestinationRoot(const std::wstring& url) {
    size_t start = url.find(L"://");
    if (start == std::wstring::npos) {
        return {};
    }
    start += 3;
    size_t end = url.find_first_of(L"/?#", start);
    std::wstring authority = url.substr(start, end - start);
    size_t user = authority.rfind(L'@');
    if (user != std::wstring::npos) {
        authority.erase(0, user + 1);
    }
    return url.substr(0, start) + authority + L"/";
}

/// Determines the referring address from the request headers and the current document.
static std::wstring RequestSource(const JsonObject& headers, const std::wstring& document) {
    using winrt::Windows::Foundation::Collections::IKeyValuePair;
    std::wstring origin;
    for (const IKeyValuePair<winrt::hstring, IJsonValue>& field : headers) {
        if (_wcsicmp(field.Key().c_str(), L"Referer") == 0) {
            return std::wstring(field.Value().GetString());
        }
        if (_wcsicmp(field.Key().c_str(), L"Origin") == 0) {
            origin = field.Value().GetString();
        }
    }
    if (document.empty()) {
        return {};
    }
    if (!origin.empty() && origin != L"null") {
        return origin;
    }
    return document;
}

/// Applies the configured cross-domain Referer rule to the intercepted request.
static void SetTargetReferer(JsonObject& arguments, const JsonObject& request, const std::wstring& document) {
    using winrt::Windows::Foundation::Collections::IKeyValuePair;
    JsonObject headers = request.GetNamedObject(L"headers");
    std::wstring source = RequestSource(headers, document);
    if (!source.starts_with(L"https://") && !source.starts_with(L"http://")) {
        return;
    }
    std::wstring address(request.GetNamedString(L"url"));
    std::wstring root = DestinationRoot(address);
    std::wstring host = CanonicalDomain(DestinationRoot(source));
    std::wstring site = RegistrableDomain(host);
    if (site.empty()) {
        site = host;
    }
    if (root.empty() || DomainMatches(CanonicalDomain(root), site)) {
        return;
    }
    JsonArray fields;
    for (const IKeyValuePair<winrt::hstring, IJsonValue>& field : headers) {
        if (_wcsicmp(field.Key().c_str(), L"Referer") == 0) {
            continue;
        }
        JsonObject entry;
        entry.SetNamedValue(L"name", JsonValue::CreateStringValue(field.Key()));
        entry.SetNamedValue(L"value", field.Value());
        fields.Append(entry);
    }
    JsonObject referer;
    referer.SetNamedValue(L"name", JsonValue::CreateStringValue(L"Referer"));
    referer.SetNamedValue(L"value", JsonValue::CreateStringValue(root));
    fields.Append(referer);
    arguments.SetNamedValue(L"headers", fields);
}

/// Preserves the applicable document policies when building headers for a text response.
static JsonArray TextResponseHeaders(const JsonObject& event) {
    JsonArray headers = JsonArray::Parse(TextHeaders);
    JsonArray empty;
    for (const IJsonValue& value : event.GetNamedArray(L"responseHeaders", empty)) {
        JsonObject header = value.GetObject();
        winrt::hstring name = header.GetNamedString(L"name");
        if (_wcsicmp(name.c_str(), L"Referrer-Policy") == 0) {
            headers.Append(header);
        }
        if (_wcsicmp(name.c_str(), L"Content-Security-Policy") != 0) {
            continue;
        }
        std::wstring policy(header.GetNamedString(L"value"));
        size_t start = policy.find_first_not_of(L";, \t");
        while (start != std::wstring::npos) {
            size_t end = policy.find_first_of(L";,", start);
            std::wstring directive = policy.substr(start, end - start);
            std::wstring key = directive.substr(0, directive.find_first_of(L" \t"));
            if (_wcsicmp(key.c_str(), L"form-action") == 0
                    || _wcsicmp(key.c_str(), L"sandbox") == 0
                    || _wcsicmp(key.c_str(), L"upgrade-insecure-requests") == 0) {
                JsonObject restriction;
                restriction.SetNamedValue(L"name", header.GetNamedValue(L"name"));
                restriction.SetNamedValue(L"value", JsonValue::CreateStringValue(directive));
                headers.Append(restriction);
            }
            if (end == std::wstring::npos) {
                break;
            }
            start = policy.find_first_not_of(L";, \t", end);
        }
    }
    return headers;
}

/// Stores the pending text response for its matching frame and address.
HRESULT ResponseFilter::PrepareTextPage(TextPageResponse& response) {
    if (!textOnly || response.frame.empty() || response.address.empty() || response.body.empty()) {
        return E_UNEXPECTED;
    }
    if (!response.headers) {
        response.headers = textHeaders ? textHeaders : JsonArray::Parse(TextHeaders);
    }
    textRequest = response;
    textRequest.address = response.address.substr(0, response.address.find(L'#'));
    textSent = false;
    return S_OK;
}

/// Clears the pending text request and reports whether the response reached the page.
bool ResponseFilter::FinishTextPage() {
    textRequest = TextPageResponse{};
    bool delivered = textSent;
    textSent = false;
    return delivered;
}

/// Resumes a paused request with the header changes required by the active policy.
HRESULT ResponseFilter::ContinueRequest(const JsonObject& event, LPCWSTR session) {
    JsonObject arguments;
    arguments.SetNamedValue(L"requestId", event.GetNamedValue(L"requestId"));
    if (!textRequest.body.empty()
            && event.GetNamedString(L"resourceType", L"") == L"Document"
            && event.GetNamedString(L"frameId", L"") == textRequest.frame) {
        JsonObject request = event.GetNamedObject(L"request");
        if (request.GetNamedString(L"url") != textRequest.address) {
            arguments.SetNamedValue(L"errorReason", JsonValue::CreateStringValue(L"Aborted"));
            return browser->CallDevToolsProtocolMethodForSession(session, L"Fetch.failRequest",
                arguments.Stringify().c_str(), this);
        }
        arguments.SetNamedValue(L"responseCode", JsonValue::CreateNumberValue(200));
        arguments.SetNamedValue(L"responseHeaders", textRequest.headers);
        arguments.SetNamedValue(L"body", JsonValue::CreateStringValue(textRequest.body));
        textRequest = TextPageResponse{};
        HRESULT result = browser->CallDevToolsProtocolMethodForSession(session, L"Fetch.fulfillRequest",
            arguments.Stringify().c_str(), this);
        textSent = SUCCEEDED(result);
        return result;
    }
    if (targetReferer) {
        JsonObject request = event.GetNamedObject(L"request");
        bool document = event.GetNamedString(L"resourceType", L"") == L"Document";
        bool main = document
            && (event.GetNamedString(L"frameId", L"") == rootFrame || request.GetNamedString(L"url") == page);
        const std::wstring& source = main ? navigationSource : page;
        SetTargetReferer(arguments, request, source);
    }
    return browser->CallDevToolsProtocolMethodForSession(session, L"Fetch.continueRequest",
        arguments.Stringify().c_str(), this);
}

/// Dispatches the protocol event for a paused request or attached target.
HRESULT STDMETHODCALLTYPE ResponseFilter::Invoke(ICoreWebView2*,
    ICoreWebView2DevToolsProtocolEventReceivedEventArgs* arguments) {
    PWSTR json = nullptr;
    PWSTR session = nullptr;
    HRESULT result = arguments->get_ParameterObjectAsJson(&json);
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceivedEventArgs2> extended;
    if (SUCCEEDED(result)) {
        result = arguments->QueryInterface(IID_PPV_ARGS(&extended));
    }
    if (SUCCEEDED(result)) {
        result = extended->get_SessionId(&session);
    }
    if (SUCCEEDED(result) && enabled) {
        try {
            JsonObject event = JsonObject::Parse(json);
            if (event.HasKey(L"targetInfo")) {
                std::wstring type(event.GetNamedObject(L"targetInfo").GetNamedString(L"type"));
                if (type == L"iframe"
                        || type == L"worker"
                        || type == L"service_worker"
                        || type == L"shared_worker") {
                    std::wstring attached(event.GetNamedString(L"sessionId"));
                    sessions.insert(attached);
                    result = Attach(attached);
                }
            } else if (event.HasKey(L"sessionId") && !event.HasKey(L"requestId")) {
                sessions.erase(std::wstring(event.GetNamedString(L"sessionId")));
            } else if (!event.HasKey(L"responseStatusCode") && !event.HasKey(L"responseErrorReason")) {
                result = ContinueRequest(event, session ? session : L"");
            } else {
                Microsoft::WRL::ComPtr<ResponseRequest> request = Microsoft::WRL::Make<ResponseRequest>();
                bool mainFrame;
                if (rootFrame.empty()) {
                    mainFrame = event.GetNamedObject(L"request").GetNamedString(L"url") == page;
                } else {
                    mainFrame = event.GetNamedString(L"frameId", L"") == rootFrame;
                }
                if (mainFrame && !textSent && event.GetNamedString(L"resourceType", L"") == L"Document") {
                    textHeaders = TextResponseHeaders(event);
                }
                if (request) {
                    result = request->Start(browser.Get(), policy.Get(), session ? session : L"", json,
                        page, mainFrame);
                } else {
                    result = E_OUTOFMEMORY;
                }
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    }
    CoTaskMemFree(json);
    CoTaskMemFree(session);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
    return S_OK;
}

/// Handles completion of a DevTools command issued by the response filter.
HRESULT STDMETHODCALLTYPE ResponseFilter::Invoke(HRESULT result, LPCWSTR json) {
    if (SUCCEEDED(result) && json) {
        try {
            JsonObject object = JsonObject::Parse(json);
            if (object.HasKey(L"frameTree")) {
                JsonObject frame = object.GetNamedObject(L"frameTree").GetNamedObject(L"frame");
                rootFrame = frame.GetNamedString(L"id");
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    }
    if (FAILED(result)) {
        std::wstring message = L"Chromium response interception failed: "
            + std::to_wstring(static_cast<unsigned long>(result));
        LogNetworkDiagnostic(message);
    }
    return S_OK;
}

/// Detaches response interception and clears the associated WebView state.
void ResponseFilter::Close() {
    if (requests) {
        requests->remove_DevToolsProtocolEventReceived(requestToken);
    }
    if (targets) {
        targets->remove_DevToolsProtocolEventReceived(targetToken);
    }
    if (detached) {
        detached->remove_DevToolsProtocolEventReceived(detachToken);
    }
    sessions.clear();
    detached.Reset();
    if (browser && enabled) {
        browser->CallDevToolsProtocolMethod(L"Fetch.disable", L"{}", nullptr);
        browser->CallDevToolsProtocolMethod(L"Target.setAutoAttach",
            L"{\"autoAttach\":false,\"waitForDebuggerOnStart\":false,\"flatten\":true}", nullptr);
    }
    requests.Reset();
    targets.Reset();
    browser.Reset();
    policy.Reset();
}
