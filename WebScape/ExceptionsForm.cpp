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

#include "ExceptionsForm.h"
#include "Localization.h"
#include "NetworkLog.h"
#include "BrowserProfile.h"
#include "NetworkRules.h"
#include "BrowserDialogs.h"
#include "SystemDialogTemplate.h"
#include "WebScape.h"
#include "TabControl.h"
#include "SettingsStorage.h"
#include "resource.h"
#include <commctrl.h>
#include <algorithm>

static constexpr int BLOCKED_PAGE = 0;
static constexpr int ALLOWED_PAGE = 1;
static constexpr UINT UPDATE_EXCEPTION_LAYOUT = WM_APP + 77;
static constexpr int MAX_EXCEPTION_LENGTH = 255;

/// Adds a column and caption to the network exceptions list.
static bool InsertColumn(HWND list, int index, const wchar_t* caption, int width, int format = LVCFMT_LEFT) {
    LVCOLUMNW column = {};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    column.fmt = format;
    column.pszText = const_cast<PWSTR>(caption);
    column.cx = width;
    return ListView_InsertColumn(list, index, &column) >= 0;
}

/// Adds an allowed domain to the native list.
static int InsertDomain(HWND list, const std::wstring& domain) {
    LVITEMW item = {};
    item.mask = LVIF_TEXT;
    item.iItem = ListView_GetItemCount(list);
    item.pszText = const_cast<PWSTR>(domain.c_str());
    return ListView_InsertItem(list, &item);
}

/// Places a network exceptions control within its tab page.
static void PositionExceptionControl(HWND control, int x, int y, int width, int height) {
    SetWindowPos(control, HWND_TOP, x, y, std::max(width, 0), std::max(height, 0), SWP_NOACTIVATE);
}

