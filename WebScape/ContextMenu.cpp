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

#include "ContextMenu.h"
#include APPLICATION_HEADER
#include "Localization.h"
#include "resource.h"
#include <windowsx.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <utility>

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;

static constexpr UINT SAVE_CONTEXT_IMAGE = 45020;
static constexpr UINT SAVE_HIT_IMAGE = 45032;
static constexpr UINT IMAGE_MENU_NAME_LIMIT = 40;

static constexpr wchar_t HIT_IMAGE_SCRIPT[] = LR"JS(
(async (x, y, native) => {
    const images = [];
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
    return images;
})
)JS";

static const wchar_t CONTEXT_MENU_GUARD[] = L"(function protectContextMenu(){"
    L"const stop=Function.prototype.call.bind(Event.prototype.stopImmediatePropagation);"
    L"window.addEventListener('contextmenu',stop,true);"
    L"})();";

/// Registers native context-menu handling for the browser page.
HRESULT ContextMenu::Initialize(ICoreWebView2* view, ICoreWebView2Controller* host, HWND window,
        ContextMenuCommands buildCommands, ContextMenuSaveTarget buildSaveTarget) {
    commands = buildCommands;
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
    INT32 coreCommand = -1;
    if (item) {
        item->get_IsEnabled(&available);
        item->get_CommandId(&coreCommand);
    }
    MENUITEMINFOW entry = {};
    entry.cbSize = sizeof(entry);
    entry.fMask = MIIM_ID | MIIM_DATA | MIIM_STRING | MIIM_STATE;
    entry.wID = static_cast<UINT>(GetMenuItemCount(menu) + 1);
    entry.dwTypeData = const_cast<PWSTR>(caption);
    entry.fState = available ? MFS_ENABLED : MFS_DISABLED;
    if (coreCommand >= 0) {
        entry.dwItemData = static_cast<ULONG_PTR>(coreCommand) + 1;
    } else {
        entry.dwItemData = static_cast<ULONG_PTR>(-static_cast<LONG_PTR>(command));
    }
    if (!InsertMenuItemW(menu, entry.wID - 1, TRUE, &entry)) {
        Diagnose(L"Append native web context command", HRESULT_FROM_WIN32(GetLastError()));
    }
}

/// Adds the specified native WebView command to the menu.
void ContextMenu::AddNative(HMENU menu, ICoreWebView2ContextMenuItemCollection* items, const wchar_t* name,
    const wchar_t* caption) {
    ComPtr<ICoreWebView2ContextMenuItem> item = FindItem(items, name);
    if (item) {
        AddItem(menu, caption, item.Get());
    }
}

