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

#include "ConnectionStatus.h"
#include "ContentPolicy.h"
#include APPLICATION_HEADER
#include "ImageTools.h"
#include "Localization.h"
#include "NetworkRules.h"
#include "GopherClient.h"
#include "SettingsStorage.h"
#include "StatusIndicators.h"
#include <commctrl.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <vector>
#include <algorithm>

using namespace winrt::Windows::Data::Json;

static constexpr UINT_PTR DEFAULT_FAVICON_TIMER = 3;
static constexpr UINT FAVICON_SETTLE_DELAY = 150;

/// Removes the fragment before comparing or tracking a request address.
static std::wstring WithoutFragment(const std::wstring& uri) {
    return uri.substr(0, uri.find(L'#'));
}

/// Initializes the state used to report the page's connection progress.
ConnectionStatus::ConnectionStatus()
        : status(nullptr),
        lookupEvent(nullptr),
        lookupCancellation(nullptr),
        winsockStarted(false),
        lookupPending(false),
        loading(false),
        connected(false),
        lookup{},
        addresses(nullptr),
        statusToken{},
        responseToken{} {}

/// Releases connection monitoring and any pending name lookup.
ConnectionStatus::~ConnectionStatus() {
    Close();
    if (lookupEvent) {
        CloseHandle(lookupEvent);
    }
    if (winsockStarted) {
        WSACleanup();
    }
}

/// Records a failure while monitoring the current connection.
void ConnectionStatus::Diagnose(const wchar_t* operation, HRESULT result) {
    if (FAILED(result)) {
        wchar_t message[256] = {};
        swprintf_s(message, PRODUCT_NAME L": %s: 0x%08X\n", operation, static_cast<unsigned int>(result));
        OutputDebugStringW(message);
    }
}

/// Subscribes to the WebView events needed to track connection status.
HRESULT ConnectionStatus::Initialize(ICoreWebView2* webView, HWND control, HWND owner) {
    window = owner;
    status = control;
    HRESULT result = webView->QueryInterface(IID_PPV_ARGS(&browser));
    if (SUCCEEDED(result)) {
        result = browser->add_StatusBarTextChanged(this, &statusToken);
    }
    Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(result)) {
        result = webView->get_Settings(&settings);
    }
    if (SUCCEEDED(result)) {
        result = settings->put_IsStatusBarEnabled(FALSE);
    }
    if (SUCCEEDED(result)) {
        result = webView->GetDevToolsProtocolEventReceiver(L"Network.responseReceived", &responses);
    }
    if (SUCCEEDED(result)) {
        result = responses->add_DevToolsProtocolEventReceived(this, &responseToken);
    }
    if (SUCCEEDED(result)) {
        result = webView->GetDevToolsProtocolEventReceiver(L"Network.requestWillBeSent", &requests);
    }
    if (SUCCEEDED(result)) {
        result = requests->add_DevToolsProtocolEventReceived(this, &requestToken);
    }
    if (SUCCEEDED(result)) {
        result = webView->GetDevToolsProtocolEventReceiver(L"Network.requestWillBeSentExtraInfo", &sent);
    }
    if (SUCCEEDED(result)) {
        result = sent->add_DevToolsProtocolEventReceived(this, &sentToken);
    }
    if (SUCCEEDED(result)) {
        result = webView->GetDevToolsProtocolEventReceiver(L"Network.loadingFinished", &finished);
    }
    if (SUCCEEDED(result)) {
        result = finished->add_DevToolsProtocolEventReceived(this, &finishedToken);
    }
    if (SUCCEEDED(result)) {
        result = webView->GetDevToolsProtocolEventReceiver(L"Network.loadingFailed", &failed);
    }
    if (SUCCEEDED(result)) {
        result = failed->add_DevToolsProtocolEventReceived(this, &failedToken);
    }
    if (SUCCEEDED(result)) {
        result = webView->CallDevToolsProtocolMethod(L"Network.enable", L"{}", this);
    }
    if (FAILED(result)) {
        Close();
        return result;
    }
    HRESULT securityResult = webView->GetDevToolsProtocolEventReceiver(
        L"Security.visibleSecurityStateChanged", &security);
    if (SUCCEEDED(securityResult)) {
        securityResult = security->add_DevToolsProtocolEventReceived(this, &securityToken);
    }
    if (SUCCEEDED(securityResult)) {
        securityResult = webView->CallDevToolsProtocolMethod(L"Security.enable", L"{}", this);
    }
    Diagnose(L"Track page security", securityResult);
    HRESULT certificateResult = webView->GetDevToolsProtocolEventReceiver(L"Security.certificateError",
        &certificates);
    if (SUCCEEDED(certificateResult)) {
        certificateResult = certificates->add_DevToolsProtocolEventReceived(this, &certificateToken);
    }
    Diagnose(L"Track server certificate errors", certificateResult);
    WSADATA data = {};
    int error = WSAStartup(MAKEWORD(2, 2), &data);
    if (error != 0) {
        return HRESULT_FROM_WIN32(error);
    }
    winsockStarted = true;
    lookupEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (lookupEvent) {
        return S_OK;
    }
    return HRESULT_FROM_WIN32(GetLastError());
}

