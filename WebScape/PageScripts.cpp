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
#include "BookmarkManager.h"
#include "StatusIndicators.h"
#include "GopherClient.h"
#include "NetworkLog.h"
#include "WebScape.h"
#include "resource.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <wrl/event.h>
#include <string_view>

using namespace winrt::Windows::Data::Json;

static constexpr std::wstring_view PageStyleToken = L"__PAGE_STYLE__";

const wchar_t GopherMenuScale[] = LR"JS(
if (document.getElementById('gopher-menu')) {
    document.documentElement.style.setProperty('--gopher-scale', window.devicePixelRatio);
}
)JS";

static constexpr wchar_t PageMetadataScript[] = LR"JS(
(function readPageMetadata() {
    const feeds = new Map();
    const types = [
        "application/rss+xml",
        "application/rss",
        "application/x-rss+xml",
        "text/rss+xml",
        "text/rss",
        "application/atom+xml",
        "application/rdf+xml",
        "application/feed+json"
    ];
    const selector = 'link[rel~="alternate" i][href], a[type][href]';
    let styles = false;
    let remaining = 1024 * 1024;
    for (const link of document.querySelectorAll(selector)) {
        const href = link.getAttribute("href").trim();
        if (!href) {
            continue;
        }
        const label = (link.getAttribute("title") || "").trim();
        if (link.matches('link[rel~="stylesheet" i]') && label) {
            styles = true;
        }
        const type = (link.getAttribute("type") || "").split(";", 1)[0].trim().toLowerCase();
        if (!types.includes(type)
                || feeds.size >= 1000
                || href.length > 65536
                || !URL.canParse(href, document.baseURI)) {
            continue;
        }
        const url = new URL(href, document.baseURI);
        if (url.username || url.password || url.href.length > 65536 || feeds.has(url.href)) {
            continue;
        }
        const caption = label || (link.localName === "a" ? link.textContent.trim() : "");
        const title = caption || (url.href === location.href ? document.title : "");
        const size = url.href.length + title.length;
        if (size <= remaining) {
            feeds.set(url.href, { url: url.href, title });
            remaining -= size;
        }
    }
    return { styles, feeds: Array.from(feeds.values()) };
})()
)JS";

/// Uses a menu caption as a player label without mnemonic markers or shortcut keys.
static IJsonValue MediaLabel(TextId id) {
    std::wstring label = T(id);
    label = label.substr(0, label.find(L'\t'));
    std::erase(label, L'&');
    return JsonValue::CreateStringValue(label);
}

/// Checks the main frame before loading any media controls.
void BrowserForm::ApplyMediaPageStyle() {
    Microsoft::WRL::ComPtr<MediaPage> probe = Microsoft::WRL::Make<MediaPage>(this);
    HRESULT result = probe ? probe->Start() : E_OUTOFMEMORY;
    if (FAILED(result)) {
        LogNetworkDiagnostic(L"Could not inspect the media page. HRESULT " + std::to_wstring(result));
    } else if (mediaState != MediaState::Ready) {
        mediaState = MediaState::Checking;
    }
}

/// Keeps the tab alive while the current navigation is being inspected.
BrowserForm::MediaPage::MediaPage(BrowserForm* owner) : page(owner), navigation(owner->activeNavigation) {}

HRESULT BrowserForm::MediaPage::Start() {
    return page->webView->CallDevToolsProtocolMethod(L"Page.getFrameTree", L"{}", this);
}

/// Runs the player's controls separately from the site's JavaScript settings.
HRESULT BrowserForm::MediaPage::ReadFrame(const JsonObject& response) {
    JsonObject main = response.GetNamedObject(L"frameTree").GetNamedObject(L"frame");
    std::wstring mime(main.GetNamedString(L"mimeType"));
    if (!mime.starts_with(L"audio/")
            && !mime.starts_with(L"video/")
            && mime != L"application/ogg"
            && mime != L"application/vnd.apple.mpegurl"
            && mime != L"application/x-mpegurl") {
        return S_FALSE;
    }
    JsonObject arguments;
    arguments.SetNamedValue(L"frameId", main.GetNamedValue(L"id"));
    arguments.SetNamedValue(L"worldName", JsonValue::CreateStringValue(PRODUCT_NAME L" Media"));
    return page->webView->CallDevToolsProtocolMethod(L"Page.createIsolatedWorld",
        arguments.Stringify().c_str(), this);
}

