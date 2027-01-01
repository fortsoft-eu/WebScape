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

#include "BrowserDialogs.h"
#include "BrowserForm.h"
#include "MailClient.h"
#include "NetworkLog.h"
#include "NetworkRules.h"
#include "PrintSettings.h"
#include "Localization.h"
#include "SelectionEdit.h"
#include "SystemDialogTemplate.h"
#include APPLICATION_HEADER
#include "resource.h"
#include <algorithm>
#include <shellapi.h>
#include <windowsx.h>
#include <winrt/Windows.Data.Json.h>

static constexpr UINT InputMetricsMessage = WM_APP + 25;
static const wchar_t CaptureGroupSelection[] = LR"JS(
(() => {
    const menu = document.getElementById('gopher-menu');
    const first = Number(menu.dataset.first);
    const selection = document.getSelection();
    if (selection.rangeCount) {
        const range = selection.getRangeAt(0);
        const links = Array.from(menu.querySelectorAll('a[class]'));
        const row = links.findIndex(link => link.firstChild === range.startContainer);
        if (row >= 0 && range.startContainer === range.endContainer) {
            return {row: first + row, start: range.startOffset, end: range.endOffset};
        }
    }
    return {row: first, start: 0, end: 0};
})()
)JS";

static const wchar_t SelectGroupText[] = LR"JS(
((row, first, last) => {
    const link = document.querySelectorAll('#gopher-menu a[class]')[row];
    const text = link.firstChild;
    const range = document.createRange();
    range.setStart(text, first);
    range.setEnd(text, Math.min(last, text.length));
    const selection = document.getSelection();
    selection.removeAllRanges();
    selection.addRange(range);
    link.scrollIntoView({block: 'center', inline: 'nearest'});
})
)JS";

static const wchar_t CapturePageText[] = LR"JS(
(() => {
    const entries = [];
    let text = '';
    function newline() {
        if (text.endsWith(' ') && entries.at(-1)?.collapsed) {
            text = text.slice(0, -1);
            entries.pop();
        }
        if (text.length && !text.endsWith('\n')) {
            text += '\r\n';
        }
    }
    function append(node, value, first, last, collapsed = false) {
        entries.push({node, first, last, collapsed, start: text.length, length: value.length});
        text += value;
    }
    function visit(node) {
        if (node.nodeType === Node.TEXT_NODE) {
            const parent = node.parentElement;
            const style = parent && parent.ownerDocument.defaultView.getComputedStyle(parent);
            if (!style || style.visibility !== 'visible') {
                return;
            }
            const range = node.ownerDocument.createRange();
            range.selectNodeContents(node);
            if (!range.getClientRects().length) {
                return;
            }
            const value = node.data;
            const preserve = /^(pre|pre-wrap|break-spaces)$/.test(style.whiteSpace);
            const parts = value.matchAll(/[\t\f\r ]+|\n|[^\t\n\f\r ]+/g);
            for (const part of parts) {
                const preserveLine = preserve || style.whiteSpace === 'pre-line' && part[0] === '\n';
                if (/^[\t\n\f\r ]/.test(part[0]) && !preserveLine) {
                    if (text.length && !text.endsWith(' ') && !text.endsWith('\n')) {
                        append(node, ' ', part.index, part.index + part[0].length, true);
                    }
                } else {
                    const rendered = part[0] === '\n' ? '\r\n' : part[0];
                    append(node, rendered, part.index, part.index + part[0].length);
                }
            }
            return;
        }
        if (node.nodeType !== Node.ELEMENT_NODE && node.nodeType !== Node.DOCUMENT_FRAGMENT_NODE) {
            return;
        }
        let block = false;
        if (node.nodeType === Node.ELEMENT_NODE) {
            if (/^(SCRIPT|STYLE|NOSCRIPT|TEMPLATE)$/.test(node.tagName)) {
                return;
            }
            const style = node.ownerDocument.defaultView.getComputedStyle(node);
            if (style.display === 'none' || style.contentVisibility === 'hidden') {
                return;
            }
            block = /^(block|flex|grid|table|list-item)/.test(style.display) || node.tagName === 'BR';
            if (block) {
                newline();
            }
        }
        for (const child of (node.shadowRoot || node).childNodes) {
            visit(child);
        }
        if (node.tagName === 'IFRAME' && node.contentDocument && node.contentDocument.body) {
            visit(node.contentDocument.body);
        }
        if (block) {
            newline();
        }
    }
    if (document.body) {
        visit(document.body);
    }
    function position(node, offset) {
        for (const entry of entries) {
            if (entry.node === node && offset >= entry.first && offset <= entry.last) {
                if (entry.length === entry.last - entry.first) {
                    return entry.start + offset - entry.first;
                }
                if (offset === entry.last) {
                    return entry.start + entry.length;
                }
                return entry.start;
            }
        }
        return -1;
    }
    const selection = document.getSelection();
    const start = selection.rangeCount ? position(selection.getRangeAt(0).startContainer,
        selection.getRangeAt(0).startOffset) : -1;
    const end = selection.rangeCount ? position(selection.getRangeAt(0).endContainer,
        selection.getRangeAt(0).endOffset) : -1;
    window.__fortsoftPageFind = function(first, last) {
        const begin = entries.find(entry => entry.start + entry.length > first);
        const finish = entries.findLast(entry => entry.start < last) || begin;
        if (!begin
                || !finish
                || !begin.node.isConnected
                || !finish.node.isConnected
                || begin.node.ownerDocument !== finish.node.ownerDocument) {
            return false;
        }
        const document = begin.node.ownerDocument;
        const range = document.createRange();
        const startOffset = begin.length === begin.last - begin.first
            ? begin.first + Math.max(0, first - begin.start)
            : begin.first;
        range.setStart(begin.node, startOffset);
        if (first === last) {
            range.collapse(true);
        } else {
            const endOffset = finish.length === finish.last - finish.first
                ? finish.first + Math.min(finish.length, last - finish.start)
                : finish.last;
            range.setEnd(finish.node, endOffset);
        }
        const selection = document.getSelection();
        selection.removeAllRanges();
        selection.addRange(range);
        begin.node.parentElement.scrollIntoView({block: 'center', inline: 'nearest'});
        return true;
    };
    return {text, start, end};
})()
)JS";

