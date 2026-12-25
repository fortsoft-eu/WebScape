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
    HRESULT Initialize(ICoreWebView2* browser, ContentPolicy* policy);
    void SetPage(const std::wstring& address, bool direct, bool redirected);
    HRESULT RefreshMainFrame();
    HRESULT PrepareTextPage(TextPageResponse& response);
    bool FinishTextPage();
    HRESULT Apply(ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* callback);
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2DevToolsProtocolEventReceivedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    class ResponseRequest;
    HRESULT Attach(const std::wstring& session);
    HRESULT ContinueRequest(const winrt::Windows::Data::Json::JsonObject& event, LPCWSTR session);
    std::wstring Patterns() const;
    std::wstring page;
    std::wstring navigationSource;
    std::wstring rootFrame;
    TextPageResponse textRequest;
    winrt::Windows::Data::Json::JsonArray textHeaders{ nullptr };
    bool textOnly = false;
    bool textSent = false;
    bool enabled = false;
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
    HRESULT Start(ICoreWebView2_11* browser, ContentPolicy* policy, const std::wstring& session,
        const std::wstring& event, const std::wstring& page, bool mainFrame);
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
    winrt::Windows::Data::Json::JsonObject event;
    winrt::Windows::Data::Json::JsonObject request;
    std::wstring identifier;
    std::wstring session;
    std::wstring page;
    std::wstring address;
    ResponseRequestStep step = ResponseRequestStep::Headers;
};
