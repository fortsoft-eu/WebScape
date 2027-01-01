/**
 * This is open-source software licensed under the terms of the MIT License.
 *
 * Copyright (c) 2026-2027 Petr Červinka - FortSoft <cervinka@fortsoft.eu>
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

#include "RequestPolicy.h"
#include "WebScape.h"
#include "BrowserPresets.h"
#include "NetworkRules.h"
#include <winrt/Windows.Data.Json.h>
#include "resource.h"
#include "NetworkLog.h"
#include "BrowserProfile.h"
#include "Localization.h"
#include <shlwapi.h>
#include <wincrypt.h>
#include <vector>
#include <string_view>

static constexpr wchar_t BackspaceScript[] = LR"JS(
(function installBackspace(message) {
    "use strict";
    const root = window.top;
    const host = window.chrome?.webview;
    if (window === root && !host) {
        return;
    }
    const post = host?.postMessage.bind(host);
    function back() {
        if (window === root) {
            post(message);
        } else {
            root.postMessage(message, "*");
        }
    }
    function fromFrame(event) {
        if (event.data === message) {
            event.stopImmediatePropagation();
            if (document.hasFocus()) {
                back();
            }
        }
    }
    function editing(event) {
        if (document.designMode === "on") {
            return true;
        }
        for (const element of event.composedPath()) {
            if (!(element instanceof HTMLElement)) {
                continue;
            }
            if (element.isContentEditable
                    || element.editContext
                    || element.matches(':read-write, select, [role="textbox"], [role="searchbox"]')) {
                return true;
            }
        }
        return false;
    }
    function keyDown(event) {
        if (event.key !== "Backspace"
                || !event.isTrusted
                || event.defaultPrevented
                || event.isComposing
                || event.ctrlKey
                || event.shiftKey
                || event.altKey
                || event.metaKey
                || editing(event)) {
            return;
        }
        event.preventDefault();
        if (!event.repeat) {
            back();
        }
    }
    if (window === root) {
        window.addEventListener("message", fromFrame, true);
    }
    window.addEventListener("keydown", keyDown);
})("__BACKSPACE__");
)JS";
static constexpr std::wstring_view BackspaceToken = L"__BACKSPACE__";

/// Keeps the request policy alive until the privacy script is registered.
RequestPolicy::ScriptRegistration::ScriptRegistration(RequestPolicy* policy, UINT64 revision)
        : owner(policy),
        generation(revision) {}

/// Releases the retained request policy.
RequestPolicy::ScriptRegistration::~ScriptRegistration() = default;

/// Returns the registration result to the matching script generation.
HRESULT STDMETHODCALLTYPE RequestPolicy::ScriptRegistration::Invoke(HRESULT result, LPCWSTR id) {
    owner->ScriptRegistered(result, id, generation);
    return S_OK;
}

/// Captures the operation and generation for this content blocker callback.
RequestPolicy::BlockerCallback::BlockerCallback(RequestPolicy* policy, BlockerCallbackKind operation,
    UINT64 revision)
        : owner(policy),
        kind(operation),
        generation(revision) {}

/// Releases the retained request policy.
RequestPolicy::BlockerCallback::~BlockerCallback() = default;

/// Routes completion to the policy or script registration that issued it.
HRESULT STDMETHODCALLTYPE RequestPolicy::BlockerCallback::Invoke(HRESULT result, LPCWSTR value) {
    if (kind == BlockerCallbackKind::Policy) {
        owner->BlockerReady(result, generation);
        return S_OK;
    }
    std::wstring identifier;
    if (SUCCEEDED(result) && value) {
        if (kind == BlockerCallbackKind::Isolated) {
            try {
                using winrt::Windows::Data::Json::JsonObject;
                JsonObject object = JsonObject::Parse(value);
                identifier = object.GetNamedString(L"identifier");
            } catch (const winrt::hresult_error& error) {
                result = error.code();
            }
        } else {
            identifier = value;
        }
    }
    owner->BlockerScriptRegistered(result, identifier, kind == BlockerCallbackKind::Isolated, generation);
    return S_OK;
}

/// Maps the WebView resource context to the content blocker request type.
static const wchar_t* FilterResourceType(COREWEBVIEW2_WEB_RESOURCE_CONTEXT type, bool document) {
    switch (type) {
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT:
            if (document) {
                return L"main_frame";
            }
            return L"sub_frame";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_STYLESHEET:
            return L"stylesheet";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_IMAGE:
            return L"image";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_MEDIA:
            return L"media";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_FONT:
            return L"font";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_SCRIPT:
            return L"script";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_XML_HTTP_REQUEST:
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_FETCH:
            return L"xmlhttprequest";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_WEBSOCKET:
            return L"websocket";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_PING:
            return L"ping";
        case COREWEBVIEW2_WEB_RESOURCE_CONTEXT_CSP_VIOLATION_REPORT:
            return L"csp_report";
        default:
            return L"other";
    }
}

/// Builds the response for a replacement provided by the content blocker.
static HRESULT CreateFilterReplacement(ICoreWebView2Environment* environment,
        ICoreWebView2WebResourceRequestedEventArgs* arguments, const std::wstring& data) {
    size_t comma = data.find(L',');
    size_t encoding = data.find(L";base64,");
    if (!data.starts_with(L"data:")
            || comma == std::wstring::npos
            || data.find_first_of(L"\r\n") != std::wstring::npos) {
        return E_INVALIDARG;
    }
    std::wstring mime = data.substr(5, (encoding == std::wstring::npos ? comma : encoding) - 5);
    std::vector<BYTE> bytes;
    if (comma + 1 < data.size()) {
        if (encoding == std::wstring::npos) {
            return E_INVALIDARG;
        }
        DWORD size = 0;
        const wchar_t* text = data.c_str() + comma + 1;
        if (!CryptStringToBinaryW(text, 0, CRYPT_STRING_BASE64, nullptr, &size, nullptr, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        bytes.resize(size);
        if (!CryptStringToBinaryW(text, 0, CRYPT_STRING_BASE64, bytes.data(), &size, nullptr, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
    }
    Microsoft::WRL::ComPtr<IStream> stream;
    if (!bytes.empty()) {
        stream.Attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));
        if (!stream) {
            return E_OUTOFMEMORY;
        }
    }
    std::wstring headers = L"Content-Type: " + mime + L"\r\nCache-Control: no-store\r\n"
        L"Access-Control-Allow-Origin: *";
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> response;
    HRESULT result = environment->CreateWebResourceResponse(stream.Get(), 200, L"OK",
        headers.c_str(), &response);
    if (SUCCEEDED(result)) {
        result = arguments->put_Response(response.Get());
    }
    return result;
}

/// Starts filtering the request while WebView holds its deferral.
HRESULT RequestPolicy::FilteredRequest::Start(ContentPolicy* policy, ICoreWebView2Environment* context,
        ICoreWebView2WebResourceRequestedEventArgs* event, const std::wstring& document) {
    environment = context;
    arguments = event;
    page = document;
    HRESULT result = arguments->GetDeferral(&deferral);
    if (SUCCEEDED(result)) {
        result = arguments->get_Request(&request);
    }
    PWSTR uri = nullptr;
    PWSTR method = nullptr;
    if (SUCCEEDED(result)) {
        result = request->get_Uri(&uri);
    }
    if (SUCCEEDED(result)) {
        address = uri;
        result = request->get_Method(&method);
    }
    if (SUCCEEDED(result)) {
        try {
            using namespace winrt::Windows::Data::Json;
            COREWEBVIEW2_WEB_RESOURCE_CONTEXT type = COREWEBVIEW2_WEB_RESOURCE_CONTEXT_OTHER;
            arguments->get_ResourceContext(&type);
            JsonObject properties;
            properties.SetNamedValue(L"page", JsonValue::CreateStringValue(page));
            properties.SetNamedValue(L"url", JsonValue::CreateStringValue(address));
            properties.SetNamedValue(L"method", JsonValue::CreateStringValue(method));
            properties.SetNamedValue(L"type", JsonValue::CreateStringValue(
                FilterResourceType(type, address == page)));
            result = policy->ExecuteFilter(std::wstring(properties.Stringify()), this);
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    }
    CoTaskMemFree(uri);
    CoTaskMemFree(method);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
    return S_OK;
}

/// Applies the filtering result and completes the request deferral.
HRESULT RequestPolicy::FilteredRequest::Complete(HRESULT result, LPCWSTR json) {
    bool blocked = true;
    std::wstring layer = L"uBlock Origin";
    if (SUCCEEDED(result) && json) {
        try {
            using namespace winrt::Windows::Data::Json;
            JsonObject decision = JsonObject::Parse(json);
            blocked = decision.GetNamedBoolean(L"blocked");
            std::wstring replacement(decision.GetNamedString(L"replacement", L""));
            if (!replacement.empty()) {
                result = CreateFilterReplacement(environment.Get(), arguments.Get(), replacement);
                if (SUCCEEDED(result)) {
                    RecordBlockedRequest(page, address, T(TXT_UBLOCK_ORIGIN_LOCAL_REPLACEMENT));
                    return S_OK;
                }
                blocked = true;
            }
            std::wstring updated(decision.GetNamedString(L"url", L""));
            if (!blocked && !updated.empty()) {
                result = request->put_Uri(updated.c_str());
                if (FAILED(result)) {
                    blocked = true;
                }
            }
            std::wstring rule(decision.GetNamedString(L"rule", L""));
            if (!rule.empty()) {
                layer += L": " + rule;
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    }
    if (blocked) {
        RecordBlockedRequest(page, address, layer.c_str());
        Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> response;
        HRESULT created = environment->CreateWebResourceResponse(nullptr, 403, L"Blocked by " PRODUCT_NAME,
            L"Content-Type: text/plain; charset=utf-8\r\nCache-Control: no-store", &response);
        if (SUCCEEDED(created)) {
            created = arguments->put_Response(response.Get());
        }
        if (FAILED(created)) {
            result = created;
        }
    }
    return result;
}

/// Handles the content blocker script result for the pending request.
HRESULT STDMETHODCALLTYPE RequestPolicy::FilteredRequest::Invoke(HRESULT result, LPCWSTR json) {
    result = Complete(result, json);
    if (FAILED(result)) {
        wchar_t diagnostic[128] = {};
        swprintf_s(diagnostic, PRODUCT_NAME L": filtering a request failed: 0x%08lX\n", result);
        OutputDebugStringW(diagnostic);
    }
    if (deferral) {
        deferral->Complete();
        deferral.Reset();
    }
    request.Reset();
    arguments.Reset();
    environment.Reset();
    return S_OK;
}

/// Loads a bundled document script from the application's resources.
HRESULT RequestPolicy::LoadDocumentScript(UINT identifier, std::wstring& source) {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HRSRC information = FindResourceW(instance, MAKEINTRESOURCEW(identifier), RT_RCDATA);
    if (!information) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HGLOBAL loaded = LoadResource(instance, information);
    if (!loaded) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    const char* bytes = static_cast<const char*>(LockResource(loaded));
    int length = static_cast<int>(SizeofResource(instance, information));
    if (!bytes || length == 0) {
        return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
    }
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, nullptr, 0);
    if (size == 0) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    source.resize(size);
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, source.data(), size)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    return S_OK;
}

/// Binds download and native request handling before WebView initialization can dispatch callbacks.
RequestPolicy::RequestPolicy(BrowserContainer& scope) : container(scope) {}

Microsoft::WRL::ComPtr<RequestPolicy> RequestPolicy::CreateForBookmark(ICoreWebView2Environment* environment) {
    BrowserContainer* scope = GetBrowserProfile().ForEnvironment(environment);
    if (!scope) {
        winrt::throw_hresult(E_ACCESSDENIED);
    }
    return Microsoft::WRL::Make<RequestPolicy>(*scope);
}

/// Retains the initiating tab's identity even during asynchronous startup and shutdown.
const std::wstring& RequestPolicy::Profile() const {
    return container.id;
}

const ProxySettings& RequestPolicy::Connection() const {
    return container.Connection();
}

/// Attaches resource filtering and the content blocker to the current WebView.
HRESULT RequestPolicy::Initialize(ICoreWebView2* webView, ICoreWebView2Environment* context, HWND parent,
        const std::wstring& bookmarkAddress) {
    if (!LoadPublicSuffixRules()) {
        return E_FAIL;
    }
    owner = parent;
    refreshingBookmark = !bookmarkAddress.empty();
    if (IsNativeAddress(bookmarkAddress)) {
        nativeBookmark = bookmarkAddress.substr(0, bookmarkAddress.find(L'#'));
    }
    environment = context;
    HRESULT result = webView->QueryInterface(IID_PPV_ARGS(&browser));
    if (SUCCEEDED(result)) {
        contentPolicy = AcquireContentPolicy(webView, context, result);
        if (SUCCEEDED(result) && contentPolicy->container != &container) {
            return E_ACCESSDENIED;
        }
        if (SUCCEEDED(result) && !refreshingBookmark) {
            contentPolicy->RegisterClient(owner);
        }
    }
    if (SUCCEEDED(result)) {
        responses = Microsoft::WRL::Make<ResponseFilter>();
        if (responses) {
            result = responses->Initialize(webView, contentPolicy.Get());
        } else {
            result = E_OUTOFMEMORY;
        }
    }
    if (SUCCEEDED(result)) {
        result = browser->AddWebResourceRequestedFilterWithRequestSourceKinds(L"*",
            COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL, COREWEBVIEW2_WEB_RESOURCE_REQUEST_SOURCE_KINDS_ALL);
    }
    if (SUCCEEDED(result)) {
        result = browser->add_WebResourceRequested(this, &requestToken);
    }
    if (FAILED(result)) {
        Close();
    }
    return result;
}

/// Sets the top-level site used to authorize network requests.
void RequestPolicy::SetSite(const std::wstring& domain) {
    site = domain;
}

/// Updates the current page address used by the filtering policy.
void RequestPolicy::SetPage(const std::wstring& address, bool direct, bool redirected,
        NativePageResponse snapshot) {
    StopGopher();
    nativeResponse = std::move(snapshot);
    pageAddress = address;
    viewSource = pageAddress.starts_with(ViewSourcePrefix);
    if (viewSource) {
        pageAddress.erase(0, wcslen(ViewSourcePrefix));
    }
    pageHost = CanonicalDomain(pageAddress);
    if (direct || !pageHost.empty()) {
        site = RegistrableDomain(pageHost);
        if (site.empty()) {
            site = pageHost;
        }
    }
    if (responses) {
        responses->SetPage(pageAddress, direct, redirected, textMode, viewSource);
    }
}

/// Requests an update of the main-frame identifier used in response filtering.
HRESULT RequestPolicy::RefreshMainFrame() {
    return responses->RefreshMainFrame();
}

/// Determines when a request must bypass the service worker for filtering or document conversion.
static bool BypassServiceWorker(const std::wstring& address, bool textMode) {
    return GetBrowserSettings().blockThirdParty
        || textMode
        || !IsWorkingOffline()
            && (address.starts_with(L"https://") || address.starts_with(L"http://"))
            && ResponseFilter::IsFeedAddress(address, false);
}

/// Applies the script policy of the destination before a top-level navigation starts.
HRESULT RequestPolicy::SetPageScript(const std::wstring& address) {
    Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
    HRESULT result = browser->get_Settings(&settings);
    if (FAILED(result)) {
        return result;
    }
    const BrowserSettings& preferences = GetBrowserSettings();
    std::wstring host = CanonicalDomain(address);
    bool scripts = preferences.SiteEnabled(host, &ExtensionRule::javaScript, preferences.javaScript);
    bool web = address.starts_with(L"https://") || address.starts_with(L"http://");
    bool text = web && preferences.SiteEnabled(host, &ExtensionRule::textOnly, preferences.textOnly);
    bool bypass = refreshingBookmark || BypassServiceWorker(address, text);
    if (bypassServiceWorker != bypass) {
        const wchar_t* parameters = bypass ? L"{\"bypass\":true}" : L"{\"bypass\":false}";
        result = browser->CallDevToolsProtocolMethod(L"Network.setBypassServiceWorker", parameters, nullptr);
        if (FAILED(result)) {
            return result;
        }
        bypassServiceWorker = bypass;
    }
    textMode = text;
    bool native = NativeText::UsesNativeScheme(address) || IsNativeSource(address);
    result = settings->put_AreDevToolsEnabled(!native);
    if (FAILED(result)) {
        return result;
    }
    return settings->put_IsScriptEnabled(!native && scripts);
}

/// Disables document scripts before WebView commits a static page.
HRESULT RequestPolicy::DisablePageScript() const {
    Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
    HRESULT result = browser->get_Settings(&settings);
    if (FAILED(result)) {
        return result;
    }
    return settings->put_IsScriptEnabled(FALSE);
}

/// Disables page scripts before handing the converted text response to the request filter.
HRESULT RequestPolicy::PrepareTextPage(TextPageResponse& response) {
    HRESULT result = DisablePageScript();
    if (SUCCEEDED(result)) {
        result = responses->PrepareTextPage(response);
    }
    return result;
}

/// Reports whether the converted document reached the WebView.
bool RequestPolicy::FinishTextPage() {
    return responses->FinishTextPage();
}

/// Identifies a preview that needs no second conversion in text mode.
PageContent RequestPolicy::PreviewContent() const {
    if (responses) {
        return responses->PreviewContent(refreshingBookmark);
    }
    return PageContent::Unknown;
}

/// Returns the HTTP status from the current native transfer or the WebView response filter.
int RequestPolicy::HttpStatus() const {
    if (gopher) {
        return gopher->HttpStatus();
    }
    if (responses) {
        return responses->HttpStatus();
    }
    return 0;
}

/// Retrieves the main document's network failure from the response filter.
bool RequestPolicy::GetNavigationError(COREWEBVIEW2_WEB_ERROR_STATUS& error) const {
    return responses && responses->GetNavigationError(error);
}

/// Returns the display mode selected at the start of this navigation.
bool RequestPolicy::TextMode() const {
    return textMode;
}

/// Returns the current site against which network requests are checked.
const std::wstring& RequestPolicy::GetSite() const {
    return site;
}

/// Returns the page address used by the request policy.
const std::wstring& RequestPolicy::GetPage() const {
    return pageAddress;
}

/// Returns the current page host used by the request policy.
const std::wstring& RequestPolicy::GetPageHost() const {
    return pageHost;
}

/// Carries the initiating gesture only through redirects of the same top-level navigation.
bool RequestPolicy::AllowsNavigation(const std::wstring& address, bool initiated, bool redirected,
        UINT64 navigation) {
    if (!redirected) {
        if (initiated) {
            userNavigation = navigation;
        } else {
            userNavigation = 0;
        }
    }
    return GetNavigationHost(address).empty()
        || AllowsLink(address, navigation && navigation == userNavigation);
}

/// Applies the navigation preference without relaxing resource filtering.
bool RequestPolicy::AllowsLink(const std::wstring& address, bool initiated) const {
    if (initiated && !GetBrowserSettings().blockUserNavigation && !CanonicalDomain(address).empty()) {
        return true;
    }
    return Allows(address);
}

/// Checks whether the request policy permits the target.
bool RequestPolicy::Allows(const std::wstring& address) const {
    if (contentPolicy && contentPolicy->OwnsResource(address)) {
        return true;
    }
    if (address.starts_with(L"about:")
            || address.starts_with(L"file:")
            || address.starts_with(L"data:")
            || address.starts_with(L"blob:")) {
        return true;
    }
    return Allows(address, site, pageHost);
}

/// Checks an Internet address using the current rules for the given site and page.
bool RequestPolicy::Allows(const std::wstring& address, const std::wstring& site,
        const std::wstring& pageHost) {
    std::wstring host = CanonicalDomain(address);
    const BrowserSettings& settings = GetBrowserSettings();
    const BrowserProfile& profile = GetBrowserProfile();
    std::set<std::wstring> exceptions = AllowedNetworkExceptions(profile.networkExceptions, pageHost);
    if (NetworkExceptionMatches(host, exceptions)) {
        return true;
    }
    std::vector<std::wstring> allowed = AllowedDomainsForSite(site, settings.domainGroups);
    return !host.empty() && IsRequestDomainAllowed(host, site, allowed, settings.blockThirdParty);
}

/// Executes the specified DevTools command in the WebView.
void RequestPolicy::Call(const wchar_t* method, const std::wstring& arguments) {
    ++pending;
    HRESULT result = browser->CallDevToolsProtocolMethod(method, arguments.c_str(), this);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
}

/// Reports whether a policy operation is still pending.
bool RequestPolicy::IsBusy() const {
    return pending != 0;
}

/// Reports whether the request policy is ready for browser navigation.
bool RequestPolicy::IsReady() const {
    return ready;
}

/// Returns the revision used to recognize policy updates.
UINT_PTR RequestPolicy::GetRevision() const {
    return revision;
}

/// Applies the current network and content filtering settings to the WebView.
void RequestPolicy::Apply() {
    if (!browser) {
        return;
    }
    ++revision;
    ready = false;
    failure = S_OK;
    Microsoft::WRL::ComPtr<ICoreWebView2Settings> behavior;
    HRESULT result = browser->get_Settings(&behavior);
    Microsoft::WRL::ComPtr<ICoreWebView2Settings4> formSettings;
    if (SUCCEEDED(result)) {
        result = behavior.As(&formSettings);
    }
    if (SUCCEEDED(result)) {
        result = formSettings->put_IsGeneralAutofillEnabled(FALSE);
    }
    if (SUCCEEDED(result)) {
        result = SetBrowserUserAgent(behavior.Get(), contentPolicy->UserAgent(), originalUserAgent);
    }
    if (FAILED(result)) {
        failure = result;
    }
    ++pending;
    if (revision == 1) {
        RegisterBackspace();
        std::wstring source;
        result = LoadDocumentScript(IDR_SCROLLBAR_SCRIPT, source);
        if (SUCCEEDED(result)) {
            ++pending;
            result = browser->AddScriptToExecuteOnDocumentCreated(source.c_str(), this);
            if (FAILED(result)) {
                Invoke(result, nullptr);
            }
        } else {
            failure = result;
        }
    }
    if (refreshingBookmark) {
        Call(L"Network.enable", L"{}");
        Call(L"Network.setCacheDisabled", L"{\"cacheDisabled\":true}");
    }
    bypassServiceWorker = refreshingBookmark || BypassServiceWorker(pageAddress, textMode);
    const wchar_t* parameters = bypassServiceWorker ? L"{\"bypass\":true}" : L"{\"bypass\":false}";
    Call(L"Network.setBypassServiceWorker", parameters);
    Microsoft::WRL::ComPtr<BlockerCallback> callback = Microsoft::WRL::Make<BlockerCallback>(this,
        BlockerCallbackKind::Policy, revision);
    if (callback) {
        ++pending;
        contentPolicy->Apply(callback.Get());
    } else {
        failure = E_OUTOFMEMORY;
    }
    ConfigurePrivacyScript();
    Invoke(S_OK, nullptr);
}

/// Applies the current User-Agent selection to the active WebView.
void RequestPolicy::UpdateUserAgent() {
    if (!browser || !contentPolicy) {
        return;
    }
    Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
    HRESULT result = browser->get_Settings(&settings);
    if (SUCCEEDED(result)) {
        result = SetBrowserUserAgent(settings.Get(), contentPolicy->UserAgent(), originalUserAgent);
    }
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": could not refresh the browser user agent.\n");
    }
}

/// Installs the page keyboard handler in all frames using a private identifier for this tab.
void RequestPolicy::RegisterBackspace() {
    GUID id = {};
    HRESULT result = CoCreateGuid(&id);
    wchar_t identifier[40] = {};
    if (SUCCEEDED(result) && !StringFromGUID2(id, identifier, ARRAYSIZE(identifier))) {
        result = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    if (SUCCEEDED(result)) {
        backspaceMessage = std::wstring(L"back:") + identifier;
        std::wstring script = BackspaceScript;
        script.replace(script.find(BackspaceToken), BackspaceToken.size(), backspaceMessage);
        ++pending;
        result = browser->AddScriptToExecuteOnDocumentCreated(script.c_str(), this);
        if (FAILED(result)) {
            Invoke(result, nullptr);
        }
    } else {
        LogNetworkDiagnostic(L"Backspace registration failed: " + std::to_wstring(result));
    }
}

/// Accepts the Backspace command only from the current document of this WebView.
bool RequestPolicy::IsBackspaceMessage(const wchar_t* message, const wchar_t* source) const {
    if (!browser || !source || backspaceMessage.empty() || backspaceMessage != message) {
        return false;
    }
    PWSTR current = nullptr;
    HRESULT result = browser->get_Source(&current);
    bool same = SUCCEEDED(result) && current && !wcscmp(current, source);
    CoTaskMemFree(current);
    return same;
}

/// Updates only the network state of the existing document.
void RequestPolicy::UpdateOfflineMode() const {
    if (responses) {
        responses->UpdateOfflineMode();
    }
}

/// Completes a pending DevTools policy operation.
HRESULT STDMETHODCALLTYPE RequestPolicy::Invoke(HRESULT result, LPCWSTR) {
    if (FAILED(result)) {
        failure = result;
        wchar_t detail[128] = {};
        swprintf_s(detail, L"Request policy callback failed: 0x%08X (revision %llu)",
            static_cast<unsigned int>(result), static_cast<unsigned long long>(revision));
        LogNetworkDiagnostic(detail);
        OutputDebugStringW(detail);
    }
    --pending;
    if (pending == 0 && owner) {
        ready = SUCCEEDED(failure);
        PostMessageW(owner, PolicyReadyMessage, revision, static_cast<LPARAM>(failure));
    }
    return S_OK;
}

/// Applies the active policy to a WebView resource request.
HRESULT STDMETHODCALLTYPE RequestPolicy::Invoke(ICoreWebView2*,
        ICoreWebView2WebResourceRequestedEventArgs* arguments) {
    if (!owner) {
        return S_OK;
    }
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceRequest> request;
    HRESULT result = arguments->get_Request(&request);
    PWSTR uri = nullptr;
    if (SUCCEEDED(result)) {
        result = request->get_Uri(&uri);
    }
    std::wstring address;
    if (uri) {
        address = GopherClient::DisplayAddress(uri);
        CoTaskMemFree(uri);
    }
    bool source = IsNativeSource(address);
    if (source) {
        address.erase(0, wcslen(ViewSourcePrefix));
    }
    bool permitted = SUCCEEDED(result) && Allows(address);
    bool allowed = ready && permitted;
    if (allowed && IsNativeAddress(address)) {
        COREWEBVIEW2_WEB_RESOURCE_CONTEXT context = COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL;
        result = arguments->get_ResourceContext(&context);
        if (SUCCEEDED(result)) {
            PWSTR method = nullptr;
            result = request->get_Method(&method);
            allowed = SUCCEEDED(result) && method && !wcscmp(method, L"GET");
            CoTaskMemFree(method);
        }
        std::wstring page = pageAddress.substr(0, pageAddress.find(L'#'));
        std::wstring_view resource(address);
        if (allowed
                && SUCCEEDED(result)
                && source == viewSource
                && context == COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT
                && page == resource.substr(0, resource.find(L'#'))) {
            StopGopher();
            try {
                HWND target = nativeBookmark.empty() ? owner : nullptr;
                const std::wstring& url = nativeBookmark.empty() ? page : nativeBookmark;
                gopher = std::make_shared<GopherClient>(url, target, Profile(), Connection());
                result = GopherClient::Show(gopher, environment.Get(), arguments, target, source,
                    nativeResponse);
            } catch (const winrt::hresult_error& error) {
                result = error.code();
            } catch (const std::exception& error) {
                OutputDebugStringA(error.what());
                result = E_OUTOFMEMORY;
            }
            if (SUCCEEDED(result)) {
                return result;
            }
            StopGopher();
            browser->Stop();
            return result;
        }
        allowed = false;
    }
    if (!permitted && !address.empty()) {
        RecordBlockedRequest(pageAddress, address, L"WebView2");
    }
    bool filterable = address.starts_with(L"http://") || address.starts_with(L"https://");
    const BrowserSettings& settings = GetBrowserSettings();
    if (filterable && (!responses || !responses->NetworkReady())) {
        allowed = false;
    }
    bool setLanguage = filterable && !settings.acceptLanguage.empty();
    bool cookies = settings.SiteEnabled(pageHost, &ExtensionRule::cookies, settings.cookies);
    if (allowed && (!cookies || setLanguage)) {
        Microsoft::WRL::ComPtr<ICoreWebView2HttpRequestHeaders> headers;
        result = request->get_Headers(&headers);
        if (SUCCEEDED(result) && !cookies) {
            result = headers->SetHeader(L"Cookie", L"");
        }
        if (SUCCEEDED(result) && setLanguage) {
            result = headers->SetHeader(L"Accept-Language", settings.acceptLanguage.c_str());
        }
        allowed = SUCCEEDED(result);
    }
    if (allowed && filterable) {
        Microsoft::WRL::ComPtr<FilteredRequest> filtered = Microsoft::WRL::Make<FilteredRequest>();
        if (filtered) {
            return filtered->Start(contentPolicy.Get(), environment.Get(), arguments, pageAddress);
        }
        result = E_OUTOFMEMORY;
        allowed = false;
    }
    if (!allowed) {
        Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> denied;
        result = environment->CreateWebResourceResponse(nullptr, 403, L"Blocked by " PRODUCT_NAME,
            L"Content-Type: text/plain; charset=utf-8\r\nCache-Control: no-store", &denied);
        if (SUCCEEDED(result)) {
            result = arguments->put_Response(denied.Get());
        }
    }
    if (FAILED(result)) {
        browser->Stop();
        OutputDebugStringW(PRODUCT_NAME L": a failed network filter stopped navigation.\n");
    }
    return result;
}

/// Completes the active blocker update after the WebView responds.
void RequestPolicy::BlockerReady(HRESULT result, UINT64 generation) {
    if (SUCCEEDED(result) && browser && owner && generation == revision) {
        RemoveBlockerScripts();
        ConfigureBlockerScript(contentPolicy->MainScript(), false, generation);
        ConfigureBlockerScript(contentPolicy->IsolatedScript(), true, generation);
        ++pending;
        HRESULT configured = responses->Apply(this, textMode);
        if (FAILED(configured)) {
            Invoke(configured, nullptr);
        }
    }
    Invoke(result, nullptr);
}

/// Registers the blocker script for the selected execution world.
void RequestPolicy::ConfigureBlockerScript(const std::wstring& script, bool isolated, UINT64 generation) {
    if (script.empty()) {
        return;
    }
    Microsoft::WRL::ComPtr<BlockerCallback> callback = Microsoft::WRL::Make<BlockerCallback>(this,
        isolated ? BlockerCallbackKind::Isolated : BlockerCallbackKind::Main, generation);
    if (!callback) {
        failure = E_OUTOFMEMORY;
        return;
    }
    ++pending;
    HRESULT result = S_OK;
    if (isolated) {
        try {
            using namespace winrt::Windows::Data::Json;
            JsonObject arguments;
            arguments.SetNamedValue(L"source", JsonValue::CreateStringValue(script));
            arguments.SetNamedValue(L"worldName",
                JsonValue::CreateStringValue(PRODUCT_NAME L" Content Blocker"));
            result = browser->CallDevToolsProtocolMethod(L"Page.addScriptToEvaluateOnNewDocument",
                arguments.Stringify().c_str(), callback.Get());
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    } else {
        result = browser->AddScriptToExecuteOnDocumentCreated(script.c_str(), callback.Get());
    }
    if (FAILED(result)) {
        BlockerScriptRegistered(result, L"", isolated, generation);
    }
}

/// Records the identifier returned for the matching blocker script.
void RequestPolicy::BlockerScriptRegistered(HRESULT result, const std::wstring& id, bool isolated,
    UINT64 generation) {
    if (SUCCEEDED(result) && browser) {
        if (generation == revision && owner) {
            if (isolated) {
                blockerIsolatedScript = id;
            } else {
                blockerMainScript = id;
            }
        } else if (isolated) {
            std::wstring arguments = L"{\"identifier\":\"" + id + L"\"}";
            result = browser->CallDevToolsProtocolMethod(L"Page.removeScriptToEvaluateOnNewDocument",
                arguments.c_str(), nullptr);
        } else {
            result = browser->RemoveScriptToExecuteOnDocumentCreated(id.c_str());
        }
    }
    Invoke(result, nullptr);
}

/// Removes previously registered blocker scripts from the WebView.
void RequestPolicy::RemoveBlockerScripts() {
    if (!blockerMainScript.empty()) {
        HRESULT result = browser->RemoveScriptToExecuteOnDocumentCreated(blockerMainScript.c_str());
        blockerMainScript.clear();
        if (FAILED(result)) {
            failure = result;
        }
    }
    if (!blockerIsolatedScript.empty()) {
        std::wstring arguments = L"{\"identifier\":\"" + blockerIsolatedScript + L"\"}";
        Call(L"Page.removeScriptToEvaluateOnNewDocument", arguments);
        blockerIsolatedScript.clear();
    }
}

/// Returns the native transfer associated with this request policy.
std::shared_ptr<GopherClient> RequestPolicy::CurrentGopher() const {
    return gopher;
}

/// Retrieves the next pending status update from the native transfer.
bool RequestPolicy::NextGopherProgress(GopherProgress& update) const {
    return gopher && gopher->NextProgress(update);
}

/// Cancels and releases the current native transfer.
void RequestPolicy::StopGopher() {
    if (gopher) {
        gopher->Cancel();
        gopher.reset();
    }
}

/// Removes policy handlers and releases the browser references.
void RequestPolicy::Close() {
    StopGopher();
    if (responses) {
        responses->Close();
        responses.Reset();
    }
    if (contentPolicy && !refreshingBookmark) {
        contentPolicy->UnregisterClient(owner);
    }
    owner = nullptr;
    if (browser) {
        RemoveBlockerScripts();
        if (!privacyScript.empty()) {
            browser->RemoveScriptToExecuteOnDocumentCreated(privacyScript.c_str());
            privacyScript.clear();
        }
        if (requestToken.value) {
            browser->remove_WebResourceRequested(requestToken);
        }
        browser->RemoveWebResourceRequestedFilterWithRequestSourceKinds(L"*",
            COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL, COREWEBVIEW2_WEB_RESOURCE_REQUEST_SOURCE_KINDS_ALL);
    }
    browser.Reset();
    originalUserAgent.clear();
    environment.Reset();
    contentPolicy.Reset();
}

/// Registers the privacy script for future documents in this WebView.
void RequestPolicy::ConfigurePrivacyScript() {
    ++scriptGeneration;
    if (!privacyScript.empty()) {
        HRESULT result = browser->RemoveScriptToExecuteOnDocumentCreated(privacyScript.c_str());
        privacyScript.clear();
        if (FAILED(result)) {
            failure = result;
        }
    }
    const BrowserSettings& settings = GetBrowserSettings();
    if (!settings.blockThirdParty) {
        return;
    }
    std::wstring source;
    HRESULT result = LoadDocumentScript(IDR_PRIVACY_SCRIPT, source);
    if (FAILED(result)) {
        failure = result;
        return;
    }
    source.replace(source.find(L"__STRICT__"), 10, settings.blockThirdParty ? L"true" : L"false");
    Microsoft::WRL::ComPtr<ScriptRegistration> callback =
        Microsoft::WRL::Make<ScriptRegistration>(this, scriptGeneration);
    if (!callback) {
        failure = E_OUTOFMEMORY;
        return;
    }
    ++pending;
    result = browser->AddScriptToExecuteOnDocumentCreated(source.c_str(), callback.Get());
    if (FAILED(result)) {
        ScriptRegistered(result, nullptr, scriptGeneration);
    }
}

/// Applies the privacy-script result to the matching generation.
void RequestPolicy::ScriptRegistered(HRESULT result, LPCWSTR id, UINT64 generation) {
    if (SUCCEEDED(result) && browser) {
        if (generation == scriptGeneration && owner) {
            privacyScript = id;
        } else {
            result = browser->RemoveScriptToExecuteOnDocumentCreated(id);
        }
    }
    Invoke(result, nullptr);
}