/// Adds an editing command with the current interface language and selection state.
static bool AppendEditCommand(HMENU menu, UINT command, TextId caption, bool enabled) {
    UINT flags = enabled ? MF_ENABLED : MF_GRAYED;
    return AppendMenuW(menu, flags, command, T(caption)) != FALSE;
}

/// Offers only Copy and Select All in read-only controls.
static bool PopulateEditMenu(HMENU menu, HWND input, bool canRedo) {
    DWORD first = 0;
    DWORD last = 0;
    SendMessageW(input, EM_GETSEL, reinterpret_cast<WPARAM>(&first), reinterpret_cast<LPARAM>(&last));
    DWORD length = static_cast<DWORD>(GetWindowTextLengthW(input));
    bool selected = first != last;
    bool copy = selected && !SendMessageW(input, EM_GETPASSWORDCHAR, 0, 0);
    bool canSelect = length != 0 && (first != 0 || last != length);
    if (GetWindowLongPtrW(input, GWL_STYLE) & ES_READONLY) {
        return AppendEditCommand(menu, WM_COPY, TXT_COPY_KOPIROVAT, copy)
            && AppendMenuW(menu, MF_SEPARATOR, 0, nullptr)
            && AppendEditCommand(menu, EM_SETSEL, TXT_SELECT_ALL_VYBRAT_VSE, canSelect);
    }
    bool undo = !canRedo && SendMessageW(input, EM_CANUNDO, 0, 0);
    bool paste = IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
    return AppendEditCommand(menu, EM_UNDO, TXT_UNDO, undo)
        && AppendMenuW(menu, MF_SEPARATOR, 0, nullptr)
        && AppendEditCommand(menu, WM_CUT, TXT_CUT, copy)
        && AppendEditCommand(menu, WM_COPY, TXT_COPY_KOPIROVAT, copy)
        && AppendEditCommand(menu, WM_PASTE, TXT_PASTE, paste)
        && AppendEditCommand(menu, WM_CLEAR, TXT_DELETE, selected)
        && AppendMenuW(menu, MF_SEPARATOR, 0, nullptr)
        && AppendEditCommand(menu, EM_SETSEL, TXT_SELECT_ALL_VYBRAT_VSE, canSelect);
}

