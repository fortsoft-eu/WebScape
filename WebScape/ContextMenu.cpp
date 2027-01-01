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

#include "ContextMenu.h"
#include APPLICATION_HEADER
#include "BrowserDialogs.h"
#include "BrowserFrame.h"
#include "NetworkRules.h"
#include "RequestPolicy.h"
#include "Localization.h"
#include "resource.h"
#include <windowsx.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <utility>
#include <algorithm>

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;

enum ContextCommand : UINT {
    OpenLinkTab = 451,
    OpenLinkWindow,
    BookmarkLink,
    CopyLink,
    CopyContact,
    OpenMediaTab,
    SendMedia,
    OpenFrameTab,
    OpenFrameWindow,
    BookmarkFrame,
    CopyFrame,
    FrameSource,
    PlayMedia,
    PauseMedia,
    MuteMedia,
    UnmuteMedia,
    FullscreenMedia,
    FirstMediaRate
};

static constexpr const wchar_t* MEDIA_COMMANDS[] = { L"play", L"pause", L"mute", L"unmute", L"fullscreen" };
static constexpr const wchar_t* MEDIA_RATES[] = { L"0.5", L"1", L"1.25", L"1.5", L"2" };
static constexpr UINT FirstImageCommand = 45032;
static constexpr UINT IMAGE_MENU_NAME_LIMIT = 40;
static constexpr TextId ImageCommands[] = {
    TXT_OPEN_IMAGE_IN_NEW_TAB,
    TXT_SAVE_IMAGE_AS,
    TXT_COPY_IMAGE,
    TXT_COPY_IMAGE_ADDRESS,
    TXT_MENU_FILE_SEND_LINK
};

enum class ImageAction : UINT {
    Open, Save, Copy, Address, Send
};

static constexpr wchar_t MEDIA_SCRIPT[] = LR"JS(
((x, y, command, source) => {
    x /= devicePixelRatio;
    y /= devicePixelRatio;
    let root = document;
    while (root) {
        const element = root.elementFromPoint(x, y);
        if (!element) {
            return {};
        }
        if (element.localName === 'iframe' && element.contentDocument) {
            const rect = element.getBoundingClientRect();
            x -= rect.left + element.clientLeft;
            y -= rect.top + element.clientTop;
            root = element.contentDocument;
        } else if (element.shadowRoot && root !== element.shadowRoot) {
            root = element.shadowRoot;
        } else if (element.localName === 'video' || element.localName === 'audio') {
            const doc = element.ownerDocument;
            if (!command) {
                return {
                    enabled: !element.error && element.networkState !== element.NETWORK_NO_SOURCE,
                    paused: element.paused || element.ended,
                    muted: element.muted,
                    fullscreen: element.localName === 'video'
                        && doc.fullscreenEnabled
                        && !doc.fullscreenElement,
                    rate: element.duration === Infinity ? '' : String(element.playbackRate)
                };
            }
            if (source !== element.currentSrc) {
                return;
            }
            if (command === 'play') {
                return element.play();
            }
            if (command === 'pause') {
                element.pause();
            } else if (command === 'mute' || command === 'unmute') {
                element.muted = command === 'mute';
            } else if (command === 'fullscreen') {
                const target = element.nextElementSibling?.id === 'webscape-controls' ? doc.body : element;
                return target.requestFullscreen();
            } else {
                element.playbackRate = Number(command);
            }
            return;
        } else {
            return {};
        }
    }
})
)JS";

