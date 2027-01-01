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

#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>
#include <set>
#include <winrt/Windows.Data.Json.h>
#include "Localization.h"

inline constexpr UINT CONNECTION_LOOKUP_READY = WM_APP + 49;
inline constexpr UINT_PTR CONNECTION_NOTICE_TIMER = 2;

class ConnectionStatus final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2StatusBarTextChangedEventHandler,
        ICoreWebView2DevToolsProtocolEventReceivedEventHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    ConnectionStatus();
    ~ConnectionStatus();
    HRESULT Initialize(ICoreWebView2* browser, HWND status, HWND owner);
    void Begin(const std::wstring& uri, bool fromCache, bool text, bool direct);
    void SetProgress(TextId text, const std::wstring& detail = L"");
    void End(const wchar_t* message, bool persistent = false);
    static std::wstring HttpStatusMessage(int status);
    void CompletePage();
    void UpdateDownloads(bool started);
    bool CanUseDefaultFavicon() const;
    COREWEBVIEW2_WEB_ERROR_STATUS CertificateError() const;
    winrt::Windows::Data::Json::JsonObject GetDocumentResponse(const std::wstring& uri) const;
    winrt::Windows::Data::Json::JsonObject GetVisibleSecurity() const;
    void SetMessage(const wchar_t* message, bool persistent = false);
    void SetHoveredLink(const std::wstring& link);
    void Acknowledge(const wchar_t* message, bool clear = false);
    void HandleTimer(UINT_PTR timer);
    void CompleteLookup(UINT_PTR generation);
    void SetVisible(bool visible);
    void RefreshLanguage();
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender, IUnknown* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2DevToolsProtocolEventReceivedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    static void CALLBACK LookupReady(void* context, BOOLEAN timedOut);
    void Display();
    void RequestSent(const std::wstring& identifier);
    void ShowResponseProgress(const winrt::Windows::Data::Json::JsonObject& response);
    void ScheduleDefaultFavicon();
    void SetDefaultFaviconReady(bool ready);
    void CancelLookup();
    void StartLookup(const std::wstring& host);
    static void Diagnose(const wchar_t* operation, HRESULT result);

    HWND window = nullptr;
    HWND status;
    HANDLE lookupEvent;
    HANDLE lookupCancellation;
    HANDLE lookupWait = nullptr;
    UINT_PTR lookupGeneration = 0;
    bool winsockStarted;
    bool lookupPending;
    int lookupResult = 0;
    size_t activeDownloads = 0;
    bool loading;
    bool connected;
    bool nativeConnection = false;
    bool textMode = false;
    bool visible = true;
    bool noticePersistent = false;
    bool pageComplete = false;
    bool defaultFaviconReady = false;
    ULONGLONG noticeExpires = 0;
    TextId navigationMessage = TXT_NAVIGATION_LOADING;
    COREWEBVIEW2_WEB_ERROR_STATUS certificateError = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
    OVERLAPPED lookup;
    PADDRINFOEXW addresses;
    std::wstring requestId;
    std::wstring navigationUri;
    std::wstring navigationDetail;
    std::wstring hoveredLink;
    std::wstring notice;
    std::set<std::wstring> sentRequests;
    std::set<std::wstring> faviconRequests;
    Microsoft::WRL::ComPtr<ICoreWebView2_12> browser;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> responses;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> requests;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> sent;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> finished;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> failed;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> security;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> certificates;
    winrt::Windows::Data::Json::JsonObject documentResponse{ nullptr };
    winrt::Windows::Data::Json::JsonObject visibleSecurity{ nullptr };
    EventRegistrationToken securityToken = {};
    EventRegistrationToken certificateToken = {};
    EventRegistrationToken requestToken = {};
    EventRegistrationToken sentToken = {};
    EventRegistrationToken statusToken;
    EventRegistrationToken responseToken;
    EventRegistrationToken finishedToken = {};
    EventRegistrationToken failedToken = {};
};
