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

#include "Localization.h"
#include APPLICATION_HEADER
#include "NetworkLogForm.h"
#include "BrowserDialogs.h"
#include "NetworkLog.h"
#include "SelectionEdit.h"
#include "resource.h"
#include <commctrl.h>
#include <algorithm>
#include "SystemDialogTemplate.h"

static const wchar_t LogWindowClass[] = PRODUCT_ID L".NetworkLog";

/// Releases the network log window and related controls.
NetworkLogForm::~NetworkLogForm() {
    Close();
}

/// Shows or activates the network log window.
void NetworkLogForm::Show(HWND owner, HINSTANCE instance) {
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
    HWND created = CreateWindowExW(WS_EX_APPWINDOW, LogWindowClass, T(TXT_NETWORK_LOG_WEBSCAPE),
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
    Refresh();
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

/// Creates the log edit, status bar and related controls.
bool NetworkLogForm::CreateControls() {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE
        | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL;
    edit = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"", style, 0, 0, 0, 0, window,
        reinterpret_cast<HMENU>(IDC_NETWORKLOG_TEXT), instance, nullptr);
    status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 1, 1, window, reinterpret_cast<HMENU>(IDC_NETWORKLOG_STATUS), instance, nullptr);
    if (!edit || !status || !InstallSelectionEditHandler(edit)) {
        return false;
    }
    SendMessageW(edit, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
    UpdateFont();
    find.SetTarget(edit);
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

/// Reloads and displays the saved log text.
void NetworkLogForm::Refresh() {
    std::wstring text;
    HRESULT result = ReadNetworkLog(text);
    if (FAILED(result)) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": reading the network log failed: 0x%08X\n",
            static_cast<unsigned int>(result));
        OutputDebugStringW(message);
        return;
    }
    if (text == content) {
        return;
    }
    DWORD start = 0;
    DWORD end = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    int firstLine = static_cast<int>(SendMessageW(edit, EM_GETFIRSTVISIBLELINE, 0, 0));
    int horizontal = GetScrollPos(edit, SB_HORZ);
    SCROLLINFO scroll = {};
    scroll.cbSize = sizeof(scroll);
    scroll.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    GetScrollInfo(edit, SB_VERT, &scroll);
    bool bottom = scroll.nPage == 0 || scroll.nPos + static_cast<int>(scroll.nPage) > scroll.nMax;
    bool follow = start == end && end == content.size() && bottom;
    SetWindowTextW(edit, text.c_str());
    content = text;
    if (follow) {
        SendMessageW(edit, EM_SETSEL, content.size(), content.size());
        int lines = static_cast<int>(SendMessageW(edit, EM_GETLINECOUNT, 0, 0));
        SendMessageW(edit, EM_LINESCROLL, 0, lines);
    } else {
        SendMessageW(edit, EM_SETSEL, start, end);
        int currentLine = static_cast<int>(SendMessageW(edit, EM_GETFIRSTVISIBLELINE, 0, 0));
        SendMessageW(edit, EM_LINESCROLL, 0, firstLine - currentLine);
        SendMessageW(edit, WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, horizontal), 0);
    }
}

/// Updates the network log window for the selected language.
void NetworkLogForm::RefreshLanguage() {
    if (!window) {
        return;
    }
    SetWindowTextW(window, T(TXT_NETWORK_LOG_WEBSCAPE));
    if (!ReplaceWindowMenu(window, CreateNetworkLogMenu())) {
        OutputDebugStringW(PRODUCT_NAME L": localizing the network log menu failed.\n");
    }
    find.RefreshLanguage();
    Layout();
}

/// Returns the network log window handle.
HWND NetworkLogForm::GetWindow() const {
    return window;
}

/// Routes keyboard input to the log viewer and its Find dialog.
bool NetworkLogForm::Translate(MSG& message) {
    if (find.GetWindow() != nullptr
            && GetAncestor(message.hwnd, GA_ROOT) == find.GetWindow()
            && message.message == WM_KEYDOWN
            && message.wParam == VK_F1) {
        Execute(ID_HELP_CONTENTS);
        return true;
    }
    if (find.Translate(&message)) {
        return true;
    }
    return window
        && GetAncestor(message.hwnd, GA_ROOT) == window
        && TranslateAcceleratorW(window, accelerators, &message);
}

/// Dispatches network log commands.
void NetworkLogForm::Execute(UINT command) {
    switch (command) {
        case ID_FILE_EXIT:
            Close();
            break;
        case ID_EDIT_COPY:
            SendMessageW(edit, WM_COPY, 0, 0);
            break;
        case ID_EDIT_SELECTALL:
            SendMessageW(edit, EM_SETSEL, 0, -1);
            break;
        case ID_EDIT_FIND:
            ShowInformationFind(find, window);
            break;
        case ID_EDIT_FIND_NEXT:
        case ID_EDIT_FIND_PREVIOUS:
            find.FindNext(window, command == ID_EDIT_FIND_PREVIOUS);
            break;
        case ID_HELP_CONTENTS:
            SendMessageW(helpTarget, WM_COMMAND, ID_HELP_CONTENTS, 0);
            break;
    }
}

/// Handles native messages for the Network Log window.
LRESULT NetworkLogForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            if (CreateControls() && ReplaceWindowMenu(window, CreateNetworkLogMenu())) {
                return 0;
            }
            return -1;
        case WM_COMMAND:
            Execute(LOWORD(wParam));
            return 0;
        case findVisibilityChangedMessage:
            return !find.GetWindow() || AttachFindForm(find.GetWindow());
        case findMatchMessage:
            return TRUE;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_SETFOCUS:
            SetFocus(edit);
            return 0;
        case WM_TIMER:
            Refresh();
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
            find.Close();
            find.SetTarget(nullptr);
            KillTimer(window, 1);
            DeleteObject(font);
            font = nullptr;
            edit = nullptr;
            status = nullptr;
            content.clear();
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
