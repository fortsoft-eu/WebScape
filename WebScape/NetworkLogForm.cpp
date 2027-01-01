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

#include "Localization.h"
#include APPLICATION_HEADER
#include "NetworkLogForm.h"
#include "SettingsStorage.h"
#include "BrowserDialogs.h"
#include "StatusIndicators.h"
#include "resource.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <windowsx.h>
#include <algorithm>
#include <new>
#include "SystemDialogTemplate.h"

static const wchar_t LogWindowClass[] = PRODUCT_ID L".NetworkLog";

/// Releases the network log window and related controls.
NetworkLogForm::~NetworkLogForm() {
    Close();
}

/// Shows or activates the network log window.
void NetworkLogForm::Show(HWND owner, HINSTANCE instance, SettingsStorage& preferences) {
    storage = &preferences;
    helpTarget = owner;
    if (window) {
        placement.BringToFront();
        return;
    }
    WNDCLASSEXW definition = {};
    definition.cbSize = sizeof(definition);
    if (!GetClassInfoExW(instance, LogWindowClass, &definition)) {
        definition.lpfnWndProc = WindowProc;
        definition.hInstance = instance;
        definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        definition.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
        definition.lpszClassName = LogWindowClass;
        if (!RegisterClassExW(&definition)) {
            MessageBoxW(owner, T(TXT_THE_NETWORK_LOG_WINDOW_COULD_NOT_BE_CREATED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            return;
        }
    }
    std::wstring title = FormatWindowTitle(TXT_NETWORK_LOG);
    HWND created = CreateWindowExW(WS_EX_APPWINDOW, LogWindowClass, title.c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        nullptr, nullptr, instance, this);
    if (!created) {
        MessageBoxW(owner, T(TXT_THE_NETWORK_LOG_WINDOW_COULD_NOT_BE_CREATED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!AttachWindowPlacement(placement, created, "NetworkLogForm")) {
        Close();
        MessageBoxW(owner, T(TXT_THE_NETWORK_LOG_WINDOW_STATE_COULD_NOT_BE), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    accelerators = LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDR_LOGACCEL));
    Reload(false);
    placement.Show();
}

/// Closes the native network log window.
void NetworkLogForm::Close() const {
    if (window) {
        DestroyWindow(window);
    }
}

/// Connects native messages to the associated network log form.
LRESULT CALLBACK NetworkLogForm::WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    NetworkLogForm* viewer = reinterpret_cast<NetworkLogForm*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* creation = reinterpret_cast<CREATESTRUCTW*>(lParam);
        viewer = static_cast<NetworkLogForm*>(creation->lpCreateParams);
        viewer->window = handle;
        SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(viewer));
    }
    if (!viewer) {
        return DefWindowProcW(handle, message, wParam, lParam);
    }
    LRESULT result = viewer->HandleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        viewer->window = nullptr;
        SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
    }
    return result;
}

/// Handles explicit copy commands and automatic copying after an enabled mouse gesture.
LRESULT CALLBACK NetworkLogForm::EditProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    NetworkLogForm* form = reinterpret_cast<NetworkLogForm*>(reference);
    if (message == WM_COPY) {
        form->CopySelection();
        return 0;
    }
    if (message == WM_LBUTTONDOWN
            || message == WM_LBUTTONDBLCLK
            || message == WM_RBUTTONDOWN
            || message == WM_KEYDOWN) {
        form->ClearCopyNotice();
    }
    if (message == WM_LBUTTONDBLCLK) {
        form->clicks = 2;
        form->doubleTime = GetMessageTime();
        form->doublePoint = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    } else if (message == WM_LBUTTONDOWN) {
        DWORD elapsed = GetMessageTime() - form->doubleTime;
        bool triple = form->doubleTime
            && elapsed <= GetDoubleClickTime()
            && abs(GET_X_LPARAM(lParam) - form->doublePoint.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2
            && abs(GET_Y_LPARAM(lParam) - form->doublePoint.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
        form->clicks = triple ? 3 : 1;
        form->doubleTime = 0;
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, EditProc, subclass);
    }
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if (message == WM_LBUTTONUP) {
        DWORD copy = GetBrowserSettings().logCopy;
        if (copy & LogCopySelection
                || form->clicks == 2 && copy & LogCopyDouble
                || form->clicks == 3 && copy & LogCopyTriple) {
            form->CopySelection();
        }
        form->clicks = 0;
    }
    return result;
}