/// Updates the progress message shown in the status bar.
void ConnectionStatus::Display() {
    ULONGLONG now = GetTickCount64();
    if (!noticePersistent && noticeExpires && now >= noticeExpires) {
        notice.clear();
        noticeExpires = 0;
    }
    if (window) {
        KillTimer(window, CONNECTION_NOTICE_TIMER);
        if (!noticePersistent && noticeExpires) {
            UINT delay = static_cast<UINT>(std::max<ULONGLONG>(1, noticeExpires - now));
            if (!SetTimer(window, CONNECTION_NOTICE_TIMER, delay, nullptr)) {
                Diagnose(L"Schedule status expiry", HRESULT_FROM_WIN32(GetLastError()));
            }
        }
    }
    if (!status || !visible) {
        return;
    }
    if (!hoveredLink.empty()) {
        SetStatusLink(status, hoveredLink);
        return;
    }
    std::wstring caption;
    if (noticePersistent && !notice.empty()) {
        caption = notice;
    } else if (loading) {
        caption = T(navigationMessage);
        size_t field = caption.find(L"%1");
        if (field != std::wstring::npos) {
            const std::wstring& value = navigationDetail.empty() ? navigationUri : navigationDetail;
            caption.replace(field, 2, value);
        } else {
            caption += navigationDetail;
            if (navigationMessage == TXT_LOOKING_UP_SERVER
                    || navigationMessage == TXT_DOWNLOADING_FROM_SERVER) {
                caption += L"...";
            }
        }
    } else if (activeDownloads) {
        caption = T(TXT_DOWNLOADING_FILE);
    } else {
        caption = notice;
    }
    SendMessageW(status, SB_SETTEXTW, StatusMessagePart, reinterpret_cast<LPARAM>(caption.c_str()));
}

/// Tracks active downloads and updates the status text when a transfer starts or ends.
void ConnectionStatus::UpdateDownloads(bool started) {
    if (started) {
        ++activeDownloads;
        if (!noticePersistent) {
            notice.clear();
            noticeExpires = 0;
        }
    } else {
        --activeDownloads;
    }
    Display();
}

/// Regenerates the current connection status in the selected language.
void ConnectionStatus::RefreshLanguage() {
    Display();
}

/// Updates the current stage of the page's connection progress.
void ConnectionStatus::SetProgress(TextId text, const std::wstring& detail) {
    navigationMessage = text;
    navigationDetail = detail;
    Display();
}

/// Records that the tracked request reached the server connection stage.
void ConnectionStatus::RequestSent(const std::wstring& identifier) {
    if (identifier == requestId && !identifier.empty()) {
        if (!connected) {
            connected = true;
            SetProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
        }
    } else {
        sentRequests.insert(identifier);
    }
}

/// Reports the source of the response received by WebView.
void ConnectionStatus::ShowResponseProgress(const JsonObject& response) {
    connected = true;
    std::wstring address(response.GetNamedString(L"remoteIPAddress", L""));
    if (response.GetNamedBoolean(L"fromDiskCache", false)) {
        SetProgress(TXT_LOADING_FROM_CACHE);
    } else if (response.GetNamedBoolean(L"fromServiceWorker", false)) {
        SetProgress(TXT_NAVIGATION_LOADING);
    } else if (address.empty()) {
        SetProgress(TXT_DOWNLOADING_PAGE);
    } else {
        SetProgress(TXT_DOWNLOADING_FROM_SERVER, address);
    }
}

