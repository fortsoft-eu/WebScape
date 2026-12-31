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
#include "GopherClient.h"
#include "MimeMessage.h"
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include "Localization.h"
#include "SettingsStorage.h"
#include "NetworkLog.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

using namespace winrt::Windows::Data::Json;
using winrt::Windows::Security::Cryptography::CryptographicBuffer;
using winrt::Windows::Storage::Streams::Buffer;
using winrt::Windows::Storage::Streams::IBuffer;

static constexpr wchar_t OfflineRules[] = LR"JSON({
    "offline": true,
    "emulateOfflineServiceWorker": true,
    "blockP2P": true,
    "matchedNetworkConditions": [{
        "urlPattern": "",
        "offline": true,
        "latency": 0,
        "downloadThroughput": -1,
        "uploadThroughput": -1
    }]
})JSON";
static constexpr wchar_t OnlineRules[] = LR"JSON({"offline":false,"matchedNetworkConditions":[]})JSON";
static constexpr wchar_t OfflineState[] =
    LR"JSON({"offline":true,"latency":0,"downloadThroughput":-1,"uploadThroughput":-1})JSON";
static constexpr wchar_t OnlineState[] =
    LR"JSON({"offline":false,"latency":0,"downloadThroughput":-1,"uploadThroughput":-1})JSON";
static constexpr wchar_t RequestPattern[] = L"{\"urlPattern\":\"http*\",\"requestStage\":\"Request\"},";
static constexpr wchar_t TextRequestPattern[] =
    L"{\"urlPattern\":\"http*\",\"requestStage\":\"Request\",\"resourceType\":\"Document\"},";
static constexpr wchar_t TextHeaders[] = LR"JSON([
    {"name":"Content-Type","value":"text/html; charset=utf-8"},
    {"name":"Cache-Control","value":"no-store"},
    {"name":"X-Content-Type-Options","value":"nosniff"},
    {"name":"Content-Security-Policy",
     "value":"default-src 'none'; script-src 'none'; style-src 'unsafe-inline'; base-uri 'none'"},
    {"name":"Content-Security-Policy","value":"frame-ancestors 'none'; form-action http: https:"}
])JSON";
static constexpr wchar_t ResponsePattern[] = L"{\"urlPattern\":\"http*\",\"requestStage\":\"Response\"}";
static constexpr wchar_t FileResponsePattern[] =
    L"{\"urlPattern\":\"file:*\",\"requestStage\":\"Response\",\"resourceType\":\"Document\"},";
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

/// Checks a feed's path and query separately after removing the URL fragment.
bool ResponseFilter::IsFeedAddress(const std::wstring& address, bool includeXml) {
    std::wstring_view target(address);
    target = target.substr(0, target.find(L'#'));
    size_t question = target.find(L'?');
    std::wstring_view query;
    if (question != target.npos) {
        query = target.substr(question + 1);
    }
    return FeedPreview::IsFeedAddress(target.substr(0, question), query, includeXml);
}

/// Selects top-level feeds and Markdown documents without intercepting explicit downloads.
static bool CanPreviewDocument(const JsonArray& headers, const std::wstring& address,
        std::string& markdownType, PageContent& content) {
    std::wstring type;
    for (const IJsonValue& value : headers) {
        JsonObject header = value.GetObject();
        winrt::hstring name = header.GetNamedString(L"name");
        winrt::hstring field = header.GetNamedString(L"value");
        if (_wcsicmp(name.c_str(), L"Content-Length") == 0
                && _wcstoui64(field.c_str(), nullptr, 10) > FeedPreview::MaximumFeedSize) {
            return false;
        }
        if (_wcsicmp(name.c_str(), L"Content-Disposition") == 0) {
            if (_wcsnicmp(field.c_str(), L"inline", 6) != 0) {
                return false;
            }
        }
        if (_wcsicmp(name.c_str(), L"Content-Type") == 0) {
            type = field;
            type.erase(0, type.find_first_not_of(L" \t"));
            type = type.substr(0, type.find_first_of(L"; \t"));
            if (!type.empty()) {
                content = PageContentFromMime(type);
            }
            if (MarkdownPreview::IsType(type)
                    || _wcsicmp(type.c_str(), L"text/plain") == 0 && MarkdownPreview::IsFile(address)) {
                markdownType = winrt::to_string(field);
            }
        }
    }
    if (!markdownType.empty()
            || _wcsicmp(type.c_str(), L"application/xml") == 0
            || _wcsicmp(type.c_str(), L"text/xml") == 0
            || _wcsicmp(type.c_str(), L"application/rss+xml") == 0
            || _wcsicmp(type.c_str(), L"application/rss") == 0
            || _wcsicmp(type.c_str(), L"application/x-rss+xml") == 0
            || _wcsicmp(type.c_str(), L"text/rss+xml") == 0
            || _wcsicmp(type.c_str(), L"text/rss") == 0
            || _wcsicmp(type.c_str(), L"application/atom+xml") == 0
            || _wcsicmp(type.c_str(), L"application/rdf+xml") == 0) {
        return true;
    }
    if (!type.empty()
            && _wcsicmp(type.c_str(), L"text/plain") != 0
            && _wcsicmp(type.c_str(), L"text/html") != 0
            && _wcsicmp(type.c_str(), L"application/octet-stream") != 0) {
        return false;
    }
    return ResponseFilter::IsFeedAddress(address, true);
}