/// Confirms a nonempty selection only after the clipboard accepts the text.
void NetworkLogForm::CopySelection() try {
    DWORD start = 0;
    DWORD end = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    if (start == end) {
        return;
    }
    std::wstring text = GetControlText(edit);
    if (end > text.size()) {
        ShowError(ERROR_INVALID_DATA);
        return;
    }
    text.resize(end);
    if (!CopyTextToClipboard(window, text.c_str() + start)) {
        ShowError(static_cast<DWORD>(CLIPBRD_E_CANT_SET));
        return;
    }
    copyNoticeExpires = GetTickCount64() + StatusNoticeDuration;
    UpdateStatus();
} catch (const std::bad_alloc&) {
    ShowError(ERROR_OUTOFMEMORY);
}

/// Restores the log status when the temporary clipboard message is dismissed.
void NetworkLogForm::ClearCopyNotice() {
    if (copyNoticeExpires) {
        copyNoticeExpires = 0;
        UpdateStatus();
    }
}

/// Creates the read-only edit with native horizontal scrolling or word wrapping.
HWND NetworkLogForm::CreateEdit(bool wrapLines) const {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
    DWORD style = WS_CHILD | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL
        | ES_NOHIDESEL;
    if (!wrapLines) {
        style |= WS_HSCROLL | ES_AUTOHSCROLL;
    }
    HWND input = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"", style, 0, 0, 0, 0, window,
        reinterpret_cast<HMENU>(IDC_NETWORKLOG_TEXT), instance, nullptr);
    if (!input) {
        return nullptr;
    }
    if (!InstallBrowserEditHandler(input)
            || !SetWindowSubclass(input, EditProc, 1, reinterpret_cast<DWORD_PTR>(this))) {
        DestroyWindow(input);
        return nullptr;
    }
    SendMessageW(input, EM_SETLIMITTEXT, 2 * NetworkLogPreload, 0);
    return input;
}