static constexpr wchar_t HIT_IMAGE_SCRIPT[] = LR"JS(
(async (x, y, native) => {
    const images = [];
    let readOnly = false;
    const seen = new Map();
    const frames = new Map();
    function splitImages(value) {
        const parts = [];
        let depth = 0;
        let start = 0;
        for (const token of value.matchAll(/"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[(),]/g)) {
            if (token[0] === '(') {
                ++depth;
            } else if (token[0] === ')') {
                --depth;
            } else if (token[0] === ',' && !depth) {
                parts.push(value.slice(start, token.index).trim());
                start = token.index + 1;
            }
        }
        parts.push(value.slice(start).trim());
        return parts;
    }
    function find(doc, root, x, y) {
        const win = doc.defaultView;
        frames.set(doc.URL, win);
        const stack = root.elementsFromPoint(x, y).filter(element => element.getRootNode() === root);
        const field = stack[0];
        if (field && (field.localName === 'textarea' || field.localName === 'input'
                && /^(text|search|email|url|tel|password|number)$/.test(field.type))) {
            readOnly = field.readOnly || field.disabled;
        }
        const add = (url, width = 0, height = 0, fallback = '', measure = false) => {
            if (!url) {
                return;
            }
            try {
                const address = new URL(url, doc.baseURI);
                if (!['https:', 'http:', 'blob:', 'data:', 'file:'].includes(address.protocol)) {
                    return;
                }
                if (seen.has(address.href)) {
                    const image = seen.get(address.href);
                    if (width && !image.width) {
                        image.width = width;
                        image.height = height;
                    }
                    if (fallback) {
                        image.fallback = fallback;
                    }
                    image.measure = image.measure || measure;
                    return;
                }
                const image = {url: address.href, frame: doc.URL, main: doc === document,
                    width, height, fallback, measure};
                seen.set(address.href, image);
                images.push(image);
            } catch (error) {
                console.debug('Ignoring invalid image address', error.message);
            }
        };
        function addStyleImages(value) {
            for (const layer of splitImages(value)) {
                const group = /^(?:-webkit-)?image-set\((.*)\)$/s.exec(layer);
                if (!group) {
                    for (const match of layer.matchAll(/url\("((?:\\.|[^"\\])*)"\)/g)) {
                        add(match[1]);
                    }
                    continue;
                }
                const choices = splitImages(group[1]).map(option => {
                    const image = /^(?:url\("((?:\\.|[^"\\])*)"\)|"((?:\\.|[^"\\])*)")/.exec(option);
                    let url = null;
                    let tail = option;
                    if (image) {
                        url = image[1] ?? image[2];
                        tail = option.slice(image[0].length);
                    }
                    const density = /(?:^|\s)([0-9.]+)(dppx|x|dpi|dpcm)(?=\s|$)/.exec(tail);
                    let scale = 1;
                    if (density) {
                        scale = Number(density[1]);
                        if (density[2] === 'dpi') {
                            scale /= 96;
                        } else if (density[2] === 'dpcm') {
                            scale = scale * 2.54 / 96;
                        }
                    }
                    return {url, scale, typed: /\btype\(/.test(tail)};
                });
                const loaded = choices.filter(option => option.url
                    && win.performance.getEntriesByName(option.url, 'resource').length);
                const candidates = loaded.length
                    ? choices.filter(option => !option.typed || loaded.includes(option))
                    : choices;
                candidates.sort((left, right) => left.scale - right.scale);
                const selected = candidates.find(option => option.scale >= win.devicePixelRatio)
                    || candidates.at(-1);
                if (selected) {
                    add(selected.url);
                }
            }
        }
        function inspect(element) {
            const ownStyle = win.getComputedStyle(element);
            if (ownStyle.visibility !== 'visible' || ownStyle.opacity === '0') {
                return;
            }
            if (element.localName === 'img' && element.complete && element.naturalWidth) {
                const source = element.currentSrc || element.src;
                const fallback = element === stack[0] && source !== element.src ? element.src : '';
                const responsive = Boolean(element.srcset || element.parentElement?.localName === 'picture');
                add(source, element.naturalWidth, element.naturalHeight, fallback, responsive);
            } else if (element.localName === 'image' && element.href) {
                add(element.href.baseVal);
            } else if (element.localName === 'input' && element.type === 'image') {
                add(element.src);
            }
            for (const pseudo of [null, '::before', '::after']) {
                const style = win.getComputedStyle(element, pseudo);
                if (style.visibility !== 'visible' || style.opacity === '0') {
                    continue;
                }
                if (pseudo && (style.content === 'none' || style.content === 'normal')) {
                    continue;
                }
                addStyleImages(style.backgroundImage);
                addStyleImages(style.content);
            }
        }
        for (const element of stack) {
            if (element.shadowRoot && root !== element.shadowRoot) {
                find(doc, element.shadowRoot, x, y);
            }
            if (element.localName === 'iframe' && element.contentDocument) {
                const bounds = element.getBoundingClientRect();
                const localX = x - bounds.left - element.clientLeft;
                const localY = y - bounds.top - element.clientTop;
                if (localX >= 0
                        && localY >= 0
                        && localX < element.clientWidth
                        && localY < element.clientHeight) {
                    find(element.contentDocument, element.contentDocument, localX, localY);
                }
            }
            inspect(element);
        }
        for (const element of root.querySelectorAll('img,svg image,input[type=image]')) {
            if (win.getComputedStyle(element).pointerEvents !== 'none') {
                continue;
            }
            const bounds = element.getBoundingClientRect();
            if (x >= bounds.left && x < bounds.right && y >= bounds.top && y < bounds.bottom) {
                const style = win.getComputedStyle(element);
                if (style.visibility === 'visible' && style.opacity !== '0') {
                    inspect(element);
                }
            }
        }
    }
    const ratio = window.devicePixelRatio || 1;
    find(document, document, x / ratio, y / ratio);
    if (native && !images.some(image => image.url === native.url || image.fallback === native.url)) {
        images.unshift(native);
    }
    if (images.length > 1) {
        const probes = [];
        for (const image of images) {
            if (image.width && image.height && !image.measure) {
                continue;
            }
            const frame = image.main ? window : frames.get(image.frame);
            if (!frame) {
                continue;
            }
            probes.push(new Promise(resolve => {
                const probe = new frame.Image();
                probe.onload = () => {
                    image.width = probe.naturalWidth;
                    image.height = probe.naturalHeight;
                    resolve();
                };
                probe.onerror = resolve;
                probe.src = image.url;
            }));
        }
        if (probes.length) {
            await Promise.race([Promise.all(probes), new Promise(resolve => setTimeout(resolve, 200))]);
        }
    }
    return { images, readOnly };
})
)JS";

static const wchar_t CONTEXT_MENU_GUARD[] = L"(function protectContextMenu(){"
    L"const stop=Function.prototype.call.bind(Event.prototype.stopImmediatePropagation);"
    L"window.addEventListener('contextmenu',stop,true);"
    L"})();";

/// Registers native context-menu handling for the browser page.
HRESULT ContextMenu::Initialize(ICoreWebView2* view, ICoreWebView2Controller* host, HWND window,
        ContextMenuState pageState, ContextMenuOpen openTarget, ContextMenuSaveTarget buildSaveTarget) {
    state = pageState;
    open = openTarget;
    saveTarget = buildSaveTarget;
    owner = window;
    controller = host;
    HRESULT result = view->QueryInterface(IID_PPV_ARGS(&browser));
    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(result)) {
        result = view->get_Settings(&settings);
    }
    if (SUCCEEDED(result)) {
        result = settings->put_AreDefaultContextMenusEnabled(TRUE);
    }
    if (SUCCEEDED(result)) {
        result = browser->add_ContextMenuRequested(this, &token);
    }
    if (SUCCEEDED(result)) {
        result = browser->AddScriptToExecuteOnDocumentCreated(CONTEXT_MENU_GUARD, this);
    }
    if (FAILED(result)) {
        Close();
    }
    return result;
}

/// Receives completion of the context-menu input script registration.
HRESULT ContextMenu::CompleteRegistration(HRESULT result, LPCWSTR id) {
    if (!owner) {
        return S_OK;
    }
    if (SUCCEEDED(result) && id) {
        scriptId = id;
    }
    if (!PostMessageW(owner, WEB_CONTEXT_MENU_READY, 0, static_cast<LPARAM>(result))) {
        Diagnose(L"Notify context-menu initialization", HRESULT_FROM_WIN32(GetLastError()));
    }
    return S_OK;
}

/// Defers a WebView context menu request to the application's menu handler.
HRESULT STDMETHODCALLTYPE ContextMenu::Invoke(ICoreWebView2*,
        ICoreWebView2ContextMenuRequestedEventArgs* arguments) {
    HRESULT result = arguments->put_Handled(TRUE);
    if (FAILED(result) || !owner || showing || pending) {
        return result;
    }
    result = arguments->GetDeferral(&pendingDeferral);
    if (SUCCEEDED(result)) {
        pending = arguments;
        if (!PostMessageW(owner, WEB_CONTEXT_MENU_SHOW, 0, 0)) {
            result = HRESULT_FROM_WIN32(GetLastError());
            pendingDeferral->Complete();
            pendingDeferral.Reset();
            pending.Reset();
        }
    }
    Diagnose(L"Prepare native web context menu", result);
    return S_OK;
}

/// Looks up a WebView menu item by its command name.
ComPtr<ICoreWebView2ContextMenuItem> ContextMenu::FindItem(ICoreWebView2ContextMenuItemCollection* items,
        const wchar_t* name) {
    UINT32 count = 0;
    if (!items || FAILED(items->get_Count(&count))) {
        return nullptr;
    }
    for (UINT32 index = 0; index < count; ++index) {
        ComPtr<ICoreWebView2ContextMenuItem> item;
        if (FAILED(items->GetValueAtIndex(index, &item))) {
            continue;
        }
        PWSTR current = nullptr;
        HRESULT result = item->get_Name(&current);
        bool match = SUCCEEDED(result) && current && _wcsicmp(current, name) == 0;
        CoTaskMemFree(current);
        if (match) {
            return item;
        }
        COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND kind = COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND_COMMAND;
        item->get_Kind(&kind);
        if (kind == COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND_SUBMENU) {
            ComPtr<ICoreWebView2ContextMenuItemCollection> children;
            if (SUCCEEDED(item->get_Children(&children))) {
                ComPtr<ICoreWebView2ContextMenuItem> found = FindItem(children.Get(), name);
                if (found) {
                    return found;
                }
            }
        }
    }
    return nullptr;
}

