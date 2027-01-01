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

#include "BookmarkRequest.h"
#include "BookmarkManager.h"
#include "BrowserProfile.h"
#include "RequestPolicy.h"
#include "NetworkRules.h"
#include "WebScape.h"

using Microsoft::WRL::ComPtr;

static constexpr ULONGLONG BookmarkTitleDelay = 250;

/// Identifies HTTP and HTTPS addresses that WebView2 can navigate to directly.
static bool WebBookmark(const std::wstring& address) {
    return address.starts_with(L"https://") || address.starts_with(L"http://");
}

/// Checks the address and offline state before requesting a hidden WebView2 controller.
bool BookmarkRequest::Start(HWND window, ICoreWebView2Environment* context, const std::wstring& address) {
    owner = window;
    started = GetTickCount64();
    environment = context;
    target = address;
    if (!environment || IsWorkingOffline() || !WebBookmark(target) && !IsNativeAddress(target)) {
        return false;
    }
    return SUCCEEDED(environment->CreateCoreWebView2Controller(owner, this));
}

/// Configures the hidden browser, registers its event handlers and applies the site's request policy.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(HRESULT result, ICoreWebView2Controller* created) {
    if (state == State::Closed) {
        if (created) {
            created->Close();
        }
        return S_OK;
    }
    try {
        winrt::check_hresult(result);
        controller = created;
        winrt::check_hresult(controller->put_IsVisible(FALSE));
        RECT bounds = { 0, 0, 1024, 768 };
        winrt::check_hresult(controller->put_Bounds(bounds));
        ComPtr<ICoreWebView2> view;
        winrt::check_hresult(controller->get_CoreWebView2(&view));
        winrt::check_hresult(view.As(&browser));
        ComPtr<ICoreWebView2Settings> settings;
        winrt::check_hresult(browser->get_Settings(&settings));
        winrt::check_hresult(settings->put_IsBuiltInErrorPageEnabled(FALSE));
        winrt::check_hresult(settings->put_AreDefaultScriptDialogsEnabled(FALSE));
        winrt::check_hresult(browser->put_IsMuted(TRUE));
        EventRegistrationToken token = {};
        winrt::check_hresult(browser->add_NavigationStarting(this, &token));
        winrt::check_hresult(browser->add_NavigationCompleted(this, &token));
        winrt::check_hresult(browser->add_NewWindowRequested(this, &token));
        winrt::check_hresult(browser->add_PermissionRequested(this, &token));
        winrt::check_hresult(browser->add_DownloadStarting(this, &token));
        winrt::check_hresult(browser->add_LaunchingExternalUriScheme(this, &token));
        winrt::check_hresult(browser->add_BasicAuthenticationRequested(this, &token));
        winrt::check_hresult(browser->add_ClientCertificateRequested(this, &token));
        BrowserContainer* scope = GetBrowserProfile().ForEnvironment(environment.Get());
        if (!scope) {
            winrt::throw_hresult(E_ACCESSDENIED);
        }
        policy = Microsoft::WRL::Make<RequestPolicy>(*scope);
        winrt::check_pointer(policy.Get());
        winrt::check_hresult(policy->Initialize(browser.Get(), environment.Get(), owner, target));
        policy->SetPage(target, true);
        policy->Apply();
        state = State::Configuring;
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(PRODUCT_NAME L": initializing bookmark refresh failed. ");
        OutputDebugStringW(error.message().c_str());
        state = State::Failed;
    }
    return S_OK;
}

/// Returns the address shown in the status bar, including any web redirects received so far.
const std::wstring& BookmarkRequest::Address() const {
    return target;
}

/// Starts navigation once the policy is ready. Reports failures immediately and allows the title to settle.
bool BookmarkRequest::Ready() {
    if (IsWorkingOffline() || state != State::Loaded && GetTickCount64() - started >= NetworkTimeout) {
        state = State::Failed;
    }
    if (state == State::Configuring && !policy->IsBusy()) {
        state = State::Loading;
        std::wstring url = GopherClient::RequestAddress(target);
        if (!policy->IsReady() || FAILED(browser->Navigate(url.c_str()))) {
            state = State::Failed;
        }
    }
    return state == State::Failed
        || state == State::Loaded && GetTickCount64() - completed >= BookmarkTitleDelay;
}