/// Switches native wrapping without reading the file or losing the selected log text.
void NetworkLogForm::ToggleWrap() {
    HWND input = CreateEdit(!wrap);
    if (!input) {
        ShowError(GetLastError());
        return;
    }
    DWORD start = 0;
    DWORD end = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    LRESULT first = SendMessageW(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    LRESULT index = SendMessageW(edit, EM_LINEINDEX, first, 0);
    SendMessageW(input, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    if (!SetWindowTextW(input, GetControlText(edit).c_str())) {
        DWORD error = GetLastError();
        DestroyWindow(input);
        ShowError(error);
        return;
    }
    DestroyWindow(edit);
    edit = input;
    wrap = !wrap;
    Layout();
    SendMessageW(edit, EM_SETSEL, start, end);
    LRESULT line = SendMessageW(edit, EM_LINEFROMCHAR, index, 0);
    SendMessageW(edit, EM_LINESCROLL, 0, line);
    ShowWindow(edit, SW_SHOWNA);
    SetFocus(edit);
}

/// Creates the log edit, status bar and related controls.
bool NetworkLogForm::CreateControls() {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
    edit = CreateEdit(wrap);
    status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 1, 1, window, reinterpret_cast<HMENU>(IDC_NETWORKLOG_STATUS), instance, nullptr);
    if (!edit || !status) {
        return false;
    }
    UpdateFont();
    ShowWindow(edit, SW_SHOWNA);
    SetTimer(window, 1, 500, nullptr);
    return true;
}

/// Positions the document and status controls within the window.
void NetworkLogForm::Layout() const {
    if (!status || !edit) {
        return;
    }
    RECT client = {};
    RECT statusBounds = {};
    GetClientRect(window, &client);
    SendMessageW(status, WM_SIZE, 0, 0);
    GetWindowRect(status, &statusBounds);
    int bottom = std::max(0L, client.bottom - statusBounds.bottom + statusBounds.top);
    SetWindowPos(edit, nullptr, 0, 0, client.right, bottom, SWP_NOZORDER | SWP_NOACTIVATE);
    UpdateStatus();
}

/// Applies current system font and icon metrics to the log controls.
void NetworkLogForm::UpdateFont() {
    ApplyBrowserWindowIcons(window);
    NONCLIENTMETRICSW metrics = {};
    metrics.cbSize = sizeof(metrics);
    if (!GetUiNonClientMetrics(GetSystemDialogDpi(window), metrics)) {
        OutputDebugStringW(PRODUCT_NAME L": reading the network log system font failed.\n");
        return;
    }
    HFONT replacement = CreateFontIndirectW(&metrics.lfMessageFont);
    if (replacement) {
        SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
        SendMessageW(status, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
        DeleteObject(font);
        font = replacement;
        Layout();
    }
}

/// Commits the file position only after the new log entries have reached the edit control.
void NetworkLogForm::Refresh() {
    NetworkLogPosition next = position;
    std::wstring text;
    bool append = false;
    HRESULT result = ReadNetworkLog(next, text, append, beginning);
    if (result == S_FALSE) {
        return;
    }
    if (FAILED(result)) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": reading the network log failed: 0x%08X\n",
            static_cast<unsigned int>(result));
        OutputDebugStringW(message);
        return;
    }
    if (!UpdateText(text, append)) {
        OutputDebugStringW(PRODUCT_NAME L": updating the network log text failed.\n");
        position = {};
        return;
    }
    if (!append) {
        cleared = {};
    }
    position = next;
    if (beginning) {
        SendMessageW(edit, EM_SETSEL, 0, 0);
        SendMessageW(edit, EM_SCROLLCARET, 0, 0);
    } else {
        SendMessageW(edit, WM_VSCROLL, SB_BOTTOM, 0);
    }
    UpdateStatus();
}

