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
#include "DownloadsForm.h"
#include "DownloadItem.h"
#include "ImageTools.h"
#include "BrowserFrame.h"
#include "StatusIndicators.h"
#include "SettingsStorage.h"
#include "WebScape.h"
#include "resource.h"
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include "SystemDialogTemplate.h"

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Xml::Dom;
using winrt::Windows::Data::Json::JsonObject;

static constexpr TextId DOWNLOAD_COLUMN_CAPTIONS[] = {
    TXT_FILE,
    TXT_STATUS,
    TXT_PROGRESS,
    TXT_DOWNLOADED,
    TXT_TOTAL,
    TXT_SPEED,
    TXT_LOCATION,
    TXT_ADDRESS_ADRESA
};

static DownloadsForm Downloads;

/// Returns the application's Downloads window instance.
DownloadsForm& GetDownloadsForm() {
    return Downloads;
}

/// Releases the Downloads window and the remaining download items.
DownloadsForm::~DownloadsForm() {
    Shutdown();
}

/// Adds a WebView transfer to the list and begins monitoring it.
HRESULT DownloadsForm::Add(const DownloadRequest& request, const std::wstring& path, DownloadManager* popup,
        ConnectionStatus* connection) {
    Load();
    ComPtr<DownloadItem> item = Microsoft::WRL::Make<DownloadItem>(this);
    if (!item) {
        return E_OUTOFMEMORY;
    }
    HRESULT result = item->Attach(request, path, popup);
    if (FAILED(result)) {
        return result;
    }
    items.insert(items.begin(), item);
    item->TrackDownload(connection);
    if (list) {
        InsertRow(0);
        UpdateMenu(GetMenu(window));
    }
    UpdateTransferTimer();
    Save();
    return S_OK;
}

void DownloadsForm::RecordDirectoryDownload(const DownloadRecord& record) {
    BrowserContainer* scope = GetBrowserProfile().FindContainer(record.profile);
    if (scope) {
        if (record.fromAddress) {
            RememberBrowserHistory(scope->addressHistory, record.address);
        }
        scope->visits.Record(record.address, L"", nullptr);
    }
}

/// Adds a native transfer to the common Downloads list.
HRESULT DownloadsForm::AddGopher(const DownloadRecord& record,
        const std::shared_ptr<GopherClient>& client, ConnectionStatus* connection) {
    Load();
    ComPtr<DownloadItem> item = Microsoft::WRL::Make<DownloadItem>(this);
    if (!item) {
        return E_OUTOFMEMORY;
    }
    HRESULT result = item->StartGopher(record, client);
    if (FAILED(result)) {
        return result;
    }
    items.insert(items.begin(), item);
    item->TrackDownload(connection);
    if (list) {
        InsertRow(0);
        UpdateMenu(GetMenu(window));
    }
    UpdateTransferTimer();
    Save();
    return S_OK;
}

/// Creates and persists a restartable download before requesting its body.
HRESULT DownloadsForm::AddResumable(const DownloadRecord& record, ConnectionStatus* connection) {
    if (!Load()) {
        return E_FAIL;
    }
    ComPtr<DownloadItem> item = Microsoft::WRL::Make<DownloadItem>(this);
    if (!item) {
        return E_OUTOFMEMORY;
    }
    HRESULT result = item->CreatePartial(record);
    if (FAILED(result)) {
        return result;
    }
    items.insert(items.begin(), item);
    if (!Save()) {
        result = E_FAIL;
    } else {
        result = item->ResumeTransfer(false);
    }
    if (FAILED(result)) {
        items.erase(items.begin());
        item->Close();
        std::wstring path = record.path + DOWNLOAD_PART_SUFFIX;
        DeleteFileW(path.c_str());
        Save();
        return result;
    }
    item->TrackDownload(connection);
    if (list) {
        InsertRow(0);
        UpdateMenu(GetMenu(window));
    }
    UpdateTransferTimer();
    return result;
}

/// Authorizes only the pending HTTP request for this download attempt.
bool DownloadsForm::AllowsTransfer(const std::wstring& containerId, const std::wstring& ticket,
        const std::wstring& address) const {
    for (const ComPtr<DownloadItem>& item : items) {
        if (item->Record().profile == containerId && item->Matches(ticket)) {
            return item->AllowsTransfer(address);
        }
    }
    return false;
}

/// Dispatches a policy-page transfer message to its download.
void DownloadsForm::ReceiveTransfer(const std::wstring& containerId, const wchar_t* message) {
    try {
        JsonObject value = JsonObject::Parse(message);
        std::wstring id(value.GetNamedString(L"id"));
        for (const ComPtr<DownloadItem>& item : items) {
            if (item->Record().profile == containerId && item->Matches(id)) {
                item->ReceiveTransfer(std::wstring(value.GetNamedString(L"status")),
                    std::wstring(value.GetNamedString(L"data")));
                return;
            }
        }
    } catch (const winrt::hresult_error& error) {
        Diagnose(L"Read download transfer message", error.code());
    }
}

/// Retains partial files when the browser profile session closes.
void DownloadsForm::InterruptTransfers(const std::wstring& containerId) {
    for (const ComPtr<DownloadItem>& item : items) {
        if (item->Record().profile == containerId
                && item->CanPause()
                && !item->Record().etag.empty()) {
            item->InterruptTransfer(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_SHUTDOWN);
        }
    }
}