/// Adds an application command to the native context menu.
void ContextMenu::AddItem(HMENU menu, const wchar_t* caption, ICoreWebView2ContextMenuItem* item,
        UINT command, bool enabled) {
    BOOL available = enabled;
    BOOL checked = FALSE;
    INT32 coreCommand = -1;
    if (item) {
        item->get_IsEnabled(&available);
        item->get_IsChecked(&checked);
        item->get_CommandId(&coreCommand);
    }
    MENUITEMINFOW entry = {};
    entry.cbSize = sizeof(entry);
    entry.fMask = MIIM_ID | MIIM_DATA | MIIM_STRING | MIIM_STATE;
    UINT position = static_cast<UINT>(GetMenuItemCount(menu));
    entry.wID = command ? command : position + 1;
    entry.dwTypeData = const_cast<PWSTR>(caption);
    entry.fState = available ? MFS_ENABLED : MFS_DISABLED;
    if (checked) {
        entry.fState |= MFS_CHECKED;
    }
    if (coreCommand >= 0) {
        entry.dwItemData = static_cast<ULONG_PTR>(coreCommand) + 1;
    } else {
        entry.dwItemData = static_cast<ULONG_PTR>(-static_cast<LONG_PTR>(command));
    }
    if (!InsertMenuItemW(menu, position, TRUE, &entry)) {
        Diagnose(L"Append native web context command", HRESULT_FROM_WIN32(GetLastError()));
    }
}

/// Adds the specified native WebView command to the menu.
void ContextMenu::AddNative(HMENU menu, ICoreWebView2ContextMenuItemCollection* items, const wchar_t* name,
        const wchar_t* caption) {
    ComPtr<ICoreWebView2ContextMenuItem> item = FindItem(items, name);
    if (!item) {
        return;
    }
    PWSTR label = nullptr;
    std::wstring saveLabel;
    if (!caption && SUCCEEDED(item->get_Label(&label))) {
        caption = label;
        if (label && *label && !wcscmp(name, L"saveMediaAs")) {
            saveLabel = label;
            saveLabel.erase(saveLabel.find_last_not_of(L" .…") + 1);
            saveLabel += L'…';
            caption = saveLabel.c_str();
        }
    }
    if (caption && *caption) {
        AddItem(menu, caption, item.Get());
    }
    CoTaskMemFree(label);
}