/// Shows or activates the network exceptions window.
void ExceptionsForm::Show(HWND browser, HINSTANCE instance, const std::wstring& domain) {
    if (window) {
        SetSite(domain);
        placement.BringToFront();
        return;
    }
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_NETWORK_EXCEPTIONS, browser);
    if (!definition) {
        MessageBoxW(browser, T(TXT_THE_NETWORK_EXCEPTIONS_WINDOW_COULD_NOT_BE_LOADED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    site = domain;
    browserWindow = browser;
    HWND created = CreateDialogIndirectParamW(instance, definition, nullptr, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (!created || !window) {
        browserWindow = nullptr;
        MessageBoxW(browser, T(TXT_THE_NETWORK_EXCEPTIONS_WINDOW_COULD_NOT_BE_CREATED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!AttachWindowPlacement(placement, window, "NetworkExceptionsForm")) {
        Close();
        MessageBoxW(browser, T(TXT_THE_NETWORK_EXCEPTIONS_WINDOW_POSITION_COULD_NOT_BE), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    ApplyBrowserWindowIcons(window);
    placement.Show();
}

/// Closes the network exceptions window and releases its resources.
void ExceptionsForm::Close() const {
    if (window) {
        DestroyWindow(window);
    }
}

/// Returns the native handle of the network exceptions window.
HWND ExceptionsForm::GetWindow() const {
    return window;
}

/// Routes applicable input to the network exceptions dialog.
bool ExceptionsForm::Translate(MSG& message) const {
    return window && GetAncestor(message.hwnd, GA_ROOT) == window && IsDialogMessageW(window, &message);
}

/// Updates the site whose requests and exceptions the window displays.
void ExceptionsForm::SetSite(const std::wstring& domain) {
    if (window && site != domain) {
        site = domain;
        Refresh();
    }
}

/// Initializes the native tabs, lists and buttons.
bool ExceptionsForm::Initialize() {
    RefreshButtonCaptions();
    tabs = GetDlgItem(window, IDC_NETWORK_EXCEPTIONS_TABS);
    blocked = GetDlgItem(window, IDC_NETWORK_BLOCKED_REQUESTS);
    allowed = GetDlgItem(window, IDC_NETWORK_ALLOWED_DOMAINS);
    status = GetDlgItem(window, IDC_NETWORK_EXCEPTIONS_STATUS);
    if (!tabs || !blocked || !allowed || !status || !InstallBorderlessTabHandler(tabs)) {
        return false;
    }
    TCITEMW tab = {};
    tab.mask = TCIF_TEXT;
    tab.pszText = const_cast<PWSTR>(T(TXT_BLOCKED_REQUESTS));
    if (TabCtrl_InsertItem(tabs, BLOCKED_PAGE, &tab) < 0) {
        return false;
    }
    tab.pszText = const_cast<PWSTR>(T(TXT_ALLOWED_DOMAINS));
    if (TabCtrl_InsertItem(tabs, ALLOWED_PAGE, &tab) < 0) {
        return false;
    }
    ListView_SetExtendedListViewStyle(blocked, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    ListView_SetExtendedListViewStyle(allowed, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    UINT dpi = GetSystemDialogDpi(window);
    if (!InsertColumn(blocked, 0, T(TXT_DOMAIN_DOMENA), MulDiv(145, dpi, USER_DEFAULT_SCREEN_DPI))
            || !InsertColumn(blocked, 1, T(TXT_REQUEST_URL), MulDiv(400, dpi, USER_DEFAULT_SCREEN_DPI))
            || !InsertColumn(blocked, 2, T(TXT_BLOCKED_BY), MulDiv(145, dpi, USER_DEFAULT_SCREEN_DPI))
            || !InsertColumn(blocked, 3, T(TXT_REQUEST_COUNT), MulDiv(66, dpi, USER_DEFAULT_SCREEN_DPI),
                LVCFMT_RIGHT)
            || !InsertColumn(allowed, 0, T(TXT_DOMAIN_DOMENA), MulDiv(360, dpi, USER_DEFAULT_SCREEN_DPI))) {
        return false;
    }
    RestoreFormTab(tabs, L"NetworkExceptionsFormTab");
    WatchBlockedRequests(window);
    Refresh();
    SelectPage();
    Layout();
    return true;
}

/// Sizes the tabs, lists and footer for the current window.
void ExceptionsForm::Layout() const {
    if (!status || !tabs) {
        return;
    }
    RECT client = {};
    RECT statusBounds = {};
    GetClientRect(window, &client);
    SendMessageW(status, WM_SIZE, 0, 0);
    GetWindowRect(status, &statusBounds);
    int bottom = std::max(0L, client.bottom - statusBounds.bottom + statusBounds.top);
    SetWindowPos(tabs, nullptr, 0, 0, client.right, bottom, SWP_NOZORDER | SWP_NOACTIVATE);
    RECT page = GetTabContentRect(tabs);
    RECT units = { 8, 4, 4, 0 };
    MapDialogRect(window, &units);
    const int commands[] = {
        IDC_NETWORK_ALLOW_DOMAINS,
        IDC_NETWORK_ADD_DOMAIN,
        IDC_NETWORK_EDIT_DOMAIN,
        IDC_NETWORK_REVOKE_DOMAINS
    };
    SIZE button = {};
    for (int id : commands) {
        SIZE preferred = DialogButtonSize(GetDlgItem(window, id), IDD_NETWORK_EXCEPTIONS);
        button.cx = std::max(button.cx, preferred.cx);
        button.cy = std::max(button.cy, preferred.cy);
    }
    int buttonY = std::max(page.top, page.bottom - units.top - button.cy);
    int listHeight = buttonY - units.top - page.top;
    PositionExceptionControl(blocked, page.left, page.top, page.right - page.left, listHeight);
    PositionExceptionControl(allowed, page.left, page.top, page.right - page.left, listHeight);
    int buttonX = std::max(units.left, page.right - units.left - button.cx);
    HWND allow = GetDlgItem(window, IDC_NETWORK_ALLOW_DOMAINS);
    HWND revoke = GetDlgItem(window, IDC_NETWORK_REVOKE_DOMAINS);
    HWND edit = GetDlgItem(window, IDC_NETWORK_EDIT_DOMAIN);
    HWND add = GetDlgItem(window, IDC_NETWORK_ADD_DOMAIN);
    PositionExceptionControl(allow, buttonX, buttonY, button.cx, button.cy);
    PositionExceptionControl(revoke, buttonX, buttonY, button.cx, button.cy);
    buttonX -= units.right + button.cx;
    PositionExceptionControl(edit, buttonX, buttonY, button.cx, button.cy);
    buttonX -= units.right + button.cx;
    PositionExceptionControl(add, buttonX, buttonY, button.cx, button.cy);
    AlignControlBaseline(edit, revoke);
    AlignControlBaseline(add, revoke);
}

/// Selects the network exceptions tab and displays its controls.
void ExceptionsForm::SelectPage() const {
    bool showBlocked = TabCtrl_GetCurSel(tabs) == BLOCKED_PAGE;
    ShowWindow(blocked, showBlocked ? SW_SHOWNA : SW_HIDE);
    ShowWindow(allowed, showBlocked ? SW_HIDE : SW_SHOWNA);
    ShowWindow(GetDlgItem(window, IDC_NETWORK_ALLOW_DOMAINS), showBlocked ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_NETWORK_REVOKE_DOMAINS), showBlocked ? SW_HIDE : SW_SHOWNA);
    ShowWindow(GetDlgItem(window, IDC_NETWORK_EDIT_DOMAIN), showBlocked ? SW_HIDE : SW_SHOWNA);
    ShowWindow(GetDlgItem(window, IDC_NETWORK_ADD_DOMAIN), showBlocked ? SW_HIDE : SW_SHOWNA);
}

/// Updates the available actions for the current tab and selection.
void ExceptionsForm::UpdateActions() const {
    EnableWindow(GetDlgItem(window, IDC_NETWORK_ALLOW_DOMAINS), ListView_GetSelectedCount(blocked) != 0);
    UINT selected = ListView_GetSelectedCount(allowed);
    EnableWindow(GetDlgItem(window, IDC_NETWORK_REVOKE_DOMAINS), selected != 0);
    EnableWindow(GetDlgItem(window, IDC_NETWORK_EDIT_DOMAIN), selected == 1);
}

/// Updates the window caption for the site being edited.
void ExceptionsForm::UpdateTitle() {
    std::wstring caption = FormatWindowTitle(TXT_NETWORK_EXCEPTIONS);
    if (!site.empty()) {
        caption += L" — " + site;
    }
    SetWindowTextW(window, caption.c_str());
}

/// Applies the current language to the network exception commands.
void ExceptionsForm::RefreshButtonCaptions() const {
    SetDlgItemTextW(window, IDC_NETWORK_ALLOW_DOMAINS, T(TXT_ALLOW_SELECTED_DOMAINS));
    std::wstring add = std::wstring(T(TXT_ADD)) + L" *";
    SetDlgItemTextW(window, IDC_NETWORK_ADD_DOMAIN, add.c_str());
    SetDlgItemTextW(window, IDC_NETWORK_EDIT_DOMAIN, T(TXT_EDIT));
    SetDlgItemTextW(window, IDC_NETWORK_REVOKE_DOMAINS, T(TXT_REMOVE_EXCEPTION));
}

/// Localizes the tabs, columns and buttons.
void ExceptionsForm::RefreshLanguage() {
    if (!window) {
        return;
    }
    UpdateTitle();
    TCITEMW tab = {};
    tab.mask = TCIF_TEXT;
    tab.pszText = const_cast<PWSTR>(T(TXT_BLOCKED_REQUESTS));
    TabCtrl_SetItem(tabs, BLOCKED_PAGE, &tab);
    tab.pszText = const_cast<PWSTR>(T(TXT_ALLOWED_DOMAINS));
    TabCtrl_SetItem(tabs, ALLOWED_PAGE, &tab);
    const TextId captions[] = { TXT_DOMAIN_DOMENA, TXT_REQUEST_URL, TXT_BLOCKED_BY, TXT_REQUEST_COUNT };
    LVCOLUMNW column = {};
    column.mask = LVCF_TEXT;
    for (int index = 0; index < ARRAYSIZE(captions); ++index) {
        column.pszText = const_cast<PWSTR>(T(captions[index]));
        ListView_SetColumn(blocked, index, &column);
    }
    column.pszText = const_cast<PWSTR>(T(TXT_DOMAIN_DOMENA));
    ListView_SetColumn(allowed, 0, &column);
    RefreshButtonCaptions();
    Layout();
}

/// Reloads the saved exceptions and blocked requests for the current site.
void ExceptionsForm::Refresh() {
    if (!window) {
        return;
    }
    UpdateTitle();
    ListView_SetItemCountEx(blocked, 0, 0);
    ListView_CancelEditLabel(allowed);
    SendMessageW(status, SB_SETTEXTW, 0, 0);
    ListView_DeleteAllItems(allowed);
    readRequests = 0;
    visibleRequests.clear();
    const BrowserProfile& profile = GetBrowserProfile();
    std::set<std::wstring> domains = AllowedNetworkExceptions(profile.networkExceptions, site);
    bool canAdd = !domains.contains(L"*") && !RegistrableDomain(site).empty();
    EnableWindow(GetDlgItem(window, IDC_NETWORK_ADD_DOMAIN), canAdd);
    for (const std::wstring& domain : domains) {
        InsertDomain(allowed, domain);
    }
    RefreshBlocked();
    UpdateActions();
}

/// Adds newly observed blocked requests to the displayed list.
void ExceptionsForm::RefreshBlocked() {
    const std::vector<BlockedRequest>& requests = BlockedRequestsForSite(site);
    const BrowserProfile& profile = GetBrowserProfile();
    std::set<std::wstring> domains = AllowedNetworkExceptions(profile.networkExceptions, site);
    size_t previous = visibleRequests.size();
    while (readRequests < requests.size()) {
        const BlockedRequest& request = requests[readRequests];
        if (!NetworkExceptionMatches(request.domain, domains)) {
            visibleRequests.push_back(readRequests);
        }
        ++readRequests;
    }
    int count = static_cast<int>(visibleRequests.size());
    if (previous != visibleRequests.size()) {
        ListView_SetItemCountEx(blocked, count, LVSICF_NOINVALIDATEALL);
        ListView_EnsureVisible(blocked, count - 1, FALSE);
    }
    if (count && IsWindowVisible(blocked)) {
        int first = ListView_GetTopIndex(blocked);
        int last = std::min(count - 1, first + ListView_GetCountPerPage(blocked));
        ListView_RedrawItems(blocked, first, last);
    }
}

/// Supplies the text requested by the virtual blocked requests list.
void ExceptionsForm::DisplayBlocked(LVITEMW& item) const {
    if (!(item.mask & LVIF_TEXT)
            || !item.pszText
            || item.cchTextMax <= 0
            || item.iItem < 0
            || static_cast<size_t>(item.iItem) >= visibleRequests.size()) {
        return;
    }
    const BlockedRequest& request = BlockedRequestsForSite(site)[visibleRequests[item.iItem]];
    const std::wstring* value = &request.domain;
    std::wstring count;
    switch (item.iSubItem) {
        case 1:
            value = &request.address;
            break;
        case 2:
            value = &request.layer;
            break;
        case 3:
            count = std::to_wstring(request.count);
            value = &count;
            break;
    }
    wcsncpy_s(item.pszText, item.cchTextMax, value->c_str(), _TRUNCATE);
}

/// Saves the staged changes to the network exceptions for this site.
void ExceptionsForm::Apply(bool allow) {
    HWND list = allow ? blocked : allowed;
    std::set<std::wstring> domains;
    for (int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
            row >= 0;
            row = ListView_GetNextItem(list, row, LVNI_SELECTED)) {
        if (allow) {
            const BlockedRequest& request = BlockedRequestsForSite(site)[visibleRequests[row]];
            domains.insert(request.domain);
        } else {
            wchar_t domain[MAX_EXCEPTION_LENGTH + 1] = {};
            ListView_GetItemText(list, row, 0, domain, ARRAYSIZE(domain));
            if (*domain) {
                domains.insert(domain);
            }
        }
    }
    if (site.empty() || domains.empty()) {
        return;
    }
    const std::set<std::wstring> empty;
    const std::set<std::wstring>& add = allow ? domains : empty;
    const std::set<std::wstring>& remove = allow ? empty : domains;
    if (!GetBrowserProfile().UpdateNetworkExceptions(site, add, remove)) {
        MessageBoxW(window, T(TXT_NETWORK_EXCEPTIONS_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    SendMessageW(browserWindow, NETWORK_EXCEPTIONS_CHANGED, 0, 0);
}

/// Starts editing the domain selected in the exceptions list.
void ExceptionsForm::EditSelectedDomain() const {
    if (ListView_GetSelectedCount(allowed) == 1) {
        int row = ListView_GetNextItem(allowed, -1, LVNI_SELECTED);
        SetFocus(allowed);
        ListView_EditLabel(allowed, row);
    }
}

/// Validates and stages the edited domain.
void ExceptionsForm::ApplyEditedDomain(int row, const wchar_t* text) {
    if (!text || site.empty()) {
        return;
    }
    wchar_t current[MAX_EXCEPTION_LENGTH + 1] = {};
    if (row >= 0) {
        ListView_GetItemText(allowed, row, 0, current, ARRAYSIZE(current));
        if (!*current) {
            return;
        }
    }
    std::wstring replacement = CanonicalNetworkException(text);
    if (replacement.empty()) {
        SendMessageW(status, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(T(TXT_ENTER_A_VALID_DOMAIN)));
        return;
    }
    if (replacement == current) {
        return;
    }
    const std::set<std::wstring> add = { replacement };
    std::set<std::wstring> remove;
    if (*current) {
        remove.insert(current);
    }
    if (!GetBrowserProfile().UpdateNetworkExceptions(site, add, remove)) {
        SendMessageW(status, SB_SETTEXTW, 0,
            reinterpret_cast<LPARAM>(T(TXT_THE_NETWORK_EXCEPTION_COULD_NOT_BE_SAVED)));
        return;
    }
    PostMessageW(browserWindow, NETWORK_EXCEPTIONS_CHANGED, 0, 0);
}

/// Connects the native dialog procedure to its form instance.
INT_PTR CALLBACK ExceptionsForm::DialogProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    ExceptionsForm* form = reinterpret_cast<ExceptionsForm*>(GetWindowLongPtrW(handle, DWLP_USER));
    if (message == WM_INITDIALOG) {
        form = reinterpret_cast<ExceptionsForm*>(lParam);
        form->window = handle;
        SetWindowLongPtrW(handle, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        if (!form->Initialize()) {
            form->Close();
        }
        return TRUE;
    }
    if (!form) {
        return FALSE;
    }
    return form->HandleMessage(message, wParam, lParam);
}

/// Handles tab changes and the list-view notifications for exceptions.
INT_PTR ExceptionsForm::HandleNotification(LPARAM data) {
    const NMHDR& notification = *reinterpret_cast<const NMHDR*>(data);
    if (notification.hwndFrom == tabs && notification.code == TCN_SELCHANGE) {
        SelectPage();
        SaveFormTab(tabs, L"NetworkExceptionsFormTab");
        return TRUE;
    }
    if (notification.hwndFrom == blocked && notification.code == LVN_GETDISPINFOW) {
        DisplayBlocked(reinterpret_cast<NMLVDISPINFOW*>(data)->item);
        return TRUE;
    }
    if (notification.hwndFrom == allowed) {
        if (notification.code == LVN_BEGINLABELEDITW) {
            HWND edit = ListView_GetEditControl(allowed);
            SendMessageW(edit, EM_SETLIMITTEXT, MAX_EXCEPTION_LENGTH, 0);
            UpdateEditLeftMargin(edit);
            if (!InstallBrowserEditHandler(edit)) {
                SendMessageW(status, SB_SETTEXTW, 0,
                    reinterpret_cast<LPARAM>(T(TXT_THE_DOMAIN_COULD_NOT_BE_EDITED)));
                SetWindowLongPtrW(window, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }
            SendMessageW(status, SB_SETTEXTW, 0, 0);
            return FALSE;
        }
        if (notification.code == LVN_ENDLABELEDITW) {
            const LVITEMW& item = reinterpret_cast<const NMLVDISPINFOW*>(data)->item;
            ApplyEditedDomain(item.iItem, item.pszText);
            SetWindowLongPtrW(window, DWLP_MSGRESULT, FALSE);
            return TRUE;
        }
        if (notification.code == LVN_KEYDOWN && reinterpret_cast<const NMLVKEYDOWN*>(data)->wVKey == VK_F2) {
            EditSelectedDomain();
            return TRUE;
        }
    }
    if ((notification.hwndFrom == blocked || notification.hwndFrom == allowed)
            && (notification.code == LVN_ITEMCHANGED || notification.code == LVN_ODSTATECHANGED)) {
        UpdateActions();
    }
    return FALSE;
}

/// Handles control commands and native notifications in the dialog.
INT_PTR ExceptionsForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleStatusContextMenu(status, message, wParam, lParam)) {
        SetWindowLongPtrW(window, DWLP_MSGRESULT, TRUE);
        return TRUE;
    }
    switch (message) {
        case WM_SIZE:
            Layout();
            return TRUE;
        case WM_DPICHANGED:
            PostMessageW(window, UPDATE_EXCEPTION_LAYOUT, 0, 0);
            return FALSE;
        case UPDATE_EXCEPTION_LAYOUT:
            ApplyBrowserWindowIcons(window);
            Layout();
            return TRUE;
        case WM_THEMECHANGED:
        case WM_SETTINGCHANGE:
            Layout();
            return FALSE;
        case WM_TIMER:
            if (wParam == BLOCKED_REQUESTS_TIMER) {
                FinishBlockedRequestsUpdate(window);
                RefreshBlocked();
                return TRUE;
            }
            break;
        case WM_NOTIFY:
            return HandleNotification(lParam);
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_NETWORK_ALLOW_DOMAINS:
                    Apply(true);
                    return TRUE;
                case IDC_NETWORK_REVOKE_DOMAINS:
                    Apply(false);
                    return TRUE;
                case IDC_NETWORK_ADD_DOMAIN:
                    ApplyEditedDomain(-1, L"*");
                    return TRUE;
                case IDC_NETWORK_EDIT_DOMAIN:
                    EditSelectedDomain();
                    return TRUE;
                case IDCANCEL:
                    Close();
                    return TRUE;
            }
            break;
        case WM_CLOSE:
            Close();
            return TRUE;
        case WM_NCDESTROY:
            UnwatchBlockedRequests(window);
            window = nullptr;
            browserWindow = nullptr;
            tabs = nullptr;
            blocked = nullptr;
            allowed = nullptr;
            status = nullptr;
            break;
    }
    return FALSE;
}