/// Carries the server's cookie and security headers over to the inert preview.
static JsonArray PreviewHeaders(const JsonArray& original) {
    JsonArray headers = JsonArray::Parse(TextHeaders);
    for (const IJsonValue& value : original) {
        winrt::hstring name = value.GetObject().GetNamedString(L"name");
        if (_wcsicmp(name.c_str(), L"Content-Type") != 0
                && _wcsicmp(name.c_str(), L"Content-Length") != 0
                && _wcsicmp(name.c_str(), L"Content-Encoding") != 0
                && _wcsicmp(name.c_str(), L"Transfer-Encoding") != 0
                && _wcsicmp(name.c_str(), L"Content-Disposition") != 0
                && _wcsicmp(name.c_str(), L"Cache-Control") != 0
                && _wcsicmp(name.c_str(), L"Refresh") != 0) {
            headers.Append(value);
        }
    }
    return headers;
}

/// Displays Markdown in the same fixed-width font and colors as a native text document.
static std::string MarkdownPage(std::string_view text, const std::wstring& address) {
    MarkdownPreview markdown;
    std::string title = NativeText::Escape(NativeText::Utf8(address));
    std::string style = NativeText::Utf8(GopherClient::TextStyle);
    style += NativeText::Utf8(GopherClient::PageStyle());
    return "<!DOCTYPE html><html><head><meta http-equiv=\"Content-Type\" content=\"text/html; "
        "charset=utf-8\"><title>" + title + "</title><style>pre{white-space:pre-wrap;overflow-wrap:anywhere}"
        + style + "</style></head><body><pre>" + markdown.Render(text) + "</pre></body></html>";
}

/// Renders the bytes left by the response filters without fetching the document again.
static PageContent PreviewDocument(const JsonObject& request, const JsonObject& output,
        const std::wstring& address, const std::string& markdownType) {
    bool filtered = output.HasKey(L"body");
    winrt::hstring body = filtered ? output.GetNamedString(L"body") : request.GetNamedString(L"body");
    if (body.size() > 4 * ((FeedPreview::MaximumFeedSize + 2) / 3)) {
        return PageContent::Unknown;
    }
    PageContent content = PageContent::Page;
    std::string page;
    if (filtered || request.GetNamedBoolean(L"base64Encoded")) {
        IBuffer bytes = CryptographicBuffer::DecodeFromBase64String(body);
        std::string_view data(reinterpret_cast<const char*>(bytes.data()), bytes.Length());
        if (markdownType.empty()) {
            page = FeedPreview::Render(data, address, content);
        } else {
            page = MarkdownPage(MimeMessage::DecodeTextPart(data, markdownType), address);
        }
    } else if (markdownType.empty()) {
        page = FeedPreview::Render(winrt::to_string(body), address, content);
    } else {
        page = MarkdownPage(winrt::to_string(body), address);
    }
    if (page.empty()) {
        return PageContent::Unknown;
    }
    Buffer bytes(static_cast<uint32_t>(page.size()));
    bytes.Length(bytes.Capacity());
    memcpy(bytes.data(), page.data(), page.size());
    winrt::hstring encoded = CryptographicBuffer::EncodeToBase64String(bytes);
    output.SetNamedValue(L"body", JsonValue::CreateStringValue(encoded));
    output.SetNamedValue(L"headers", PreviewHeaders(output.GetNamedArray(L"headers")));
    return content;
}