/// Keeps the arrow cursor visible while the context menu owns input.
LRESULT CALLBACK ContextMenu::KeepMenuCursor(int code, WPARAM wParam, LPARAM lParam) {
    LRESULT result = CallNextHookEx(nullptr, code, wParam, lParam);
    if (code == MSGF_MENU) {
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
    return result;
}

/// Reads or controls just the player under the original click, including same-origin frames.
HRESULT ContextMenu::InspectMedia(const wchar_t* command, const std::wstring& source) {
    std::wstring script = MEDIA_SCRIPT;
    script += L"(" + std::to_wstring(media.point.x) + L"," + std::to_wstring(media.point.y) + L",";
    script += JsonValue::CreateStringValue(command).Stringify();
    script += L",";
    script += JsonValue::CreateStringValue(source).Stringify();
    script += L")";
    JsonObject request;
    request.SetNamedValue(L"expression", JsonValue::CreateStringValue(script));
    request.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
    request.SetNamedValue(L"userGesture", JsonValue::CreateBooleanValue(*command != 0));
    return browser->CallDevToolsProtocolMethod(L"Runtime.evaluate", request.Stringify().c_str(),
        *command ? nullptr : this);
}

/// Identifies both kinds of playable content reported by WebView.
static bool IsMediaTarget(COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND kind) {
    return kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_VIDEO
        || kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_AUDIO;
}

/// Checks the document at the click position before opening the native menu.
void ContextMenu::Show() {
    if (!pending || !browser || !controller || !owner) {
        return;
    }
    if (showing) {
        if (hitTestComplete) {
            OpenMenu();
        }
        return;
    }
    showing = true;
    hitTestComplete = false;
    readOnly = false;
    media = MediaState{};
    hitImages.clear();
    POINT point = {};
    HRESULT result = pending->get_Location(&point);
    if (SUCCEEDED(result)) {
        ComPtr<ICoreWebView2ContextMenuTarget> target;
        COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND kind = COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_PAGE;
        if (SUCCEEDED(pending->get_ContextMenuTarget(&target))) {
            target->get_Kind(&kind);
        }
        if (IsMediaTarget(kind)) {
            media.point = point;
            if (FAILED(InspectMedia(L"", L""))) {
                OpenMenu();
            }
            return;
        }
        std::wstring native = L"null";
        HitImage image = {};
        if (kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_IMAGE
                && SUCCEEDED(ReadNativeImage(target.Get(), image))) {
            JsonObject candidate;
            candidate.SetNamedValue(L"url", JsonValue::CreateStringValue(image.address));
            candidate.SetNamedValue(L"frame", JsonValue::CreateStringValue(image.frame));
            candidate.SetNamedValue(L"main", JsonValue::CreateBooleanValue(image.mainFrame));
            native = candidate.Stringify();
        }
        std::wstring script = HIT_IMAGE_SCRIPT;
        script += L"(" + std::to_wstring(point.x) + L"," + std::to_wstring(point.y) + L"," + native + L")";
        JsonObject request;
        request.SetNamedValue(L"expression", JsonValue::CreateStringValue(script));
        request.SetNamedValue(L"awaitPromise", JsonValue::CreateBooleanValue(true));
        request.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
        result = browser->CallDevToolsProtocolMethod(L"Runtime.evaluate", request.Stringify().c_str(), this);
    }
    if (FAILED(result)) {
        OpenMenu();
    }
}

/// Receives the element details under the pointer and opens the native context menu.
HRESULT STDMETHODCALLTYPE ContextMenu::Invoke(HRESULT result, LPCWSTR id) {
    if (!owner) {
        return S_OK;
    }
    if (showing && pending) {
        try {
            JsonObject response{ nullptr };
            if (SUCCEEDED(result)
                    && id
                    && JsonObject::TryParse(id, response)
                    && !response.HasKey(L"exceptionDetails")) {
                JsonObject hit = response.GetNamedObject(L"result").GetNamedObject(L"value");
                if (hit.HasKey(L"enabled")) {
                    media.enabled = hit.GetNamedBoolean(L"enabled");
                    media.paused = hit.GetNamedBoolean(L"paused");
                    media.muted = hit.GetNamedBoolean(L"muted");
                    media.fullscreen = hit.GetNamedBoolean(L"fullscreen");
                    media.rate = hit.GetNamedString(L"rate");
                    media.available = true;
                } else if (hit.HasKey(L"images")) {
                    readOnly = hit.GetNamedBoolean(L"readOnly");
                    JsonArray images = hit.GetNamedArray(L"images");
                    for (const IJsonValue& value : images) {
                        JsonObject image = value.GetObject();
                        UINT width = static_cast<UINT>(image.GetNamedNumber(L"width", 0));
                        UINT height = static_cast<UINT>(image.GetNamedNumber(L"height", 0));
                        HitImage item = {
                            std::wstring(image.GetNamedString(L"url")),
                            std::wstring(image.GetNamedString(L"frame")),
                            std::wstring(image.GetNamedString(L"fallback", L"")),
                            image.GetNamedBoolean(L"main"),
                            width,
                            height
                        };
                        hitImages.push_back(std::move(item));
                    }
                }
            }
        } catch (const winrt::hresult_error& error) {
            hitImages.clear();
            Diagnose(L"Read the context menu target", error.code());
        }
        hitTestComplete = true;
        if (!PostMessageW(owner, WEB_CONTEXT_MENU_SHOW, 0, 0)) {
            Diagnose(L"Dispatch context menu after hit testing", HRESULT_FROM_WIN32(GetLastError()));
            pendingDeferral->Complete();
            pendingDeferral.Reset();
            pending.Reset();
            showing = false;
        }
        return S_OK;
    }
    return CompleteRegistration(result, id);
}

/// Uses the same command order for an HTML editor and the native edit placed over a form field.
void ContextMenu::AddEditCommands(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        HWND input, bool selection) const {
    bool canUndo = false;
    bool canPaste = false;
    bool canSelect = true;
    bool masked = false;
    if (input) {
        DWORD first = 0;
        DWORD last = 0;
        SendMessageW(input, EM_GETSEL, reinterpret_cast<WPARAM>(&first), reinterpret_cast<LPARAM>(&last));
        DWORD length = static_cast<DWORD>(GetWindowTextLengthW(input));
        selection = first != last;
        masked = SendMessageW(input, EM_GETPASSWORDCHAR, 0, 0) != 0;
        canUndo = SendMessageW(input, EM_CANUNDO, 0, 0) != 0;
        canPaste = IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
        canSelect = length && (first != 0 || last != length);
    }
    ComPtr<ICoreWebView2ContextMenuItem> undo = FindItem(defaults, L"undo");
    ComPtr<ICoreWebView2ContextMenuItem> cut = FindItem(defaults, L"cut");
    ComPtr<ICoreWebView2ContextMenuItem> copy = FindItem(defaults, L"copy");
    ComPtr<ICoreWebView2ContextMenuItem> paste = FindItem(defaults, L"paste");
    ComPtr<ICoreWebView2ContextMenuItem> remove = FindItem(defaults, L"delete");
    ComPtr<ICoreWebView2ContextMenuItem> select = FindItem(defaults, L"selectAll");
    AddItem(menu, T(TXT_MENU_EDIT_UNDO), undo.Get(), ID_EDIT_UNDO, canUndo);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AddItem(menu, T(TXT_MENU_EDIT_CUT), cut.Get(), ID_EDIT_CUT, selection && !masked);
    AddItem(menu, T(TXT_COPY), copy.Get(), ID_EDIT_COPY, selection && !masked);
    AddItem(menu, T(TXT_MENU_EDIT_PASTE), paste.Get(), ID_EDIT_PASTE, canPaste);
    AddItem(menu, T(TXT_MENU_EDIT_DELETE), remove.Get(), ID_EDIT_DELETE, selection);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AddItem(menu, T(TXT_SELECT_ALL), select.Get(), ID_EDIT_SELECTALL, canSelect);
}

/// Shows the browser editing menu for the focused native form field.
void ContextMenu::ShowEdit(HWND input, LPARAM position) {
    if (!owner || showing || pending || GetFocus() != input) {
        return;
    }
    ComPtr<ContextMenu> lifetime(this);
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        Diagnose(L"Create form context menu", HRESULT_FROM_WIN32(GetLastError()));
        return;
    }
    showing = true;
    AddEditCommands(menu, nullptr, input, false);
    POINT point = { GET_X_LPARAM(position), GET_Y_LPARAM(position) };
    if (point.x == -1 && point.y == -1) {
        RECT bounds = {};
        SendMessageW(input, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&bounds));
        if (!GetCaretPos(&point)) {
            point.x = bounds.left;
        }
        point.y = bounds.bottom;
        ClientToScreen(input, &point);
    }
    LONG_PTR action = TrackMenu(menu, point);
    DestroyMenu(menu);
    showing = false;
    if (action >= 0 || !owner || GetFocus() != input) {
        return;
    }
    UINT command = static_cast<UINT>(-action);
    switch (command) {
        case ID_EDIT_UNDO:
            SendMessageW(input, EM_UNDO, 0, 0);
            break;
        case ID_EDIT_CUT:
            SendMessageW(input, WM_CUT, 0, 0);
            break;
        case ID_EDIT_COPY:
            SendMessageW(input, WM_COPY, 0, 0);
            break;
        case ID_EDIT_PASTE:
            SendMessageW(input, WM_PASTE, 0, 0);
            break;
        case ID_EDIT_DELETE:
            SendMessageW(input, WM_CLEAR, 0, 0);
            break;
        case ID_EDIT_SELECTALL:
            SendMessageW(input, EM_SETSEL, 0, -1);
            break;
        default:
            PostMessageW(owner, WM_COMMAND, command, 0);
            break;
    }
}

/// Tracks the popup menu and returns the selected command.
LONG_PTR ContextMenu::TrackMenu(HMENU menu, POINT point) const {
    LONG_PTR action = 0;
    HHOOK cursorHook = SetWindowsHookExW(WH_MSGFILTER, KeepMenuCursor, nullptr, GetCurrentThreadId());
    if (!cursorHook) {
        Diagnose(L"Protect native menu cursor", HRESULT_FROM_WIN32(GetLastError()));
    }
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    UINT selected = static_cast<UINT>(TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
        point.x, point.y, owner, nullptr));
    if (cursorHook && !UnhookWindowsHookEx(cursorHook)) {
        Diagnose(L"Release native menu cursor", HRESULT_FROM_WIN32(GetLastError()));
    }
    if (BrowserFrame::IsContainerCommand(selected)) {
        return -static_cast<LONG_PTR>(selected);
    }
    if (selected) {
        MENUITEMINFOW entry = {};
        entry.cbSize = sizeof(entry);
        entry.fMask = MIIM_DATA;
        if (GetMenuItemInfoW(menu, selected, FALSE, &entry)) {
            action = static_cast<LONG_PTR>(entry.dwItemData);
        }
    }
    return action;
}

/// Reads a context address or label supplied by WebView for this specific click.
static std::wstring TargetValue(ICoreWebView2ContextMenuTarget* hit,
        HRESULT(STDMETHODCALLTYPE ICoreWebView2ContextMenuTarget::* get)(PWSTR*)) {
    PWSTR value = nullptr;
    std::wstring text;
    if (SUCCEEDED((hit->*get)(&value)) && value) {
        text = value;
    }
    CoTaskMemFree(value);
    return text;
}