/// Cancels the pending host lookup.
void ConnectionStatus::CancelLookup() {
    if (lookupWait) {
        if (!UnregisterWaitEx(lookupWait, INVALID_HANDLE_VALUE)) {
            Diagnose(L"Disconnect DNS completion", HRESULT_FROM_WIN32(GetLastError()));
        }
        lookupWait = nullptr;
    }
    if (lookupPending) {
        if (WaitForSingleObject(lookupEvent, 0) != WAIT_OBJECT_0) {
            int result = GetAddrInfoExCancel(&lookupCancellation);
            Diagnose(L"Cancel DNS lookup", HRESULT_FROM_WIN32(result));
            WaitForSingleObject(lookupEvent, INFINITE);
        }
        lookupPending = false;
    }
    if (addresses) {
        FreeAddrInfoExW(addresses);
        addresses = nullptr;
    }
    lookupCancellation = nullptr;
}

/// Starts resolving the host of the current navigation.
void ConnectionStatus::StartLookup(const std::wstring& host) {
    if (!lookupEvent) {
        return;
    }
    ++lookupGeneration;
    ResetEvent(lookupEvent);
    lookup = {};
    lookup.hEvent = lookupEvent;
    ADDRINFOEXW hints = {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    timeval timeout = { NetworkTimeout / 1000, 0 };
    int result = GetAddrInfoExW(host.c_str(), nullptr, NS_DNS, nullptr, &hints, &addresses,
        &timeout, &lookup, nullptr, &lookupCancellation);
    lookupResult = result;
    if (result == WSA_IO_PENDING) {
        lookupPending = true;
        if (!RegisterWaitForSingleObject(&lookupWait, lookupEvent, LookupReady, this, INFINITE,
            WT_EXECUTEONLYONCE)) {
            Diagnose(L"Watch DNS completion", HRESULT_FROM_WIN32(GetLastError()));
            CancelLookup();
        }
    } else if (result == 0) {
        lookupPending = true;
        SetEvent(lookupEvent);
        CompleteLookup(lookupGeneration);
    } else {
        Diagnose(L"Resolve connection address", HRESULT_FROM_WIN32(result));
    }
}

/// Starts tracking connection progress for the new navigation.
void ConnectionStatus::Begin(const std::wstring& uri, bool fromCache, bool text) {
    textMode = text;
    CancelLookup();
    navigationUri = WithoutFragment(uri);
    documentResponse = nullptr;
    certificateError = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
    visibleSecurity = nullptr;
    hoveredLink.clear();
    notice.clear();
    noticePersistent = false;
    noticeExpires = 0;
    loading = !fromCache;
    connected = false;
    requestId.clear();
    sentRequests.clear();
    faviconRequests.clear();
    pageComplete = false;
    if (window) {
        KillTimer(window, DEFAULT_FAVICON_TIMER);
    }
    SetDefaultFaviconReady(false);
    if (fromCache) {
        return;
    }
    nativeConnection = IsNativeAddress(navigationUri) || IsNativeSource(navigationUri);
    if (nativeConnection) {
        SetProgress(TXT_NAVIGATION_LOADING);
        return;
    }
    std::wstring host = GetNavigationHost(uri);
    if (host.empty() || IsWorkingOffline()) {
        SetProgress(TXT_NAVIGATION_LOADING);
        return;
    }
    SetProgress(TXT_LOOKING_UP_SERVER, host);
    if (StartupBrowserSettings().proxyMode == ProxyMode::Direct) {
        StartLookup(host);
    }
}

/// Receives the result of the pending name lookup.
void CALLBACK ConnectionStatus::LookupReady(void* context, BOOLEAN) {
    ConnectionStatus* connection = static_cast<ConnectionStatus*>(context);
    if (!PostMessageW(connection->window, CONNECTION_LOOKUP_READY, connection->lookupGeneration, 0)) {
        Diagnose(L"Post DNS completion", HRESULT_FROM_WIN32(GetLastError()));
    }
}

/// Updates the connection progress when its timer expires.
void ConnectionStatus::HandleTimer(UINT_PTR timer) {
    if (timer == CONNECTION_NOTICE_TIMER) {
        Display();
    } else if (timer == DEFAULT_FAVICON_TIMER) {
        KillTimer(window, DEFAULT_FAVICON_TIMER);
        if (pageComplete && faviconRequests.empty()) {
            SetDefaultFaviconReady(true);
        }
    }
}

/// Formats an HTTP status code with its description for the browser status bar.
std::wstring ConnectionStatus::HttpStatusMessage(int status) {
    std::wstring code = std::to_wstring(status);
    std::wstring message = L"HTTP " + code;
    std::wstring detail;
    if (status == 401) {
        detail = T(TXT_THE_SERVER_REQUIRES_VALID_CREDENTIALS);
    } else if (status == 407) {
        detail = T(TXT_THE_PROXY_SERVER_REQUIRES_VALID_CREDENTIALS);
    } else {
        const wchar_t* locale = LanguageLocale(static_cast<AppLanguage>(GetApplicationLanguage()));
        LANGID language = LANGIDFROMLCID(LocaleNameToLCID(locale, 0));
        DWORD flags = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
        HRESULT result = MAKE_HRESULT(SEVERITY_ERROR, FACILITY_HTTP, status);
        wchar_t text[512] = {};
        if (FormatMessageW(flags, nullptr, result, language, text, ARRAYSIZE(text), nullptr)) {
            detail = text;
            detail.resize(detail.find_last_not_of(L"\r\n .") + 1);
            std::wstring suffix = L" (" + code + L")";
            if (detail.ends_with(suffix)) {
                detail.resize(detail.size() - suffix.size());
            }
        }
    }
    if (!detail.empty()) {
        message += L" — " + detail;
    }
    return message;
}

/// Marks connection tracking complete for the current page.
void ConnectionStatus::CompletePage() {
    pageComplete = true;
    ScheduleDefaultFavicon();
}

/// Indicates whether the tab can show its fallback icon.
bool ConnectionStatus::CanUseDefaultFavicon() const {
    return defaultFaviconReady;
}

/// Lets WebView2 report a discovered icon after a navigation or completed image request.
void ConnectionStatus::ScheduleDefaultFavicon() {
    if (window
            && pageComplete
            && faviconRequests.empty()
            && !SetTimer(window, DEFAULT_FAVICON_TIMER, FAVICON_SETTLE_DELAY, nullptr)) {
        Diagnose(L"Schedule default favicon", HRESULT_FROM_WIN32(GetLastError()));
        SetDefaultFaviconReady(true);
    }
}

/// Updates when the fallback icon may be shown for the loaded page.
void ConnectionStatus::SetDefaultFaviconReady(bool ready) {
    if (defaultFaviconReady != ready) {
        defaultFaviconReady = ready;
        PostMessageW(GetAncestor(window, GA_ROOT), BrowserFaviconChangedMessage,
            reinterpret_cast<WPARAM>(window), 0);
    }
}

/// Finishes the host lookup and advances the connection status.
void ConnectionStatus::CompleteLookup(UINT_PTR generation) {
    if (generation != lookupGeneration
            || !lookupPending
            || WaitForSingleObject(lookupEvent, 0) != WAIT_OBJECT_0) {
        return;
    }
    int result = lookupResult;
    if (result == WSA_IO_PENDING) {
        result = GetAddrInfoExOverlappedResult(&lookup);
    }
    lookupPending = false;
    if (result == 0 && loading && !connected) {
        std::vector<std::wstring> unique;
        for (PADDRINFOEXW entry = addresses; entry; entry = entry->ai_next) {
            wchar_t numeric[NI_MAXHOST] = {};
            result = GetNameInfoW(entry->ai_addr, static_cast<socklen_t>(entry->ai_addrlen),
                numeric, ARRAYSIZE(numeric), nullptr, 0, NI_NUMERICHOST);
            if (result == 0 && std::find(unique.begin(), unique.end(), numeric) == unique.end()) {
                unique.push_back(std::wstring(numeric));
            }
        }
        std::wstring text;
        for (const std::wstring& address : unique) {
            if (!text.empty()) {
                text += L", ";
            }
            text += address;
        }
        if (!text.empty()) {
            SetProgress(TXT_CONNECTING_TO_SERVER, text);
        }
    } else if (result != 0) {
        Diagnose(L"Complete DNS lookup", HRESULT_FROM_WIN32(result));
    }
    CancelLookup();
}

/// Controls whether this page's connection progress is displayed.
void ConnectionStatus::SetVisible(bool enabled) {
    visible = enabled;
    if (!visible) {
        hoveredLink.clear();
        if (!noticePersistent) {
            notice.clear();
            noticeExpires = 0;
        }
    }
    Display();
}

/// Updates the status bar with the requested text.
void ConnectionStatus::SetMessage(const wchar_t* message, bool persistent) {
    if (!persistent && noticePersistent && !notice.empty()) {
        return;
    }
    if (!persistent && (!visible || !hoveredLink.empty())) {
        notice.clear();
        noticeExpires = 0;
        return;
    }
    notice = message;
    noticePersistent = persistent;
    noticeExpires = persistent || notice.empty() ? 0 : GetTickCount64() + StatusNoticeDuration;
    Display();
}

/// Clears a persistent notice when its matching message is acknowledged.
void ConnectionStatus::Acknowledge(const wchar_t* message, bool clear) {
    if (noticePersistent && notice == message) {
        noticePersistent = false;
        SetMessage(clear ? L"" : message);
    }
}

/// Ends tracking for the current navigation.
void ConnectionStatus::End(const wchar_t* message, bool persistent) {
    loading = false;
    CancelLookup();
    navigationDetail.clear();
    if (persistent) {
        hoveredLink.clear();
    }
    requestId.clear();
    sentRequests.clear();
    if (noticePersistent && !persistent) {
        Display();
        return;
    }
    SetMessage(message, persistent);
}

/// Unsubscribes connection handlers and clears their state.
void ConnectionStatus::Close() {
    if (certificates && certificateToken.value != 0) {
        certificates->remove_DevToolsProtocolEventReceived(certificateToken);
        certificateToken = {};
    }
    certificates.Reset();
    if (security && securityToken.value != 0) {
        security->remove_DevToolsProtocolEventReceived(securityToken);
        securityToken = {};
    }
    security.Reset();
    if (browser && statusToken.value != 0) {
        Diagnose(L"Disconnect status events", browser->remove_StatusBarTextChanged(statusToken));
        statusToken = {};
    }
    if (responses && responseToken.value != 0) {
        HRESULT result = responses->remove_DevToolsProtocolEventReceived(responseToken);
        Diagnose(L"Disconnect network events", result);
        responseToken = {};
    }
    if (requests && requestToken.value != 0) {
        HRESULT result = requests->remove_DevToolsProtocolEventReceived(requestToken);
        Diagnose(L"Disconnect request events", result);
        requestToken = {};
    }
    if (sent && sentToken.value != 0) {
        HRESULT result = sent->remove_DevToolsProtocolEventReceived(sentToken);
        Diagnose(L"Disconnect sent-request events", result);
        sentToken = {};
    }
    if (finished && finishedToken.value != 0) {
        HRESULT result = finished->remove_DevToolsProtocolEventReceived(finishedToken);
        Diagnose(L"Disconnect finished-request events", result);
        finishedToken = {};
    }
    if (failed && failedToken.value != 0) {
        HRESULT result = failed->remove_DevToolsProtocolEventReceived(failedToken);
        Diagnose(L"Disconnect failed-request events", result);
        failedToken = {};
    }
    responses.Reset();
    requests.Reset();
    sent.Reset();
    finished.Reset();
    failed.Reset();
    sentRequests.clear();
    faviconRequests.clear();
    browser.Reset();
    CancelLookup();
    if (window) {
        KillTimer(window, CONNECTION_NOTICE_TIMER);
        KillTimer(window, DEFAULT_FAVICON_TIMER);
    }
    window = nullptr;
    status = nullptr;
}

/// Shows a page or menu link in place of a temporary status notice.
void ConnectionStatus::SetHoveredLink(const std::wstring& link) {
    hoveredLink = link;
    if (!hoveredLink.empty() && !noticePersistent) {
        notice.clear();
        noticeExpires = 0;
    }
    Display();
}

/// Handles a WebView change notification related to connection tracking.
HRESULT STDMETHODCALLTYPE ConnectionStatus::Invoke(ICoreWebView2*, IUnknown*) {
    if (browser && visible) {
        PWSTR text = nullptr;
        HRESULT result = browser->get_StatusBarText(&text);
        if (SUCCEEDED(result)) {
            SetHoveredLink(GopherClient::DisplayAddress(text ? text : L""));
        }
        CoTaskMemFree(text);
        Diagnose(L"Read hovered link", result);
    }
    return S_OK;
}

/// Returns the main document's certificate failure before the response filter cancels navigation.
COREWEBVIEW2_WEB_ERROR_STATUS ConnectionStatus::CertificateError() const {
    return certificateError;
}

/// Returns the recorded network response for the current document.
JsonObject ConnectionStatus::GetDocumentResponse(const std::wstring& uri) const {
    if (WithoutFragment(uri) == navigationUri) {
        return documentResponse;
    }
    return nullptr;
}

/// Returns Chromium's latest visible security state for the current document.
JsonObject ConnectionStatus::GetVisibleSecurity() const {
    return visibleSecurity;
}

/// Processes DevTools events for the monitored document.
HRESULT STDMETHODCALLTYPE ConnectionStatus::Invoke(ICoreWebView2*,
    ICoreWebView2DevToolsProtocolEventReceivedEventArgs* arguments) {
    if (!window) {
        return S_OK;
    }
    PWSTR json = nullptr;
    HRESULT result = arguments->get_ParameterObjectAsJson(&json);
    if (FAILED(result)) {
        Diagnose(L"Read network response", result);
        return S_OK;
    }
    try {
        JsonObject event;
        if (JsonObject::TryParse(json, event)) {
            std::wstring identifier(event.GetNamedString(L"requestId", L""));
            if (loading && !nativeConnection && event.HasKey(L"errorType")) {
                std::wstring uri(event.GetNamedString(L"requestURL", L""));
                if (WithoutFragment(uri) == navigationUri) {
                    winrt::hstring error = event.GetNamedString(L"errorType");
                    if (error == L"ERR_CERT_COMMON_NAME_INVALID") {
                        certificateError = COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_COMMON_NAME_IS_INCORRECT;
                    } else if (error == L"ERR_CERT_DATE_INVALID") {
                        certificateError = COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_EXPIRED;
                    } else if (error == L"ERR_CERT_REVOKED") {
                        certificateError = COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_REVOKED;
                    } else {
                        certificateError = COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_IS_INVALID;
                    }
                }
            } else if (event.HasKey(L"visibleSecurityState")) {
                visibleSecurity = event.GetNamedObject(L"visibleSecurityState");
            } else if (event.HasKey(L"request")
                    && event.GetNamedString(L"type", L"") == L"Other"
                    && event.GetNamedObject(L"initiator").GetNamedString(L"type", L"") == L"other") {
                std::wstring documentUri(event.GetNamedString(L"documentURL", L""));
                if (WithoutFragment(documentUri) == navigationUri) {
                    faviconRequests.insert(identifier);
                    KillTimer(window, DEFAULT_FAVICON_TIMER);
                    SetDefaultFaviconReady(false);
                }
            } else if ((event.HasKey(L"encodedDataLength") || event.HasKey(L"errorText"))
                    && faviconRequests.erase(identifier)) {
                ScheduleDefaultFavicon();
            }
            if (loading && !nativeConnection && event.HasKey(L"request")) {
                JsonObject request = event.GetNamedObject(L"request");
                std::wstring uri(request.GetNamedString(L"url", L""));
                if (event.GetNamedString(L"type", L"") == L"Document"
                        && WithoutFragment(uri) == navigationUri) {
                    requestId = identifier;
                    if (sentRequests.erase(identifier)) {
                        RequestSent(identifier);
                    }
                } else {
                    sentRequests.erase(identifier);
                }
            } else if (loading && !nativeConnection && event.HasKey(L"associatedCookies")) {
                RequestSent(identifier);
            } else if (loading
                    && event.HasKey(L"response")
                    && event.GetNamedString(L"type", L"") == L"Document"
                    && (!documentResponse || !textMode)) {
                JsonObject response = event.GetNamedObject(L"response");
                std::wstring uri(response.GetNamedString(L"url", L""));
                if (WithoutFragment(uri) == navigationUri && (requestId.empty() || requestId == identifier)) {
                    documentResponse = response;
                    if (!nativeConnection) {
                        ShowResponseProgress(response);
                    }
                }
            }
        }
    } catch (const winrt::hresult_error& error) {
        Diagnose(L"Parse network progress", error.code());
    }
    CoTaskMemFree(json);
    return S_OK;
}

/// Receives completion of a DevTools setup command.
HRESULT STDMETHODCALLTYPE ConnectionStatus::Invoke(HRESULT result, LPCWSTR) {
    Diagnose(L"Enable Chromium network events", result);
    return S_OK;
}