/// Starts filtering the paused response in its DevTools session.
HRESULT ResponseFilter::ResponseRequest::Start(ResponseFilter* filter, const std::wstring& targetSession,
        const std::wstring& json, bool mainFrame) {
    browser = filter->browser;
    policy = filter->policy;
    session = targetSession;
    page = filter->page;
    try {
        event = JsonObject::Parse(json);
        identifier = event.GetNamedString(L"requestId");
        JsonObject networkRequest = event.GetNamedObject(L"request");
        address = networkRequest.GetNamedString(L"url");
        if (!event.HasKey(L"responseStatusCode")) {
            winrt::hstring reason = event.GetNamedString(L"responseErrorReason", L"");
            if (mainFrame
                    && event.GetNamedString(L"resourceType", L"") == L"Document"
                    && address == page.substr(0, page.find(L'#'))
                    && !reason.empty()
                    && reason != L"Aborted") {
                filter->navigationError = reason;
                step = ResponseRequestStep::Finished;
                JsonObject arguments;
                arguments.SetNamedValue(L"requestId", event.GetNamedValue(L"requestId"));
                arguments.SetNamedValue(L"errorReason", JsonValue::CreateStringValue(L"Aborted"));
                HRESULT result = Call(L"Fetch.failRequest", arguments);
                if (FAILED(result)) {
                    Fail(result);
                }
            } else {
                Continue();
            }
            return S_OK;
        }
        if (address.starts_with(L"file:")) {
            Continue();
            return S_OK;
        }
        request.SetNamedValue(L"url", JsonValue::CreateStringValue(address));
        request.SetNamedValue(L"page", JsonValue::CreateStringValue(page));
        request.SetNamedValue(L"method", networkRequest.GetNamedValue(L"method"));
        request.SetNamedValue(L"status", event.GetNamedValue(L"responseStatusCode"));
        JsonArray emptyHeaders;
        request.SetNamedValue(L"headers", event.GetNamedArray(L"responseHeaders", emptyHeaders));
        std::wstring type(event.GetNamedString(L"resourceType", L"Other"));
        textDocument = filter->activeTextMode && mainFrame && type == L"Document";
        if (mainFrame
                && !filter->viewSource
                && type == L"Document"
                && event.GetNamedNumber(L"responseStatusCode") == 200
                && CanPreviewDocument(request.GetNamedArray(L"headers"), address, markdownType,
                    filter->responseContent)) {
            previewOwner = filter;
            navigation = filter->navigation;
        }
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

/// Keeps standalone SVG images inert when displayed directly in text mode.
static void RestrictSvgScripts(const JsonObject& response) {
    JsonArray headers = response.GetNamedArray(L"headers");
    for (const IJsonValue& value : headers) {
        JsonObject header = value.GetObject();
        if (_wcsicmp(header.GetNamedString(L"name").c_str(), L"Content-Type") != 0) {
            continue;
        }
        std::wstring type(header.GetNamedString(L"value"));
        type = type.substr(0, type.find_first_of(L"; \t"));
        if (_wcsicmp(type.c_str(), L"image/svg+xml") != 0) {
            return;
        }
        JsonObject policy;
        policy.SetNamedValue(L"name", JsonValue::CreateStringValue(L"Content-Security-Policy"));
        policy.SetNamedValue(L"value", JsonValue::CreateStringValue(L"script-src 'none'; frame-src 'none'; "
            L"object-src 'none'"));
        headers.Append(policy);
        response.SetNamedValue(L"headersChanged", JsonValue::CreateBooleanValue(true));
        return;
    }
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
            if (!filteredHeaders) {
                result = Execute();
                if (FAILED(result)) {
                    Fail(result);
                }
                return S_OK;
            }
            output = filteredHeaders;
        }
        if (textDocument && output.HasKey(L"headers")) {
            RestrictSvgScripts(output);
        }
        if (output.GetNamedBoolean(L"blocked", false)) {
            RecordBlockedRequest(page, address, T(TXT_UBLOCK_ORIGIN_RESPONSE));
            Fail(E_ACCESSDENIED);
            return S_OK;
        }
        if (previewOwner
                && step == ResponseRequestStep::FilteredBody
                && navigation == previewOwner->navigation) {
            previewOwner->previewContent = PreviewDocument(request, output, address, markdownType);
        }
        bool filterBody = output.GetNamedBoolean(L"bodyNeeded", false);
        if (step == ResponseRequestStep::Headers && (filterBody || previewOwner)) {
            if (!filterBody) {
                filteredHeaders = output;
            }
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
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        Fail(E_FAIL);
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
    if (SUCCEEDED(result) && IsWorkingOffline()) {
        UpdateOfflineMode();
    }
    return result;
}

/// Applies the current network rules to an attached frame or worker.
HRESULT ResponseFilter::SetSessionOffline(const std::wstring& session, bool offline) {
    const wchar_t* rules = offline ? OfflineRules : OnlineRules;
    return browser->CallDevToolsProtocolMethodForSession(session.c_str(),
        L"Network.emulateNetworkConditionsByRule", rules, nullptr);
}

/// Changes the network state without clearing the browser cache or reloading the document.
void ResponseFilter::UpdateOfflineMode() {
    bool offline = IsWorkingOffline();
    offlineReady = false;
    const wchar_t* rules = offline ? OfflineRules : OnlineRules;
    const wchar_t* state = offline ? OfflineState : OnlineState;
    HRESULT result = browser->CallDevToolsProtocolMethod(L"Network.emulateNetworkConditionsByRule",
        rules, this);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
    result = browser->CallDevToolsProtocolMethod(L"Network.overrideNetworkState", state, this);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
    for (const std::wstring& session : sessions) {
        result = SetSessionOffline(session, offline);
        if (FAILED(result)) {
            Invoke(result, nullptr);
        }
    }
}

/// Keeps network requests blocked until Chromium confirms the offline rule.
bool ResponseFilter::NetworkReady() const {
    return !IsWorkingOffline() || offlineReady;
}

/// Sets the page address associated with the response filter.
void ResponseFilter::SetPage(const std::wstring& address, bool direct, bool redirected, bool textMode,
        bool source) {
    ++navigation;
    navigationError.clear();
    httpStatus = 0;
    previewContent = PageContent::Unknown;
    responseContent = PageContent::Unknown;
    viewSource = source;
    activeTextMode = textMode;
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
    patterns += FileResponsePattern;
    patterns += filterAll ? ResponsePattern : DocumentResponsePattern;
    return patterns + L"]}";
}

/// Enables or updates response interception for the active content rules.
HRESULT ResponseFilter::Apply(ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* callback,
        bool textMode) {
    bool all = policy->FiltersResponses();
    const BrowserSettings& settings = GetBrowserSettings();
    bool replace = settings.refererMode == RefererMode::TargetRoot;
    bool text = textMode || settings.textOnly;
    if (!text) {
        for (const ExtensionRule& rule : settings.extensionRules) {
            if (rule.textOnly == ExtensionState::Enabled) {
                text = true;
                break;
            }
        }
    }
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

/// Identifies the input of a completed preview independently of its generated HTML.
PageContent ResponseFilter::PreviewContent(bool includeMime) const {
    if (includeMime && previewContent == PageContent::Unknown) {
        return responseContent;
    }
    return previewContent;
}

/// Returns the HTTP status captured for the current main document.
int ResponseFilter::HttpStatus() const {
    return httpStatus;
}

/// Maps the recorded network failure to the corresponding WebView navigation error.
bool ResponseFilter::GetNavigationError(COREWEBVIEW2_WEB_ERROR_STATUS& error) const {
    if (navigationError.empty()) {
        return false;
    }
    if (navigationError == L"NameNotResolved") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_HOST_NAME_NOT_RESOLVED;
    } else if (navigationError == L"ConnectionRefused" || navigationError == L"ConnectionFailed") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_CANNOT_CONNECT;
    } else if (navigationError == L"TimedOut") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_TIMEOUT;
    } else if (navigationError == L"AddressUnreachable") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_SERVER_UNREACHABLE;
    } else if (navigationError == L"InternetDisconnected") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_DISCONNECTED;
    } else if (navigationError == L"ConnectionReset" || navigationError == L"ConnectionClosed") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_RESET;
    } else if (navigationError == L"ConnectionAborted") {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_ABORTED;
    } else {
        error = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
    }
    return true;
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
        && (event.GetNamedString(L"frameId", L"") == textRequest.frame
            || !rootFrame.empty() && event.GetNamedString(L"frameId", L"") == rootFrame)) {
        JsonObject request = event.GetNamedObject(L"request");
        if (request.GetNamedString(L"url") != textRequest.address
                || IsWorkingOffline() && request.GetNamedString(L"method", L"") != L"GET") {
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
                    if (IsWorkingOffline()) {
                        result = SetSessionOffline(attached, true);
                        if (FAILED(result)) {
                            Invoke(result, nullptr);
                        }
                    }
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
                    httpStatus = static_cast<int>(event.GetNamedNumber(L"responseStatusCode", 0));
                    textHeaders = TextResponseHeaders(event);
                }
                if (request) {
                    result = request->Start(this, session ? session : L"", json, mainFrame);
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
            if (object.HasKey(L"ruleIds")) {
                offlineReady = object.GetNamedArray(L"ruleIds").Size() != 0;
            } else if (object.HasKey(L"frameTree")) {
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
