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

#include "BrowserForm.h"
#include <winrt/Windows.Data.Json.h>

extern const wchar_t GopherMenuScale[];

class BrowserForm::MediaPage final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    explicit MediaPage(BrowserForm* owner);
    HRESULT Start();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    HRESULT ReadFrame(const winrt::Windows::Data::Json::JsonObject& response);
    HRESULT Show(const winrt::Windows::Data::Json::JsonObject& response);

    Microsoft::WRL::ComPtr<BrowserForm> page;
    UINT64 navigation;
};

class BrowserForm::PageFeaturesProbe final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ExecuteScriptCompletedHandler> {

public:
    PageFeaturesProbe(BrowserForm* page, UINT64 navigation);
    ~PageFeaturesProbe();
    HRESULT Start(ICoreWebView2* webView);
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    Microsoft::WRL::ComPtr<BrowserForm> page;
    UINT64 navigation;
};

class BrowserForm::TextPage final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    explicit TextPage(BrowserForm* owner);
    HRESULT Start();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    HRESULT ReadFrame(const winrt::Windows::Data::Json::JsonObject& response);
    HRESULT ReadDocument(const winrt::Windows::Data::Json::JsonObject& response);
    HRESULT Show(const winrt::Windows::Data::Json::JsonObject& response);

    Microsoft::WRL::ComPtr<BrowserForm> page;
    UINT64 navigation;
    std::wstring frame;
};