/// Keeps the file size visible beside the temporary message or pause indicator.
void NetworkLogForm::UpdateStatus() const try {
    const wchar_t* message = L"";
    if (copyNoticeExpires) {
        message = T(TXT_LOG_COPIED);
    } else if (paused) {
        message = T(TXT_LOG_PAUSED);
    }
    std::wstring size = ShowSize(position.offset);
    RECT client = {};
    GetClientRect(status, &client);
    int borders[3] = {};
    SendMessageW(status, SB_GETBORDERS, 0, reinterpret_cast<LPARAM>(borders));
    HDC dc = GetDC(status);
    HFONT current = reinterpret_cast<HFONT>(SendMessageW(status, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, current);
    SIZE extent = {};
    GetTextExtentPoint32W(dc, size.c_str(), static_cast<int>(size.size()), &extent);
    SelectObject(dc, previous);
    ReleaseDC(status, dc);
    UINT dpi = GetSystemDialogDpi(status);
    int padding = 3 * GetUiSystemMetric(SM_CXEDGE, dpi);
    int right = std::max(0L, client.right - GetUiSystemMetric(SM_CXVSCROLL, dpi));
    int width = extent.cx + 2 * (padding + borders[0] + borders[2]);
    int edges[] = { std::max(0, right - width), right };
    SendMessageW(status, SB_SETPARTS, ARRAYSIZE(edges), reinterpret_cast<LPARAM>(edges));
    SendMessageW(status, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(message));
    SendMessageW(status, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(size.c_str()));
} catch (const std::bad_alloc&) {
    OutputDebugStringW(PRODUCT_NAME L": insufficient memory to update the network log.\n");
}

/// Updates the bounded log text and retains any selection still present after trimming.
bool NetworkLogForm::UpdateText(const std::wstring& text, bool append) const {
    if (!append) {
        if (!SetWindowTextW(edit, text.c_str())) {
            return false;
        }
        if (!beginning) {
            SendMessageW(edit, EM_SETSEL, text.size(), text.size());
        }
        return true;
    }
    DWORD length = GetWindowTextLengthW(edit);
    DWORD start = 0;
    DWORD end = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    if (length + text.size() > 2 * NetworkLogPreload) {
        int line = static_cast<int>(SendMessageW(edit, EM_LINEFROMCHAR, length - NetworkLogPreload, 0));
        int index = static_cast<int>(SendMessageW(edit, EM_LINEINDEX, line + 1, 0));
        DWORD removed = index < 0 ? length : static_cast<DWORD>(index);
        SendMessageW(edit, EM_SETSEL, 0, removed);
        SendMessageW(edit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
        start -= std::min(start, removed);
        end -= std::min(end, removed);
        length -= removed;
    }
    SendMessageW(edit, EM_SETSEL, length, length);
    SendMessageW(edit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
    if (start != end) {
        SendMessageW(edit, EM_SETSEL, start, end);
    }
    return static_cast<size_t>(GetWindowTextLengthW(edit)) == length + text.size();
}

/// Updates the network log window for the selected language.
void NetworkLogForm::RefreshLanguage() {
    if (!window) {
        return;
    }
    SetWindowTextW(window, FormatWindowTitle(TXT_NETWORK_LOG).c_str());
    if (!ReplaceWindowMenu(window, CreateNetworkLogMenu())) {
        OutputDebugStringW(PRODUCT_NAME L": localizing the network log menu failed.\n");
    }
    Layout();
}

/// Returns the network log window handle.
HWND NetworkLogForm::GetWindow() const {
    return window;
}

/// Routes the log window's accelerators without intercepting shortcuts in other windows.
bool NetworkLogForm::Translate(MSG& message) const {
    return window
        && GetAncestor(message.hwnd, GA_ROOT) == window
        && TranslateAcceleratorW(window, accelerators, &message);
}

/// Updates commands immediately before the menu opens.
void NetworkLogForm::UpdateMenu() const {
    HMENU menu = GetMenu(window);
    DWORD start = 0;
    DWORD end = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    DWORD length = GetWindowTextLengthW(edit);
    bool top = GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST;
    EnableMenuItem(menu, ID_EDIT_COPY, start < end ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(menu, ID_EDIT_SELECTALL, end - start < length ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(menu, ID_EDIT_FIND_NEXT, length ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(menu, ID_EDIT_FIND_PREVIOUS, length ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(menu, ID_FILE_PRINT, length ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(menu, ID_LOG_CLEAR, length ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(menu, ID_LOG_TRUNCATE, position.offset ? MF_ENABLED : MF_GRAYED);
    CheckMenuItem(menu, ID_LOG_PAUSE, paused ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, ID_LOG_TOP, top ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, ID_LOG_WRAP, wrap ? MF_CHECKED : MF_UNCHECKED);
    DWORD copy = GetBrowserSettings().logCopy;
    CheckMenuItem(menu, ID_LOG_SELECTION, copy & LogCopySelection ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, ID_LOG_DOUBLE, copy & LogCopyDouble ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, ID_LOG_TRIPLE, copy & LogCopyTriple ? MF_CHECKED : MF_UNCHECKED);
}

/// Toggles one mouse copy command without changing the other log options.
void NetworkLogForm::ToggleCopy(DWORD flag) const {
    if (!storage->SetLogCopy(GetBrowserSettings().logCopy ^ flag)) {
        OutputDebugStringW(PRODUCT_NAME L": saving network log copy options failed.\n");
    }
}

/// Stops automatic updates and resumes at the saved file position.
void NetworkLogForm::SetPaused(bool value) {
    paused = value;
    copyNoticeExpires = 0;
    if (!paused) {
        if (beginning) {
            Reload(false);
        } else {
            Refresh();
        }
    }
    UpdateStatus();
}

/// Keeps the first portion of a large log visible until the user resumes following the tail.
void NetworkLogForm::Reload(bool fromStart) {
    position = {};
    cleared = {};
    beginning = fromStart;
    Refresh();
    if (beginning && position.offset > NetworkLogPreload) {
        SetPaused(true);
    } else {
        beginning = false;
    }
    if (!position.offset) {
        SetWindowTextW(edit, L"");
        UpdateStatus();
    }
}

/// Displays the native error description in the log window.
void NetworkLogForm::ShowError(DWORD error) const {
    wchar_t text[512] = {};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0,
        text, ARRAYSIZE(text), nullptr);
    MessageBoxW(window, *text ? text : T(TXT_AN_UNEXPECTED_ERROR_OCCURRED),
        FormatWindowTitle(TXT_NETWORK_LOG).c_str(), MB_OK | MB_ICONERROR);
}

/// Truncates the log on disk only after explicit confirmation.
void NetworkLogForm::TruncateLog() {
    int answer = MessageBoxW(window, T(TXT_LOG_CONFIRM), FormatWindowTitle(TXT_NETWORK_LOG).c_str(),
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    if (answer != IDYES) {
        return;
    }
    std::wstring path = NetworkLogPath();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
        TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        ShowError(GetLastError());
        return;
    }
    CloseHandle(file);
    Reload(false);
}

/// Reveals the log file in its containing folder.
static HRESULT ShowLogLocation(const std::wstring& path) {
    PIDLIST_ABSOLUTE file = nullptr;
    HRESULT result = SHParseDisplayName(path.c_str(), nullptr, &file, 0, nullptr);
    if (SUCCEEDED(result)) {
        PIDLIST_ABSOLUTE folder = ILCloneFull(file);
        if (!folder) {
            result = E_OUTOFMEMORY;
        } else {
            PCUITEMID_CHILD child = ILFindLastID(file);
            ILRemoveLastID(folder);
            result = SHOpenFolderAndSelectItems(folder, 1, &child, 0);
            ILFree(folder);
        }
    }
    CoTaskMemFree(file);
    return result;
}

/// Opens the existing file or copies the requested part of its path.
void NetworkLogForm::FileCommand(UINT command) const {
    std::wstring path = NetworkLogPath();
    if (path.empty()) {
        ShowError(ERROR_PATH_NOT_FOUND);
        return;
    }
    OPENASINFO open = { path.c_str(), nullptr, OAIF_EXEC };
    HRESULT result = S_OK;
    HINSTANCE launched = nullptr;
    bool copied = true;
    switch (command) {
        case ID_LOG_OPEN_WITH:
            result = SHOpenWithDialog(window, &open);
            break;
        case ID_LOG_EDITOR:
            launched = ShellExecuteW(window, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(launched) <= 32) {
                ShowError(GetLastError());
            }
            break;
        case ID_LOG_FOLDER:
            result = ShowLogLocation(path);
            break;
        case ID_LOG_COPY_NAME:
            copied = CopyTextToClipboard(window, PathFindFileNameW(path.c_str()));
            break;
        case ID_LOG_COPY_PATH:
            copied = CopyTextToClipboard(window, path);
            break;
        case ID_LOG_COPY_FOLDER:
            path.resize(path.find_last_of(L'\\'));
            copied = CopyTextToClipboard(window, path);
            break;
    }
    if (!copied) {
        ShowError(static_cast<DWORD>(CLIPBRD_E_CANT_SET));
    } else if (FAILED(result) && result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        ShowError(static_cast<DWORD>(result));
    }
}

/// Dispatches network log commands. The browser handles the shared Find and Print commands.
void NetworkLogForm::Execute(UINT command) {
    bool top = GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST;
    switch (command) {
        case ID_FILE_EXIT:
            Close();
            break;
        case ID_EDIT_COPY:
            CopySelection();
            break;
        case ID_EDIT_SELECTALL:
            SendMessageW(edit, EM_SETSEL, 0, -1);
            break;
        case ID_LOG_PAUSE:
            SetPaused(!paused);
            break;
        case ID_NAV_RELOAD:
            if (cleared.offset) {
                position = cleared;
                SetWindowTextW(edit, L"");
                Refresh();
            } else {
                Reload(beginning);
            }
            break;
        case ID_LOG_START:
            Reload(true);
            break;
        case ID_LOG_TAIL:
            if (beginning) {
                paused = false;
            }
            Reload(false);
            break;
        case ID_LOG_CLEAR:
            beginning = false;
            cleared = position;
            SetWindowTextW(edit, L"");
            break;
        case ID_LOG_TOP:
            SetWindowPos(window, top ? HWND_NOTOPMOST : HWND_TOPMOST, 0, 0, 0, 0,
                SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
            break;
        case ID_LOG_WRAP:
            ToggleWrap();
            break;
        case ID_LOG_SELECTION:
            ToggleCopy(LogCopySelection);
            break;
        case ID_LOG_DOUBLE:
            ToggleCopy(LogCopyDouble);
            break;
        case ID_LOG_TRIPLE:
            ToggleCopy(LogCopyTriple);
            break;
        case ID_LOG_OPEN_WITH:
        case ID_LOG_EDITOR:
        case ID_LOG_FOLDER:
        case ID_LOG_COPY_NAME:
        case ID_LOG_COPY_PATH:
        case ID_LOG_COPY_FOLDER:
            FileCommand(command);
            break;
        case ID_LOG_TRUNCATE:
            TruncateLog();
            break;
        case ID_HELP_CONTENTS:
        case ID_HELP_ABOUT:
            SendMessageW(helpTarget, WM_COMMAND, command, 0);
            break;
    }
}

/// Handles native messages for the Network Log window.
LRESULT NetworkLogForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleStatusContextMenu(status, message, wParam, lParam)) {
        return TRUE;
    }
    switch (message) {
        case WM_CREATE:
            if (CreateControls() && ReplaceWindowMenu(window, CreateNetworkLogMenu())) {
                return 0;
            }
            return -1;
        case WM_COMMAND:
            Execute(LOWORD(wParam));
            return 0;
        case WM_INITMENU:
            UpdateMenu();
            return 0;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_SETFOCUS:
            SetFocus(edit);
            return 0;
        case WM_TIMER:
            if (wParam == 1) {
                if (copyNoticeExpires && GetTickCount64() >= copyNoticeExpires) {
                    ClearCopyNotice();
                }
                if (!paused && GetCapture() != edit) {
                    Refresh();
                }
            }
            return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            UpdateFont();
            return 0;
        case WM_DPICHANGED:
            SetWindowPos(window, nullptr, reinterpret_cast<RECT*>(lParam)->left,
                reinterpret_cast<RECT*>(lParam)->top,
                reinterpret_cast<RECT*>(lParam)->right - reinterpret_cast<RECT*>(lParam)->left,
                reinterpret_cast<RECT*>(lParam)->bottom - reinterpret_cast<RECT*>(lParam)->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
            UpdateFont();
            return 0;
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            paused = false;
            beginning = false;
            KillTimer(window, 1);
            copyNoticeExpires = 0;
            DeleteObject(font);
            font = nullptr;
            edit = nullptr;
            status = nullptr;
            position = {};
            cleared = {};
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
