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

#include "BrowserDialogs.h"
#include "NetworkLog.h"
#include "PrintSettings.h"
#include "Localization.h"
#include "SelectionEdit.h"
#include "SystemDialogTemplate.h"
#include APPLICATION_HEADER
#include "resource.h"
#include <algorithm>
#include <winrt/Windows.Data.Json.h>

static constexpr UINT InputMetricsMessage = WM_APP + 25;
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
                    if (text.length && !/[ \n]$/.test(text)) {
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
        AlignControlBaseline(GetDlgItem(window, IDCANCEL), GetDlgItem(window, IDOK));
        CenterBrowserDialog(window);
        if (!InstallSelectionEditHandler(edit)) {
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
        AlignControlBaseline(GetDlgItem(window, IDCANCEL), GetDlgItem(window, IDOK));
    }
    return FALSE;
}

/// Prompts for a favorite or folder name and returns the confirmed value.
bool BookmarkNameForm::Show(HWND owner, HINSTANCE instance, const wchar_t* title, std::wstring& name) {
    caption = title;
    value = name;
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_BOOKMARK_NAME, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_THE_BOOKMARK_NAME_DIALOG_COULD_NOT_BE_OPENED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return false;
    }
    INT_PTR result = DialogBoxIndirectParamW(instance, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (result == IDOK) {
        name = value;
        return true;
    }
    return false;
}

