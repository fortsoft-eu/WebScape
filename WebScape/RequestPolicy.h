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

#include "SettingsStorage.h"
#include "GopherClient.h"
#include "ContentPolicy.h"
#include "ResponseFilter.h"
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>

inline constexpr UINT PolicyReadyMessage = WM_APP + 31;

class RequestPolicy final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2WebResourceRequestedEventHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
        ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler> {

public:
    static Microsoft::WRL::ComPtr<RequestPolicy> CreateForBookmark(ICoreWebView2Environment* environment);
    explicit RequestPolicy(BrowserContainer& scope);
    HRESULT Initialize(ICoreWebView2* browser, ICoreWebView2Environment* environment, HWND owner,
        const std::wstring& bookmarkAddress = {});
    const std::wstring& Profile() const;
    const ProxySettings& Connection() const;
    void StopGopher();
    std::shared_ptr<GopherClient> CurrentGopher() const;
    bool NextGopherProgress(GopherProgress& update) const;
    void SetSite(const std::wstring& site);
    void SetPage(const std::wstring& address, bool direct = false, bool redirected = false,
        NativePageResponse snapshot = {});
    HRESULT RefreshMainFrame();
    static HRESULT LoadDocumentScript(UINT identifier, std::wstring& source);
    HRESULT SetPageScript(const std::wstring& address);
    HRESULT DisablePageScript() const;
    bool TextMode() const;
    HRESULT PrepareTextPage(TextPageResponse& response);
    bool FinishTextPage();
    PageContent PreviewContent() const;
    int HttpStatus() const;
    bool GetNavigationError(COREWEBVIEW2_WEB_ERROR_STATUS& error) const;
    const std::wstring& GetSite() const;
    const std::wstring& GetPage() const;
    const std::wstring& GetPageHost() const;
    bool AllowsNavigation(const std::wstring& address, bool initiated, bool redirected, UINT64 navigation);
    bool AllowsLink(const std::wstring& address, bool initiated) const;
    bool Allows(const std::wstring& address) const;
    static bool Allows(const std::wstring& address, const std::wstring& site, const std::wstring& pageHost);
    bool IsBusy() const;
    bool IsReady() const;
    UINT_PTR GetRevision() const;
    void Apply();
    void UpdateUserAgent();
    void UpdateOfflineMode() const;
    bool IsBackspaceMessage(const wchar_t* message, const wchar_t* source) const;
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2WebResourceRequestedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    class FilteredRequest;
    class ScriptRegistration;
    class BlockerCallback;

    enum class BlockerCallbackKind {
        Policy,
        Main,
        Isolated
    };

    void BlockerReady(HRESULT result, UINT64 generation);
    void BlockerScriptRegistered(HRESULT result, const std::wstring& id, bool isolated, UINT64 generation);
    void ConfigureBlockerScript(const std::wstring& script, bool isolated, UINT64 generation);
    void RemoveBlockerScripts();
    void ScriptRegistered(HRESULT result, LPCWSTR id, UINT64 generation);
    void RegisterBackspace();
    void ConfigurePrivacyScript();
    void Call(const wchar_t* method, const std::wstring& arguments);

    HWND owner = nullptr;
    std::shared_ptr<GopherClient> gopher;
    NativePageResponse nativeResponse;
    int pending = 0;
    UINT_PTR revision = 0;
    UINT64 userNavigation = 0;
    bool ready = false;
    bool refreshingBookmark = false;
    bool viewSource = false;
    bool textMode = false;
    bool bypassServiceWorker = false;
    HRESULT failure = S_OK;
    std::wstring site;
    std::wstring pageAddress;
    std::wstring nativeBookmark;
    std::wstring pageHost;
    std::wstring originalUserAgent;
    std::wstring backspaceMessage;
    std::wstring privacyScript;
    std::wstring blockerMainScript;
    std::wstring blockerIsolatedScript;
    UINT64 scriptGeneration = 0;
    Microsoft::WRL::ComPtr<ICoreWebView2_22> browser;
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    BrowserContainer& container;
    Microsoft::WRL::ComPtr<ContentPolicy> contentPolicy;
    Microsoft::WRL::ComPtr<ResponseFilter> responses;
    EventRegistrationToken requestToken{};
};

class RequestPolicy::ScriptRegistration final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler> {

public:
    ScriptRegistration(RequestPolicy* owner, UINT64 generation);
    ~ScriptRegistration();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR id) override;

private:
    Microsoft::WRL::ComPtr<RequestPolicy> owner;
    UINT64 generation;
};

class RequestPolicy::BlockerCallback final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
        ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler> {

public:
    BlockerCallback(RequestPolicy* owner, BlockerCallbackKind kind, UINT64 generation);
    ~BlockerCallback();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR value) override;

private:
    Microsoft::WRL::ComPtr<RequestPolicy> owner;
    BlockerCallbackKind kind;
    UINT64 generation;
};

/// Keeps the deferral and request data together until filtering finishes.
class RequestPolicy::FilteredRequest final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ExecuteScriptCompletedHandler> {

public:
    HRESULT Start(ContentPolicy* policy, ICoreWebView2Environment* environment,
        ICoreWebView2WebResourceRequestedEventArgs* arguments, const std::wstring& page);
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    HRESULT Complete(HRESULT result, LPCWSTR json);
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceRequestedEventArgs> arguments;
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceRequest> request;
    Microsoft::WRL::ComPtr<ICoreWebView2Deferral> deferral;
    std::wstring page;
    std::wstring address;
};
