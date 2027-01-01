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

#include <windows.h>
#include <commctrl.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>
#include <vector>

inline constexpr UINT ContentFiltersChangedMessage = WM_APP + 40;
inline constexpr UINT BrowserVersionChangedMessage = WM_APP + 99;
inline constexpr UINT WorkOfflineChangedMessage = WM_APP + 106;

bool IsWorkingOffline();
void SetWorkingOffline(bool offline);

struct BrowserContainer;

class ContentPolicy final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ProfileAddBrowserExtensionCompletedHandler,
        ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
        ICoreWebView2WebMessageReceivedEventHandler,
        ICoreWebView2NavigationCompletedEventHandler,
        ICoreWebView2WebResourceRequestedEventHandler> {

public:
    HRESULT Initialize(ICoreWebView2* browser, ICoreWebView2Environment* environment, HWND owner);
    void Apply(ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* callback);
    bool FiltersResponses() const;
    HRESULT PostDownloadMessage(const std::wstring& json, bool start) const;
    HRESULT ExecuteResponse(const std::wstring& request,
        ICoreWebView2ExecuteScriptCompletedHandler* callback);
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2WebResourceRequestedEventArgs* arguments) override;
    BrowserContainer* container = nullptr;
    void Close();
    void RequestFilterUpdate();
    void UpdateOfflineMode() const;
    std::wstring OptionsUrl() const;
    bool OwnsResource(const std::wstring& address) const;
    std::wstring UserAgent() const;
    void RegisterClient(HWND client);
    void UnregisterClient(HWND client);
    const std::wstring& MainScript() const;
    const std::wstring& IsolatedScript() const;
    HRESULT ExecuteFilter(const std::wstring& request, ICoreWebView2ExecuteScriptCompletedHandler* callback);
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2BrowserExtension* extension) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller* controller) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2WebMessageReceivedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NavigationCompletedEventArgs* arguments) override;

private:
    static LRESULT CALLBACK OwnerProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    HRESULT InstallPreparedExtension();
    void Navigate();
    void Configure();
    void UpdateBrowserVersion(const std::wstring& message);
    static void RecordBlock(const wchar_t* json);
    void Complete(HRESULT result);

    HWND owner = nullptr;
    HRESULT failure = S_OK;
    bool applying = false;
    bool pageReady = false;
    bool refreshFilters = false;
    bool filtersResponses = false;
    ULONGLONG preparationStarted = 0;
    UINT64 revision = 0;
    UINT64 appliedRevision = 0;
    UINT64 generation = 0;
    std::wstring filterDiagnostics;
    std::wstring mainScript;
    std::wstring isolatedScript;
    std::wstring policyUrl;
    std::wstring navigationUrl;
    std::wstring appliedConfiguration;
    std::wstring versionUrl;
    std::wstring browserVersion;
    Microsoft::WRL::ComPtr<ICoreWebView2Profile7> extensionInstaller;
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> browser;
    std::vector<Microsoft::WRL::ComPtr<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>> pending;
    std::vector<HWND> clients;
    EventRegistrationToken messageToken{};
    EventRegistrationToken navigationToken{};
    EventRegistrationToken resourceToken{};
};

Microsoft::WRL::ComPtr<ContentPolicy> AcquireContentPolicy(ICoreWebView2* browser,
    ICoreWebView2Environment* environment, HRESULT& result);
HRESULT StartContentPolicyPreparation();
void CloseContentPolicy();
HRESULT PostDownloadMessage(const std::wstring& id, const std::wstring& json, bool start);
void RequestContentFilterUpdate();
std::wstring EnhancerOptionsUrl(const std::wstring& id);
