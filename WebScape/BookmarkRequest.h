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

#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>

struct Bookmark;
class RequestPolicy;

inline constexpr UINT BookmarkAddressMessage = WM_APP + 117;

/// Loads one bookmark in a hidden browser and exposes the result to the manager's refresh timer.
class BookmarkRequest final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
        ICoreWebView2NavigationStartingEventHandler,
        ICoreWebView2NavigationCompletedEventHandler,
        ICoreWebView2NewWindowRequestedEventHandler,
        ICoreWebView2PermissionRequestedEventHandler,
        ICoreWebView2DownloadStartingEventHandler,
        ICoreWebView2LaunchingExternalUriSchemeEventHandler,
        ICoreWebView2BasicAuthenticationRequestedEventHandler,
        ICoreWebView2ClientCertificateRequestedEventHandler> {

public:
    bool Start(HWND window, ICoreWebView2Environment* environment, const std::wstring& address);
    const std::wstring& Address() const;
    bool Ready();
    bool Read(Bookmark& result) const;
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller* created) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NavigationStartingEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NavigationCompletedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NewWindowRequestedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2PermissionRequestedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2DownloadStartingEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2LaunchingExternalUriSchemeEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2BasicAuthenticationRequestedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2ClientCertificateRequestedEventArgs* arguments) override;

private:
    enum class State {
        Creating,
        Configuring,
        Loading,
        Loaded,
        Failed,
        Closed
    };

    HWND owner = nullptr;
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller;
    Microsoft::WRL::ComPtr<ICoreWebView2_18> browser;
    Microsoft::WRL::ComPtr<RequestPolicy> policy;
    State state = State::Creating;
    ULONGLONG started = 0;
    ULONGLONG completed = 0;
    UINT64 navigation = 0;
    std::wstring target;
};