/// Restricts explicit navigation to supported documents and local links from local pages.
static bool CanOpenTarget(const std::wstring& address, const std::wstring& page) {
    if (address.starts_with(L"file:///")) {
        return page.starts_with(L"file:///");
    }
    return CanViewSource(address);
}

/// Distinguishes the element under the pointer from the containing document and frame.
ContextMenu::Target ContextMenu::ReadTarget(ICoreWebView2ContextMenuItemCollection* defaults,
        ICoreWebView2ContextMenuTarget* hit) const {
    Target target;
    COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND kind = COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_PAGE;
    BOOL editable = FALSE;
    BOOL selected = FALSE;
    BOOL link = FALSE;
    hit->get_Kind(&kind);
    hit->get_IsEditable(&editable);
    hit->get_HasSelection(&selected);
    hit->get_HasLinkUri(&link);
    target.selected = selected || kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_SELECTED_TEXT;
    target.editable = editable != FALSE;
    target.image = kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_IMAGE;
    target.media = IsMediaTarget(kind);
    target.canvas = kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_PAGE && FindItem(defaults, L"copyImage");
    target.page = TargetValue(hit, &ICoreWebView2ContextMenuTarget::get_PageUri);
    target.frame = TargetValue(hit, &ICoreWebView2ContextMenuTarget::get_FrameUri);
    if (target.frame == target.page || !CanOpenTarget(target.frame, target.page)) {
        target.frame.clear();
    }
    if (target.editable || readOnly) {
        return target;
    }
    if (link) {
        target.link = TargetValue(hit, &ICoreWebView2ContextMenuTarget::get_LinkUri);
        target.title = TargetValue(hit, &ICoreWebView2ContextMenuTarget::get_LinkText);
    } else if (target.selected) {
        std::wstring text = TargetValue(hit, &ICoreWebView2ContextMenuTarget::get_SelectionText);
        if ((text.starts_with(L"https://") || text.starts_with(L"http://"))
                && text.find_first_of(L" \t\r\n") == text.npos
                && !GetNavigationHost(text).empty()) {
            target.link = text;
        }
    }
    if (!target.link.empty() && target.link.find(L"://") != target.link.npos) {
        target.link = BuildNavigationTarget(target.link);
    }
    if (target.title.empty()) {
        target.title = target.link;
    }
    if (target.media || target.image) {
        target.source = TargetValue(hit, &ICoreWebView2ContextMenuTarget::get_SourceUri);
    }
    return target;
}

/// Separates adjacent nonempty groups without putting a separator at the top.
static void StartGroup(HMENU menu) {
    if (GetMenuItemCount(menu) > 0) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
}

/// Keeps link commands independent of any image that is also part of the link.
void ContextMenu::AddLink(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        const ContextPage& page, const Target& target) {
    StartGroup(menu);
    if (target.link.starts_with(L"mailto:") || target.link.starts_with(L"tel:")) {
        TextId label = target.link.starts_with(L"mailto:") ? TXT_COPY_EMAIL_ADDRESS : TXT_COPY_PHONE_NUMBER;
        AddItem(menu, T(label), nullptr, CopyContact, true);
        return;
    }
    if (CanOpenTarget(target.link, target.page)) {
        bool enabled = page.policy && page.policy->AllowsLink(target.link, true);
        ComPtr<ICoreWebView2ContextMenuItem> tab = FindItem(defaults, L"openLinkInNewWindow");
        AddItem(menu, T(TXT_OPEN_LINK_IN_NEW_TAB), enabled ? tab.Get() : nullptr, OpenLinkTab, enabled);
        HMENU containers = CreatePopupMenu();
        if (containers) {
            BrowserFrame::FillContainerMenu(containers);
            UINT flags;
            if (enabled) {
                flags = MF_POPUP;
            } else {
                flags = MF_POPUP | MF_GRAYED;
            }
            if (!AppendMenuW(menu, flags, reinterpret_cast<UINT_PTR>(containers), T(TXT_CONTAINER_LINK))) {
                DestroyMenu(containers);
            }
        }
        if (page.newWindow) {
            AddItem(menu, T(TXT_OPEN_LINK_IN_NEW_WINDOW), nullptr, OpenLinkWindow, enabled);
        }
        StartGroup(menu);
        AddItem(menu, T(TXT_BOOKMARK_LINK), nullptr, BookmarkLink, true);
        if (!saveTarget || !saveTarget(owner, menu, target.link.c_str())) {
            AddNative(menu, defaults, L"saveLinkAs", T(TXT_SAVE_TARGET_AS));
        }
    }
    AddItem(menu, T(TXT_COPY_LINK_ADDRESS), nullptr, CopyLink, true);
}

/// Offers the image under the pointer while retaining the complete overlapping image list.
void ContextMenu::AddImages(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        const ContextPage& page, ICoreWebView2ContextMenuTarget* hit, const Target& target) {
    StartGroup(menu);
    if (target.canvas) {
        AddNative(menu, defaults, L"saveImageAs", T(TXT_SAVE_IMAGE_AS));
        AddNative(menu, defaults, L"copyImage", T(TXT_COPY_IMAGE));
        if (target.link.empty() && !target.selected) {
            StartGroup(menu);
            AddItem(menu, T(TXT_SELECT_ALL), nullptr, ID_EDIT_SELECTALL, true);
        }
        return;
    }
    if (hitImages.empty()) {
        HitImage image;
        if (!target.image || FAILED(ReadNativeImage(hit, image))) {
            AddNative(menu, defaults, L"saveImageAs", T(TXT_SAVE_IMAGE_AS));
            AddNative(menu, defaults, L"copyImage", T(TXT_COPY_IMAGE));
            return;
        }
        hitImages.push_back(std::move(image));
    }
    ComPtr<ICoreWebView2ContextMenuItem> copy = FindItem(defaults, L"copyImage");
    ComPtr<ICoreWebView2ContextMenuItem> save = FindItem(defaults, L"saveImageAs");
    BOOL canSave = TRUE;
    if (save) {
        save->get_IsEnabled(&canSave);
    }
    bool multiple = hitImages.size() > 1;
    std::vector<std::wstring> captions;
    if (multiple) {
        captions.reserve(hitImages.size());
        for (size_t index = 0; index < hitImages.size(); ++index) {
            captions.push_back(ImageCaption(hitImages[index], index));
        }
    }
    for (UINT action = 0; action < ARRAYSIZE(ImageCommands); ++action) {
        HMENU items = multiple ? CreatePopupMenu() : menu;
        if (!items) {
            continue;
        }
        std::wstring label = T(ImageCommands[action]);
        bool prompt = multiple && label.ends_with(L'…');
        if (prompt) {
            label.pop_back();
        }
        bool applicable = false;
        for (UINT index = 0; index < hitImages.size(); ++index) {
            const HitImage& image = hitImages[index];
            bool original = target.image && image.address == target.source;
            bool show = true;
            bool enabled = true;
            ICoreWebView2ContextMenuItem* native = nullptr;
            switch (static_cast<ImageAction>(action)) {
                case ImageAction::Open:
                    show = image.address != target.page && CanOpenTarget(image.address, target.page);
                    enabled = show && page.policy && page.policy->AllowsLink(image.address, true);
                    break;
                case ImageAction::Save:
                    enabled = !imageSaver && (!original || canSave);
                    break;
                case ImageAction::Copy:
                    native = original ? copy.Get() : nullptr;
                    enabled = !imageSaver;
                    break;
                case ImageAction::Address:
                    break;
                case ImageAction::Send:
                    show = CanOpenTarget(image.address, target.page);
                    enabled = show;
                    break;
            }
            applicable = applicable || show;
            if (multiple || show) {
                UINT id = FirstImageCommand + index * static_cast<UINT>(ARRAYSIZE(ImageCommands)) + action;
                if (prompt) {
                    std::wstring caption = captions[index];
                    caption.insert(caption.find(L'\t'), 1, L'…');
                    AddItem(items, caption.c_str(), native, id, enabled);
                } else {
                    AddItem(items, multiple ? captions[index].c_str() : label.c_str(), native, id, enabled);
                }
            }
        }
        if (multiple) {
            UINT_PTR handle = reinterpret_cast<UINT_PTR>(items);
            if (!applicable || !AppendMenuW(menu, MF_POPUP, handle, label.c_str())) {
                DestroyMenu(items);
            }
        }
    }
}

