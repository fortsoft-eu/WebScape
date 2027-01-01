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

#pragma once

#include "ContentPolicy.h"
#include APPLICATION_HEADER
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>
#include <set>
#include <winrt/Windows.Data.Json.h>

struct TextPageResponse {
    std::wstring frame;
    std::wstring address;
    winrt::hstring body;
    winrt::Windows::Data::Json::JsonArray headers{ nullptr };
};

class ResponseFilter final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2DevToolsProtocolEventReceivedEventHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    static bool IsFeedAddress(const std::wstring& address, bool includeXml);
    HRESULT Initialize(ICoreWebView2* browser, ContentPolicy* policy);
    void SetPage(const std::wstring& address, bool direct, bool redirected, bool textMode, bool source);
    HRESULT RefreshMainFrame();
    HRESULT PrepareTextPage(TextPageResponse& response);
    bool FinishTextPage();
    PageContent PreviewContent(bool includeMime) const;
    int HttpStatus() const;
    bool GetNavigationError(COREWEBVIEW2_WEB_ERROR_STATUS& error) const;
    HRESULT Apply(ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* callback, bool textMode);
    void UpdateOfflineMode();
    bool NetworkReady() const;
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2DevToolsProtocolEventReceivedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    class ResponseRequest;
    HRESULT Attach(const std::wstring& session);
    HRESULT SetSessionOffline(const std::wstring& session, bool offline);
    HRESULT ContinueRequest(const winrt::Windows::Data::Json::JsonObject& event, LPCWSTR session);
    std::wstring Patterns() const;
    std::wstring page;
    std::wstring navigationSource;
    std::wstring navigationError;
    int httpStatus = 0;
    std::wstring rootFrame;
    TextPageResponse textRequest;
    winrt::Windows::Data::Json::JsonArray textHeaders{ nullptr };
    bool textOnly = false;
    bool activeTextMode = false;
    UINT64 navigation = 0;
    bool viewSource = false;
    PageContent previewContent = PageContent::Unknown;
    PageContent responseContent = PageContent::Unknown;
    bool textSent = false;
    bool enabled = false;
    bool offlineReady = false;
    bool filterAll = false;
    bool targetReferer = false;
    std::set<std::wstring> sessions;
    Microsoft::WRL::ComPtr<ICoreWebView2_11> browser;
    Microsoft::WRL::ComPtr<ContentPolicy> policy;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> requests;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> targets;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> detached;
    EventRegistrationToken requestToken{};
    EventRegistrationToken targetToken{};
    EventRegistrationToken detachToken{};
};

class ResponseFilter::ResponseRequest final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ExecuteScriptCompletedHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    HRESULT Start(ResponseFilter* filter, const std::wstring& session, const std::wstring& event,
        bool mainFrame);
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    enum class ResponseRequestStep {
        Headers,
        Body,
        FilteredBody,
        Finished
    };

    HRESULT Execute();
    HRESULT Call(const wchar_t* method, const winrt::Windows::Data::Json::JsonObject& arguments);
    void Continue();
    void Fail(HRESULT result);
    Microsoft::WRL::ComPtr<ICoreWebView2_11> browser;
    Microsoft::WRL::ComPtr<ContentPolicy> policy;
    Microsoft::WRL::ComPtr<ResponseFilter> previewOwner;
    winrt::Windows::Data::Json::JsonObject filteredHeaders{ nullptr };
    winrt::Windows::Data::Json::JsonObject event;
    winrt::Windows::Data::Json::JsonObject request;
    std::wstring identifier;
    std::wstring session;
    std::wstring page;
    std::wstring address;
    std::string markdownType;
    UINT64 navigation = 0;
    bool textDocument = false;
    ResponseRequestStep step = ResponseRequestStep::Headers;
};