/// Opens or activates the Downloads window.
void DownloadsForm::Show(HWND browser, HINSTANCE instance) {
    Load();
    helpTarget = browser;
    if (window) {
        placement.BringToFront();
        return;
    }
    WNDCLASSEXW definition = {};
    definition.cbSize = sizeof(definition);
    if (!GetClassInfoExW(instance, DOWNLOADS_WINDOW_CLASS, &definition)) {
        definition.lpfnWndProc = WindowProc;
        definition.hInstance = instance;
        definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        definition.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
        definition.lpszClassName = DOWNLOADS_WINDOW_CLASS;
        if (!RegisterClassExW(&definition)) {
            Report(T(TXT_CREATE_THE_DOWNLOAD_MANAGER), HRESULT_FROM_WIN32(GetLastError()));
            return;
        }
    }
    std::wstring title = FormatWindowTitle(TXT_DOWNLOADS_STAHOVANI);
    HWND created = CreateWindowExW(WS_EX_APPWINDOW, DOWNLOADS_WINDOW_CLASS, title.c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        nullptr, nullptr, instance, this);
    if (!created) {
        Report(T(TXT_CREATE_THE_DOWNLOAD_MANAGER), HRESULT_FROM_WIN32(GetLastError()));
        return;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!AttachWindowPlacement(placement, created, "DownloadsForm")) {
        Close();
        Report(T(TXT_RESTORE_THE_DOWNLOAD_MANAGER_WINDOW), E_FAIL);
        return;
    }
    placement.Show();
    if (!valid) {
        Report(T(TXT_LOAD_DOWNLOAD_HISTORY), E_FAIL);
    }
}

/// Refreshes the transfer state before checking whether closing would interrupt a download.
bool DownloadsForm::HasActiveDownloads() {
    bool active = false;
    for (const ComPtr<DownloadItem>& item : items) {
        item->Refresh(true);
        active = active || item->Record().state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    }
    return active;
}

/// Includes transfers that still own a temporary file outside the chosen folder.
bool DownloadsForm::HasActivePath(const std::wstring& path) const {
    for (const ComPtr<DownloadItem>& item : items) {
        if (!item->CanRemove() && !_wcsicmp(item->Record().path.c_str(), path.c_str())) {
            return true;
        }
    }
    return false;
}

/// Returns the native handle of the Downloads window.
HWND DownloadsForm::GetWindow() const {
    return window;
}

/// Closes the Downloads window.
void DownloadsForm::Close() const {
    if (window) {
        DestroyWindow(window);
    }
}

/// Releases download operations and saves their records during application shutdown.
void DownloadsForm::Shutdown() {
    if (shuttingDown) {
        return;
    }
    shuttingDown = true;
    StopTransferTimer();
    Close();
    for (const ComPtr<DownloadItem>& item : items) {
        item->Close();
    }
    if (loaded) {
        Save();
    }
    items.clear();
    historyPath.clear();
    loaded = false;
    valid = true;
    shuttingDown = false;
}

/// Dispatches native messages for the Downloads window.
LRESULT CALLBACK DownloadsForm::WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    DownloadsForm* downloads = reinterpret_cast<DownloadsForm*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* creation = reinterpret_cast<CREATESTRUCTW*>(lParam);
        downloads = static_cast<DownloadsForm*>(creation->lpCreateParams);
        downloads->window = handle;
        SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(downloads));
    }
    if (!downloads) {
        return DefWindowProcW(handle, message, wParam, lParam);
    }
    LRESULT result = downloads->HandleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        downloads->window = nullptr;
        downloads->list = nullptr;
        downloads->status = nullptr;
        downloads->helpTarget = nullptr;
        SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
    }
    return result;
}