/// Handles layout, validation and confirmation in the bookmark-name dialog.
INT_PTR CALLBACK BookmarkNameForm::DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    BookmarkNameForm* form = reinterpret_cast<BookmarkNameForm*>(GetWindowLongPtrW(window, DWLP_USER));
    if (message == WM_INITDIALOG) {
        ApplyBrowserWindowIcons(window);
        SetDlgItemTextW(window, IDC_BOOKMARK_NAME_LABEL, T(TXT_NAME));
        SetDlgItemTextW(window, IDOK, T(TXT_OK));
        SetDlgItemTextW(window, IDCANCEL, T(TXT_CANCEL));
        form = reinterpret_cast<BookmarkNameForm*>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        SetWindowTextW(window, form->caption);
        HWND edit = GetDlgItem(window, IDC_BOOKMARK_NAME);
        SetWindowTextW(edit, form->value.c_str());
        UpdateEditMetrics(edit, nullptr);
        AlignControlBaseline(GetDlgItem(window, IDCANCEL), GetDlgItem(window, IDOK));
        CenterBrowserDialog(window);
        if (!InstallSelectionEditHandler(edit)) {
            MessageBoxW(window, T(TXT_THE_NAME_EDITOR_COULD_NOT_BE_INITIALIZED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            EndDialog(window, IDCANCEL);
        }
        SendMessageW(edit, EM_SETSEL, 0, -1);
        return TRUE;
    }
    if (message == WM_COMMAND && form) {
        if (LOWORD(wParam) == IDOK) {
            std::wstring name = GetControlText(GetDlgItem(window, IDC_BOOKMARK_NAME));
            if (name.find_first_not_of(L" \t\r\n") == std::wstring::npos) {
                MessageBoxW(window, T(TXT_ENTER_A_NAME_FOR_THE_ITEM), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
                return TRUE;
            }
            form->value = name;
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
        UpdateEditMetrics(GetDlgItem(window, IDC_BOOKMARK_NAME), nullptr);
        AlignControlBaseline(GetDlgItem(window, IDCANCEL), GetDlgItem(window, IDOK));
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

/// Closes the Find form and releases the page search resources.
PageFind::~PageFind() {
    Close();
}

/// Reports a failed page search to the browser or Find dialog.
void PageFind::ReportFailure(HRESULT result) const {
    std::wstring diagnostic = L"Page find failed: " + std::to_wstring(result);
    LogNetworkDiagnostic(diagnostic);
    MessageBoxW(form.GetWindow() ? form.GetWindow() : owner, T(TXT_FIND_FAILED), PRODUCT_NAME,
        MB_OK | MB_ICONERROR);
}

/// Starts a text search in the current WebView page.
void PageFind::Start(ICoreWebView2* view, HWND parent, bool show, bool reverse) {
    if (pending) {
        return;
    }
    owner = parent;
    webView = view;
    showForm = show;
    reverseSearch = reverse;
    if (!target) {
        target = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_MULTILINE | ES_READONLY,
            0, 0, 0, 0, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!target || !SetWindowSubclass(target, TargetProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
            ReportFailure(HRESULT_FROM_WIN32(GetLastError()));
            Close();
            return;
        }
        SendMessageW(target, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
    }
    pending = true;
    HRESULT result = webView->ExecuteScript(CapturePageText, this);
    if (FAILED(result)) {
        pending = false;
        ReportFailure(result);
    }
}

/// Applies the WebView script result to the pending Find request.
HRESULT STDMETHODCALLTYPE PageFind::Invoke(HRESULT result, LPCWSTR json) {
    pending = false;
    if (!webView || !owner || !IsWindow(owner)) {
        return S_OK;
    }
    if (FAILED(result)) {
        ReportFailure(result);
        return S_OK;
    }
    try {
        winrt::Windows::Data::Json::JsonObject snapshot = winrt::Windows::Data::Json::JsonObject::Parse(json);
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
        form.SetTarget(target);
        if (showForm) {
            ShowInformationFind(form, owner);
        } else {
            form.FindNext(owner, reverseSearch);
        }
    } catch (const winrt::hresult_error& error) {
        ReportFailure(error.code());
    }
    return S_OK;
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

/// Handles search messages sent to the owning browser page.
LRESULT CALLBACK PageFind::TargetProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR reference) {
    PageFind* find = reinterpret_cast<PageFind*>(reference);
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if (message == EM_SETSEL && !find->updating && find->webView) {
        find->SelectMatch();
    } else if (message == WM_SETFOCUS) {
        SetFocus(find->owner);
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, TargetProc, subclass);
    }
    return result;
}

/// Handles native messages for the page's Find dialog.
LRESULT CALLBACK PageFind::FormProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR reference) {
    PageFind* find = reinterpret_cast<PageFind*>(reference);
    if (message == WM_COMMAND && LOWORD(wParam) == IDOK) {
        find->Start(find->webView.Get(), find->owner, false, GetKeyState(VK_SHIFT) < 0);
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, FormProc, subclass);
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

/// Attaches shared Find settings and page-specific behavior to the dialog.
bool PageFind::AttachForm() {
    HWND window = form.GetWindow();
    return !window
        || AttachFindForm(window)
            && SetWindowSubclass(window, FormProc, 0, reinterpret_cast<DWORD_PTR>(this));
}

/// Routes keyboard input to Find when the dialog is active.
bool PageFind::Translate(MSG& message) {
    HWND window = form.GetWindow();
    if (window && GetAncestor(message.hwnd, GA_ROOT) == window && message.message == WM_KEYDOWN) {
        if (message.wParam == VK_F1) {
            SendMessageW(owner, WM_COMMAND, ID_HELP_CONTENTS, 0);
            return true;
        }
        if (message.wParam == VK_F3
            || message.wParam == VK_RETURN
                && GetFocus() != GetDlgItem(window, IDCANCEL)
                && !SendDlgItemMessageW(window, IDC_FIND_TEXT, CB_GETDROPPEDSTATE, 0, 0)) {
            Start(webView.Get(), owner, false, GetKeyState(VK_SHIFT) < 0);
            return true;
        }
    }
    return form.Translate(&message);
}

/// Updates the page Find dialog for the selected interface language.
void PageFind::RefreshLanguage() {
    form.RefreshLanguage();
}

/// Closes Find for the page and clears its active search.
void PageFind::Close() {
    form.Close();
    form.SetTarget(nullptr);
    if (target && IsWindow(target)) {
        DestroyWindow(target);
    }
    target = nullptr;
    owner = nullptr;
    text.clear();
    webView.Reset();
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
