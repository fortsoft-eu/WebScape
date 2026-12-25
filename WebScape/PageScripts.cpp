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

#include "PageScripts.h"
#include "GopherClient.h"
#include "WebScape.h"
#include "resource.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <string_view>

using namespace winrt::Windows::Data::Json;

static constexpr std::wstring_view PageStyleToken = L"__PAGE_STYLE__";

const wchar_t GopherMenuScale[] = LR"JS(
(function prepareMenu() {
    function applyScale() {
        const scale = window.devicePixelRatio;
        document.documentElement.style.setProperty('--gopher-scale', scale);
        const resolution = window.matchMedia('(resolution: ' + scale + 'dppx)');
        resolution.addEventListener('change', applyScale, { once: true });
    }
    function initialize() {
        if (['gopher:', 'native-ftp:', 'ftps:', 'sftp:', 'fsp:', 'dav:', 'davs:', 'webdav:', 'webdavs:',
                'nntp:', 'pop3:', 'pop3s:', 'imap:', 'imaps:'].includes(location.protocol)
                && document.getElementById('gopher-menu')) {
            applyScale();
        }
    }
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', initialize, { once: true });
    } else {
        initialize();
    }
})();
)JS";

static constexpr wchar_t PageMetadataScript[] = LR"(
(() => {
    let styles = false;
    let feed = false;
    for (const link of document.querySelectorAll('link[rel~="alternate" i][href]')) {
        if (!link.getAttribute('href').trim()) {
            continue;
        }
        if (link.matches('[rel~="stylesheet" i]') && link.title.trim()) {
            styles = true;
        }
        const type = link.type.split(';', 1)[0].trim().toLowerCase();
        if (type === 'application/rss+xml'
                || type === 'application/atom+xml'
                || type === 'application/rdf+xml'
                || type === 'application/feed+json') {
            feed = true;
        }
    }
    let features = 0;
    if (styles) {
        features = 1;
    }
    if (feed) {
        return features + 2;
    }
    return features;
})()
)";

/// Captures the navigation this metadata request belongs to.
BrowserForm::PageFeaturesProbe::PageFeaturesProbe(BrowserForm* page, UINT64 navigation)
        : page(page),
        navigation(navigation) {}

/// Releases the browser tab retained by the asynchronous request.
BrowserForm::PageFeaturesProbe::~PageFeaturesProbe() = default;

/// Checks the document for alternate styles and feed links.
HRESULT BrowserForm::PageFeaturesProbe::Start(ICoreWebView2* webView) {
    return webView->ExecuteScript(PageMetadataScript, this);
}

/// Updates the status pane when the result still belongs to the active document.
HRESULT STDMETHODCALLTYPE BrowserForm::PageFeaturesProbe::Invoke(HRESULT result, LPCWSTR json) {
    if (page->closing || page->navigationFailed || page->activeNavigation != navigation) {
        return S_OK;
    }
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": inspecting page styles and feeds failed.\n");
    } else if (json && json[0] >= L'0' && json[0] <= L'3' && json[1] == L'\0') {
        page->SetPageFeatures(json[0] - L'0');
    }
    return S_OK;
}

/// Binds the text capture to the owning tab and its current navigation.
BrowserForm::TextPage::TextPage(BrowserForm* owner) : page(owner), navigation(owner->activeNavigation) {}

/// Requests the frame tree to identify the document for text capture.
HRESULT BrowserForm::TextPage::Start() {
    return page->webView->CallDevToolsProtocolMethod(L"Page.getFrameTree", L"{}", this);
}

/// Checks the main frame's media type and selects the document to convert.
HRESULT BrowserForm::TextPage::ReadFrame(const JsonObject& response) {
    JsonObject main = response.GetNamedObject(L"frameTree").GetNamedObject(L"frame");
    std::wstring mime(main.GetNamedString(L"mimeType"));
    if (mime != L"text/html"
            && mime != L"application/xhtml+xml"
            && !mime.starts_with(L"audio/")
            && !mime.starts_with(L"video/")) {
        return S_FALSE;
    }
    frame = main.GetNamedString(L"id");
    JsonObject arguments;
    arguments.SetNamedValue(L"frameId", JsonValue::CreateStringValue(frame));
    arguments.SetNamedValue(L"worldName", JsonValue::CreateStringValue(PRODUCT_NAME L" Text"));
    return page->webView->CallDevToolsProtocolMethod(L"Page.createIsolatedWorld",
        arguments.Stringify().c_str(), this);
}

/// Loads the text conversion script and runs it against the selected document.
HRESULT BrowserForm::TextPage::ReadDocument(const JsonObject& response) {
    std::wstring script;
    HRESULT result = RequestPolicy::LoadDocumentScript(IDR_TEXT_PAGE_SCRIPT, script);
    if (FAILED(result)) {
        return result;
    }
    script.replace(script.find(PageStyleToken), PageStyleToken.size(), GopherClient::PageStyle());
    JsonObject arguments;
    arguments.SetNamedValue(L"contextId", response.GetNamedValue(L"executionContextId"));
    arguments.SetNamedValue(L"expression", JsonValue::CreateStringValue(script));
    arguments.SetNamedValue(L"awaitPromise", JsonValue::CreateBooleanValue(true));
    arguments.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
    return page->webView->CallDevToolsProtocolMethod(L"Runtime.evaluate",
        arguments.Stringify().c_str(), this);
}

/// Validates the captured address and prepares the converted response for display.
HRESULT BrowserForm::TextPage::Show(const JsonObject& response) {
    if (response.HasKey(L"exceptionDetails")) {
        return E_FAIL;
    }
    JsonObject value = response.GetNamedObject(L"result").GetNamedObject(L"value");
    std::wstring target(value.GetNamedString(L"address"));
    if (!page->policy->Allows(target)) {
        return E_ACCESSDENIED;
    }
    page->pendingTextPage.frame = frame;
    page->pendingTextPage.address = target;
    page->pendingTextPage.body = value.GetNamedString(L"body");
    page->textPhase = TextPhase::Replacing;
    page->navigationTarget = target;
    HRESULT result = page->policy->PrepareTextPage(page->pendingTextPage);
    if (SUCCEEDED(result)) {
        result = page->webView->Reload();
    }
    return result;
}

/// Advances the capture only while the original tab and navigation are still current.
HRESULT STDMETHODCALLTYPE BrowserForm::TextPage::Invoke(HRESULT result, LPCWSTR json) {
    if (page->closing
            || page->navigationFailed
            || page->activeNavigation != navigation
            || page->textPhase != TextPhase::Capturing) {
        return S_OK;
    }
    if (SUCCEEDED(result)) {
        try {
            JsonObject response = JsonObject::Parse(json);
            if (response.HasKey(L"frameTree")) {
                result = ReadFrame(response);
            } else if (response.HasKey(L"executionContextId")) {
                result = ReadDocument(response);
            } else {
                result = Show(response);
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    }
    if (result == S_FALSE || FAILED(result)) {
        page->CompleteTextPage(result);
    }
    return S_OK;
}