/// Creates the commands used by the downloads context menu.
HMENU DownloadsForm::CreateCommands(bool context) {
    HMENU commands = CreatePopupMenu();
    if (!commands) {
        return nullptr;
    }
    AppendMenuW(commands, MF_STRING, DOWNLOAD_OPEN_FILE, T(TXT_OPEN_FILE));
    AppendMenuW(commands, MF_STRING, DOWNLOAD_OPEN_FOLDER, T(TXT_OPEN_FOLDER));
    AppendMenuW(commands, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(commands, MF_STRING, DOWNLOAD_PAUSE, T(TXT_PAUSE));
    AppendMenuW(commands, MF_STRING, DOWNLOAD_RESUME, T(TXT_RESUME));
    AppendMenuW(commands, MF_STRING, DOWNLOAD_CANCEL, T(TXT_CANCEL_DOWNLOAD));
    AppendMenuW(commands, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(commands, MF_STRING, DOWNLOAD_REMOVE, T(TXT_REMOVE_ENTRY));
    AppendMenuW(commands, MF_STRING, DOWNLOAD_CLEAR, T(TXT_CLEAR_HISTORY));
    AppendMenuW(commands, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(commands, MF_STRING, DOWNLOAD_CLOSE, T(TXT_CLOSE_ZAVRIT_ESC));
    if (context) {
        ResolveMenuMnemonics(commands);
        UpdateMenu(commands);
        return commands;
    }
    HMENU menu = CreateMenu();
    HMENU help = CreatePopupMenu();
    if (!menu || !help) {
        DestroyMenu(commands);
        if (menu) {
            DestroyMenu(menu);
        }
        if (help) {
            DestroyMenu(help);
        }
        return nullptr;
    }
    AppendMenuW(help, MF_STRING, ID_HELP_CONTENTS, T(TXT_MENU_HELP_CONTENTS));
    AppendMenuW(help, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(help, MF_STRING, ID_HELP_ABOUT, T(TXT_MENU_HELP_ABOUT));
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(commands), T(TXT_DOWNLOADS));
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(help), T(TXT_MENU_HELP));
    ResolveMenuMnemonics(menu);
    return menu;
}

/// Creates the download list and status controls.
bool DownloadsForm::CreateControls() {
    HMENU menu = CreateCommands(false);
    if (!menu) {
        return false;
    }
    if (!SetMenu(window, menu)) {
        DestroyMenu(menu);
        return false;
    }
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
    list = CreateWindowExW(0, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
        0, 0, 0, 0, window, reinterpret_cast<HMENU>(DOWNLOADS_LIST), instance, nullptr);
    if (!list) {
        return false;
    }
    status = CreateListStatusBar(window);
    if (!status) {
        return false;
    }
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    SHFILEINFOW file = {};
    DWORD_PTR images = SHGetFileInfoW(L"download", FILE_ATTRIBUTE_NORMAL, &file, sizeof(file),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
    if (images) {
        ListView_SetImageList(list, reinterpret_cast<HIMAGELIST>(images), LVSIL_SMALL);
    }
    const int widths[] = { 220, 170, 85, 105, 105, 105, 300, 360 };
    dpi = GetSystemDialogDpi(window);
    for (int column = 0; column < ARRAYSIZE(DOWNLOAD_COLUMN_CAPTIONS); ++column) {
        LVCOLUMNW information = {};
        information.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        information.pszText = const_cast<PWSTR>(T(DOWNLOAD_COLUMN_CAPTIONS[column]));
        information.cx = MulDiv(widths[column], dpi, USER_DEFAULT_SCREEN_DPI);
        information.fmt = column >= 2 && column <= 5 ? LVCFMT_RIGHT : LVCFMT_LEFT;
        if (ListView_InsertColumn(list, column, &information) == -1) {
            return false;
        }
    }
    UpdateFont();
    for (size_t index = 0; index < items.size(); ++index) {
        InsertRow(static_cast<int>(index));
    }
    UpdateMenu(menu);
    return true;
}

/// Updates the downloads captions and columns for the current language.
void DownloadsForm::RefreshLanguage() {
    if (!window || !list) {
        return;
    }
    std::wstring title = FormatWindowTitle(TXT_DOWNLOADS_STAHOVANI);
    SetWindowTextW(window, title.c_str());
    HMENU menu = CreateCommands(false);
    if (ReplaceWindowMenu(window, menu)) {
        UpdateMenu(menu);
    } else {
        OutputDebugStringW(PRODUCT_NAME L": localizing the download menu failed.\n");
    }
    for (int column = 0; column < ARRAYSIZE(DOWNLOAD_COLUMN_CAPTIONS); ++column) {
        LVCOLUMNW information = {};
        information.mask = LVCF_TEXT;
        information.pszText = const_cast<PWSTR>(T(DOWNLOAD_COLUMN_CAPTIONS[column]));
        ListView_SetColumn(list, column, &information);
    }
    for (size_t index = 0; index < items.size(); ++index) {
        UpdateRow(static_cast<int>(index));
    }
}

/// Applies the current Windows font to the download controls.
void DownloadsForm::UpdateFont() {
    ApplyBrowserWindowIcons(window);
    UINT currentDpi = GetSystemDialogDpi(window);
    NONCLIENTMETRICSW metrics = {};
    metrics.cbSize = sizeof(metrics);
    if (!GetUiNonClientMetrics(currentDpi, metrics)) {
        Diagnose(L"Read download window font", HRESULT_FROM_WIN32(GetLastError()));
        return;
    }
    HFONT replacement = CreateFontIndirectW(&metrics.lfMessageFont);
    HFONT replacementStatus = CreateFontIndirectW(&metrics.lfStatusFont);
    if (!replacement || !replacementStatus) {
        DWORD error = GetLastError();
        if (replacement) {
            DeleteObject(replacement);
        }
        if (replacementStatus) {
            DeleteObject(replacementStatus);
        }
        Diagnose(L"Create download window font", HRESULT_FROM_WIN32(error));
        return;
    }
    SendMessageW(list, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(status, WM_SETFONT, reinterpret_cast<WPARAM>(replacementStatus), TRUE);
    if (font) {
        DeleteObject(font);
        DeleteObject(statusFont);
    }
    font = replacement;
    statusFont = replacementStatus;
    if (currentDpi != dpi) {
        for (int column = 0; column < 8; ++column) {
            int width = ListView_GetColumnWidth(list, column);
            ListView_SetColumnWidth(list, column, MulDiv(width, currentDpi, dpi));
        }
    }
    dpi = currentDpi;
    Layout();
}

/// Sizes the download list and status bar within the window.
void DownloadsForm::Layout() const {
    if (!status || IsIconic(window)) {
        return;
    }
    RECT client = {};
    RECT statusBounds = {};
    GetClientRect(window, &client);
    SendMessageW(status, WM_SIZE, 0, 0);
    LayoutStatusIndicators(status, false);
    GetWindowRect(status, &statusBounds);
    int height = std::max(0L, client.bottom - statusBounds.bottom + statusBounds.top);
    SetWindowPos(list, nullptr, 0, 0, client.right, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

/// Updates the Downloads status bar.
void DownloadsForm::UpdateStatus() const {
    if (status && !IsIconic(window)) {
        UpdateStatusIndicators(status);
    }
}

/// Builds a list view item with the download text and icon.
static LVITEMW DownloadListItem(int index, const DownloadRecord& record) {
    LVITEMW row = {};
    row.mask = LVIF_TEXT | LVIF_IMAGE;
    row.iItem = index;
    row.pszText = PathFindFileNameW(record.path.c_str());
    SHFILEINFOW file = {};
    DWORD attributes;
    if (GopherClient::IsScpDirectory(record.address)) {
        attributes = FILE_ATTRIBUTE_DIRECTORY;
    } else {
        attributes = FILE_ATTRIBUTE_NORMAL;
    }
    DWORD_PTR images = SHGetFileInfoW(row.pszText, attributes, &file, sizeof(file),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
    row.iImage = images ? file.iIcon : I_IMAGENONE;
    return row;
}

/// Adds the list row for a download record.
void DownloadsForm::InsertRow(int index) {
    const DownloadRecord& record = items[index]->Record();
    LVITEMW row = DownloadListItem(index, record);
    if (ListView_InsertItem(list, &row) == -1) {
        Diagnose(L"Insert download row", E_OUTOFMEMORY);
        return;
    }
    ListView_SetItemText(list, index, 6, const_cast<PWSTR>(record.path.c_str()));
    ListView_SetItemText(list, index, 7, const_cast<PWSTR>(record.address.c_str()));
    UpdateRow(index);
}

/// Sets the text shown in a download list cell.
void DownloadsForm::SetCell(int row, int column, const std::wstring& text) {
    wchar_t previous[256] = {};
    ListView_GetItemText(list, row, column, previous, ARRAYSIZE(previous));
    if (text != previous) {
        ListView_SetItemText(list, row, column, const_cast<PWSTR>(text.c_str()));
    }
}

/// Refreshes the displayed cells of the given download.
void DownloadsForm::UpdateRow(int index) {
    const DownloadItem& item = *items[index].Get();
    const DownloadRecord& record = item.Record();
    SetCell(index, 1, FormatState(item));
    std::wstring progress = L"— %";
    if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        progress = L"100 %";
    } else if (record.total > 0) {
        int percent = static_cast<int>(100.0 * record.received / record.total);
        progress = std::to_wstring(std::clamp(percent, 0, 99)) + L" %";
    }
    SetCell(index, 2, progress);
    SetCell(index, 3, FormatBytes(record.received));
    SetCell(index, 4, FormatBytes(record.total));
    std::wstring rate = item.Speed() > 0 ? FormatBytes(item.Speed()) + L"/s" : L"";
    SetCell(index, 5, rate);
}

/// Checks active transfers on the browser thread even when the Downloads window is closed.
void CALLBACK DownloadsForm::TransferTimerProc(HWND, UINT, UINT_PTR id, DWORD) {
    if (id == Downloads.transferTimer) {
        Downloads.RefreshTransfers();
    }
}

/// Updates progress only while the download list contains an active transfer.
void DownloadsForm::UpdateTransferTimer() {
    bool active = false;
    for (const ComPtr<DownloadItem>& item : items) {
        if (item->Record().state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) {
            active = true;
            break;
        }
    }
    if (active && !transferTimer) {
        transferTimer = SetTimer(nullptr, 0, DOWNLOAD_SAMPLE_INTERVAL, TransferTimerProc);
        if (!transferTimer) {
            Diagnose(L"Start download progress timer", HRESULT_FROM_WIN32(GetLastError()));
        }
    } else if (!active) {
        StopTransferTimer();
    }
}

/// Removes the browser thread's download timer.
void DownloadsForm::StopTransferTimer() {
    if (transferTimer) {
        KillTimer(nullptr, transferTimer);
        transferTimer = 0;
    }
}

/// Refreshes live transfers, including those that have stopped delivering byte notifications.
void DownloadsForm::RefreshTransfers() {
    for (const ComPtr<DownloadItem>& item : items) {
        if (item->Record().state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) {
            item->Refresh(true);
        }
    }
}

/// Updates the list and persistence after a download changes.
void DownloadsForm::Changed(DownloadItem* item, bool save) {
    item->UpdateDownloadStatus();
    if (shuttingDown) {
        return;
    }
    for (size_t index = 0; index < items.size(); ++index) {
        if (items[index].Get() == item) {
            if (list) {
                int row = static_cast<int>(index);
                const DownloadRecord& record = item->Record();
                if (save && record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
                    LVITEMW entry = DownloadListItem(row, record);
                    ListView_SetItem(list, &entry);
                    SetCell(row, 6, record.path);
                }
                UpdateRow(row);
                if (save) {
                    UpdateMenu(GetMenu(window));
                }
            }
            if (save) {
                UpdateTransferTimer();
                Save();
            }
            return;
        }
    }
}

/// Enables the commands appropriate to the selected download.
void DownloadsForm::UpdateMenu(HMENU menu) {
    int selection = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    bool single = selection >= 0
        && selection < static_cast<int>(items.size())
        && ListView_GetSelectedCount(list) == 1;
    bool open = single && items[selection]->CanOpen();
    bool pause = false;
    bool resume = false;
    bool cancel = false;
    bool remove = false;
    bool clear = false;
    for (size_t index = 0; index < items.size(); ++index) {
        const DownloadItem& item = *items[index].Get();
        clear = clear || item.CanRemove();
        if (ListView_GetItemState(list, static_cast<int>(index), LVIS_SELECTED) & LVIS_SELECTED) {
            pause = pause || item.CanPause();
            resume = resume || item.CanResume();
            cancel = cancel || item.CanCancel();
            remove = remove || item.CanRemove();
        }
    }
    EnableMenuItem(menu, DOWNLOAD_OPEN_FILE, MF_BYCOMMAND | (open ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, DOWNLOAD_OPEN_FOLDER, MF_BYCOMMAND | (open ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, DOWNLOAD_PAUSE, MF_BYCOMMAND | (pause ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, DOWNLOAD_RESUME, MF_BYCOMMAND | (resume ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, DOWNLOAD_CANCEL, MF_BYCOMMAND | (cancel ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, DOWNLOAD_REMOVE, MF_BYCOMMAND | (remove ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, DOWNLOAD_CLEAR, MF_BYCOMMAND | (clear ? MF_ENABLED : MF_GRAYED));
}

/// Dispatches the selected download command.
void DownloadsForm::Execute(UINT command) {
    if (command == DOWNLOAD_CLOSE) {
        Close();
        return;
    }
    if (command == ID_HELP_CONTENTS || command == ID_HELP_ABOUT) {
        HWND browser;
        if (IsWindow(helpTarget)) {
            browser = helpTarget;
        } else {
            browser = FindWindowW(BrowserFrameClassName, nullptr);
        }
        if (browser) {
            SendMessageW(browser, WM_COMMAND, command, 0);
        }
        return;
    }
    if (command == DOWNLOAD_REMOVE || command == DOWNLOAD_CLEAR) {
        if (!RemoveRecords(command == DOWNLOAD_CLEAR)) {
            Report(T(TXT_SAVE_DOWNLOAD_HISTORY), E_FAIL);
        }
        return;
    }
    int selected = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (selected < 0 || selected >= static_cast<int>(items.size())) {
        return;
    }
    if (command == DOWNLOAD_OPEN_FILE || command == DOWNLOAD_OPEN_FOLDER) {
        if (ListView_GetSelectedCount(list) != 1 || !items[selected]->CanOpen()) {
            return;
        }
        const DownloadRecord& record = items[selected]->Record();
        HRESULT result = command == DOWNLOAD_OPEN_FILE ? OpenFile(record) : OpenFolder(record);
        Report(T(TXT_OPEN_THE_DOWNLOADED_FILE_OR_ITS_FOLDER), result);
        return;
    }
    for (int index = 0; index < static_cast<int>(items.size()); ++index) {
        if (!(ListView_GetItemState(list, index, LVIS_SELECTED) & LVIS_SELECTED)) {
            continue;
        }
        ComPtr<DownloadItem> item = items[index];
        HRESULT result = S_OK;
        if (command == DOWNLOAD_PAUSE && item->CanPause()) {
            result = item->Pause();
        } else if (command == DOWNLOAD_RESUME && item->CanResume()) {
            result = item->Resume();
        } else if (command == DOWNLOAD_CANCEL && item->CanCancel()) {
            result = item->Cancel();
        }
        Report(T(TXT_UPDATE_DOWNLOAD_STATUS), result);
    }
}

/// Begins a shell drag for a completed download.
void DownloadsForm::DragDownloadedFile(int index) {
    if (index < 0 || index >= static_cast<int>(items.size())) {
        return;
    }
    if (!items[index]->CanOpen()) {
        return;
    }
    const DownloadRecord& record = items[index]->Record();
    std::wstring path = record.path;
    DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || attributes & FILE_ATTRIBUTE_DIRECTORY) {
        return;
    }
    HRESULT result = DragFile(window, path.c_str(), DROPEFFECT_COPY);
    if (FAILED(result)) {
        Diagnose(L"Drag a completed download", result);
    }
}

/// Invokes Windows' default action for an existing file in the download list.
HRESULT DownloadsForm::OpenFile(const DownloadRecord& record) const {
    DWORD attributes = GetFileAttributesW(record.path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (attributes & FILE_ATTRIBUTE_DIRECTORY && !GopherClient::IsScpDirectory(record.address)) {
        return HRESULT_FROM_WIN32(ERROR_DIRECTORY);
    }
    std::filesystem::path directory = std::filesystem::path(record.path).parent_path();
    SHELLEXECUTEINFOW action = {};
    action.cbSize = sizeof(action);
    action.fMask = SEE_MASK_INVOKEIDLIST;
    action.hwnd = window;
    action.lpFile = record.path.c_str();
    action.lpDirectory = directory.c_str();
    action.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&action)) {
        return S_OK;
    }
    DWORD error = GetLastError();
    if (error == ERROR_CANCELLED) {
        return S_FALSE;
    }
    return HRESULT_FROM_WIN32(error);
}

/// Opens Explorer for the selected downloaded file.
HRESULT DownloadsForm::OpenFolder(const DownloadRecord& record) {
    PIDLIST_ABSOLUTE file = nullptr;
    HRESULT result = SHParseDisplayName(record.path.c_str(), nullptr, &file, 0, nullptr);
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

/// Checks whether the history contains any records that can be removed.
bool DownloadsForm::HasHistory(const std::wstring& containerId) {
    if (!Load()) {
        return false;
    }
    for (const ComPtr<DownloadItem>& item : items) {
        if (item->Record().profile == containerId && item->CanRemove()) {
            return true;
        }
    }
    return false;
}

/// Looks for a completed download matching the specified address.
bool DownloadsForm::HasCompleted(const std::wstring& address, const std::wstring& containerId) {
    if (!Load()) {
        return false;
    }
    for (const ComPtr<DownloadItem>& item : items) {
        const DownloadRecord& record = item->Record();
        if (record.address == address
                && record.profile == containerId
                && record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
            return true;
        }
    }
    return false;
}

/// Removes eligible history entries while keeping active downloads.
bool DownloadsForm::ClearHistory(const std::wstring& containerId) {
    return Load() && RemoveRecords(true, containerId);
}

/// Removes the selected eligible records from download history.
bool DownloadsForm::RemoveRecords(bool all, const std::wstring& containerId) {
    if (all && !Save(true, containerId)) {
        return false;
    }
    int firstRemoved = -1;
    for (int index = static_cast<int>(items.size()) - 1; index >= 0; --index) {
        bool remove = all || ListView_GetItemState(list, index, LVIS_SELECTED) & LVIS_SELECTED;
        if (remove
                && items[index]->CanRemove()
                && (containerId.empty() || items[index]->Record().profile == containerId)) {
            items[index]->Close();
            items.erase(items.begin() + index);
            if (list) {
                ListView_DeleteItem(list, index);
            }
            firstRemoved = index;
        }
    }
    if (!all && firstRemoved >= 0 && !items.empty() && !ListView_GetSelectedCount(list)) {
        int next = std::min(firstRemoved, static_cast<int>(items.size()) - 1);
        ListView_SetItemState(list, next, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, next, FALSE);
    }
    if (window) {
        UpdateMenu(GetMenu(window));
    }
    return all || firstRemoved < 0 || Save();
}

/// Opens the downloads context menu at the requested position.
void DownloadsForm::ShowContextMenu(LPARAM position) {
    POINT point = POINT{ GET_X_LPARAM(position), GET_Y_LPARAM(position) };
    if (point.x == -1 && point.y == -1) {
        int selected = ListView_GetNextItem(list, -1, LVNI_SELECTED);
        RECT bounds = {};
        if (selected >= 0 && ListView_GetItemRect(list, selected, &bounds, LVIR_BOUNDS)) {
            point = POINT{ bounds.left, bounds.bottom };
        } else {
            point = POINT{ 0, 0 };
        }
        ClientToScreen(list, &point);
    } else {
        LVHITTESTINFO hit = {};
        hit.pt = point;
        ScreenToClient(list, &hit.pt);
        int row = ListView_SubItemHitTest(list, &hit);
        if (row < 0 || !(ListView_GetItemState(list, row, LVIS_SELECTED) & LVIS_SELECTED)) {
            ListView_SetItemState(list, -1, 0, LVIS_SELECTED);
        }
        if (row >= 0) {
            ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        }
    }
    HMENU menu = CreateCommands(true);
    if (!menu) {
        Report(T(TXT_CREATE_THE_DOWNLOADS_MENU), E_OUTOFMEMORY);
        return;
    }
    UINT command = static_cast<UINT>(TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
        point.x, point.y, window, nullptr));
    DestroyMenu(menu);
    if (command) {
        Execute(command);
    }
}

/// Routes applicable keyboard input to the Downloads window.
bool DownloadsForm::Translate(MSG& message) {
    if (!window || GetAncestor(message.hwnd, GA_ROOT) != window || message.message != WM_KEYDOWN) {
        return false;
    }
    bool control = GetKeyState(VK_CONTROL) < 0;
    if (control && message.wParam == 'A') {
        ListView_SetItemState(list, -1, LVIS_SELECTED, LVIS_SELECTED);
        return true;
    }
    if (control && message.wParam == 'J') {
        return true;
    }
    UINT command = 0;
    if (message.wParam == VK_ESCAPE) {
        command = DOWNLOAD_CLOSE;
    } else if (message.wParam == VK_DELETE) {
        command = DOWNLOAD_REMOVE;
    } else if (message.wParam == VK_RETURN) {
        command = DOWNLOAD_OPEN_FILE;
    } else if (message.wParam == VK_F1) {
        command = ID_HELP_CONTENTS;
    }
    if (!command) {
        return false;
    }
    Execute(command);
    return true;
}

/// Handles the Downloads window's native control and menu messages.
LRESULT DownloadsForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleStatusContextMenu(status, message, wParam, lParam)) {
        return TRUE;
    }
    switch (message) {
        case WM_CREATE:
            if (CreateControls()) {
                return 0;
            }
            return -1;
        case WM_COMMAND:
            Execute(LOWORD(wParam));
            return 0;
        case WM_INITMENUPOPUP:
            UpdateMenu(reinterpret_cast<HMENU>(wParam));
            return 0;
        case WM_CONTEXTMENU:
            if (reinterpret_cast<HWND>(wParam) == list) {
                ShowContextMenu(lParam);
                return 0;
            }
            break;
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(lParam)->hwndFrom == list) {
                UINT code = reinterpret_cast<NMHDR*>(lParam)->code;
                if (code == NM_DBLCLK) {
                    Execute(DOWNLOAD_OPEN_FILE);
                } else if (code == LVN_BEGINDRAG) {
                    DragDownloadedFile(reinterpret_cast<NMLISTVIEW*>(lParam)->iItem);
                } else if (code == LVN_ITEMCHANGED
                        && reinterpret_cast<NMLISTVIEW*>(lParam)->uChanged & LVIF_STATE) {
                    UpdateMenu(GetMenu(window));
                }
            }
            return 0;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_SETFOCUS:
            SetFocus(list);
            return 0;
        case WM_HELP:
            Execute(ID_HELP_CONTENTS);
            return TRUE;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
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
            Close();
            return 0;
        case WM_DESTROY:
            DeleteObject(font);
            DeleteObject(statusFont);
            font = nullptr;
            statusFont = nullptr;
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

/// Formats a download size or transfer rate for the current language.
std::wstring DownloadsForm::FormatBytes(INT64 value) {
    if (value < 0) {
        return L"—";
    }
    return ShowSize(value);
}

/// Formats the current download state for display in the list.
std::wstring DownloadsForm::FormatState(const DownloadItem& item) {
    const DownloadRecord& record = item.Record();
    if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        return T(TXT_COMPLETED);
    }
    if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) {
        return T(TXT_DOWNLOADS_STAHOVANI);
    }
    if (record.etag.empty() && item.CanResume()) {
        return L"Pozastaveno";
    }
    if (record.reason == COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_PAUSED) {
        return T(TXT_THE_DOWNLOAD_WAS_PAUSED);
    }
    if (record.reason == COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED) {
        return T(TXT_CANCELED);
    }
    return T(TXT_INTERRUPTED) + InterruptText(record.reason);
}

/// Converts a WebView download interruption reason to localized text.
std::wstring DownloadsForm::InterruptText(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason) {
    switch (reason) {
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_ACCESS_DENIED:
            return T(TXT_FILE_ACCESS_WAS_DENIED);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_NO_SPACE:
            return T(TXT_NOT_ENOUGH_DISK_SPACE);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_NAME_TOO_LONG:
            return T(TXT_FILE_NAME_IS_TOO_LONG);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_TOO_LARGE:
            return T(TXT_FILE_IS_TOO_LARGE);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_MALICIOUS:
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_BLOCKED_BY_POLICY:
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_SECURITY_CHECK_FAILED:
            return T(TXT_FILE_SECURITY_CHECK);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_DISCONNECTED:
            return T(TXT_THE_NETWORK_CONNECTION_WAS_INTERRUPTED_SITOVE_PRIPOJENI_BYLO_PRERUSENO);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_TIMEOUT:
            return T(TXT_THE_CONNECTION_TIMED_OUT);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_SERVER_DOWN:
            return T(TXT_THE_SERVER_IS_UNAVAILABLE_SERVER_NENI_DOSTUPNY);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_UNAUTHORIZED:
            return T(TXT_THE_SERVER_REQUIRES_AUTHENTICATION);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_FORBIDDEN:
            return T(TXT_THE_SERVER_DENIED_ACCESS);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_CERTIFICATE_PROBLEM:
            return T(TXT_SERVER_CERTIFICATE_ERROR);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_BAD_CONTENT:
            return T(TXT_THE_SERVER_SENT_AN_INVALID_RESPONSE);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_CONTENT_LENGTH_MISMATCH:
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_TOO_SHORT:
            return T(TXT_THE_SERVER_RESPONSE_WAS_INCOMPLETE);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_SHUTDOWN:
            return T(TXT_THE_APPLICATION_CLOSED);
        case COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_PAUSED:
            return T(TXT_THE_DOWNLOAD_WAS_PAUSED);
        default:
            return L"chyba " + std::to_wstring(reason);
    }
}

/// Reads a numeric value from a saved download record.
INT64 DownloadsForm::ReadNumber(const XmlElement& element, const wchar_t* attribute, INT64 minimum,
    INT64 maximum) {
    std::wstring text(element.GetAttribute(attribute));
    wchar_t* end = nullptr;
    errno = 0;
    INT64 value = wcstoll(text.c_str(), &end, 10);
    if (text.empty() || !end || *end || errno == ERANGE || value < minimum || value > maximum) {
        winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
    }
    return value;
}

/// Loads saved download records from XML.
bool DownloadsForm::Load() {
    if (loaded) {
        return valid;
    }
    loaded = true;
    PWSTR roaming = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming);
    if (SUCCEEDED(result)) {
        historyPath = std::wstring(roaming) + L"\\" PRODUCT_PATH L"\\downloads.xml";
    }
    CoTaskMemFree(roaming);
    if (FAILED(result)) {
        valid = false;
        Diagnose(L"Find download history", result);
        return false;
    }
    DWORD attributes = GetFileAttributesW(historyPath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            return true;
        }
        valid = false;
        Diagnose(L"Read download history", HRESULT_FROM_WIN32(error));
        return false;
    }
    try {
        XmlDocument document;
        winrt::check_hresult(LoadXmlFile(historyPath, document));
        XmlElement root = document.DocumentElement();
        if (!root || root.TagName() != L"Downloads" || root.GetAttribute(L"version") != L"1") {
            winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
        }
        std::vector<ComPtr<DownloadItem>> restored;
        for (const IXmlNode& node : root.SelectNodes(L"./Download")) {
            XmlElement element = node.as<XmlElement>();
            DownloadRecord record;
            record.received = ReadNumber(element, L"received", 0, INT64_MAX);
            record.total = ReadNumber(element, L"total", -1, INT64_MAX);
            record.state = static_cast<COREWEBVIEW2_DOWNLOAD_STATE>(ReadNumber(element, L"state", 0, 2));
            record.reason = static_cast<COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON>(
                ReadNumber(element, L"reason", 0,
                    COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_DOWNLOAD_PROCESS_CRASHED));
            IXmlNode address = element.SelectSingleNode(L"./Address");
            IXmlNode path = element.SelectSingleNode(L"./Path");
            if (!address || !path || address.InnerText().empty() || path.InnerText().empty()) {
                winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
            }
            record.profile = element.GetAttribute(L"container");
            record.address = address.InnerText();
            record.path = path.InnerText();
            IXmlNode etag = element.SelectSingleNode(L"./ETag");
            IXmlNode page = element.SelectSingleNode(L"./Page");
            IXmlNode site = element.SelectSingleNode(L"./Site");
            if (etag && page && site && record.total > 0) {
                record.etag = etag.InnerText();
                record.page = page.InnerText();
                record.site = site.InnerText();
            }
            ComPtr<DownloadItem> item = Microsoft::WRL::Make<DownloadItem>(this);
            if (!item) {
                winrt::throw_hresult(E_OUTOFMEMORY);
            }
            item->Restore(record);
            restored.push_back(item);
        }
        items.swap(restored);
        return true;
    } catch (const winrt::hresult_error& error) {
        valid = false;
        Diagnose(L"Load download history XML", error.code());
        return false;
    }
}

/// Adds a named text element to the downloads history document.
void DownloadsForm::AppendText(const XmlDocument& document, const XmlElement& parent, const wchar_t* name,
    const std::wstring& text) {
    parent.AppendChild(document.CreateTextNode(L"\r\n        "));
    XmlElement element = document.CreateElement(name);
    element.InnerText(text);
    parent.AppendChild(element);
}

/// Saves the current downloads history to XML.
bool DownloadsForm::Save(bool clearHistory, const std::wstring& containerId) {
    if (!valid || historyPath.empty()) {
        return false;
    }
    try {
        XmlDocument document;
        XmlElement root = document.CreateElement(L"Downloads");
        root.SetAttribute(L"version", L"1");
        document.AppendChild(root);
        for (const ComPtr<DownloadItem>& item : items) {
            if (clearHistory
                    && item->CanRemove()
                    && (containerId.empty() || item->Record().profile == containerId)) {
                continue;
            }
            const DownloadRecord& record = item->Record();
            root.AppendChild(document.CreateTextNode(L"\r\n    "));
            XmlElement element = document.CreateElement(L"Download");
            element.SetAttribute(L"received", std::to_wstring(record.received));
            element.SetAttribute(L"total", std::to_wstring(record.total));
            element.SetAttribute(L"state", std::to_wstring(record.state));
            element.SetAttribute(L"reason", std::to_wstring(record.reason));
            if (!record.profile.empty()) {
                element.SetAttribute(L"container", record.profile);
            }
            AppendText(document, element, L"Address", record.address);
            AppendText(document, element, L"Path", record.path);
            if (!record.etag.empty()) {
                AppendText(document, element, L"ETag", record.etag);
                AppendText(document, element, L"Page", record.page);
                AppendText(document, element, L"Site", record.site);
            }
            element.AppendChild(document.CreateTextNode(L"\r\n    "));
            root.AppendChild(element);
        }
        root.AppendChild(document.CreateTextNode(L"\r\n"));
        HRESULT result = SaveXmlFile(historyPath, document);
        Diagnose(L"Save download history XML", result);
        return SUCCEEDED(result);
    } catch (const winrt::hresult_error& error) {
        Diagnose(L"Save download history XML", error.code());
        return false;
    }
}

/// Records a failure in download history or window handling.
void DownloadsForm::Diagnose(const wchar_t* action, HRESULT result) {
    if (FAILED(result)) {
        wchar_t message[256] = {};
        swprintf_s(message, PRODUCT_NAME L": %ls failed: 0x%08X\n", action,
            static_cast<unsigned int>(result));
        OutputDebugStringW(message);
    }
}

/// Displays the error associated with a downloads action.
void DownloadsForm::Report(const wchar_t* action, HRESULT result) const {
    if (FAILED(result)) {
        wchar_t message[256] = {};
        swprintf_s(message, T(TXT_LS_FAILED), action, static_cast<unsigned int>(result));
        MessageBoxW(window, message, PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Adds a completed file to the download history.
HRESULT DownloadsForm::AddCompleted(const DownloadRecord& record) {
    Load();
    ComPtr<DownloadItem> item = Microsoft::WRL::Make<DownloadItem>(this);
    if (!item) {
        return E_OUTOFMEMORY;
    }
    item->Restore(record);
    items.insert(items.begin(), item);
    if (list) {
        InsertRow(0);
        UpdateMenu(GetMenu(window));
    }
    Save();
    return S_OK;
}

/// Adds an image saved from the page to the download history.
HRESULT RecordImageDownload(ICoreWebView2* browser, const std::wstring& address, const std::wstring& path,
        INT64 size) {
    ComPtr<ICoreWebView2_2> view;
    ComPtr<ICoreWebView2Environment> environment;
    if (!browser
            || FAILED(browser->QueryInterface(IID_PPV_ARGS(&view)))
            || FAILED(view->get_Environment(&environment))) {
        return E_FAIL;
    }
    BrowserContainer* scope = GetBrowserProfile().ForEnvironment(environment.Get());
    if (!scope) {
        return E_ACCESSDENIED;
    }
    DownloadRecord record;
    record.profile = scope->id;
    record.address = address;
    record.path = path;
    record.received = size;
    record.total = record.received;
    record.state = COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED;
    return GetDownloadsForm().AddCompleted(record);
}