/// Mirrors the player state without changing the mute setting of the entire tab.
void ContextMenu::AddPlayback(HMENU menu) const {
    AddItem(menu, T(media.paused ? TXT_MEDIA_PLAY : TXT_PAUSE), nullptr,
        media.paused ? PlayMedia : PauseMedia, media.enabled);
    AddItem(menu, T(media.muted ? TXT_MEDIA_UNMUTE : TXT_MEDIA_MUTE), nullptr,
        media.muted ? UnmuteMedia : MuteMedia, media.enabled);
    if (media.rate.empty()) {
        return;
    }
    HMENU rates = CreatePopupMenu();
    if (!rates) {
        return;
    }
    for (UINT index = 0; index < ARRAYSIZE(MEDIA_RATES); ++index) {
        std::wstring caption = MEDIA_RATES[index];
        caption += L"×";
        AddItem(rates, caption.c_str(), nullptr, FirstMediaRate + index, media.enabled);
        if (media.rate == MEDIA_RATES[index]) {
            CheckMenuRadioItem(rates, index, index, index, MF_BYPOSITION);
        }
    }
    UINT flags = MF_POPUP | (media.enabled ? MF_ENABLED : MF_GRAYED);
    if (!AppendMenuW(menu, flags, reinterpret_cast<UINT_PTR>(rates), T(TXT_SPEED))) {
        DestroyMenu(rates);
    }
}

/// Uses the localized native controls and download permissions for the particular audio or video.
void ContextMenu::AddMedia(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        const ContextPage& page, const Target& target) {
    StartGroup(menu);
    if (media.available) {
        AddPlayback(menu);
    }
    AddNative(menu, defaults, L"loop");
    AddNative(menu, defaults, L"showAllControls");
    if (media.fullscreen) {
        std::wstring caption = T(TXT_MENU_VIEW_FULLSCREEN);
        caption = caption.substr(0, caption.find(L'\t'));
        AddItem(menu, caption.c_str(), nullptr, FullscreenMedia, media.enabled);
    }
    bool reusable = CanOpenTarget(target.source, target.page);
    if (!reusable && !FindItem(defaults, L"saveMediaAs") && !FindItem(defaults, L"copyLink")) {
        return;
    }
    StartGroup(menu);
    if (reusable && target.source != target.page) {
        bool enabled = page.policy && page.policy->AllowsLink(target.source, true);
        AddItem(menu, T(TXT_OPEN_IN_NEW_TAB), nullptr, OpenMediaTab, enabled);
    }
    AddNative(menu, defaults, L"saveMediaAs");
    AddNative(menu, defaults, L"copyLink", T(TXT_COPY_LINK_ADDRESS));
    if (reusable) {
        AddItem(menu, T(TXT_MENU_FILE_SEND_LINK), nullptr, SendMedia, true);
    }
}

/// Groups commands for a separately addressable embedded document.
void ContextMenu::AddFrame(HMENU menu, const ContextPage& page, const Target& target) const {
    HMENU frame = CreatePopupMenu();
    if (!frame) {
        return;
    }
    bool enabled = page.policy && page.policy->AllowsLink(target.frame, true);
    AddItem(frame, T(TXT_OPEN_IN_NEW_TAB), nullptr, OpenFrameTab, enabled);
    if (page.newWindow) {
        AddItem(frame, T(TXT_OPEN_IN_NEW_WINDOW), nullptr, OpenFrameWindow, enabled);
    }
    StartGroup(frame);
    AddItem(frame, T(TXT_BOOKMARK_LINK), nullptr, BookmarkFrame, true);
    AddItem(frame, T(TXT_COPY_LINK_ADDRESS), nullptr, CopyFrame, true);
    StartGroup(frame);
    std::wstring source = T(TXT_MENU_VIEW_SOURCE);
    source = source.substr(0, source.find(L'\t'));
    AddItem(frame, source.c_str(), nullptr, FrameSource, enabled);
    StartGroup(menu);
    if (!AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(frame), T(TXT_CONTEXT_FRAME))) {
        DestroyMenu(frame);
    }
}

/// Shows navigation only for the document background, without a selection or an interactive target.
void ContextMenu::AddCommands(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        ICoreWebView2ContextMenuTarget* hit, const Target& target) {
    ContextPage page = state(owner);
    if (target.editable && !readOnly) {
        AddEditCommands(menu, defaults, nullptr, target.selected);
    } else if (target.selected || readOnly) {
        ComPtr<ICoreWebView2ContextMenuItem> copy = FindItem(defaults, L"copy");
        AddItem(menu, T(TXT_COPY), copy.Get(), ID_EDIT_COPY, target.selected);
        StartGroup(menu);
        AddItem(menu, T(TXT_SELECT_ALL), nullptr, ID_EDIT_SELECTALL, true);
    } else if (target.link.empty() && !target.image && !target.canvas && !target.media) {
        AddItem(menu, T(TXT_WEB_MENU_GO_BACK), nullptr, ID_NAV_BACK, page.back);
        AddItem(menu, T(TXT_WEB_MENU_GO_FORWARD), nullptr, ID_NAV_FORWARD, page.forward);
        if (page.loading) {
            AddItem(menu, T(TXT_MENU_NAV_STOP), nullptr, ID_NAV_STOP, true);
        } else {
            AddItem(menu, T(TXT_MENU_NAV_RELOAD), nullptr, ID_NAV_RELOAD, page.reload);
            AddItem(menu, T(TXT_MENU_NAV_HARDRELOAD), nullptr, ID_NAV_HARDRELOAD, page.reload);
        }
        StartGroup(menu);
        AddItem(menu, T(TXT_MENU_BOOKMARK_ADD), nullptr, ID_BOOKMARK_ADD, page.loaded);
        AddItem(menu, T(TXT_MENU_FILE_SAVE_PAGE_AS), nullptr, ID_FILE_SAVEAS, page.loaded);
        StartGroup(menu);
        AddItem(menu, T(TXT_SELECT_ALL), nullptr, ID_EDIT_SELECTALL, true);
        if (page.source) {
            StartGroup(menu);
            AddItem(menu, T(TXT_MENU_VIEW_SOURCE), nullptr, ID_VIEW_SOURCE, page.loaded);
        }
    }
    if (!target.link.empty()) {
        AddLink(menu, defaults, page, target);
    }
    if (!target.editable && !readOnly) {
        if (target.media) {
            AddMedia(menu, defaults, page, target);
        } else if (target.canvas || target.image || !target.selected && !hitImages.empty()) {
            AddImages(menu, defaults, page, hit, target);
        }
    }
    if (!target.frame.empty()) {
        AddFrame(menu, page, target);
    }
}