/// Adds the same persistent controls to standalone audio and video documents in WebView.
HRESULT BrowserForm::MediaPage::Show(const JsonObject& response) {
    std::wstring script;
    HRESULT result = RequestPolicy::LoadDocumentScript(IDR_MEDIA_PAGE_SCRIPT, script);
    if (FAILED(result)) {
        return result;
    }
    JsonObject labels;
    labels.SetNamedValue(L"play", MediaLabel(TXT_MEDIA_PLAY));
    labels.SetNamedValue(L"pause", MediaLabel(TXT_PAUSE));
    labels.SetNamedValue(L"mute", MediaLabel(TXT_MEDIA_MUTE));
    labels.SetNamedValue(L"unmute", MediaLabel(TXT_MEDIA_UNMUTE));
    labels.SetNamedValue(L"volume", MediaLabel(TXT_MEDIA_VOLUME));
    labels.SetNamedValue(L"progress", MediaLabel(TXT_PROGRESS));
    labels.SetNamedValue(L"full", MediaLabel(TXT_MENU_VIEW_FULLSCREEN));
    labels.SetNamedValue(L"exit", MediaLabel(TXT_EXIT_ELEMENT_FULL_SCREEN));
    script += L"(";
    script += labels.Stringify();
    script += L")";
    JsonObject arguments;
    arguments.SetNamedValue(L"contextId", response.GetNamedValue(L"executionContextId"));
    arguments.SetNamedValue(L"expression", JsonValue::CreateStringValue(script));
    arguments.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
    return page->webView->CallDevToolsProtocolMethod(L"Runtime.evaluate",
        arguments.Stringify().c_str(), this);
}

/// Resolves a navigation interrupted when WebView handed the document to its media player.
HRESULT STDMETHODCALLTYPE BrowserForm::MediaPage::Invoke(HRESULT result, LPCWSTR json) {
    if (page->closing || page->activeNavigation != navigation || page->navigationFailed) {
        return S_OK;
    }
    bool media = false;
    if (SUCCEEDED(result)) {
        try {
            JsonObject response = JsonObject::Parse(json ? json : L"");
            if (response.HasKey(L"frameTree")) {
                result = ReadFrame(response);
            } else if (response.HasKey(L"executionContextId")) {
                result = Show(response);
            } else {
                media = response.GetNamedObject(L"result").GetNamedBoolean(L"value", false);
                if (!media) {
                    result = E_FAIL;
                }
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        } catch (const std::exception& error) {
            OutputDebugStringA(error.what());
            result = E_OUTOFMEMORY;
        }
    }
    if (result == S_OK && !media) {
        return S_OK;
    }
    if (FAILED(result)) {
        LogNetworkDiagnostic(L"Could not apply the media page style. HRESULT " + std::to_wstring(result));
    }
    bool deferred = page->mediaState == MediaState::Interrupted;
    if (media) {
        page->mediaState = MediaState::Ready;
    } else {
        page->mediaState = MediaState::None;
    }
    if (deferred) {
        return page->CompleteNavigation(media, COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_ABORTED, true);
    }
    return S_OK;
}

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
        return S_OK;
    }
    try {
        JsonObject metadata;
        if (!json || !JsonObject::TryParse(json, metadata)) {
            return S_OK;
        }
        std::vector<PageFeed> discovered;
        for (const IJsonValue& value : metadata.GetNamedArray(L"feeds")) {
            JsonObject entry = value.GetObject();
            std::wstring url(entry.GetNamedString(L"url"));
            if (!NativeText::IsSafeLink(NativeText::Utf8(url), false)) {
                continue;
            }
            std::wstring title(entry.GetNamedString(L"title"));
            if (title.empty()) {
                title = url;
            }
            discovered.push_back(PageFeed{ std::move(url), std::move(title) });
            if (discovered.size() == NativeBookmarkMenuCapacity) {
                break;
            }
        }
        unsigned int features = metadata.GetNamedBoolean(L"styles") ? AlternateStyles : 0;
        if (!discovered.empty()) {
            features |= SyndicationFeed;
        }
        page->feeds = std::move(discovered);
        page->SetPageFeatures(features);
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(PRODUCT_NAME L": reading page styles and feeds failed.\n");
        OutputDebugStringW(error.message().c_str());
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
    if (mime.starts_with(L"image/")) {
        return S_FALSE;
    }
    if (!mime.starts_with(L"text/")
            && mime != L"application/xml"
            && mime != L"application/json"
            && !mime.ends_with(L"+json")
            && !mime.ends_with(L"+xml")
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
    size_t style = script.find(PageStyleToken);
    if (style == script.npos) {
        return E_UNEXPECTED;
    }
    script.replace(style, PageStyleToken.size(), GopherClient::PageStyle());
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
    PWSTR source = nullptr;
    HRESULT current = page->webView->get_Source(&source);
    bool matches = SUCCEEDED(current) && source && target == source;
    CoTaskMemFree(source);
    if (!matches
            || !target.starts_with(L"https://") && !target.starts_with(L"http://")
            || !page->policy->Allows(target)) {
        return E_ACCESSDENIED;
    }
    TextPageResponse document;
    document.frame = frame;
    document.address = target;
    document.body = value.GetNamedString(L"body");
    if (document.body.size() > 4 * ((NativeText::MaximumPageSize + 2) / 3)) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    page->textPhase = TextPhase::Replacing;
    page->navigationTarget = target;
    HRESULT result = page->policy->PrepareTextPage(document);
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
            JsonObject response = JsonObject::Parse(json ? json : L"");
            if (response.HasKey(L"frameTree")) {
                result = ReadFrame(response);
            } else if (response.HasKey(L"executionContextId")) {
                result = ReadDocument(response);
            } else {
                result = Show(response);
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        } catch (const std::exception& error) {
            OutputDebugStringA(error.what());
            result = E_OUTOFMEMORY;
        }
    }
    if (result == S_FALSE || FAILED(result)) {
        page->CompleteTextPage(result);
    }
    return S_OK;
}