/// Keeps the arrow cursor visible while the context menu owns input.
LRESULT CALLBACK ContextMenu::KeepMenuCursor(int code, WPARAM wParam, LPARAM lParam) {
    LRESULT result = CallNextHookEx(nullptr, code, wParam, lParam);
    if (code == MSGF_MENU) {
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
    return result;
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
    hitImages.clear();
    POINT point = {};
    HRESULT result = pending->get_Location(&point);
    if (SUCCEEDED(result)) {
        ComPtr<ICoreWebView2ContextMenuTarget> target;
        COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND kind = COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_PAGE;
        if (SUCCEEDED(pending->get_ContextMenuTarget(&target))) {
            target->get_Kind(&kind);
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

/// Receives the images under the pointer and opens the native context menu.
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
                JsonArray images = response.GetNamedObject(L"result").GetNamedArray(L"value");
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
        } catch (const winrt::hresult_error& error) {
            hitImages.clear();
            Diagnose(L"Read images at the context menu position", error.code());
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

/// Builds the available context commands from the target, selection and editing state.
void ContextMenu::AddCommands(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        ICoreWebView2ContextMenuTarget* target, HWND input) const {
    BOOL editable = FALSE;
    BOOL selection = FALSE;
    bool canUndo = false;
    bool canPaste = false;
    bool canSelect = true;
    if (input) {
        DWORD first = 0;
        DWORD last = 0;
        SendMessageW(input, EM_GETSEL, reinterpret_cast<WPARAM>(&first), reinterpret_cast<LPARAM>(&last));
        DWORD length = static_cast<DWORD>(GetWindowTextLengthW(input));
        editable = TRUE;
        selection = first != last;
        canUndo = SendMessageW(input, EM_CANUNDO, 0, 0) != 0;
        canPaste = IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
        canSelect = length && (first != 0 || last != length);
    } else {
        target->get_IsEditable(&editable);
        target->get_HasSelection(&selection);
    }
    ComPtr<ICoreWebView2ContextMenuItem> copy = FindItem(defaults, L"copy");
    bool textFirst = editable || selection || copy;
    if (!textFirst) {
        commands(owner, menu);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    if (editable) {
        ComPtr<ICoreWebView2ContextMenuItem> undo = FindItem(defaults, L"undo");
        ComPtr<ICoreWebView2ContextMenuItem> cut = FindItem(defaults, L"cut");
        ComPtr<ICoreWebView2ContextMenuItem> paste = FindItem(defaults, L"paste");
        ComPtr<ICoreWebView2ContextMenuItem> remove = FindItem(defaults, L"delete");
        AddItem(menu, T(TXT_MENU_EDIT_UNDO), undo.Get(), ID_EDIT_UNDO, canUndo);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AddItem(menu, T(TXT_MENU_EDIT_CUT), cut.Get(), ID_EDIT_CUT, input && selection);
        AddItem(menu, T(TXT_COPY), copy.Get(), ID_EDIT_COPY, selection != FALSE);
        AddItem(menu, T(TXT_MENU_EDIT_PASTE), paste.Get(), ID_EDIT_PASTE, canPaste);
        AddItem(menu, T(TXT_MENU_EDIT_DELETE), remove.Get(), ID_EDIT_DELETE, selection != FALSE);
    } else {
        AddItem(menu, T(TXT_COPY), copy.Get(), ID_EDIT_COPY, selection != FALSE);
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ComPtr<ICoreWebView2ContextMenuItem> select = FindItem(defaults, L"selectAll");
    AddItem(menu, T(TXT_SELECT_ALL), select.Get(), ID_EDIT_SELECTALL, canSelect);
    if (textFirst) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        commands(owner, menu);
    }
}

/// Shows the browser editing menu for the focused native form field.
void ContextMenu::ShowEdit(HWND input, LPARAM position) {
    if (!owner || !commands || showing || pending || GetFocus() != input) {
        return;
    }
    ComPtr<ContextMenu> lifetime(this);
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        Diagnose(L"Create form context menu", HRESULT_FROM_WIN32(GetLastError()));
        return;
    }
    showing = true;
    AddCommands(menu, nullptr, nullptr, input);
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
    if (selected == SAVE_CONTEXT_IMAGE
            || selected >= SAVE_HIT_IMAGE && selected < SAVE_HIT_IMAGE + hitImages.size()) {
        action = -static_cast<LONG_PTR>(selected);
    } else if (selected) {
        MENUITEMINFOW entry = {};
        entry.cbSize = sizeof(entry);
        entry.fMask = MIIM_DATA;
        if (GetMenuItemInfoW(menu, selected, FALSE, &entry)) {
            action = static_cast<LONG_PTR>(entry.dwItemData);
        }
    }
    return action;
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
    ComPtr<ICoreWebView2ContextMenuTarget> target;
    HRESULT result = arguments->get_MenuItems(&defaults);
    if (SUCCEEDED(result)) {
        result = arguments->get_ContextMenuTarget(&target);
    }
    ComPtr<ICoreWebView2ContextMenuItem> image;
    if (SUCCEEDED(result)) {
        image = FindItem(defaults.Get(), L"saveImageAs");
    }
    if (!commands && hitImages.empty() && !image) {
        Diagnose(L"Restore default web context menu", arguments->put_Handled(FALSE));
        Diagnose(L"Complete default web context menu", deferral->Complete());
        showing = false;
        return;
    }
    HMENU menu = SUCCEEDED(result) ? CreatePopupMenu() : nullptr;
    LONG_PTR action = 0;
    if (menu) {
        if (commands) {
            AddCommands(menu, defaults.Get(), target.Get(), nullptr);
        }
        BOOL link = FALSE;
        target->get_HasLinkUri(&link);
        if (link) {
            if (GetMenuItemCount(menu)) {
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            }
            AddNative(menu, defaults.Get(), L"openLinkInNewWindow", T(TXT_OPEN_LINK_IN_NEW_TAB));
            PWSTR address = nullptr;
            bool custom = saveTarget
                && SUCCEEDED(target->get_LinkUri(&address))
                && address
                && saveTarget(owner, menu, address);
            CoTaskMemFree(address);
            if (!custom) {
                AddNative(menu, defaults.Get(), L"saveLinkAs", T(TXT_SAVE_TARGET_AS));
            }
            AddNative(menu, defaults.Get(), L"copyLinkLocation", T(TXT_COPY_LINK_ADDRESS));
        }
        AddHitImages(menu, target.Get(), image != nullptr);
        if (image) {
            AddNative(menu, defaults.Get(), L"copyImage", T(TXT_COPY_IMAGE));
            AddNative(menu, defaults.Get(), L"copyImageLocation", T(TXT_COPY_IMAGE_ADDRESS));
        }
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
    if (action == -static_cast<LONG_PTR>(SAVE_CONTEXT_IMAGE) && owner) {
        SaveNativeImage(target.Get());
    } else if (action <= -static_cast<LONG_PTR>(SAVE_HIT_IMAGE)
            && action > -static_cast<LONG_PTR>(SAVE_HIT_IMAGE + hitImages.size())
            && owner) {
        SaveHitImage(hitImages[static_cast<size_t>(-action - SAVE_HIT_IMAGE)]);
    } else if (action < 0 && owner) {
        PostMessageW(owner, WM_COMMAND, static_cast<WPARAM>(-action), 0);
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
    UINT kept = limit > suffix + 3 ? limit - suffix - 1 : 2;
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

/// Returns the display name for an image address.
static std::wstring ImageMenuName(std::wstring_view address) {
    if (address.starts_with(L"data:")) {
        return std::wstring(address.substr(0, address.find_first_of(L";,")));
    }
    std::wstring_view path = address.substr(0, address.find_first_of(L"?#"));
    return std::wstring(path.substr(path.find_last_of(L'/') + 1));
}

/// Adds a direct image save or a submenu for several overlapping images.
void ContextMenu::AddHitImages(HMENU menu, ICoreWebView2ContextMenuTarget* target, bool hasNativeImage) {
    std::wstring nativeAddress;
    if (hasNativeImage) {
        PWSTR address = nullptr;
        if (SUCCEEDED(target->get_SourceUri(&address)) && address) {
            nativeAddress = address;
        }
        CoTaskMemFree(address);
        for (const HitImage& item : hitImages) {
            if (item.address == nativeAddress || !item.fallback.empty() && item.fallback == nativeAddress) {
                hasNativeImage = false;
                break;
            }
        }
    }
    UINT nativeCount = hasNativeImage ? 1 : 0;
    size_t count = nativeCount + hitImages.size();
    if (!count) {
        return;
    }
    if (GetMenuItemCount(menu)) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    if (count == 1) {
        UINT command = hasNativeImage ? SAVE_CONTEXT_IMAGE : SAVE_HIT_IMAGE;
        AddItem(menu, T(TXT_SAVE_IMAGE_AS), nullptr, command, !imageSaver);
        return;
    }
    HMENU images = CreatePopupMenu();
    if (!images) {
        return;
    }
    for (UINT i = 0; i < count; ++i) {
        UINT command = SAVE_CONTEXT_IMAGE;
        std::wstring_view address = nativeAddress;
        UINT width = 0;
        UINT height = 0;
        if (i >= nativeCount) {
            UINT index = i - nativeCount;
            command = SAVE_HIT_IMAGE + index;
            const HitImage& image = hitImages[index];
            address = image.address;
            width = image.width;
            height = image.height;
        }
        std::wstring caption = std::to_wstring(i + 1) + L". ";
        std::wstring name = ImageMenuName(address);
        if (name.empty()) {
            caption += T(TXT_SAVE_IMAGE_AS);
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
        UINT flags = MF_STRING | (imageSaver ? MF_GRAYED : MF_ENABLED);
        if (!AppendMenuW(images, flags, command, caption.c_str())) {
            Diagnose(L"Append image save command", HRESULT_FROM_WIN32(GetLastError()));
        }
    }
    if (!AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(images), T(TXT_IMAGES_AT_POINT))) {
        DestroyMenu(images);
    }
}

/// Retrieves a DOM image from the document or frame that reported it.
void ContextMenu::SaveHitImage(const HitImage& image) {
    imageSaver = Microsoft::WRL::Make<ImageSaver>();
    if (imageSaver) {
        imageSaver->Start(browser.Get(), owner, image.address, image.frame, WEB_IMAGE_SAVE_READY,
            image.mainFrame);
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
            image.mainFrame = mainFrame != FALSE;
        } else {
            status = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        }
    }
    CoTaskMemFree(address);
    CoTaskMemFree(frameAddress);
    return status;
}

/// Saves the image identified by WebView2's native context menu target.
void ContextMenu::SaveNativeImage(ICoreWebView2ContextMenuTarget* target) {
    HitImage image = {};
    HRESULT status = ReadNativeImage(target, image);
    if (SUCCEEDED(status)) {
        SaveHitImage(image);
    }
    Diagnose(L"Prepare image saving", status);
}

/// Detaches context-menu handling and releases pending request state.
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
void ContextMenu::PromptImage(ImageSavedHandler saved) {
    if (imageSaver) {
        ComPtr<ImageSaver> saving;
        saving.Swap(imageSaver);
        saving->Prompt(saved);
        saving->Close();
    }
}