/// Copies only the recipient or number, omitting the URI scheme and message parameters.
static void CopyContactAddress(HWND owner, const std::wstring& address) {
    size_t start = address.find(L':') + 1;
    std::wstring value = address.substr(start, address.find_first_of(L"?#", start) - start);
    try {
        winrt::hstring decoded = winrt::Windows::Foundation::Uri::UnescapeComponent(value);
        CopyTextToClipboard(owner, decoded.c_str());
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(error.message().c_str());
        CopyTextToClipboard(owner, value);
    }
}

/// Returns the display name for an image address.
static std::wstring ImageMenuName(std::wstring_view address) {
    if (address.starts_with(L"data:")) {
        return std::wstring(address.substr(0, address.find_first_of(L";,")));
    }
    std::wstring_view path = address.substr(0, address.find_first_of(L"?#"));
    return std::wstring(path.substr(path.find_last_of(L'/') + 1));
}

/// Dispatches the chosen target only after completing the original WebView request.
void ContextMenu::ExecuteTarget(UINT command, const Target& target) {
    if (command >= PlayMedia && command < FirstMediaRate + ARRAYSIZE(MEDIA_RATES)) {
        const wchar_t* action;
        if (command < FirstMediaRate) {
            action = MEDIA_COMMANDS[command - PlayMedia];
        } else {
            action = MEDIA_RATES[command - FirstMediaRate];
        }
        Diagnose(L"Control the selected media element", InspectMedia(action, target.source));
        return;
    }
    HWND root = GetAncestor(owner, GA_ROOT);
    if (BrowserFrame::IsContainerCommand(command)) {
        BrowserFrame::OpenContainer(root, command, target.link);
        return;
    }
    switch (command) {
        case OpenLinkTab:
            open(root, ContextAction::Tab, target.link, target.title);
            break;
        case OpenLinkWindow:
            open(root, ContextAction::Window, target.link, target.title);
            break;
        case BookmarkLink:
            open(root, ContextAction::Bookmark, target.link, target.title);
            break;
        case CopyLink:
            CopyTextToClipboard(owner, target.link);
            break;
        case CopyContact:
            CopyContactAddress(owner, target.link);
            break;
        case OpenMediaTab:
            open(root, ContextAction::Tab, target.source, target.source);
            break;
        case SendMedia:
            SendPageLink(root, ImageMenuName(target.source), target.source);
            break;
        case OpenFrameTab:
            open(root, ContextAction::Tab, target.frame, target.frame);
            break;
        case OpenFrameWindow:
            open(root, ContextAction::Window, target.frame, target.frame);
            break;
        case BookmarkFrame:
            open(root, ContextAction::Bookmark, target.frame, target.frame);
            break;
        case CopyFrame:
            CopyTextToClipboard(owner, target.frame);
            break;
        case FrameSource:
            open(root, ContextAction::Tab, ViewSourcePrefix + target.frame, target.frame);
            break;
        default:
            PostMessageW(owner, WM_COMMAND, command, 0);
            break;
    }
}

/// Builds and opens the native menu for the pending WebView request.
void ContextMenu::OpenMenu() {
    ComPtr<ContextMenu> lifetime(this);
    ComPtr<ICoreWebView2ContextMenuRequestedEventArgs> arguments;
    ComPtr<ICoreWebView2Deferral> deferral;
    arguments.Swap(pending);
    deferral.Swap(pendingDeferral);
    showing = true;
    ComPtr<ICoreWebView2ContextMenuItemCollection> defaults;
    ComPtr<ICoreWebView2ContextMenuTarget> hit;
    HRESULT result = arguments->get_MenuItems(&defaults);
    if (SUCCEEDED(result)) {
        result = arguments->get_ContextMenuTarget(&hit);
    }
    HMENU menu = SUCCEEDED(result) ? CreatePopupMenu() : nullptr;
    LONG_PTR action = 0;
    Target target;
    if (menu) {
        target = ReadTarget(defaults.Get(), hit.Get());
        AddCommands(menu, defaults.Get(), hit.Get(), target);
        POINT point = {};
        RECT bounds = {};
        arguments->get_Location(&point);
        controller->get_Bounds(&bounds);
        point.x += bounds.left;
        point.y += bounds.top;
        ClientToScreen(owner, &point);
        action = TrackMenu(menu, point);
        DestroyMenu(menu);
    } else if (SUCCEEDED(result)) {
        result = E_OUTOFMEMORY;
    }
    if (action > 0) {
        Diagnose(L"Execute web context command",
            arguments->put_SelectedCommandId(static_cast<INT32>(action - 1)));
    }
    Diagnose(L"Prepare native web context menu", result);
    Diagnose(L"Complete native web context menu", deferral->Complete());
    showing = false;
    if (action < 0 && owner) {
        UINT command = static_cast<UINT>(-action);
        if (command >= FirstImageCommand) {
            ExecuteImage(command);
        } else {
            ExecuteTarget(command, target);
        }
    }
    hitImages.clear();
}