/// Validates each navigation, applies the page policy and reports changes to the target address.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2NavigationStartingEventArgs* arguments) {
    if (state == State::Closed || state == State::Failed || !policy) {
        return arguments->put_Cancel(TRUE);
    }
    PWSTR uri = nullptr;
    HRESULT result = arguments->get_Uri(&uri);
    std::wstring address;
    if (SUCCEEDED(result) && uri) {
        address = GopherClient::DisplayAddress(uri);
    }
    CoTaskMemFree(uri);
    BOOL redirected = FALSE;
    bool allowed = WebBookmark(target) ? WebBookmark(address) : !navigation && IsNativeAddress(address);
    if (!allowed
            || IsWorkingOffline()
            || FAILED(arguments->get_NavigationId(&navigation))
            || FAILED(arguments->get_IsRedirected(&redirected))
            || FAILED(policy->SetPageScript(address))) {
        state = State::Failed;
        return arguments->put_Cancel(TRUE);
    }
    policy->SetPage(address, true, redirected != FALSE);
    state = State::Loading;
    if (WebBookmark(address) && address != target) {
        target = std::move(address);
        SendMessageW(owner, BookmarkAddressMessage, 0, 0);
    }
    return S_OK;
}

/// Checks the active navigation's HTTP or native protocol result before waiting for its document title.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2NavigationCompletedEventArgs* arguments) {
    UINT64 id = 0;
    if (state != State::Loading || FAILED(arguments->get_NavigationId(&id)) || id != navigation) {
        return S_OK;
    }
    BOOL success = FALSE;
    int status = 0;
    ComPtr<ICoreWebView2NavigationCompletedEventArgs2> response;
    COREWEBVIEW2_WEB_ERROR_STATUS error = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
    bool loaded = SUCCEEDED(arguments->get_IsSuccess(&success))
        && success
        && !policy->GetNavigationError(error);
    if (loaded && WebBookmark(target)) {
        loaded = SUCCEEDED(arguments->QueryInterface(IID_PPV_ARGS(&response)))
            && SUCCEEDED(response->get_HttpStatusCode(&status))
            && status >= 200
            && status < 300
            && status != 204
            && status != 205;
    } else if (loaded) {
        std::shared_ptr<GopherClient> native = policy->CurrentGopher();
        loaded = native && native->PageResult() == S_OK;
    }
    completed = GetTickCount64();
    state = loaded ? State::Loaded : State::Failed;
    return S_OK;
}

/// Collects the final address, document title and content type from a successfully loaded page.
bool BookmarkRequest::Read(Bookmark& result) const {
    if (state != State::Loaded) {
        return false;
    }
    PWSTR source = nullptr;
    PWSTR name = nullptr;
    bool success = SUCCEEDED(browser->get_Source(&source))
        && source
        && SUCCEEDED(browser->get_DocumentTitle(&name));
    if (success) {
        result.url = WebBookmark(target) ? source : target;
        if (name && wcscmp(name, source) != 0) {
            result.title = name;
        }
        std::shared_ptr<GopherClient> native = policy->CurrentGopher();
        result.content = native ? native->GetPageContent() : policy->PreviewContent();
    }
    CoTaskMemFree(name);
    CoTaskMemFree(source);
    return success && (WebBookmark(result.url) || result.url == target);
}

/// Marks the request closed before releasing the policy and browser so late callbacks cannot restart it.
void BookmarkRequest::Close() {
    state = State::Closed;
    owner = nullptr;
    if (policy) {
        policy->Close();
        policy.Reset();
    }
    if (controller) {
        controller->Close();
        controller.Reset();
    }
    browser.Reset();
    environment.Reset();
}

/// Suppresses windows requested by a page during a background bookmark refresh.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2NewWindowRequestedEventArgs* arguments) {
    return arguments->put_Handled(TRUE);
}

/// Denies permission requests and disables saving the decision when WebView2 supports that option.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2PermissionRequestedEventArgs* arguments) {
    ComPtr<ICoreWebView2PermissionRequestedEventArgs3> permission;
    if (SUCCEEDED(arguments->QueryInterface(IID_PPV_ARGS(&permission)))) {
        permission->put_SavesInProfile(FALSE);
    }
    return arguments->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
}

/// Cancels downloads from the hidden browser and suppresses the download dialog.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2DownloadStartingEventArgs* arguments) {
    arguments->put_Handled(TRUE);
    return arguments->put_Cancel(TRUE);
}

/// Prevents a background refresh from opening an external application.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2LaunchingExternalUriSchemeEventArgs* arguments) {
    return arguments->put_Cancel(TRUE);
}

/// Cancels HTTP authentication so the background refresh cannot prompt for credentials.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2BasicAuthenticationRequestedEventArgs* arguments) {
    return arguments->put_Cancel(TRUE);
}

/// Cancels client certificate requests without displaying a certificate picker.
HRESULT STDMETHODCALLTYPE BookmarkRequest::Invoke(ICoreWebView2*,
        ICoreWebView2ClientCertificateRequestedEventArgs* arguments) {
    return arguments->put_Cancel(TRUE);
}