/// Displays the native edit menu for a mouse or keyboard request.
void ShowBrowserEditMenu(HWND input, LPARAM position, bool* canRedo) {
    SetFocus(input);
    HMENU menu = CreatePopupMenu();
    HWND owner = GetAncestor(input, GA_ROOT);
    if (!menu) {
        MessageBoxW(owner, T(TXT_CREATE_THE_EDITING_CONTEXT_MENU), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    if (!PopulateEditMenu(menu, input, canRedo && *canRedo)) {
        DestroyMenu(menu);
        MessageBoxW(owner, T(TXT_POPULATE_THE_EDITING_CONTEXT_MENU), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    ResolveMenuMnemonics(menu);
    POINT point = POINT{ GET_X_LPARAM(position), GET_Y_LPARAM(position) };
    if (point.x == -1 && point.y == -1) {
        RECT bounds = {};
        SendMessageW(input, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&bounds));
        point = POINT{ bounds.left, bounds.bottom };
        ClientToScreen(input, &point);
    }
    UINT flags = TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON;
    UINT command = static_cast<UINT>(TrackPopupMenuEx(menu, flags, point.x, point.y, owner, nullptr));
    DestroyMenu(menu);
    if (!command || !IsWindow(input)) {
        return;
    }
    if (command == EM_SETSEL) {
        SendMessageW(input, EM_SETSEL, 0, -1);
    } else {
        LRESULT result = SendMessageW(input, command, 0, 0);
        if (command == EM_UNDO && result && canRedo) {
            *canRedo = true;
        }
    }
}

/// Routes context menu requests from a native edit to the browser's editing commands.
static LRESULT CALLBACK BrowserEditMenuProc(HWND input, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR data) {
    if (message == WM_CONTEXTMENU) {
        ShowBrowserEditMenu(input, lParam, reinterpret_cast<bool*>(data));
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(input, BrowserEditMenuProc, subclass);
    }
    return DefSubclassProc(input, message, wParam, lParam);
}

/// Attaches the menu without changing an edit's existing selection handling.
bool InstallBrowserEditMenu(HWND input, bool* canRedo) {
    return SetWindowSubclass(input, BrowserEditMenuProc, 0, reinterpret_cast<DWORD_PTR>(canRedo)) != FALSE;
}

/// Installs selection gestures and the browser menu on an application edit.
bool InstallBrowserEditHandler(HWND input, bool* canRedo) {
    return InstallSelectionEditHandler(input) && InstallBrowserEditMenu(input, canRedo);
}

/// Opens a draft in the user's default mail client without sending it.
void SendPageLink(HWND owner, const std::wstring& title, const std::wstring& address) {
    std::wstring target = BuildMailTarget(title, address);
    SHELLEXECUTEINFOW action = {};
    action.cbSize = sizeof(action);
    action.fMask = SEE_MASK_NOASYNC;
    action.hwnd = owner;
    action.lpVerb = L"open";
    action.lpFile = target.c_str();
    action.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&action)) {
        DWORD error = GetLastError();
        LogNetworkDiagnostic(L"Opening the mail client failed: " + std::to_wstring(error));
    }
}

/// Skips a native dialog-template string or ordinal resource identifier.
static const WORD* SkipDialogTemplateString(const WORD* value) {
    if (*value == 0xFFFF) {
        return value + 2;
    }
    while (*value != 0) {
        value++;
    }
    return value + 1;
}

/// Lets Windows map a control's authored minimum width using the current native dialog font.
static LONG DialogResourceControlWidth(HWND window, int resourceId, int id) {
    HINSTANCE hInstance = GetModuleHandleW(nullptr);
    HRSRC resource = FindResourceW(hInstance, MAKEINTRESOURCEW(resourceId), RT_DIALOG);
    HGLOBAL loaded;
    if (resource == nullptr) {
        loaded = nullptr;
    } else {
        loaded = LoadResource(hInstance, resource);
    }
    const WORD* definition;
    if (loaded == nullptr) {
        definition = nullptr;
    } else {
        definition = static_cast<const WORD*>(LockResource(loaded));
    }
    if (definition == nullptr || SizeofResource(hInstance, resource) < 26 || definition[1] != 0xFFFF) {
        return 0;
    }
    WORD count = definition[8];
    const WORD* item = SkipDialogTemplateString(definition + 13);
    item = SkipDialogTemplateString(item);
    item = SkipDialogTemplateString(item);
    if ((definition[6] & DS_SETFONT) != 0) {
        item = SkipDialogTemplateString(item + 3);
    }
    for (WORD index = 0; index < count; index++) {
        item = reinterpret_cast<const WORD*>(reinterpret_cast<UINT_PTR>(item) + 3 & ~UINT_PTR{ 3 });
        int controlId = item[10] | item[11] << 16;
        if (controlId == id) {
            RECT bounds = RECT{ 0, 0, static_cast<short>(item[8]), 0 };
            MapDialogRect(window, &bounds);
            return bounds.right;
        }
        item = SkipDialogTemplateString(item + 12);
        item = SkipDialogTemplateString(item);
        WORD bytes = *item++;
        item = reinterpret_cast<const WORD*>(reinterpret_cast<const BYTE*>(item) + bytes);
    }
    return 0;
}

/// Fits localized button text above its template width while preserving the current native height.
SIZE DialogButtonSize(HWND button, int resourceId) {
    HWND parent = GetParent(button);
    LONG width = DialogResourceControlWidth(parent, resourceId, GetDlgCtrlID(button));
    SIZE size{};
    if (!SendMessageW(button, BCM_GETIDEALSIZE, 0, reinterpret_cast<LPARAM>(&size))) {
        HDC dc = GetDC(button);
        if (dc != nullptr) {
            HFONT font = reinterpret_cast<HFONT>(SendMessageW(button, WM_GETFONT, 0, 0));
            HGDIOBJ previous = font == nullptr ? nullptr : SelectObject(dc, font);
            std::wstring text(GetWindowTextLengthW(button) + 1, L'\0');
            GetWindowTextW(button, &text[0], static_cast<int>(text.size()));
            RECT bounds{};
            DrawTextW(dc, text.c_str(), -1, &bounds, DT_CALCRECT | DT_SINGLELINE);
            RECT padding = RECT{ 0, 0, 12, 0 };
            MapDialogRect(parent, &padding);
            size.cx = bounds.right + padding.right + 2 * GetSystemMetrics(SM_CXEDGE);
            if (previous != nullptr) {
                SelectObject(dc, previous);
            }
            ReleaseDC(button, dc);
        }
    }
    if (size.cx < width) {
        size.cx = width;
    }
    RECT bounds{};
    GetWindowRect(button, &bounds);
    size.cy = bounds.bottom - bounds.top;
    return size;
}

/// Fits both localized buttons to the available space and aligns their text.
void LayoutDialogButtons(HWND window, int resourceId, int referenceId) {
    HWND accept = GetDlgItem(window, IDOK);
    HWND cancel = GetDlgItem(window, IDCANCEL);
    SIZE first = DialogButtonSize(accept, resourceId);
    SIZE second = DialogButtonSize(cancel, resourceId);
    LONG width = std::max(first.cx, second.cx);
    RECT bounds = ControlRect(accept, window);
    RECT gap = { 0, 0, 4, 0 };
    MapDialogRect(window, &gap);
    LONG right = ControlRect(GetDlgItem(window, referenceId), window).right;
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    SetWindowPos(accept, nullptr, right - 2 * width - gap.right, bounds.top, width, first.cy, flags);
    SetWindowPos(cancel, nullptr, right - width, bounds.top, width, first.cy, flags);
    AlignControlBaseline(cancel, accept);
}

/// Centers a modal dialog over its owner and keeps it within the monitor work area.
void CenterBrowserDialog(HWND window) {
    HWND owner = GetWindow(window, GW_OWNER);
    RECT bounds = {};
    RECT ownerBounds = {};
    if (!GetWindowRect(owner, &ownerBounds) || !GetWindowRect(window, &bounds)) {
        return;
    }
    LONG width = bounds.right - bounds.left;
    LONG height = bounds.bottom - bounds.top;
    LONG left = ownerBounds.left + (ownerBounds.right - ownerBounds.left - width) / 2;
    LONG top = ownerBounds.top + (ownerBounds.bottom - ownerBounds.top - height) / 2;
    RECT desired = { left, top, left + width, top + height };
    HMONITOR monitor = MonitorFromRect(&desired, MONITOR_DEFAULTTONEAREST);
    MONITORINFO information = { sizeof(information) };
    if (GetMonitorInfoW(monitor, &information)) {
        const RECT& work = information.rcWork;
        left = std::clamp(left, work.left, std::max(work.left, work.right - width));
        top = std::clamp(top, work.top, std::max(work.top, work.bottom - height));
    }
    SetWindowPos(window, nullptr, left, top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/// Prompts for a JavaScript input value and returns it on confirmation.
bool ScriptPromptForm::Show(HWND owner, const std::wstring& title, const std::wstring& text,
        std::wstring& input) {
    caption = title;
    message = text;
    value = input;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_SCRIPT_PROMPT, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    INT_PTR result = DialogBoxIndirectParamW(instance, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (result == IDOK) {
        input = value;
        return true;
    }
    return false;
}

/// Handles prompt controls, DPI changes and the user’s response.
INT_PTR CALLBACK ScriptPromptForm::DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    ScriptPromptForm* form = reinterpret_cast<ScriptPromptForm*>(GetWindowLongPtrW(window, DWLP_USER));
    if (message == WM_INITDIALOG) {
        ApplyBrowserWindowIcons(window);
        SetDlgItemTextW(window, IDOK, T(TXT_OK));
        SetDlgItemTextW(window, IDCANCEL, T(TXT_CANCEL));
        form = reinterpret_cast<ScriptPromptForm*>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        SetWindowTextW(window, form->caption.c_str());
        SetDlgItemTextW(window, IDC_SCRIPT_MESSAGE, form->message.c_str());
        HWND edit = GetDlgItem(window, IDC_SCRIPT_VALUE);
        SetWindowTextW(edit, form->value.c_str());
        UpdateEditMetrics(edit, nullptr);
        LayoutDialogButtons(window, IDD_SCRIPT_PROMPT, IDC_SCRIPT_VALUE);
        CenterBrowserDialog(window);
        if (!InstallBrowserEditHandler(GetDlgItem(window, IDC_SCRIPT_MESSAGE))
                || !InstallBrowserEditHandler(edit)) {
            MessageBoxW(window, T(TXT_DIALOG_INPUT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            EndDialog(window, IDCANCEL);
        }
        SendMessageW(edit, EM_SETSEL, 0, -1);
        return TRUE;
    }
    if (message == WM_COMMAND && form) {
        if (LOWORD(wParam) == IDOK) {
            form->value = GetControlText(GetDlgItem(window, IDC_SCRIPT_VALUE));
            EndDialog(window, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(window, IDCANCEL);
            return TRUE;
        }
    }
    if (message == WM_DPICHANGED) {
        PostMessageW(window, InputMetricsMessage, 0, 0);
        return FALSE;
    }
    if (message == WM_SETFONT || message == WM_THEMECHANGED || message == InputMetricsMessage) {
        UpdateEditMetrics(GetDlgItem(window, IDC_SCRIPT_VALUE), nullptr);
        LayoutDialogButtons(window, IDD_SCRIPT_PROMPT, IDC_SCRIPT_VALUE);
    }
    return FALSE;
}

/// Opens Find with keyboard focus on the edit inside the search-history combo.
void ShowInformationFind(FindForm& find, HWND owner) {
    find.Show(owner);
    HWND window = find.GetWindow();
    if (window) {
        COMBOBOXINFO combo = { sizeof(combo) };
        if (GetComboBoxInfo(GetDlgItem(window, IDC_FIND_TEXT), &combo)) {
            SetFocus(combo.hwndItem);
        }
    }
}

/// Uses the same modeless Find form for browser documents and native text controls.
PageFind::PageFind(FindForm& dialog) : form(dialog) {}

/// Releases the page search resources before the associated Find form is destroyed.
PageFind::~PageFind() {
    SetEdit(nullptr);
}

/// Discards pending results and redirects the open Find dialog to a native edit or no document.
void PageFind::SetEdit(HWND edit) {
    if (pending) {
        pending->search = nullptr;
        pending.Reset();
    }
    webView.Reset();
    form.SetTarget(edit);
    if (target) {
        DestroyWindow(target);
        target = nullptr;
    }
    owner = nullptr;
    tab = nullptr;
    text.clear();
    groupStarts.clear();
    groupTarget.clear();
}

/// Reports whether page search is attached to a document.
bool PageFind::Active() const {
    return webView != nullptr;
}

/// Tracks the active document without reading its contents or activating the dialog.
void PageFind::SetPage(HWND parent, BrowserForm* page, UINT action) {
    if (page && tab == page && !groupTarget.empty() && page->GetAddress() == groupTarget) {
        if (page->HasLoadedPage()) {
            navigation = page->GetNavigationId();
            groupTarget.clear();
            SelectGroup();
        } else if (action == ID_EDIT_FIND) {
            ShowInformationFind(form, owner);
        }
        return;
    }
    if (!page || !page->HasLoadedPage()) {
        SetEdit(nullptr);
        return;
    }
    bool changed = page != tab || page->GetNavigationId() != navigation;
    if (changed) {
        SetEdit(nullptr);
        owner = parent;
        tab = page;
        webView = page->GetWebView();
        navigation = page->GetNavigationId();
    }
    if (action || changed && form.GetWindow()) {
        Start(action);
    }
}

/// Reports a failed page search to the browser or Find dialog.
void PageFind::ReportFailure(HRESULT result) const {
    std::wstring diagnostic = L"Page find failed: " + std::to_wstring(result);
    LogNetworkDiagnostic(diagnostic);
    if (!command) {
        return;
    }
    MessageBoxW(form.GetWindow() ? form.GetWindow() : owner, T(TXT_FIND_FAILED), PRODUCT_NAME,
        MB_OK | MB_ICONERROR);
}

/// Captures page text only for a search with a query.
void PageFind::Start(UINT action) {
    command = action;
    if (!target) {
        target = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_MULTILINE | ES_READONLY,
            0, 0, 0, 0, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!target || !SetWindowSubclass(target, TargetProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
            HRESULT failure = HRESULT_FROM_WIN32(GetLastError());
            if (target) {
                DestroyWindow(target);
                target = nullptr;
            }
            ReportFailure(failure);
            return;
        }
        SendMessageW(target, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
        form.SetTarget(target);
    }
    if (!action) {
        return;
    }
    HWND dialog = form.GetWindow();
    bool ready;
    if (dialog && GetActiveWindow() == dialog) {
        ready = GetWindowTextLengthW(GetDlgItem(dialog, IDC_FIND_TEXT)) > 0;
    } else {
        ready = hasQuery;
    }
    if (action == ID_EDIT_FIND || !ready) {
        command = 0;
        ShowInformationFind(form, owner);
        return;
    }
    if (pending || !groupTarget.empty()) {
        return;
    }
    pending = Microsoft::WRL::Make<Capture>();
    if (!pending) {
        ReportFailure(E_OUTOFMEMORY);
        return;
    }
    pending->search = this;
    try {
        PrepareGroups();
    } catch (const std::bad_alloc&) {
        pending.Reset();
        ReportFailure(E_OUTOFMEMORY);
        return;
    }
    const wchar_t* script = groupStarts.empty() ? CapturePageText : CaptureGroupSelection;
    HRESULT result = webView->ExecuteScript(script, pending.Get());
    if (FAILED(result)) {
        pending.Reset();
        ReportFailure(result);
    }
}

/// Builds the search text on the first submitted query, without populating a large hidden edit.
void PageFind::PrepareGroups() {
    if (!groupStarts.empty()) {
        return;
    }
    std::shared_ptr<const std::vector<NewsGroup>> groups = tab->GetNewsGroups();
    if (!groups) {
        return;
    }
    std::wstring names;
    std::vector<DWORD> starts;
    starts.reserve(groups->size());
    for (const NewsGroup& group : *groups) {
        if (!names.empty()) {
            names += L'\n';
        }
        starts.push_back(static_cast<DWORD>(names.size()));
        names.append(group.name.begin(), group.name.end());
    }
    text = std::move(names);
    groupStarts = std::move(starts);
}

/// Ignores captures from a document that no longer owns the search target.
HRESULT STDMETHODCALLTYPE PageFind::Capture::Invoke(HRESULT result, LPCWSTR json) {
    if (!search) {
        return S_OK;
    }
    return search->Complete(result, json);
}

/// Applies the WebView script result to the pending Find request.
HRESULT PageFind::Complete(HRESULT result, LPCWSTR json) {
    pending.Reset();
    if (!command || !webView || !owner || !IsWindow(owner)) {
        return S_OK;
    }
    if (FAILED(result)) {
        ReportFailure(result);
        return S_OK;
    }
    try {
        winrt::Windows::Data::Json::JsonObject snapshot = winrt::Windows::Data::Json::JsonObject::Parse(json);
        if (!groupStarts.empty()) {
            size_t row = static_cast<size_t>(snapshot.GetNamedNumber(L"row"));
            if (row >= groupStarts.size()) {
                ReportFailure(E_UNEXPECTED);
                return S_OK;
            }
            groupFirst = groupStarts[row] + static_cast<DWORD>(snapshot.GetNamedNumber(L"start"));
            groupLast = groupStarts[row] + static_cast<DWORD>(snapshot.GetNamedNumber(L"end"));
            form.FindNext(owner, command == ID_EDIT_FIND_PREVIOUS);
            return S_OK;
        }
        std::wstring captured = snapshot.GetNamedString(L"text").c_str();
        DWORD first = 0;
        DWORD last = 0;
        SendMessageW(target, EM_GETSEL, reinterpret_cast<WPARAM>(&first), reinterpret_cast<LPARAM>(&last));
        if (captured != text) {
            text = captured;
            updating = true;
            BOOL stored = SetWindowTextW(target, text.c_str());
            updating = false;
            if (!stored) {
                ReportFailure(HRESULT_FROM_WIN32(GetLastError()));
                return S_OK;
            }
            form.SetTarget(nullptr);
            form.SetTarget(target);
        }
        int selectedStart = static_cast<int>(snapshot.GetNamedNumber(L"start"));
        int selectedEnd = static_cast<int>(snapshot.GetNamedNumber(L"end"));
        updating = true;
        if (selectedStart >= 0 && selectedEnd >= 0) {
            SendMessageW(target, EM_SETSEL, selectedStart, selectedEnd);
        } else {
            SendMessageW(target, EM_SETSEL, first, last);
        }
        updating = false;
        form.FindNext(owner, command == ID_EDIT_FIND_PREVIOUS);
    } catch (const winrt::hresult_error& error) {
        ReportFailure(error.code());
    }
    return S_OK;
}

/// Navigates to the matching group page and selects just the matching portion of its link.
void PageFind::SelectGroup() {
    std::vector<DWORD>::const_iterator next = std::upper_bound(groupStarts.cbegin(), groupStarts.cend(),
        groupFirst);
    size_t index = next - groupStarts.cbegin() - 1;
    std::shared_ptr<const std::vector<NewsGroup>> groups = tab->GetNewsGroups();
    if (!groups || index >= groups->size()) {
        ReportFailure(E_UNEXPECTED);
        return;
    }
    size_t number = groups->at(index).row / MailClient::PageSize + 1;
    std::wstring address = tab->GetAddress();
    std::wstring destination = address.substr(0, address.find_first_of(L"?#"));
    if (number > 1) {
        destination += L"?page=" + std::to_wstring(number);
    }
    if (address != destination) {
        groupTarget = std::move(destination);
        tab->Navigate(groupTarget);
        return;
    }
    size_t row = (number - 1) * MailClient::PageSize;
    size_t first = std::ranges::lower_bound(*groups, row, {}, &NewsGroup::row) - groups->begin();
    std::wstring script = SelectGroupText;
    script += L"(" + std::to_wstring(index - first) + L","
        + std::to_wstring(groupFirst - groupStarts[index]) + L","
        + std::to_wstring(groupLast - groupStarts[index]) + L")";
    HRESULT result = webView->ExecuteScript(script.c_str(), nullptr);
    if (FAILED(result)) {
        ReportFailure(result);
    }
}

/// Selects and displays the requested search result in the document.
void PageFind::SelectMatch() {
    DWORD first = 0;
    DWORD last = 0;
    SendMessageW(target, EM_GETSEL, reinterpret_cast<WPARAM>(&first), reinterpret_cast<LPARAM>(&last));
    std::wstring script = L"window.__fortsoftPageFind?.(" + std::to_wstring(first) + L","
        + std::to_wstring(last) + L")";
    HRESULT result = webView->ExecuteScript(script.c_str(), nullptr);
    if (FAILED(result)) {
        ReportFailure(result);
    }
}

/// Keeps the deferred search target available to Find even before the first text capture.
LRESULT CALLBACK PageFind::TargetProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    PageFind* find = reinterpret_cast<PageFind*>(reference);
    if (!find->groupStarts.empty()) {
        if (message == WM_GETTEXTLENGTH) {
            return find->text.size();
        }
        if (message == WM_GETTEXT && wParam) {
            wchar_t* buffer = reinterpret_cast<wchar_t*>(lParam);
            size_t count = find->text.copy(buffer, wParam - 1);
            buffer[count] = 0;
            return count;
        }
        if (message == EM_GETSEL) {
            if (wParam) {
                *reinterpret_cast<DWORD*>(wParam) = find->groupFirst;
            }
            if (lParam) {
                *reinterpret_cast<DWORD*>(lParam) = find->groupLast;
            }
            if (find->groupLast > MAXWORD) {
                return -1;
            }
            return MAKELONG(find->groupFirst, find->groupLast);
        }
        if (message == EM_SETSEL) {
            find->groupFirst = static_cast<DWORD>(wParam);
            find->groupLast = static_cast<DWORD>(lParam);
            find->SelectGroup();
            return 0;
        }
    }
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if (message == WM_GETTEXTLENGTH && !result && find->webView) {
        return 1;
    }
    if (message == EM_SETSEL && !find->updating && find->webView) {
        find->SelectMatch();
    } else if (message == WM_SETFOCUS) {
        SetFocus(find->owner);
    } else if (message == WM_NCDESTROY) {
        find->target = nullptr;
        RemoveWindowSubclass(window, TargetProc, subclass);
    }
    return result;
}

/// Handles native messages for the page's Find dialog.
LRESULT CALLBACK PageFind::FormProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    PageFind* find = reinterpret_cast<PageFind*>(reference);
    if (find->webView && message == WM_COMMAND && LOWORD(wParam) == IDOK) {
        find->Start(GetKeyState(VK_SHIFT) < 0 ? ID_EDIT_FIND_PREVIOUS : ID_EDIT_FIND_NEXT);
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, FormProc, subclass);
        if (find->webView) {
            find->SetEdit(nullptr);
        }
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

/// Attaches shared Find settings and page-specific behavior to the dialog.
bool PageFind::AttachForm(std::vector<std::wstring>& history) {
    HWND window = form.GetWindow();
    return !window
        || AttachFindForm(window, hasQuery, history)
            && SetWindowSubclass(window, FormProc, 0, reinterpret_cast<DWORD_PTR>(this));
}

/// Refreshes web text before searching and uses native Find handling for other targets.
bool PageFind::Translate(MSG& message) {
    HWND window = form.GetWindow();
    if (webView && window && GetAncestor(message.hwnd, GA_ROOT) == window && message.message == WM_KEYDOWN) {
        if (message.wParam == VK_F3
            || message.wParam == VK_RETURN
                && GetFocus() != GetDlgItem(window, IDCANCEL)
                && !SendDlgItemMessageW(window, IDC_FIND_TEXT, CB_GETDROPPEDSTATE, 0, 0)) {
            Start(GetKeyState(VK_SHIFT) < 0 ? ID_EDIT_FIND_PREVIOUS : ID_EDIT_FIND_NEXT);
            return true;
        }
    }
    return form.Translate(&message);
}

/// Builds a print job from the current information text and page settings.
PrintJob* CapturePrintJob(HWND owner, HWND edit, const wchar_t* title, const RECT& margins) {
    PrintJob* job = static_cast<PrintJob*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PrintJob)));
    if (!job) {
        return nullptr;
    }
    job->target = owner;
    job->fontDpi = WindowDpi(edit);
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(edit, WM_GETFONT, 0, 0));
    HFONT systemFont = font ? nullptr : CreateUiFont(edit);
    if (!font) {
        font = systemFont;
    }
    job->report = CopyControlText(edit);
    bool captured = job->report && GetObjectW(font, sizeof(job->font), &job->font) == sizeof(job->font);
    if (systemFont) {
        DeleteObject(systemFont);
    }
    if (!captured) {
        FreePrintJob(job);
        return nullptr;
    }
    wcsncpy_s(job->title, title, _TRUNCATE);
    job->margins = margins;
    return job;
}

/// Selects a printer and captures its print settings for the report.
PrintJob* ChooseReportPrinter(HWND owner, HWND edit, const wchar_t* title, PrintSettings& settings,
        wchar_t* error, int errorCapacity) {
    error[0] = 0;
    PrintJob* job = CapturePrintJob(owner, edit, title, settings.GetMargins());
    if (!job) {
        wcsncpy_s(error, errorCapacity, T(TXT_PRINT_FAILED), _TRUNCATE);
        return nullptr;
    }
    job->printer = settings.ChoosePrinter(owner, &job->printToFile, T(TXT_PRINT_FAILED),
        error, errorCapacity);
    if (!job->printer) {
        FreePrintJob(job);
        return nullptr;
    }
    return job;
}

/// Sends the prepared information report pages to the printer.
bool PrintReportPages(PrintJob* job) {
    if (job->canceled || !job->fontDpi) {
        return false;
    }
    PrintLayout layout;
    RECT area = PrintContentRect(job->printer, job->margins);
    bool initialized = layout.Initialize(*job, job->printer, area, GetDeviceCaps(job->printer, LOGPIXELSX),
        GetDeviceCaps(job->printer, LOGPIXELSY));
    if (!initialized) {
        return false;
    }
    DOCINFOW document = DOCINFOW{};
    document.cbSize = sizeof(document);
    document.lpszDocName = job->title;
    document.lpszOutput = job->printToFile ? L"FILE:" : nullptr;
    bool started = !job->canceled && StartDocW(job->printer, &document) > 0;
    bool success = started;
    for (UINT page = 0; page < layout.GetPageCount() && success; ++page) {
        if (job->canceled || StartPage(job->printer) <= 0) {
            success = false;
            break;
        }
        success = layout.DrawPage(job->printer, page) && EndPage(job->printer) > 0;
    }
    if (success && !job->canceled) {
        success = EndDoc(job->printer) > 0;
    } else {
        success = false;
    }
    if (!success) {
        DWORD failure = GetLastError();
        if (failure == ERROR_CANCELLED || failure == ERROR_PRINT_CANCELLED) {
            InterlockedExchange(&job->canceled, 1);
        }
        if (started) {
            AbortDoc(job->printer);
        }
    }
    return success;
}