/// Shortens text in the middle while retaining both ends, an optional complete extension and valid surrogate
/// pairs.
static void FormatMiddleCaption(const wchar_t* name, UINT limit, bool keepExtension, wchar_t* caption,
        DWORD capacity) {
    if (!capacity) {
        return;
    }
    UINT length = static_cast<UINT>(lstrlenW(name));
    if (length <= limit) {
        wcsncpy_s(caption, capacity, name, _TRUNCATE);
        return;
    }
    const wchar_t* extension = name + length;
    if (keepExtension) {
        for (const wchar_t* cursor = name + 1; cursor < name + length; ++cursor) {
            if (*cursor == L'.') {
                extension = cursor;
            }
        }
    }
    UINT suffix = static_cast<UINT>(name + length - extension);
    UINT stem = static_cast<UINT>(extension - name);
    UINT kept;
    if (limit > suffix + 3) {
        kept = limit - suffix - 1;
    } else {
        kept = 2;
    }
    if (kept >= stem) {
        wcsncpy_s(caption, capacity, name, _TRUNCATE);
        return;
    }
    UINT left = (kept + 1) / 2;
    UINT right = kept / 2;
    if (left && name[left - 1] >= 0xD800 && name[left - 1] <= 0xDBFF) {
        if (left == 1) {
            ++left;
        } else {
            --left;
        }
    }
    if (extension[-static_cast<int>(right)] >= 0xDC00 && extension[-static_cast<int>(right)] <= 0xDFFF) {
        if (right == 1) {
            ++right;
        } else {
            --right;
        }
    }
    DWORD used = 0;
    for (UINT index = 0; index < left && used + 1 < capacity; ++index) {
        caption[used++] = name[index];
    }
    if (used + 1 < capacity) {
        caption[used++] = L'\u2026';
    }
    for (const wchar_t* cursor = extension - right; *cursor && used + 1 < capacity; ++cursor) {
        caption[used++] = *cursor;
    }
    if (used && caption[used - 1] >= 0xD800 && caption[used - 1] <= 0xDBFF) {
        --used;
    }
    caption[used] = 0;
}

/// Uses the same numbered name and pixel dimensions in every image action submenu.
std::wstring ContextMenu::ImageCaption(const HitImage& image, size_t index) {
    std::wstring_view address = image.address;
    UINT width = image.width;
    UINT height = image.height;
    std::wstring caption = std::to_wstring(index + 1) + L". ";
    std::wstring name = ImageMenuName(address);
    if (name.empty()) {
        caption += T(TXT_UNTITLED);
    } else {
        wchar_t shortened[IMAGE_MENU_NAME_LIMIT + 1] = {};
        size_t dot = name.find_last_of(L'.');
        bool keepExtension = dot != std::wstring::npos
            && dot > 0
            && name.size() - dot + 3 <= IMAGE_MENU_NAME_LIMIT;
        FormatMiddleCaption(name.c_str(), IMAGE_MENU_NAME_LIMIT, keepExtension, shortened,
            ARRAYSIZE(shortened));
        for (const wchar_t* ch = shortened; *ch; ++ch) {
            if (*ch == L'&') {
                caption += L'&';
            }
            if (*ch >= L' ') {
                caption += *ch;
            }
        }
    }
    if (width && height) {
        caption += L"\t" + std::to_wstring(width) + L" × " + std::to_wstring(height);
    } else {
        caption += L"\t? × ?";
    }
    return caption;
}

/// Applies the chosen command to the selected layer, independently of the topmost element.
void ContextMenu::ExecuteImage(UINT command) {
    UINT offset = command - FirstImageCommand;
    size_t index = offset / ARRAYSIZE(ImageCommands);
    if (index >= hitImages.size()) {
        return;
    }
    const HitImage& image = hitImages[index];
    ImageAction action = static_cast<ImageAction>(offset % ARRAYSIZE(ImageCommands));
    HWND root = GetAncestor(owner, GA_ROOT);
    switch (action) {
        case ImageAction::Open:
            open(root, ContextAction::Tab, image.address, image.address);
            break;
        case ImageAction::Save:
        case ImageAction::Copy:
            imageSaver = Microsoft::WRL::Make<ImageSaver>();
            if (imageSaver) {
                UINT ready;
                if (action == ImageAction::Save) {
                    ready = WEB_IMAGE_SAVE_READY;
                } else {
                    ready = WEB_IMAGE_COPY_READY;
                }
                imageSaver->Start(browser.Get(), owner, image.address, image.frame, ready, image.mainFrame,
                    state(owner).document);
            }
            break;
        case ImageAction::Address:
            CopyTextToClipboard(owner, image.address);
            break;
        case ImageAction::Send:
            SendPageLink(root, ImageMenuName(image.address), image.address);
            break;
    }
}

/// Copies a retrieved image directly to the clipboard without showing a file dialog.
void ContextMenu::CopyImage() {
    if (!imageSaver) {
        return;
    }
    ComPtr<ImageSaver> image;
    image.Swap(imageSaver);
    HRESULT result = image->CopyToClipboard();
    image->Close();
    if (FAILED(result)) {
        Diagnose(L"Copy the selected image", result);
        MessageBoxW(GetAncestor(owner, GA_ROOT), T(TXT_IMAGE_COPY_FAILED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
    }
}

/// Reads the address and frame of the native image under the pointer.
HRESULT ContextMenu::ReadNativeImage(ICoreWebView2ContextMenuTarget* target, HitImage& image) {
    PWSTR address = nullptr;
    PWSTR frameAddress = nullptr;
    BOOL mainFrame = FALSE;
    HRESULT status = target->get_SourceUri(&address);
    if (SUCCEEDED(status)) {
        status = target->get_IsRequestedForMainFrame(&mainFrame);
    }
    if (SUCCEEDED(status) && !mainFrame) {
        status = target->get_FrameUri(&frameAddress);
    }
    if (SUCCEEDED(status)) {
        if (address && *address) {
            image.address = address;
            image.frame = frameAddress ? frameAddress : L"";
            image.mainFrame = mainFrame
                || image.frame == TargetValue(target, &ICoreWebView2ContextMenuTarget::get_PageUri);
        } else {
            status = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        }
    }
    CoTaskMemFree(address);
    CoTaskMemFree(frameAddress);
    return status;
}

/// Releases the pending request and disconnects the document event handler.
void ContextMenu::Close() {
    owner = nullptr;
    if (imageSaver) {
        imageSaver->Close();
        imageSaver.Reset();
    }
    if (pendingDeferral) {
        Diagnose(L"Close pending web context menu", pendingDeferral->Complete());
        pendingDeferral.Reset();
        pending.Reset();
    }
    if (browser && token.value) {
        Diagnose(L"Disconnect web context menu", browser->remove_ContextMenuRequested(token));
        token = {};
    }
    if (browser && !scriptId.empty()) {
        Diagnose(L"Remove context-menu protection",
            browser->RemoveScriptToExecuteOnDocumentCreated(scriptId.c_str()));
        scriptId.clear();
    }
    controller.Reset();
    browser.Reset();
}

/// Reports a failure while preparing or dispatching a context menu.
void ContextMenu::Diagnose(const wchar_t* operation, HRESULT result) {
    if (FAILED(result)) {
        wchar_t text[256] = {};
        swprintf_s(text, PRODUCT_NAME L": %ls failed: 0x%08X\n", operation,
            static_cast<unsigned int>(result));
        OutputDebugStringW(text);
    }
}

/// Releases the context menu subscription and pending data.
ContextMenu::~ContextMenu() {
    Close();
}

/// Starts saving the image selected by the context menu.
void ContextMenu::PromptImage(ConnectionStatus* connection, const DownloadManager* history) {
    if (imageSaver) {
        ComPtr<ImageSaver> saving;
        saving.Swap(imageSaver);
        saving->Prompt(connection, history);
        saving->Close();
    }
}
