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

#include "PreferencesForm.h"
#include "BrowserDialogs.h"
#include "BrowserPresets.h"
#include "DownloadsForm.h"
#include "BrowserRegistration.h"
#include "Localization.h"
#include "NetworkRules.h"
#include "SystemDialogTemplate.h"
#include "TabControl.h"
#include "WebScape.h"
#include "SettingsStorage.h"
#include "resource.h"
#include <commctrl.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <algorithm>
#include <memory>

struct BrowserRegistrationCheck {
    HWND window = nullptr;
    UINT_PTR revision = 0;
    std::wstring iconLibrary;
};

struct PreferencesPageInfo {
    int resource;
    TextId title;
};

struct HistoryControl {
    int label;
    int button;
    TextId text;
};

struct ProxyProtocolInfo {
    ProxyProtocol protocol;
    TextId title;
};

static constexpr PreferencesPageInfo PreferencesPages[] = {
    { IDD_PREFERENCES_GENERAL, TXT_GENERAL_TAB },
    { IDD_PREFERENCES_PROXY, TXT_PROXY_SETTINGS_TAB },
    { IDD_EXTENSIONS, TXT_EXTENSIONS_AND_DOMAIN_EXCEPTIONS },
    { IDD_DOMAIN_GROUPS, TXT_DOMAIN_GROUPS_TAB },
    { IDD_PREFERENCES_HISTORY, TXT_HISTORY_TAB }
};

static constexpr UINT ClearDataMetricsMessage = WM_APP + 105;
static constexpr TextId ClearDataCancel = TXT_CANCEL_ZRUSIT;
static constexpr HistoryControl HistoryControls[] = {
    { IDC_ADDRESS_HISTORY_LABEL, IDC_CLEAR_ADDRESS_HISTORY, TXT_ADDRESS_HISTORY },
    { IDC_SEARCH_HISTORY_LABEL, IDC_CLEAR_SEARCH_HISTORY, TXT_SEARCH_HISTORY },
    { IDC_DOWNLOAD_HISTORY_LABEL, IDC_CLEAR_DOWNLOAD_HISTORY, TXT_DOWNLOAD_HISTORY },
    { IDC_BROWSING_HISTORY_LABEL, IDC_CLEAR_BROWSING_HISTORY, TXT_BROWSING_HISTORY },
    { IDC_BROWSER_CACHE_LABEL, IDC_CLEAR_BROWSER_CACHE, TXT_BROWSER_CACHE },
    { IDC_COOKIES_LABEL, IDC_CLEAR_COOKIES, TXT_COOKIES },
    { IDC_FORM_AUTOFILL_LABEL, IDC_CLEAR_FORM_AUTOFILL, TXT_FORM_AUTOFILL_HISTORY }
};

static constexpr ProxyProtocolInfo ProxyProtocols[] = {
    { ProxyProtocol::Http, TXT_HTTP },
    { ProxyProtocol::Https, TXT_HTTPS },
    { ProxyProtocol::Socks4, TXT_SOCKS_4 },
    { ProxyProtocol::Socks5, TXT_SOCKS_5 }
};

static constexpr UINT PreferencesMetricsMessage = WM_APP + 36;
static constexpr UINT PreferencesActionsMessage = WM_APP + 92;
static constexpr UINT BrowserRegistrationFinishedMessage = WM_APP + 100;
static constexpr UINT BrowserRegistrationCheckedMessage = WM_APP + 104;
static constexpr int PreferencesFooter[] = { IDOK, IDCANCEL, IDC_PREFERENCES_APPLY };
static const int ProxyModeControls[] = {
    IDC_PROXY_SYSTEM,
    IDC_PROXY_DIRECT,
    IDC_PROXY_MANUAL,
    IDC_PROXY_AUTOMATIC,
    IDC_PROXY_AUTO_DETECT
};

static constexpr TextId RefererOptions[] = {
    TXT_REFERER_NORMAL,
    TXT_REFERER_NEVER,
    TXT_REFERER_SAME_DOMAIN,
    TXT_REFERER_TARGET_ROOT
};

static const int ProxyEdits[] = {
    IDC_PROXY_HOST,
    IDC_PROXY_PORT,
    IDC_PROXY_URL,
    IDC_PROXY_BYPASS,
    IDC_PROXY_RULES
};

static const int ProxyLabels[] = {
    IDC_PROXY_HOST_LABEL,
    IDC_PROXY_PORT_LABEL,
    IDC_PROXY_PROTOCOL_LABEL,
    IDC_PROXY_URL_LABEL,
    IDC_PROXY_BYPASS_LABEL,
    IDC_PROXY_RULES_LABEL
};

static const int GroupButtons[] = {
    IDC_GROUP_ADD,
    IDC_GROUP_RENAME,
    IDC_GROUP_REMOVE,
    IDC_GROUP_DOMAIN_ADD,
    IDC_GROUP_DOMAIN_REMOVE
};

struct ExtensionOption {
    int control;
    bool BrowserSettings::* value;
    ExtensionState ExtensionRule::* overrideValue;
    int general;
};

static constexpr ExtensionOption ExtensionControls[] = {
    { IDC_EXTENSION_UBLOCK, &BrowserSettings::blockContent, &ExtensionRule::ublock, 0 },
    { IDC_EXTENSION_PERSONAL, &BrowserSettings::customFiltersEnabled, &ExtensionRule::personal, 0 },
    { IDC_EXTENSION_ENHANCER, &BrowserSettings::enhancerEnabled, &ExtensionRule::enhancer, 0 },
    { IDC_EXTENSION_SHORTS, &BrowserSettings::shortsEnabled, &ExtensionRule::shorts, 0 },
    { IDC_EXTENSION_SEARCHLINKFIX, &BrowserSettings::searchLinkFixEnabled, &ExtensionRule::searchLinkFix, 0 },
    { IDC_SITE_JAVASCRIPT, &BrowserSettings::javaScript, &ExtensionRule::javaScript, IDC_ENABLE_JAVASCRIPT },
    { IDC_SITE_COOKIES, &BrowserSettings::cookies, &ExtensionRule::cookies, IDC_ENABLE_COOKIES },
    { IDC_SITE_TEXT_ONLY, &BrowserSettings::textOnly, &ExtensionRule::textOnly, IDC_TEXT_ONLY }
};

static constexpr TextId ExtensionColumns[] = {
    TXT_DOMAIN_DOMENA,
    TXT_UBLOCK,
    TXT_PERSONAL_LIST,
    TXT_ENHANCER,
    TXT_SHORTS,
    TXT_SEARCH_LINK_FIX,
    TXT_ENABLE_JAVASCRIPT,
    TXT_ENABLE_COOKIES,
    TXT_TEXT_ONLY
};

static_assert(ARRAYSIZE(ExtensionColumns) == ARRAYSIZE(ExtensionControls) + 1);

static bool InitializeProxyPage(HWND page, const ProxySettings& settings);
static void SetProxyPage(HWND page, const ProxySettings& settings);
static void RefreshProxyLanguage(HWND proxy);
static void LayoutProxyPage(HWND proxy);
static void UpdateProxyControls(HWND page);
static void ReadProxyPage(HWND proxy, ProxySettings& updated);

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
    HGLOBAL loaded = resource == nullptr ? nullptr : LoadResource(hInstance, resource);
    const WORD* definition = loaded == nullptr ? nullptr : static_cast<const WORD*>(LockResource(loaded));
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
static SIZE DialogButtonSize(HWND button, int resourceId) {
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

/// Returns the selected cleanup commands only after the user confirms the dialog.
bool ClearDataForm::Show(HWND owner, DWORD& selection, std::vector<int>& controls, bool hasProfile) {
    checked = selection;
    profileAvailable = hasProfile;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_CLEAR_DATA, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    INT_PTR result = DialogBoxIndirectParamW(instance, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (result == -1) {
        MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
    if (result != IDOK) {
        return false;
    }
    selection = checked;
    controls = std::move(selected);
    return true;
}

/// Fits both localized buttons to the available space and aligns their text.
void ClearDataForm::Layout(HWND window) {
    HWND accept = GetDlgItem(window, IDOK);
    HWND cancel = GetDlgItem(window, IDCANCEL);
    SIZE first = DialogButtonSize(accept, IDD_CLEAR_DATA);
    SIZE second = DialogButtonSize(cancel, IDD_CLEAR_DATA);
    LONG width = std::max(first.cx, second.cx);
    RECT bounds = ControlRect(accept, window);
    RECT gap = { 0, 0, 5, 0 };
    MapDialogRect(window, &gap);
    LONG right = ControlRect(GetDlgItem(window, IDC_CLEAR_ADDRESS_HISTORY), window).right;
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    SetWindowPos(accept, nullptr, right - 2 * width - gap.right, bounds.top, width, first.cy, flags);
    SetWindowPos(cancel, nullptr, right - width, bounds.top, width, first.cy, flags);
    AlignControlBaseline(cancel, accept);
}

/// Restores the saved checkboxes using the same categories as the History page.
void ClearDataForm::Initialize(HWND window) const {
    ApplyBrowserWindowIcons(window);
    SetWindowTextW(window, T(TXT_CLEAR_ALL_CONTAINERS));
    SetDlgItemTextW(window, IDOK, T(TXT_DELETE_DATA));
    SetDlgItemTextW(window, IDCANCEL, T(ClearDataCancel));
    DWORD bit = 1;
    for (const HistoryControl& row : HistoryControls) {
        std::wstring caption = T(row.text);
        while (!caption.empty() && (caption.back() == L':' || caption.back() == L' ')) {
            caption.pop_back();
        }
        SetDlgItemTextW(window, row.button, caption.c_str());
        CheckDlgButton(window, row.button, checked & bit ? BST_CHECKED : BST_UNCHECKED);
        bool enabled = profileAvailable || row.button == IDC_CLEAR_DOWNLOAD_HISTORY;
        EnableWindow(GetDlgItem(window, row.button), enabled);
        bit <<= 1;
    }
    Layout(window);
    CenterBrowserDialog(window);
}

/// Keeps Delete unavailable until at least one enabled category is selected.
void ClearDataForm::ReadSelection(HWND window) {
    selected.clear();
    checked = 0;
    DWORD bit = 1;
    for (const HistoryControl& row : HistoryControls) {
        if (IsDlgButtonChecked(window, row.button) == BST_CHECKED) {
            checked |= bit;
            if (IsWindowEnabled(GetDlgItem(window, row.button))) {
                selected.push_back(row.button);
            }
        }
        bit <<= 1;
    }
    EnableWindow(GetDlgItem(window, IDOK), !selected.empty());
}

/// Handles confirmation, cancellation and changes to the cleanup selection.
INT_PTR CALLBACK ClearDataForm::DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    ClearDataForm* form = reinterpret_cast<ClearDataForm*>(GetWindowLongPtrW(window, DWLP_USER));
    if (message == WM_INITDIALOG) {
        form = reinterpret_cast<ClearDataForm*>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        form->Initialize(window);
        form->ReadSelection(window);
        return TRUE;
    }
    if (!form) {
        return FALSE;
    }
    if (message == WM_COMMAND) {
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(window, IDCANCEL);
            return TRUE;
        }
        if (LOWORD(wParam) == IDOK) {
            if (!form->selected.empty()) {
                EndDialog(window, IDOK);
            }
            return TRUE;
        }
        if (HIWORD(wParam) == BN_CLICKED) {
            form->ReadSelection(window);
            return TRUE;
        }
    }
    if (message == WM_DPICHANGED) {
        PostMessageW(window, ClearDataMetricsMessage, 0, 0);
    } else if (message == WM_THEMECHANGED || message == WM_SETFONT || message == ClearDataMetricsMessage) {
        Layout(window);
    }
    return FALSE;
}

/// Applies the active Preferences font to a child control.
static BOOL CALLBACK SetPreferencesFont(HWND control, LPARAM font) {
    SendMessageW(control, WM_SETFONT, static_cast<WPARAM>(font), TRUE);
    return TRUE;
}

/// Closes the modeless Preferences window during destruction.
PreferencesForm::~PreferencesForm() {
    Close(false);
}

/// Opens or activates the modeless preferences window for the browser.
HWND PreferencesForm::Show(HWND owner, HINSTANCE instance, BrowserContainer& scope, bool proxyPage) {
    if (window && browserWindow != owner && !Close()) {
        return window;
    }
    if (window) {
        SelectContainer(scope);
        if (proxyPage) {
            SelectPage(ProxyPage);
        }
        placement.BringToFront();
        if (pages[GeneralPage] && !registrationPending) {
            CheckBrowserRegistration();
        }
        if (!IsWindowEnabled(window)) {
            SetForegroundWindow(GetLastActivePopup(window));
        }
        return window;
    }
    settings = GetBrowserSettings();
    container = &scope;
    proxies.clear();
    static_cast<ProxySettings&>(settings) = scope.proxy;
    original = settings;
    originalXml = GetSettingsStorage().UsesXml();
    browserWindow = owner;
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_PREFERENCES, owner);
    if (!definition) {
        return nullptr;
    }
    HWND created = CreateDialogIndirectParamW(instance, definition, nullptr, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (!created || !window) {
        return nullptr;
    }
    if (proxyPage) {
        SelectPage(ProxyPage);
    }
    placement.Show();
    if (pages[GeneralPage]) {
        CheckBrowserRegistration();
    }
    return window;
}

/// Closes preferences after resolving unsaved changes and registration state.
bool PreferencesForm::Close(bool confirm) {
    if (!window) {
        return true;
    }
    if (confirm) {
        if (!IsWindowEnabled(window)) {
            SetForegroundWindow(GetLastActivePopup(window));
            return false;
        }
        if (HasChanges()) {
            std::wstring title = FormatWindowTitle(TXT_PREFERENCES_TITLE);
            int response = MessageBoxW(window, T(TXT_UNSAVED_SETTINGS_PROMPT), title.c_str(),
                MB_YESNOCANCEL | MB_ICONWARNING);
            if (response == IDYES) {
                if (!Save()) {
                    return false;
                }
            } else if (response != IDNO) {
                return false;
            }
        }
    }
    return DestroyWindow(window) != FALSE;
}

/// Returns the browser window that opened preferences.
HWND PreferencesForm::Owner() const {
    if (window) {
        return browserWindow;
    }
    return nullptr;
}

/// Routes tab navigation and other input to Preferences and its child pages.
bool PreferencesForm::Translate(MSG& message) {
    if (!window) {
        return false;
    }
    if (message.message == WM_MOUSEWHEEL
            && ScrollTabHeaders(window, tabs, message.wParam, message.lParam)) {
        return true;
    }
    if (GetAncestor(message.hwnd, GA_ROOT) != window) {
        return false;
    }
    if (message.message == WM_KEYDOWN
            && message.wParam == VK_TAB
            && GetKeyState(VK_CONTROL) < 0) {
        bool backwards = GetKeyState(VK_SHIFT) < 0;
        int selected = (TabCtrl_GetCurSel(tabs) + (backwards ? PageCount - 1 : 1)) % PageCount;
        if (SelectPage(selected)) {
            SendMessageW(window, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
            SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(tabs), TRUE);
        }
        return true;
    }
    if (message.message == WM_KEYDOWN && message.wParam == VK_F9) {
        SendMessageW(window, WM_HELP, 0, 0);
        return true;
    }
    return TranslateExtensionMessage(message) || IsDialogMessageW(window, &message);
}

/// Initializes tabs, shared placement and the settings snapshot.
bool PreferencesForm::Initialize(HINSTANCE instance) {
    ApplyInformationFormIcons(window, instance, PreferencesIconIndex);
    tabs = GetDlgItem(window, IDC_PREFERENCES_TABS);
    if (!CreateTabs()) {
        return false;
    }
    RefreshWindowLanguage();
    Layout();
    if (!RestorePage()) {
        return false;
    }
    initialized = true;
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(false);
    placement.SetUseWindowsDefaultSize(false);
    placement.SetDisableSaveSize(true);
    placement.SetDisableSaveWindowState(true);
    const PersistWindowStateData& saved = placement.GetState();
    bool defaultPosition = saved.x == CW_USEDEFAULT || saved.y == CW_USEDEFAULT;
    if (defaultPosition && !PositionInformationWindowByWindowsDefault(window)
            || !AttachWindowPlacement(placement, window, "PreferencesForm")) {
        OutputDebugStringW(PRODUCT_NAME L": initializing Preferences window placement failed.\n");
        return false;
    }
    return true;
}

/// Adds the tab captions without constructing the pages behind them.
bool PreferencesForm::CreateTabs() {
    static_assert(ARRAYSIZE(PreferencesPages) == PageCount);
    controls.clear();
    editingExtension = 0;
    for (int index = 0; index < PageCount; ++index) {
        pages[index] = nullptr;
        TCITEMW item = {};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<PWSTR>(T(PreferencesPages[index].title));
        if (SendMessageW(tabs, TCM_INSERTITEMW, index, reinterpret_cast<LPARAM>(&item)) == -1) {
            return false;
        }
    }
    SetWindowPos(tabs, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return true;
}

/// Creates a page on first use and finishes its layout before it becomes visible.
HWND PreferencesForm::CreatePage(int index) {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
    int resource = PreferencesPages[index].resource;
    HFONT dialogFont = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, resource, window, dialogFont);
    if (!definition) {
        return nullptr;
    }
    HHOOK inputCreation = SetWindowsHookExW(WH_CBT, ComboEditCreationProc, nullptr, GetCurrentThreadId());
    HWND page = nullptr;
    if (inputCreation) {
        page = CreateDialogIndirectParamW(instance, definition, window, PageProcedure,
            reinterpret_cast<LPARAM>(window));
        if (!UnhookWindowsHookEx(inputCreation)) {
            OutputDebugStringW(PRODUCT_NAME L": could not remove the preferences input hook.\n");
        }
    }
    HeapFree(GetProcessHeap(), 0, definition);
    if (!page) {
        return nullptr;
    }
    pages[index] = page;
    SetWindowLongPtrW(page, GWLP_ID, resource);
    if (!InitializePage(index)) {
        DestroyWindow(page);
        pages[index] = nullptr;
        return nullptr;
    }
    SetWindowPos(page, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    CapturePageLayout(page);
    LayoutPage(index);
    if (index == GroupsPage) {
        RefreshGroups(settings.domainGroups.empty() ? -1 : 0);
    }
    if (index == GeneralPage && initialized) {
        CheckBrowserRegistration();
    }
    return page;
}

/// Stores the page controls in dialog units for later DPI layout.
void PreferencesForm::CapturePageLayout(HWND page) {
    HFONT pageFont = reinterpret_cast<HFONT>(SendMessageW(page, WM_GETFONT, 0, 0));
    SIZE units = InformationDialogUnits(pageFont, 4, 8);
    if (units.cx == 0 || units.cy == 0) {
        OutputDebugStringW(PRODUCT_NAME L": measuring the Preferences page font failed.\n");
        return;
    }
    for (HWND control = GetWindow(page, GW_CHILD); control; control = GetWindow(control, GW_HWNDNEXT)) {
        RECT bounds = ControlRect(control, page);
        wchar_t className[32] = {};
        GetClassNameW(control, className, ARRAYSIZE(className));
        if (_wcsicmp(className, WC_COMBOBOXW) == 0 || _wcsicmp(className, WC_COMBOBOXEXW) == 0) {
            RECT dropdown = {};
            SendMessageW(control, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&dropdown));
            bounds.bottom = bounds.top + dropdown.bottom - dropdown.top;
        }
        RECT authored = {
            MulDiv(bounds.left, 4, units.cx),
            MulDiv(bounds.top, 8, units.cy),
            MulDiv(bounds.right - bounds.left, 4, units.cx),
            MulDiv(bounds.bottom - bounds.top, 8, units.cy)
        };
        controls.push_back(ControlLayout{ control, authored });
    }
}

/// Routes notifications and commands from the hosted preference pages.
INT_PTR CALLBACK PreferencesForm::PageProcedure(HWND target, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrW(target, DWLP_USER, lParam);
        BufferedPaintInit();
        EnableThemeDialogTexture(target, ETDT_ENABLETAB);
        return TRUE;
    }
    if (message == WM_NCDESTROY) {
        BufferedPaintUnInit();
    }
    if (message == WM_COMMAND && !IsWindowVisible(target)) {
        return FALSE;
    }
    if (message == WM_COMMAND || message == WM_NOTIFY || message == WM_HELP) {
        HWND parent = reinterpret_cast<HWND>(GetWindowLongPtrW(target, DWLP_USER));
        return SendMessageW(parent, message, wParam, lParam);
    }
    return FALSE;
}

/// Loads only the controls belonging to the requested page.
bool PreferencesForm::InitializePage(int index) {
    if (index == ProxyPage || index == HistoryPage) {
        RefreshContainers();
    }
    switch (index) {
        case GeneralPage:
            return InitializeGeneralPage();
        case ProxyPage:
            return InitializeProxyPage(pages[ProxyPage], settings);
        case ExtensionPage:
            return InitializeExtensionsPage();
        case GroupsPage:
            return InitializeGroupsPage();
        case HistoryPage:
            RefreshHistoryLanguage();
            SendDlgItemMessageW(pages[HistoryPage], IDC_HISTORY_MENU_SPIN, UDM_SETRANGE32, 1,
                HistoryForm::MenuMaximum);
            SendDlgItemMessageW(pages[HistoryPage], IDC_HISTORY_MENU_SPIN, UDM_SETPOS32, 0,
                settings.historyMenuLimit);
            CheckDlgButton(pages[HistoryPage], IDC_ENABLE_FORM_AUTOFILL,
                settings.formAutofill ? BST_CHECKED : BST_UNCHECKED);
            CheckDlgButton(pages[HistoryPage], IDC_ENABLE_AUTOCOMPLETE,
                settings.autoComplete ? BST_CHECKED : BST_UNCHECKED);
            return InstallBrowserEditHandler(GetDlgItem(pages[HistoryPage], IDC_HISTORY_MENU_LIMIT));
    }
    return false;
}

/// Sets up the general controls and the browser registration button.
bool PreferencesForm::InitializeGeneralPage() const {
    HWND page = pages[GeneralPage];
    if (!InstallBrowserHeaderSelection(page) || !InstallBrowserEditHandler(GetDlgItem(page, IDC_HOME_PAGE))) {
        return false;
    }
    RefreshGeneralLanguage();
    EnableWindow(GetDlgItem(page, IDC_REGISTER_BROWSER), FALSE);
    SendDlgItemMessageW(page, IDC_REGISTER_BROWSER, BCM_SETSHIELD, 0, TRUE);
    HWND language = GetDlgItem(page, IDC_INTERFACE_LANGUAGE);
    for (int index = 0; index < LANG_COUNT; ++index) {
        SendMessageW(language, CB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(LanguageName(static_cast<AppLanguage>(index))));
    }
    SendMessageW(language, CB_SETCURSEL, settings.language, 0);
    SetDlgItemTextW(page, IDC_HOME_PAGE, settings.homePage.c_str());
    HWND search = GetDlgItem(page, IDC_SEARCH_ENGINE);
    for (const SearchEngine& engine : GetSearchEngines()) {
        LRESULT index = SendMessageW(search, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(engine.name.c_str()));
        if (index < 0) {
            return false;
        }
    }
    if (SendMessageW(search, CB_SETCURSEL, SearchEngineIndex(settings.searchEngine), 0) == CB_ERR) {
        return false;
    }
    SetWindowPos(GetDlgItem(page, IDC_SEARCH_ENGINE_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetBrowserHeaderLabels(page);
    PopulateBrowserHeader(GetDlgItem(page, IDC_USER_AGENT), BrowserUserAgents, settings.userAgent);
    PopulateBrowserHeader(GetDlgItem(page, IDC_ACCEPT_LANGUAGE), BrowserAcceptLanguages,
        settings.acceptLanguage);
    PopulateBrowserHeader(GetDlgItem(page, IDC_ACCEPT), BrowserAcceptValues, settings.accept);
    HWND encoding = GetDlgItem(page, IDC_ACCEPT_ENCODING);
    for (const wchar_t* value : BrowserAcceptEncodings) {
        SendMessageW(encoding, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value));
    }
    SendMessageW(encoding, CB_SETCURSEL, static_cast<WPARAM>(settings.acceptEncoding), 0);
    SetWindowPos(GetDlgItem(page, IDC_ACCEPT_ENCODING_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    HWND referer = GetDlgItem(page, IDC_REFERER);
    for (TextId id : RefererOptions) {
        SendMessageW(referer, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(T(id)));
    }
    SendMessageW(referer, CB_SETCURSEL, static_cast<WPARAM>(settings.refererMode), 0);
    SetWindowPos(GetDlgItem(page, IDC_REFERER_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(GetDlgItem(page, IDC_USER_AGENT_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(GetDlgItem(page, IDC_ACCEPT_LANGUAGE_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(GetDlgItem(page, IDC_ACCEPT_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    CheckRadioButton(page, IDC_STORAGE_REGISTRY, IDC_STORAGE_XML,
        GetSettingsStorage().UsesXml() ? IDC_STORAGE_XML : IDC_STORAGE_REGISTRY);
    CheckDlgButton(page, IDC_BLOCK_THIRD_PARTY, settings.blockThirdParty ? BST_CHECKED : BST_UNCHECKED);
    UINT navigationState = settings.blockUserNavigation ? BST_CHECKED : BST_UNCHECKED;
    CheckDlgButton(page, IDC_BLOCK_USER_NAVIGATION, navigationState);
    EnableWindow(GetDlgItem(page, IDC_BLOCK_USER_NAVIGATION), settings.blockThirdParty);
    CheckDlgButton(page, IDC_ENABLE_JAVASCRIPT, settings.javaScript ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_ENABLE_COOKIES, settings.cookies ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_SEND_FETCH_METADATA, settings.sendFetchMetadata ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_SEND_GPC, settings.sendGpc ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_SEND_DNT, settings.sendDnt ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_HIDE_WEBVIEW_HEADERS, settings.hideWebViewHeaders ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_RESTORE_TABS, settings.restoreTabs ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_CLOSE_TABS_ON_DOUBLE_CLICK,
        settings.closeTabsOnDoubleClick ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_BOLD_ACTIVE_TAB, settings.boldActiveTab ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_TEXT_ONLY, settings.textOnly ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_SYSTEM_PRINT, settings.useSystemPrintDialog ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(page, IDC_SHOW_NAVIGATION, settings.showNavigationButtons ? BST_CHECKED : BST_UNCHECKED);
    SetWindowPos(GetDlgItem(page, IDC_INTERFACE_LANGUAGE_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return true;
}

/// Restores the selected proxy mode and configures its controls.
static bool InitializeProxyPage(HWND page, const ProxySettings& settings) {
    for (int id : ProxyEdits) {
        if (!InstallBrowserEditHandler(GetDlgItem(page, id))) {
            return false;
        }
    }
    RefreshProxyLanguage(page);
    SetProxyPage(page, settings);
    return true;
}

/// Displays the chosen container's pending connection settings without reinstalling its edit handlers.
static void SetProxyPage(HWND page, const ProxySettings& settings) {
    for (int index = 0; index < ARRAYSIZE(ProxyModeControls); ++index) {
        CheckDlgButton(page, ProxyModeControls[index],
            index == static_cast<int>(settings.proxyMode) ? BST_CHECKED : BST_UNCHECKED);
    }
    HWND protocol = GetDlgItem(page, IDC_PROXY_PROTOCOL);
    SendMessageW(protocol, CB_RESETCONTENT, 0, 0);
    for (const ProxyProtocolInfo& info : ProxyProtocols) {
        LRESULT index = SendMessageW(protocol, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(T(info.title)));
        if (index >= 0) {
            SendMessageW(protocol, CB_SETITEMDATA, index, static_cast<LPARAM>(info.protocol));
            if (info.protocol == settings.proxyProtocol) {
                SendMessageW(protocol, CB_SETCURSEL, index, 0);
            }
        }
    }
    SetDlgItemTextW(page, IDC_PROXY_HOST, settings.proxyHost.c_str());
    SetDlgItemInt(page, IDC_PROXY_PORT, settings.proxyPort, FALSE);
    SetDlgItemTextW(page, IDC_PROXY_URL, settings.proxyUrl.c_str());
    SetDlgItemTextW(page, IDC_PROXY_BYPASS, settings.proxyBypass.c_str());
    SetDlgItemTextW(page, IDC_PROXY_RULES, settings.proxyRules.c_str());
    for (int index = ARRAYSIZE(ProxyLabels) - 1; index >= 0; --index) {
        SetWindowPos(GetDlgItem(page, ProxyLabels[index]), HWND_BOTTOM, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    UpdateProxyControls(page);
}

/// Synchronizes both container lists, including containers created while Preferences is open.
void PreferencesForm::RefreshContainers() const {
    for (int index : { ProxyPage, HistoryPage }) {
        HWND page = pages[index];
        if (!page) {
            continue;
        }
        HWND label = GetDlgItem(page, IDC_CONTAINER_LABEL);
        SetWindowTextW(label, T(TXT_CONTAINER));
        SetWindowPos(label, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        HWND list = GetDlgItem(page, IDC_CONTAINERS);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        HDC dc = GetDC(list);
        HFONT listFont = reinterpret_cast<HFONT>(SendMessageW(list, WM_GETFONT, 0, 0));
        HGDIOBJ previous = SelectObject(dc, listFont);
        LONG width = 0;
        for (BrowserContainer& entry : GetBrowserProfile().containers) {
            const wchar_t* name = entry.name.c_str();
            LRESULT row = SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
            if (row < 0) {
                continue;
            }
            SendMessageW(list, LB_SETITEMDATA, row, reinterpret_cast<LPARAM>(&entry));
            if (&entry == container) {
                SendMessageW(list, LB_SETCURSEL, row, 0);
            }
            SIZE size = {};
            GetTextExtentPoint32W(dc, name, static_cast<int>(entry.name.size()), &size);
            width = std::max(width, size.cx);
        }
        SelectObject(dc, previous);
        ReleaseDC(list, dc);
        int edge = GetUiSystemMetric(SM_CXEDGE, GetSystemDialogDpi(list));
        SendMessageW(list, LB_SETHORIZONTALEXTENT, width + 2 * edge, 0);
    }
}

/// Keeps pending proxy edits for every container until Apply, Save or Cancel.
bool PreferencesForm::SelectContainer(BrowserContainer& scope) {
    if (container == &scope) {
        return true;
    }
    BrowserSettings pending = ReadControls();
    std::wstring error;
    if (!ValidateBrowserSettings(pending, error)) {
        RefreshContainers();
        SelectPage(ProxyPage);
        MessageBoxW(window, error.c_str(), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        return false;
    }
    if (container->proxy == static_cast<const ProxySettings&>(pending)) {
        proxies.erase(container);
    } else {
        proxies[container] = pending;
    }
    container = &scope;
    std::map<BrowserContainer*, ProxySettings>::iterator found = proxies.find(container);
    static_cast<ProxySettings&>(settings) = found == proxies.end() ? scope.proxy : found->second;
    static_cast<ProxySettings&>(original) = scope.proxy;
    proxies.erase(container);
    if (pages[ProxyPage]) {
        SetProxyPage(pages[ProxyPage], settings);
    }
    RefreshContainers();
    retryDownloadClear = false;
    UpdateHistoryButtons();
    BrowsingDataChanged();
    UpdateActions();
    return true;
}

/// Exchanges the saved and edited connection settings for both commit and rollback.
void PreferencesForm::SwapProxies() {
    for (std::pair<BrowserContainer* const, ProxySettings>& item : proxies) {
        std::swap(item.first->proxy, item.second);
    }
}

/// Reflects a saved menu selection without changing other pending preferences.
void PreferencesForm::RefreshSearchEngine() {
    if (!initialized) {
        return;
    }
    original.searchEngine = GetBrowserSettings().searchEngine;
    settings.searchEngine = original.searchEngine;
    if (pages[GeneralPage]) {
        UINT index = SearchEngineIndex(settings.searchEngine);
        SendDlgItemMessageW(pages[GeneralPage], IDC_SEARCH_ENGINE, CB_SETCURSEL, index, 0);
    }
    UpdateActions();
}

/// Merges a menu change into the open editor without discarding unrelated edits.
void PreferencesForm::RefreshBrowserOptions(const std::wstring& host, ExtensionState ExtensionRule::* option,
        ExtensionState state) {
    if (!initialized) {
        return;
    }
    original.extensionRules = GetBrowserSettings().extensionRules;
    int count = static_cast<int>(settings.extensionRules.size());
    int index = 1;
    while (index <= count && settings.extensionRules[index - 1].domain != host) {
        ++index;
    }
    settings.SetSiteOption(host, option, state);
    if (pages[ExtensionPage]) {
        HWND list = GetDlgItem(pages[ExtensionPage], IDC_EXTENSION_SITES);
        int size = static_cast<int>(settings.extensionRules.size());
        if (size < count) {
            if (editingExtension == index) {
                CancelExtensionDomainEdit();
            } else if (editingExtension > index) {
                --editingExtension;
            }
            ListView_DeleteItem(list, index);
            if (selectedExtension >= index) {
                --selectedExtension;
                ListView_SetItemState(list, selectedExtension, LVIS_SELECTED, LVIS_SELECTED);
            }
        } else if (index <= size) {
            if (size > count) {
                LVITEMW item = {};
                item.mask = LVIF_TEXT;
                item.iItem = index;
                item.pszText = settings.extensionRules.back().domain.data();
                ListView_InsertItem(list, &item);
            }
            UpdateExtensionRow(index);
        }
        if (selectedExtension >= 0) {
            SelectExtensionRule(selectedExtension);
        }
    }
    UpdateActions();
}

/// Updates all page captions and the tab labels for the selected language.
void PreferencesForm::RefreshLanguage() {
    if (!initialized) {
        return;
    }
    RefreshWindowLanguage();
    for (int index = 0; index < PageCount; ++index) {
        TCITEMW item = {};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<PWSTR>(T(PreferencesPages[index].title));
        SendMessageW(tabs, TCM_SETITEMW, index, reinterpret_cast<LPARAM>(&item));
    }
    if (pages[GeneralPage]) {
        RefreshGeneralLanguage();
    }
    if (pages[ProxyPage]) {
        RefreshProxyLanguage(pages[ProxyPage]);
    }
    if (pages[ExtensionPage]) {
        RefreshExtensionsLanguage();
    }
    if (pages[GroupsPage]) {
        RefreshGroupsLanguage();
    }
    RefreshContainers();
    if (pages[HistoryPage]) {
        RefreshHistoryLanguage();
    }
    Layout();
}

/// Localizes the window and its permanent buttons.
void PreferencesForm::RefreshWindowLanguage() const {
    std::wstring title = FormatWindowTitle(TXT_PREFERENCES_TITLE);
    SetWindowTextW(window, title.c_str());
    SetDlgItemTextW(window, IDOK, T(TXT_SAVE));
    SetDlgItemTextW(window, IDCANCEL, T(TXT_CANCEL_ZRUSIT));
    SetDlgItemTextW(window, IDC_PREFERENCES_APPLY, T(TXT_APPLY));
}

/// Localizes the general browser settings.
void PreferencesForm::RefreshGeneralLanguage() const {
    HWND general = pages[GeneralPage];
    SetDlgItemTextW(general, IDC_BLOCK_THIRD_PARTY, T(TXT_BLOCK_REQUESTS_TO_OTHER_DOMAINS));
    SetDlgItemTextW(general, IDC_BLOCK_USER_NAVIGATION, T(TXT_BLOCK_USER_NAVIGATION));
    SetDlgItemTextW(general, IDC_ENABLE_JAVASCRIPT, T(TXT_ENABLE_JAVASCRIPT));
    SetDlgItemTextW(general, IDC_ENABLE_COOKIES, T(TXT_ENABLE_COOKIES));
    SetDlgItemTextW(general, IDC_SEND_FETCH_METADATA, T(TXT_SEND_FETCH_METADATA));
    SetDlgItemTextW(general, IDC_SEND_GPC, T(TXT_SEND_GPC));
    SetDlgItemTextW(general, IDC_SEND_DNT, T(TXT_SEND_DNT));
    SetDlgItemTextW(general, IDC_HIDE_WEBVIEW_HEADERS, T(TXT_HIDE_WEBVIEW_HEADERS));
    SetDlgItemTextW(general, IDC_RESTORE_TABS, T(TXT_RESTORE_OPEN_TABS_AT_STARTUP));
    SetDlgItemTextW(general, IDC_CLOSE_TABS_ON_DOUBLE_CLICK, T(TXT_CLOSE_ON_DOUBLE_CLICK));
    SetDlgItemTextW(general, IDC_BOLD_ACTIVE_TAB, T(TXT_BOLD_ACTIVE_TAB));
    SetDlgItemTextW(general, IDC_TEXT_ONLY, T(TXT_TEXT_ONLY));
    SetDlgItemTextW(general, IDC_SYSTEM_PRINT, T(TXT_SYSTEM_PRINT));
    SetDlgItemTextW(general, IDC_SHOW_NAVIGATION, T(TXT_SHOW_NAVIGATION_BUTTONS));
    SetDlgItemTextW(general, IDC_STORAGE_GROUP, T(TXT_PREFERENCES_STORAGE));
    SetDlgItemTextW(general, IDC_STORAGE_REGISTRY, T(TXT_WINDOWS_REGISTRY));
    SetDlgItemTextW(general, IDC_STORAGE_XML, T(TXT_XML_IN_THE_ROAMING_USER_PROFILE));
    SetDlgItemTextW(general, IDC_INTERFACE_LANGUAGE_LABEL, T(TXT_INTERFACE_LANGUAGE));
    SetDlgItemTextW(general, IDC_HOME_PAGE_LABEL, T(TXT_HOME_PAGE));
    SetDlgItemTextW(general, IDC_SEARCH_ENGINE_LABEL, T(TXT_SEARCH_ENGINE));
    SetDlgItemTextW(general, IDC_REGISTER_BROWSER, T(TXT_REGISTER_AS_DEFAULT_BROWSER));
}

/// Localizes the proxy configuration controls.
static void RefreshProxyLanguage(HWND proxy) {
    SetDlgItemTextW(proxy, IDC_PROXY_SYSTEM, T(TXT_USE_WINDOWS_SETTINGS));
    SetDlgItemTextW(proxy, IDC_PROXY_DIRECT, T(TXT_USE_A_DIRECT_CONNECTION));
    SetDlgItemTextW(proxy, IDC_PROXY_MANUAL, T(TXT_MANUAL_CONFIGURATION));
    SetDlgItemTextW(proxy, IDC_PROXY_AUTO_DETECT, T(TXT_AUTOMATICALLY_DETECT_PROXY));
    SetDlgItemTextW(proxy, IDC_PROXY_AUTOMATIC, T(TXT_AUTOMATIC_CONFIGURATION));
    SetDlgItemTextW(proxy, IDC_PROXY_HOST_LABEL, T(TXT_SERVER));
    SetDlgItemTextW(proxy, IDC_PROXY_PORT_LABEL, T(TXT_PORT));
    SetDlgItemTextW(proxy, IDC_PROXY_PROTOCOL_LABEL, T(TXT_PROTOCOL));
    SetDlgItemTextW(proxy, IDC_PROXY_RULES_LABEL, T(TXT_RULES));
    SetDlgItemTextW(proxy, IDC_PROXY_URL_LABEL, T(TXT_PAC_URL));
    SetDlgItemTextW(proxy, IDC_PROXY_BYPASS_LABEL, T(TXT_BYPASS_LIST));
    SetDlgItemTextW(proxy, IDC_PROXY_RESTART_HINT,
        T(TXT_CHANGES_TO_PROXY_SETTINGS_TAKE_EFFECT_AFTER_RESTARTING));
}

/// Localizes the history and browsing data controls.
void PreferencesForm::RefreshHistoryLanguage() const {
    SetDlgItemTextW(pages[HistoryPage], IDC_ENABLE_FORM_AUTOFILL, T(TXT_ENABLE_FORM_AUTOFILL));
    SetDlgItemTextW(pages[HistoryPage], IDC_ENABLE_AUTOCOMPLETE, T(TXT_ENABLE_AUTOCOMPLETE));
    SetDlgItemTextW(pages[HistoryPage], IDC_HISTORY_MENU_LIMIT_LABEL, T(TXT_HISTORY_MENU_LIMIT));
    for (const HistoryControl& row : HistoryControls) {
        SetDlgItemTextW(pages[HistoryPage], row.label, T(row.text));
        SetDlgItemTextW(pages[HistoryPage], row.button, T(TXT_CLEAR_DATA_BUTTON));
    }
}

/// Sizes and positions the tabs, their pages and the action buttons.
void PreferencesForm::Layout() {
    HFONT layoutFont = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
    SIZE pageSize = InformationDialogUnits(layoutFont, 416, 334);
    SIZE inset = InformationDialogUnits(layoutFont, 8, 3);
    SIZE gap = InformationDialogUnits(layoutFont, 4, 2);
    SIZE button = {};
    for (int id : PreferencesFooter) {
        SIZE preferred = DialogButtonSize(GetDlgItem(window, id), IDD_PREFERENCES);
        button.cx = std::max(button.cx, preferred.cx);
        button.cy = std::max(button.cy, preferred.cy);
    }
    RECT tabBounds = { 0, 0, pageSize.cx, pageSize.cy };
    SendMessageW(tabs, TCM_ADJUSTRECT, TRUE, reinterpret_cast<LPARAM>(&tabBounds));
    LONG tabWidth = tabBounds.right - tabBounds.left;
    LONG tabHeight = tabBounds.bottom - tabBounds.top;
    RECT outer = {};
    RECT client = {};
    GetWindowRect(window, &outer);
    GetClientRect(window, &client);
    LONG width = tabWidth + 2 * inset.cx + outer.right - outer.left - client.right;
    LONG height = tabHeight + 2 * inset.cy + gap.cy + button.cy + outer.bottom - outer.top - client.bottom;
    if (width != outer.right - outer.left || height != outer.bottom - outer.top) {
        SetWindowPos(window, nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    SetWindowPos(tabs, nullptr, inset.cx, inset.cy, tabWidth, tabHeight, SWP_NOZORDER | SWP_NOACTIVATE);
    GetClientRect(tabs, &display);
    SendMessageW(tabs, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&display));
    MapWindowPoints(tabs, window, reinterpret_cast<POINT*>(&display), 2);
    SIZE units = InformationDialogUnits(layoutFont, 4, 8);
    for (const ControlLayout& layout : controls) {
        SetWindowPos(layout.control, nullptr, MulDiv(layout.units.left, units.cx, 4),
            MulDiv(layout.units.top, units.cy, 8), MulDiv(layout.units.right, units.cx, 4),
            MulDiv(layout.units.bottom, units.cy, 8), SWP_NOZORDER | SWP_NOACTIVATE);
    }
    RefreshContainers();
    SIZE footerInset = InformationDialogUnits(layoutFont, 3, 0);
    LONG right = display.right - footerInset.cx;
    LONG top = inset.cy + tabHeight + gap.cy;
    for (size_t index = ARRAYSIZE(PreferencesFooter); index > 0; --index) {
        right -= button.cx;
        HWND control = GetDlgItem(window, PreferencesFooter[index - 1]);
        SetWindowPos(control, nullptr, right, top, button.cx, button.cy, SWP_NOZORDER | SWP_NOACTIVATE);
        right -= gap.cx;
    }
    AlignControlBaseline(GetDlgItem(window, IDCANCEL), GetDlgItem(window, IDOK));
    AlignControlBaseline(GetDlgItem(window, IDC_PREFERENCES_APPLY), GetDlgItem(window, IDOK));
    for (int index = 0; index < PageCount; ++index) {
        if (pages[index]) {
            LayoutPage(index);
        }
    }
}

/// Positions the page and aligns its controls using the current dialog font.
void PreferencesForm::LayoutPage(int index) const {
    HWND page = pages[index];
    SetWindowPos(page, nullptr, display.left, display.top, display.right - display.left,
        display.bottom - display.top, SWP_NOZORDER | SWP_NOACTIVATE);
    HFONT pageFont = reinterpret_cast<HFONT>(SendMessageW(page, WM_GETFONT, 0, 0));
    SIZE gap = InformationDialogUnits(pageFont, 4, 2);
    if (index == ProxyPage || index == HistoryPage) {
        AlignControlBaseline(GetDlgItem(page, IDC_CONTAINER_LABEL), GetDlgItem(page, IDC_CONTAINERS));
    }
    switch (index) {
        case GeneralPage:
            LayoutGeneralPage();
            break;
        case ProxyPage:
            LayoutProxyPage(pages[ProxyPage]);
            break;
        case GroupsPage:
            LayoutGroupsPage();
            break;
        case ExtensionPage:
            LayoutExtensionsPage();
            break;
        case HistoryPage:
            LayoutHistoryPage(gap.cx);
            break;
    }
}

/// Positions the browsing data removal buttons on the history page.
void PreferencesForm::LayoutHistoryPage(LONG gap) const {
    HWND page = pages[HistoryPage];
    RECT action = ControlRect(GetDlgItem(window, IDOK), window);
    SIZE button = { action.right - action.left, action.bottom - action.top };
    HWND first = GetDlgItem(page, IDC_CLEAR_ADDRESS_HISTORY);
    SIZE preferred = DialogButtonSize(first, IDD_PREFERENCES_HISTORY);
    button.cx = std::max(button.cx, preferred.cx);
    button.cy = std::max(button.cy, preferred.cy);
    for (const HistoryControl& row : HistoryControls) {
        HWND label = GetDlgItem(page, row.label);
        HWND clear = GetDlgItem(page, row.button);
        RECT bounds = ControlRect(clear, page);
        LONG left = ControlRect(label, page).left;
        LONG rightButton = bounds.right - button.cx;
        SetWindowPos(clear, nullptr, rightButton, bounds.top, button.cx, button.cy,
            SWP_NOZORDER | SWP_NOACTIVATE);
        SetWindowPos(label, nullptr, left, bounds.top, rightButton - gap - left, button.cy,
            SWP_NOZORDER | SWP_NOACTIVATE);
        AlignControlBaseline(label, clear);
    }
    HWND limit = GetDlgItem(page, IDC_HISTORY_MENU_LIMIT);
    UpdateEditMetrics(limit, nullptr);
    HWND spin = GetDlgItem(page, IDC_HISTORY_MENU_SPIN);
    RECT field = ControlRect(limit, page);
    RECT arrows = ControlRect(spin, page);
    SetWindowPos(spin, nullptr, arrows.left, field.top, arrows.right - arrows.left, field.bottom - field.top,
        SWP_NOZORDER | SWP_NOACTIVATE);
    AlignSettingsControl(GetDlgItem(page, IDC_HISTORY_MENU_LIMIT_LABEL), limit);
}

/// Moves focus to another control before disabling a focused history button.
void PreferencesForm::EnableHistoryButton(int id, bool enabled) const {
    HWND control = GetDlgItem(pages[HistoryPage], id);
    const bool wasEnabled = IsWindowEnabled(control) != FALSE;
    if (wasEnabled == enabled) {
        return;
    }
    if (!enabled && GetFocus() == control) {
        HWND next = GetNextDlgTabItem(window, control, FALSE);
        SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(next), TRUE);
    }
    EnableWindow(control, enabled);
}

/// Refreshes the available removal actions when the history page is visible.
void PreferencesForm::UpdateHistoryButtons() const {
    if (!window || selectedPage != HistoryPage) {
        return;
    }
    const BrowserContainer& profile = *container;
    EnableHistoryButton(IDC_CLEAR_ADDRESS_HISTORY, !profile.addressHistory.empty());
    EnableHistoryButton(IDC_CLEAR_SEARCH_HISTORY, !profile.searchHistory.empty());
    bool downloads = retryDownloadClear || GetDownloadsForm().HasHistory(profile.id);
    EnableHistoryButton(IDC_CLEAR_DOWNLOAD_HISTORY, downloads);
}

/// Re-enables the profile cleanup commands after browsing data changes.
void PreferencesForm::BrowsingDataChanged() const {
    if (initialized && pages[HistoryPage]) {
        EnableHistoryButton(IDC_CLEAR_BROWSING_HISTORY, true);
        EnableHistoryButton(IDC_CLEAR_BROWSER_CACHE, true);
        EnableHistoryButton(IDC_CLEAR_COOKIES, true);
        EnableHistoryButton(IDC_CLEAR_FORM_AUTOFILL, true);
    }
}

/// Restores the affected cleanup action and reports why removal failed.
void PreferencesForm::ReportClearError(UINT control, HRESULT result) {
    if (control == IDC_CLEAR_DOWNLOAD_HISTORY) {
        retryDownloadClear = true;
    }
    if (initialized && pages[HistoryPage]) {
        EnableHistoryButton(control, true);
    }
    wchar_t error[256] = {};
    swprintf_s(error, T(TXT_LS_FAILED), T(TXT_CLEAR_DATA), static_cast<unsigned int>(result));
    MessageBoxW(window, error, PRODUCT_NAME, MB_OK | MB_ICONERROR);
}

/// Aligns the general controls against the text baseline of their row.
void PreferencesForm::LayoutGeneralPage() const {
    HWND general = pages[GeneralPage];
    HWND registration = GetDlgItem(general, IDC_REGISTER_BROWSER);
    RECT bounds = ControlRect(registration, general);
    SIZE current = { bounds.right - bounds.left, bounds.bottom - bounds.top };
    SIZE preferred = PreferredButtonSize(registration, current);
    SetWindowPos(registration, nullptr, 0, 0, preferred.cx, current.cy,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    HWND language = GetDlgItem(general, IDC_INTERFACE_LANGUAGE);
    AlignSettingsControl(language, GetDlgItem(general, IDC_INTERFACE_LANGUAGE_LABEL));
    UpdateComboBoxDropDownSize(language);
    HWND homePage = GetDlgItem(general, IDC_HOME_PAGE);
    HWND homeLabel = GetDlgItem(general, IDC_HOME_PAGE_LABEL);
    UpdateEditMetrics(homePage, nullptr);
    AlignSettingsControl(homeLabel, homePage);
    SetWindowPos(homeLabel, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    HWND search = GetDlgItem(general, IDC_SEARCH_ENGINE);
    AlignSettingsControl(search, GetDlgItem(general, IDC_SEARCH_ENGINE_LABEL));
    UpdateComboBoxDropDownSize(search);
    LayoutBrowserHeader(general, IDC_USER_AGENT, IDC_USER_AGENT_LABEL);
    LayoutBrowserHeader(general, IDC_ACCEPT_LANGUAGE, IDC_ACCEPT_LANGUAGE_LABEL);
    LayoutBrowserHeader(general, IDC_ACCEPT, IDC_ACCEPT_LABEL);
    HWND encoding = GetDlgItem(general, IDC_ACCEPT_ENCODING);
    UpdateComboBoxMetrics(encoding);
    AlignSettingsControl(GetDlgItem(general, IDC_ACCEPT_ENCODING_LABEL), encoding);
    UpdateComboBoxDropDownSize(encoding);
    HWND referer = GetDlgItem(general, IDC_REFERER);
    UpdateComboBoxMetrics(referer);
    AlignSettingsControl(GetDlgItem(general, IDC_REFERER_LABEL), referer);
    UpdateComboBoxDropDownSize(referer);
    AlignSettingsControl(GetDlgItem(general, IDC_SEND_FETCH_METADATA),
        GetDlgItem(general, IDC_HIDE_WEBVIEW_HEADERS));
    AlignSettingsControl(GetDlgItem(general, IDC_SEND_GPC), GetDlgItem(general, IDC_SEND_DNT));
}

/// Aligns the proxy controls against the text baseline of their row.
static void LayoutProxyPage(HWND proxy) {
    for (int id : ProxyEdits) {
        UpdateEditMetrics(GetDlgItem(proxy, id));
    }
    AlignSettingsControl(GetDlgItem(proxy, IDC_PROXY_HOST), GetDlgItem(proxy, IDC_PROXY_HOST_LABEL));
    AlignSettingsControl(GetDlgItem(proxy, IDC_PROXY_PORT), GetDlgItem(proxy, IDC_PROXY_HOST_LABEL));
    AlignSettingsControl(GetDlgItem(proxy, IDC_PROXY_PORT_LABEL), GetDlgItem(proxy, IDC_PROXY_HOST_LABEL));
    HWND protocol = GetDlgItem(proxy, IDC_PROXY_PROTOCOL);
    AlignSettingsControl(protocol, GetDlgItem(proxy, IDC_PROXY_PROTOCOL_LABEL));
    UpdateComboBoxDropDownSize(protocol);
    AlignSettingsControl(GetDlgItem(proxy, IDC_PROXY_URL), GetDlgItem(proxy, IDC_PROXY_URL_LABEL));
    AlignSettingsControl(GetDlgItem(proxy, IDC_PROXY_BYPASS), GetDlgItem(proxy, IDC_PROXY_BYPASS_LABEL));
    AlignSettingsControl(GetDlgItem(proxy, IDC_PROXY_RULES), GetDlgItem(proxy, IDC_PROXY_RULES_LABEL));
}

/// Restores the saved page by its dialog resource ID, independently of tab order.
bool PreferencesForm::RestorePage() {
    DWORD size = sizeof(savedPage);
    LSTATUS result = GetSettingsStorage().Read(L"SettingsFormTab", REG_DWORD, &savedPage, &size);
    if (result != ERROR_SUCCESS || size != sizeof(savedPage)) {
        savedPage = 0;
        if (result != ERROR_FILE_NOT_FOUND && result != ERROR_PATH_NOT_FOUND) {
            OutputDebugStringW(PRODUCT_NAME L": could not load the selected Preferences tab.\n");
        }
    }
    for (int index = 0; index < PageCount; ++index) {
        if (savedPage == static_cast<DWORD>(PreferencesPages[index].resource)) {
            return SelectPage(index);
        }
    }
    return SelectPage(GeneralPage);
}

/// Persists the selected tab separately from the editable browser settings.
void PreferencesForm::SavePage() {
    if (selectedPage < 0) {
        return;
    }
    DWORD identifier = static_cast<DWORD>(PreferencesPages[selectedPage].resource);
    if (identifier == savedPage) {
        return;
    }
    SettingsStorage& storage = GetSettingsStorage();
    LSTATUS result = storage.Write(L"SettingsFormTab", REG_DWORD, &identifier, sizeof(identifier));
    if (result == ERROR_SUCCESS && storage.Commit()) {
        savedPage = identifier;
    } else {
        OutputDebugStringW(PRODUCT_NAME L": could not save the selected Preferences tab.\n");
    }
}

/// Prepares the selected page before showing it and hiding the previous one.
bool PreferencesForm::SelectPage(int selected) {
    if (selected < 0 || selected >= PageCount) {
        return false;
    }
    HWND page = pages[selected] ? pages[selected] : CreatePage(selected);
    if (!page) {
        if (selectedPage >= 0) {
            TabCtrl_SetCurSel(tabs, selectedPage);
            TextId error = TXT_THE_PREFERENCES_EDITOR_COULD_NOT_BE_INITIALIZED;
            if (selected == ExtensionPage) {
                error = TXT_THE_DOMAIN_EDITOR_COULD_NOT_BE_INITIALIZED;
            } else if (selected == GroupsPage) {
                error = TXT_THE_DOMAIN_GROUP_EDITOR_COULD_NOT_BE_INITIALIZED;
            }
            MessageBoxW(window, T(error), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        }
        return false;
    }
    if (TabCtrl_GetCurSel(tabs) != selected) {
        TabCtrl_SetCurSel(tabs, selected);
    }
    if (selected != selectedPage) {
        constexpr UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE;
        SetWindowPos(page, nullptr, 0, 0, 0, 0, flags | SWP_SHOWWINDOW);
        if (selectedPage >= 0) {
            SetWindowPos(pages[selectedPage], nullptr, 0, 0, 0, 0, flags | SWP_HIDEWINDOW);
        }
        selectedPage = selected;
    }
    if (selected == HistoryPage) {
        UpdateHistoryButtons();
    }
    return true;
}

/// Applies the current system dialog font to preferences.
void PreferencesForm::UpdateSystemFont() {
    HFONT replacement = CreateSystemDialogFont(window);
    if (!replacement) {
        OutputDebugStringW(PRODUCT_NAME L": updating the Preferences system font failed.\n");
        return;
    }
    SendMessageW(window, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    EnumChildWindows(window, SetPreferencesFont, reinterpret_cast<LPARAM>(replacement));
    DeleteObject(font);
    font = replacement;
}

/// Enables the proxy fields required by the selected mode.
static void UpdateProxyControls(HWND page) {
    bool manual = IsDlgButtonChecked(page, IDC_PROXY_MANUAL) == BST_CHECKED;
    bool automatic = IsDlgButtonChecked(page, IDC_PROXY_AUTOMATIC) == BST_CHECKED;
    bool endpoint = manual && GetControlText(GetDlgItem(page, IDC_PROXY_RULES)).empty();
    EnableWindow(GetDlgItem(page, IDC_PROXY_HOST), endpoint);
    EnableWindow(GetDlgItem(page, IDC_PROXY_PORT), endpoint);
    EnableWindow(GetDlgItem(page, IDC_PROXY_PROTOCOL), endpoint);
    EnableWindow(GetDlgItem(page, IDC_PROXY_URL), automatic);
    EnableWindow(GetDlgItem(page, IDC_PROXY_BYPASS), manual);
    EnableWindow(GetDlgItem(page, IDC_PROXY_RULES), manual);
}

/// Reads the current controls into a settings snapshot.
BrowserSettings PreferencesForm::ReadControls() const {
    BrowserSettings updated = settings;
    if (pages[GeneralPage]) {
        ReadGeneralPage(updated);
    }
    if (pages[ProxyPage]) {
        ReadProxyPage(pages[ProxyPage], updated);
    }
    HWND history = pages[HistoryPage];
    if (history) {
        updated.formAutofill = IsDlgButtonChecked(history, IDC_ENABLE_FORM_AUTOFILL) == BST_CHECKED;
        updated.autoComplete = IsDlgButtonChecked(history, IDC_ENABLE_AUTOCOMPLETE) == BST_CHECKED;
        updated.historyMenuLimit = GetDlgItemInt(history, IDC_HISTORY_MENU_LIMIT, nullptr, FALSE);
    }
    HWND extensions = pages[ExtensionPage];
    if (extensions) {
        updated.customFilterUrl = GetControlText(GetDlgItem(extensions, IDC_CUSTOM_FILTER_URL));
    }
    return updated;
}

/// Reads the general browser options after the page has been opened.
void PreferencesForm::ReadGeneralPage(BrowserSettings& updated) const {
    HWND general = pages[GeneralPage];
    LRESULT language = SendDlgItemMessageW(general, IDC_INTERFACE_LANGUAGE, CB_GETCURSEL, 0, 0);
    if (language >= 0 && language < LANG_COUNT) {
        updated.language = static_cast<AppLanguage>(language);
    }
    updated.blockThirdParty = IsDlgButtonChecked(general, IDC_BLOCK_THIRD_PARTY) == BST_CHECKED;
    updated.blockUserNavigation = IsDlgButtonChecked(general, IDC_BLOCK_USER_NAVIGATION) == BST_CHECKED;
    updated.javaScript = IsDlgButtonChecked(general, IDC_ENABLE_JAVASCRIPT) == BST_CHECKED;
    updated.cookies = IsDlgButtonChecked(general, IDC_ENABLE_COOKIES) == BST_CHECKED;
    updated.sendFetchMetadata = IsDlgButtonChecked(general, IDC_SEND_FETCH_METADATA) == BST_CHECKED;
    updated.sendGpc = IsDlgButtonChecked(general, IDC_SEND_GPC) == BST_CHECKED;
    updated.sendDnt = IsDlgButtonChecked(general, IDC_SEND_DNT) == BST_CHECKED;
    LRESULT encoding = SendDlgItemMessageW(general, IDC_ACCEPT_ENCODING, CB_GETCURSEL, 0, 0);
    if (encoding != CB_ERR) {
        updated.acceptEncoding = static_cast<AcceptEncoding>(encoding);
    }
    LRESULT referer = SendDlgItemMessageW(general, IDC_REFERER, CB_GETCURSEL, 0, 0);
    if (referer != CB_ERR) {
        updated.refererMode = static_cast<RefererMode>(referer);
    }
    updated.hideWebViewHeaders = IsDlgButtonChecked(general, IDC_HIDE_WEBVIEW_HEADERS) == BST_CHECKED;
    updated.restoreTabs = IsDlgButtonChecked(general, IDC_RESTORE_TABS) == BST_CHECKED;
    updated.closeTabsOnDoubleClick =
        IsDlgButtonChecked(general, IDC_CLOSE_TABS_ON_DOUBLE_CLICK) == BST_CHECKED;
    updated.boldActiveTab = IsDlgButtonChecked(general, IDC_BOLD_ACTIVE_TAB) == BST_CHECKED;
    updated.textOnly = IsDlgButtonChecked(general, IDC_TEXT_ONLY) == BST_CHECKED;
    updated.useSystemPrintDialog = IsDlgButtonChecked(general, IDC_SYSTEM_PRINT) == BST_CHECKED;
    updated.showNavigationButtons = IsDlgButtonChecked(general, IDC_SHOW_NAVIGATION) == BST_CHECKED;
    updated.homePage = GetControlText(GetDlgItem(general, IDC_HOME_PAGE));
    std::span<const SearchEngine> engines = GetSearchEngines();
    UINT search = static_cast<UINT>(SendDlgItemMessageW(general, IDC_SEARCH_ENGINE, CB_GETCURSEL, 0, 0));
    if (search < engines.size() && search != SearchEngineIndex(updated.searchEngine)) {
        updated.searchEngine = engines[search].id;
    }
    updated.userAgent = GetControlText(GetDlgItem(general, IDC_USER_AGENT));
    updated.acceptLanguage = GetControlText(GetDlgItem(general, IDC_ACCEPT_LANGUAGE));
    updated.accept = GetControlText(GetDlgItem(general, IDC_ACCEPT));
}

/// Reads the proxy options after the page has been opened.
static void ReadProxyPage(HWND proxy, ProxySettings& updated) {
    for (int index = 0; index < ARRAYSIZE(ProxyModeControls); ++index) {
        if (IsDlgButtonChecked(proxy, ProxyModeControls[index]) == BST_CHECKED) {
            updated.proxyMode = static_cast<ProxyMode>(index);
        }
    }
    LRESULT protocol = SendDlgItemMessageW(proxy, IDC_PROXY_PROTOCOL, CB_GETCURSEL, 0, 0);
    if (protocol != CB_ERR) {
        LRESULT value = SendDlgItemMessageW(proxy, IDC_PROXY_PROTOCOL, CB_GETITEMDATA, protocol, 0);
        updated.proxyProtocol = static_cast<ProxyProtocol>(value);
    }
    updated.proxyHost = GetControlText(GetDlgItem(proxy, IDC_PROXY_HOST));
    updated.proxyUrl = GetControlText(GetDlgItem(proxy, IDC_PROXY_URL));
    updated.proxyBypass = GetControlText(GetDlgItem(proxy, IDC_PROXY_BYPASS));
    updated.proxyRules = GetControlText(GetDlgItem(proxy, IDC_PROXY_RULES));
    updated.proxyPort = GetDlgItemInt(proxy, IDC_PROXY_PORT, nullptr, FALSE);
}

/// Returns the storage mode selected in preferences.
bool PreferencesForm::UsesXml() const {
    if (!pages[GeneralPage]) {
        return originalXml;
    }
    return IsDlgButtonChecked(pages[GeneralPage], IDC_STORAGE_XML) == BST_CHECKED;
}

/// Compares the controls with the last saved settings.
bool PreferencesForm::HasChanges() const {
    return !proxies.empty() || UsesXml() != originalXml || ReadControls() != original;
}

/// Updates the enabled state of the Save and Apply buttons.
void PreferencesForm::UpdateActions() {
    if (initialized) {
        EnableWindow(GetDlgItem(window, IDC_PREFERENCES_APPLY), HasChanges());
    }
}

/// Validates and persists the current preferences.
bool PreferencesForm::Save() {
    BrowserSettings updated = ReadControls();
    bool xml = UsesXml();
    if (proxies.empty() && updated == original && xml == originalXml) {
        return true;
    }
    if (!updated.historyMenuLimit || updated.historyMenuLimit > HistoryForm::MenuMaximum) {
        SelectPage(HistoryPage);
        wchar_t message[128] = {};
        swprintf_s(message, T(TXT_HISTORY_MENU_LIMIT_RANGE), HistoryForm::MenuMaximum);
        MessageBoxW(window, message, PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        HWND limit = GetDlgItem(pages[HistoryPage], IDC_HISTORY_MENU_LIMIT);
        SetFocus(limit);
        SendMessageW(limit, EM_SETSEL, 0, -1);
        return false;
    }
    updated.homePage = BuildHomePageTarget(updated.homePage);
    if (updated.homePage.empty()) {
        SelectPage(GeneralPage);
        HWND homePage = GetDlgItem(pages[GeneralPage], IDC_HOME_PAGE);
        MessageBoxW(window, T(TXT_INVALID_ADDRESS), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        SetFocus(homePage);
        SendMessageW(homePage, EM_SETSEL, 0, -1);
        return false;
    }
    if (ReadBrowserHeader(updated.userAgent) != updated.userAgent) {
        SelectPage(GeneralPage);
        ShowBrowserHeaderError(window, GetDlgItem(pages[GeneralPage], IDC_USER_AGENT), L"User-Agent");
        return false;
    }
    if (ReadBrowserHeader(updated.acceptLanguage) != updated.acceptLanguage) {
        SelectPage(GeneralPage);
        ShowBrowserHeaderError(window, GetDlgItem(pages[GeneralPage], IDC_ACCEPT_LANGUAGE),
            L"Accept-Language");
        return false;
    }
    if (ReadBrowserHeader(updated.accept) != updated.accept) {
        SelectPage(GeneralPage);
        ShowBrowserHeaderError(window, GetDlgItem(pages[GeneralPage], IDC_ACCEPT), L"Accept");
        return false;
    }
    if (!ValidateFilterUrl(updated.customFilterUrl)) {
        SelectPage(ExtensionPage);
        MessageBoxW(window, T(TXT_ENTER_THE_FULL_HTTP_OR_HTTPS_URL_OF), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        SetFocus(GetDlgItem(pages[ExtensionPage], IDC_CUSTOM_FILTER_URL));
        return false;
    }
    if (!ValidateGroups()) {
        MessageBoxW(window, T(TXT_EACH_GROUP_MUST_HAVE_A_NAME_AND_AT), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        SetFocus(GetDlgItem(pages[GroupsPage], IDC_GROUP_DOMAIN));
        return false;
    }
    std::wstring error;
    if (!ValidateBrowserSettings(updated, error)) {
        SelectPage(ProxyPage);
        MessageBoxW(window, error.c_str(), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        return false;
    }
    BrowserSettings previous = GetBrowserSettings();
    updated.clearDataSelection = previous.clearDataSelection;
    updated.logCopy = previous.logCopy;
    if (!SwitchSettingsStorage(xml)) {
        MessageBoxW(window, T(TXT_THE_PREFERENCES_COULD_NOT_BE_MOVED_TO_THE),
            PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    SwapProxies();
    ProxySettings previousProxy = container->proxy;
    GetBrowserSettings() = updated;
    container->proxy = updated;
    static_cast<ProxySettings&>(GetBrowserSettings()) = previous;
    if (!SaveBrowserSettings()) {
        SwapProxies();
        container->proxy = previousProxy;
        GetBrowserSettings() = previous;
        MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    if (pages[GeneralPage]
            && updated.homePage != GetControlText(GetDlgItem(pages[GeneralPage], IDC_HOME_PAGE))) {
        SetDlgItemTextW(pages[GeneralPage], IDC_HOME_PAGE, updated.homePage.c_str());
    }
    proxies.clear();
    settings = updated;
    original = updated;
    originalXml = xml;
    SavePage();
    RefreshExtensionDefaults();
    UpdateActions();
    if (browserWindow) {
        SendMessageW(browserWindow, PreferencesAppliedMessage, 0, 0);
    }
    return true;
}

/// Makes the owned notification visible even when the message queue never becomes idle.
static HRESULT CALLBACK RegistrationDialogProc(HWND dialog, UINT message, WPARAM, LPARAM, LONG_PTR) {
    if (message == TDN_CREATED) {
        ShowWindow(dialog, SW_SHOW);
    }
    return S_OK;
}

/// Shows the registration result in a dialog owned by the preferences window.
static void ShowRegistrationResult(HWND owner, const wchar_t* message, bool error) {
    TASKDIALOGCONFIG dialog = {};
    dialog.cbSize = sizeof(dialog);
    dialog.hwndParent = owner;
    dialog.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON;
    dialog.pszWindowTitle = PRODUCT_NAME;
    if (error) {
        dialog.pszMainIcon = TD_ERROR_ICON;
    } else {
        dialog.pszMainIcon = TD_INFORMATION_ICON;
    }
    dialog.pszContent = message;
    dialog.pfCallback = RegistrationDialogProc;
    if (FAILED(TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr))) {
        UINT icon;
        if (error) {
            icon = MB_ICONERROR;
        } else {
            icon = MB_ICONINFORMATION;
        }
        MessageBoxW(owner, message, PRODUCT_NAME, MB_OK | MB_SETFOREGROUND | icon);
    }
}

/// Shows the localized error for a failed browser registration.
void PreferencesForm::ReportBrowserRegistrationError(DWORD error) const {
    const wchar_t* caption = T(TXT_THE_DEFAULT_BROWSER_REGISTRATION_COULD_NOT_BE_COMPLETED);
    if (error & BrowserRegistrationRollbackFailed) {
        caption = T(TXT_THE_ORIGINAL_ASSOCIATIONS_COULD_NOT_BE_FULLY_RESTORED);
    }
    error &= ~BrowserRegistrationRollbackFailed;
    std::wstring message = caption;
    PWSTR detail = nullptr;
    constexpr DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER
        | FORMAT_MESSAGE_FROM_SYSTEM
        | FORMAT_MESSAGE_IGNORE_INSERTS;
    BOOL formatted = error != ERROR_NO_ASSOCIATION
        && FormatMessageW(flags, nullptr, error, 0, reinterpret_cast<PWSTR>(&detail), 0, nullptr);
    if (formatted) {
        message += L"\n\n";
        message += detail;
        LocalFree(detail);
    }
    wchar_t code[32] = {};
    swprintf_s(code, L"\n\n0x%08X", static_cast<unsigned int>(error));
    message += code;
    ShowRegistrationResult(window, message.c_str(), true);
}

/// Reads Windows associations without accessing the Preferences controls.
static DWORD BrowserRegistrationStatus(const std::wstring& iconLibrary) {
    if (!CanRegisterBrowser()) {
        return ERROR_NOT_SUPPORTED;
    }
    bool registered = false;
    DWORD result = QueryBrowserRegistration(iconLibrary, registered);
    if (result == ERROR_SUCCESS && !registered) {
        return ERROR_NO_ASSOCIATION;
    }
    return result;
}

/// Returns the registration status to the originating dialog without retaining the form.
static DWORD WINAPI ReadBrowserRegistration(void* context) {
    std::unique_ptr<BrowserRegistrationCheck> check(static_cast<BrowserRegistrationCheck*>(context));
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    DWORD result = HRESULT_CODE(initialized);
    if (SUCCEEDED(initialized)) {
        try {
            result = BrowserRegistrationStatus(check->iconLibrary);
        } catch (const std::bad_alloc&) {
            result = ERROR_OUTOFMEMORY;
        }
        CoUninitialize();
    }
    if (!PostMessageW(check->window, BrowserRegistrationCheckedMessage, check->revision, result)) {
        OutputDebugStringW(PRODUCT_NAME L": posting the registration check result failed.\n");
    }
    return 0;
}

/// Checks associations in the background so opening Preferences never waits for the shell.
void PreferencesForm::CheckBrowserRegistration() {
    std::wstring iconLibrary;
    HRESULT result = GetApplicationIconLibraryPath(GetModuleHandleW(nullptr), iconLibrary);
    if (SUCCEEDED(result)) {
        BrowserRegistrationCheck* check = new (std::nothrow) BrowserRegistrationCheck;
        if (check) {
            check->window = window;
            check->revision = ++registrationCheck;
            check->iconLibrary = std::move(iconLibrary);
            if (QueueUserWorkItem(ReadBrowserRegistration, check, WT_EXECUTEDEFAULT)) {
                return;
            }
            delete check;
        }
    }
    OutputDebugStringW(PRODUCT_NAME L": could not schedule the browser registration check.\n");
    RefreshBrowserRegistration();
}

/// Refreshes the registration button after the registration helper exits.
DWORD PreferencesForm::RefreshBrowserRegistration() const {
    std::wstring iconLibrary;
    HRESULT iconResult = GetApplicationIconLibraryPath(GetModuleHandleW(nullptr), iconLibrary);
    DWORD result;
    if (SUCCEEDED(iconResult)) {
        result = BrowserRegistrationStatus(iconLibrary);
    } else {
        result = HRESULT_CODE(iconResult);
    }
    BOOL enabled = result != ERROR_SUCCESS && result != ERROR_NOT_SUPPORTED;
    EnableWindow(GetDlgItem(pages[GeneralPage], IDC_REGISTER_BROWSER), enabled);
    return result;
}

/// Notifies the dialog when the registration process exits, independently of low-priority timers.
static void CALLBACK BrowserRegistrationFinished(void* context, BOOLEAN) {
    HWND owner = static_cast<HWND>(context);
    if (!PostMessageW(owner, BrowserRegistrationFinishedMessage, 0, 0)) {
        OutputDebugStringW(PRODUCT_NAME L": posting the registration result failed.\n");
    }
}

/// Stops watching the helper without terminating it or waiting for the registration itself.
void PreferencesForm::ReleaseBrowserRegistration() {
    if (registrationWait) {
        if (!UnregisterWaitEx(registrationWait, INVALID_HANDLE_VALUE)) {
            OutputDebugStringW(PRODUCT_NAME L": unregistering the browser registration wait failed.\n");
        }
        registrationWait = nullptr;
    }
    if (registrationProcess) {
        CloseHandle(registrationProcess);
        registrationProcess = nullptr;
    }
    registrationPending = false;
}

/// Starts the browser registration helper.
void PreferencesForm::StartBrowserRegistration() {
    HWND button = GetDlgItem(pages[GeneralPage], IDC_REGISTER_BROWSER);
    if (registrationPending || !IsWindowEnabled(button)) {
        return;
    }
    ++registrationCheck;
    registrationPending = true;
    if (GetFocus() == button) {
        SendMessageW(window, WM_NEXTDLGCTL, 0, FALSE);
    }
    EnableWindow(button, FALSE);
    HWND owner = window;
    HANDLE process = nullptr;
    DWORD error = LaunchBrowserRegistration(owner, process);
    if (window != owner) {
        if (process) {
            CloseHandle(process);
        }
        return;
    }
    if (error == ERROR_SUCCESS) {
        registrationProcess = process;
        BOOL watching = RegisterWaitForSingleObject(&registrationWait, process, BrowserRegistrationFinished,
            owner, INFINITE, WT_EXECUTEONLYONCE);
        if (watching) {
            return;
        }
        error = GetLastError();
        registrationWait = nullptr;
    }
    ReleaseBrowserRegistration();
    RefreshBrowserRegistration();
    if (error != ERROR_CANCELLED) {
        ReportBrowserRegistrationError(error);
    }
}

/// Collects the helper result and refreshes the registration state.
void PreferencesForm::FinishBrowserRegistration() {
    if (!registrationProcess) {
        return;
    }
    DWORD wait = WaitForSingleObject(registrationProcess, 0);
    if (wait == WAIT_TIMEOUT) {
        return;
    }
    DWORD result = 0;
    if (wait == WAIT_FAILED || !GetExitCodeProcess(registrationProcess, &result)) {
        result = GetLastError();
    }
    ReleaseBrowserRegistration();
    DWORD association = RefreshBrowserRegistration();
    if (result == ERROR_SUCCESS && association == ERROR_NO_ASSOCIATION) {
        HINSTANCE launched = ShellExecuteW(window, L"open",
            L"ms-settings:defaultapps?registeredAppMachine=" PRODUCT_NAME, nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(launched) > 32) {
            return;
        }
    }
    if (result == ERROR_SUCCESS) {
        result = association;
    }
    if (result != ERROR_SUCCESS) {
        ReportBrowserRegistrationError(result);
        return;
    }
    ShowRegistrationResult(window, T(TXT_WEBSCAPE_IS_THE_DEFAULT_BROWSER), false);
}

/// Dispatches commands from the preferences window and its pages.
bool PreferencesForm::HandleCommand(WPARAM command) {
    UINT control = LOWORD(command);
    UINT notification = HIWORD(command);
    if (control == IDC_CONTAINERS && notification == LBN_SELCHANGE && selectedPage >= 0) {
        HWND list = GetDlgItem(pages[selectedPage], control);
        LRESULT row = SendMessageW(list, LB_GETCURSEL, 0, 0);
        LRESULT data = SendMessageW(list, LB_GETITEMDATA, row, 0);
        if (data && data != LB_ERR) {
            SelectContainer(*reinterpret_cast<BrowserContainer*>(data));
        }
        return true;
    }
    if (notification == CBN_DROPDOWN && (control == IDC_INTERFACE_LANGUAGE || control == IDC_SEARCH_ENGINE)) {
        UpdateComboBoxDropDownSize(GetDlgItem(pages[GeneralPage], control));
        return true;
    }
    if (control == IDC_PROXY_PROTOCOL && notification == CBN_DROPDOWN) {
        UpdateComboBoxDropDownSize(GetDlgItem(pages[ProxyPage], control));
        return true;
    }
    if (control == IDC_USER_AGENT
            || control == IDC_ACCEPT_LANGUAGE
            || control == IDC_ACCEPT
            || control == IDC_ACCEPT_ENCODING
            || control == IDC_REFERER) {
        if (notification == CBN_DROPDOWN) {
            UpdateComboBoxDropDownSize(GetDlgItem(pages[GeneralPage], control));
        } else if (notification == CBN_EDITCHANGE || notification == CBN_SELCHANGE) {
            PostMessageW(window, PreferencesActionsMessage, 0, 0);
        }
        return true;
    }
    bool clear = control >= IDC_CLEAR_ADDRESS_HISTORY && control <= IDC_CLEAR_BROWSER_CACHE
        || control == IDC_CLEAR_COOKIES
        || control == IDC_CLEAR_FORM_AUTOFILL;
    if (clear && notification == BN_CLICKED) {
        if (control == IDC_CLEAR_DOWNLOAD_HISTORY) {
            retryDownloadClear = false;
        }
        EnableHistoryButton(control, false);
        SendMessageW(browserWindow, WM_COMMAND, control, 0);
        return true;
    }
    if (control == IDC_BLOCK_THIRD_PARTY && notification == BN_CLICKED) {
        HWND general = pages[GeneralPage];
        EnableWindow(GetDlgItem(general, IDC_BLOCK_USER_NAVIGATION),
            IsDlgButtonChecked(general, IDC_BLOCK_THIRD_PARTY) == BST_CHECKED);
        return true;
    }
    if (control == IDC_REGISTER_BROWSER && notification == BN_CLICKED) {
        StartBrowserRegistration();
        return true;
    }
    if (control == IDOK || control == IDC_PREFERENCES_APPLY) {
        if (IsWindowEnabled(window)
                && IsWindowEnabled(GetDlgItem(window, control))
                && Save()
                && control == IDOK) {
            Close(false);
        }
        return true;
    }
    if (control == IDCANCEL) {
        Close();
        return true;
    }
    if (control >= IDC_PROXY_SYSTEM && control <= IDC_PROXY_AUTOMATIC && notification == BN_CLICKED
            || control == IDC_PROXY_AUTO_DETECT && notification == BN_CLICKED
            || control == IDC_PROXY_RULES && notification == EN_CHANGE) {
        UpdateProxyControls(pages[ProxyPage]);
        return true;
    }
    return HandleExtensionCommand(command) || HandleGroupCommand(command);
}

/// Handles native preferences window messages.
INT_PTR CALLBACK PreferencesForm::DialogProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    PreferencesForm* form = reinterpret_cast<PreferencesForm*>(GetWindowLongPtrW(handle, DWLP_USER));
    if (message == WM_INITDIALOG) {
        form = reinterpret_cast<PreferencesForm*>(lParam);
        form->window = handle;
        form->initialized = false;
        form->selectedPage = -1;
        SetWindowLongPtrW(handle, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(handle, GWLP_HINSTANCE));
        if (!form->Initialize(instance)) {
            DestroyWindow(handle);
        }
        return TRUE;
    }
    if (!form) {
        return FALSE;
    }
    if (message == WM_WINDOWPOSCHANGED
            && reinterpret_cast<const WINDOWPOS*>(lParam)->flags & SWP_SHOWWINDOW) {
        RedrawWindow(handle, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
    }
    if (message == WM_HELP) {
        if (form->browserWindow) {
            SendMessageW(form->browserWindow, WM_COMMAND, ID_HELP_CONTENTS, 0);
        }
        return TRUE;
    }
    if (message == WM_CLOSE) {
        form->Close();
        return TRUE;
    }
    if (message == WM_DESTROY) {
        form->SavePage();
    }
    if (message == WM_NCDESTROY) {
        ++form->registrationCheck;
        form->initialized = false;
        form->ReleaseBrowserRegistration();
        form->window = nullptr;
        form->browserWindow = nullptr;
        if (form->font) {
            DeleteObject(form->font);
            form->font = nullptr;
        }
        return FALSE;
    }
    if (message == WM_DPICHANGED
            || message == WM_THEMECHANGED
            || message == WM_SETTINGCHANGE
            || message == WM_DISPLAYCHANGE) {
        PostMessageW(handle, PreferencesMetricsMessage, message, 0);
    }
    if (message == PreferencesMetricsMessage) {
        if (wParam == WM_SETTINGCHANGE || wParam == WM_DPICHANGED) {
            form->UpdateSystemFont();
        }
        ApplyInformationFormIcons(handle, GetModuleHandleW(nullptr), PreferencesIconIndex);
        form->Layout();
        return TRUE;
    }
    if (message == PreferencesActionsMessage) {
        form->UpdateActions();
        return TRUE;
    }
    if (message == BrowserRegistrationCheckedMessage) {
        if (wParam == form->registrationCheck && !form->registrationPending) {
            HWND button = GetDlgItem(form->pages[GeneralPage], IDC_REGISTER_BROWSER);
            EnableWindow(button, lParam != ERROR_SUCCESS && lParam != ERROR_NOT_SUPPORTED);
        }
        return TRUE;
    }
    if (message == BrowserRegistrationFinishedMessage) {
        form->FinishBrowserRegistration();
        return TRUE;
    }
    if (message == WM_MOUSEWHEEL) {
        return ScrollTabHeaders(handle, form->tabs, wParam, lParam);
    }
    if (message == WM_NOTIFY) {
        const NMHDR& notification = *reinterpret_cast<const NMHDR*>(lParam);
        if (notification.idFrom == IDC_PREFERENCES_TABS && notification.code == TCN_SELCHANGE) {
            form->SelectPage(TabCtrl_GetCurSel(form->tabs));
            return TRUE;
        }
        form->HandleExtensionNotification(notification);
    }
    if (message == WM_COMMAND) {
        bool handled = form->HandleCommand(wParam);
        if (HIWORD(wParam) == BN_CLICKED || HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == CBN_SELCHANGE) {
            form->UpdateActions();
        }
        return handled;
    }
    return FALSE;
}

/// Reads a three-state extension option from its checkbox.
static ExtensionState ReadExtensionCheck(HWND window, int control) {
    UINT state = IsDlgButtonChecked(window, control);
    if (state == BST_INDETERMINATE) {
        return ExtensionState::Inherit;
    }
    if (state == BST_CHECKED) {
        return ExtensionState::Enabled;
    }
    return ExtensionState::Disabled;
}

/// Returns the localized label for an extension rule state.
static const wchar_t* ExtensionStateText(ExtensionState state) {
    if (state == ExtensionState::Enabled) {
        return T(TXT_ENABLED);
    }
    if (state == ExtensionState::Disabled) {
        return T(TXT_DISABLED);
    }
    return T(TXT_INHERIT);
}

/// Initializes the domain exceptions list and default extension settings.
bool PreferencesForm::InitializeExtensionsPage() {
    HWND page = pages[ExtensionPage];
    selectedExtension = -1;
    editingExtension = 0;
    SetDlgItemTextW(page, IDC_CUSTOM_FILTER_URL, settings.customFilterUrl.c_str());
    HWND domain = GetDlgItem(page, IDC_EXTENSION_DOMAIN);
    if (!InstallBrowserEditHandler(domain)
            || !InstallBrowserEditHandler(GetDlgItem(page, IDC_CUSTOM_FILTER_URL))) {
        return false;
    }
    SetWindowPos(GetDlgItem(page, IDC_EXTENSION_DOMAIN_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(GetDlgItem(page, IDC_CUSTOM_FILTER_URL_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    RefreshExtensionsLanguage();
    PopulateExtensionRules();
    return true;
}

/// Fills the rule list once, when its page is first selected.
void PreferencesForm::PopulateExtensionRules() {
    HWND page = pages[ExtensionPage];
    HWND list = GetDlgItem(page, IDC_EXTENSION_SITES);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    for (int index = 0; index < ARRAYSIZE(ExtensionColumns); ++index) {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT;
        column.pszText = const_cast<PWSTR>(T(ExtensionColumns[index]));
        ListView_InsertColumn(list, index, &column);
    }
    for (int index = 0; index <= static_cast<int>(settings.extensionRules.size()); ++index) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = index;
        if (index == 0) {
            item.pszText = const_cast<PWSTR>(T(TXT_DEFAULTS));
        } else {
            item.pszText = const_cast<PWSTR>(settings.extensionRules[index - 1].domain.c_str());
        }
        ListView_InsertItem(list, &item);
        UpdateExtensionRow(index);
    }
    ListView_SetItemState(list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    UpdatePersonalList();
}

/// Sizes and aligns the extension preferences controls.
void PreferencesForm::LayoutExtensionsPage() const {
    HWND page = pages[ExtensionPage];
    HWND list = GetDlgItem(page, IDC_EXTENSION_SITES);
    HWND domain = GetDlgItem(page, IDC_EXTENSION_DOMAIN);
    UpdateEditMetrics(domain);
    HWND label = GetDlgItem(page, IDC_EXTENSION_DOMAIN_LABEL);
    AlignSettingsControl(domain, label);
    AlignSettingsControl(GetDlgItem(page, IDC_EXTENSION_ADD), label);
    AlignSettingsControl(GetDlgItem(page, IDC_EXTENSION_EDIT), label);
    AlignSettingsControl(GetDlgItem(page, IDC_EXTENSION_REMOVE), label);
    HWND url = GetDlgItem(page, IDC_CUSTOM_FILTER_URL);
    UpdateEditMetrics(url);
    AlignSettingsControl(url, GetDlgItem(page, IDC_CUSTOM_FILTER_URL_LABEL));
    HFONT pageFont = reinterpret_cast<HFONT>(SendMessageW(page, WM_GETFONT, 0, 0));
    for (int index = 0; index < ARRAYSIZE(ExtensionColumns) - 1; ++index) {
        SIZE width = InformationDialogUnits(pageFont, index == 0 ? 115 : 57, 0);
        if (index && ExtensionControls[index - 1].general) {
            ListView_SetColumnWidth(list, index, LVSCW_AUTOSIZE_USEHEADER);
            width.cx = std::max<LONG>(width.cx, ListView_GetColumnWidth(list, index));
        }
        ListView_SetColumnWidth(list, index, width.cx);
    }
    ListView_SetColumnWidth(list, ARRAYSIZE(ExtensionColumns) - 1, LVSCW_AUTOSIZE_USEHEADER);
}

/// Returns the displayed state of a global option or a single host override.
static ExtensionState ExtensionValue(const BrowserSettings& settings, const ExtensionOption& option,
        int index) {
    if (index > 0) {
        return settings.extensionRules[index - 1].*option.overrideValue;
    }
    if (settings.*option.value) {
        return ExtensionState::Enabled;
    }
    return ExtensionState::Disabled;
}

/// Updates the displayed option values of a domain or the default row.
void PreferencesForm::UpdateExtensionRow(int index) {
    HWND list = GetDlgItem(pages[ExtensionPage], IDC_EXTENSION_SITES);
    int column = 1;
    for (const ExtensionOption& option : ExtensionControls) {
        ExtensionState state = ExtensionValue(settings, option, index);
        ListView_SetItemText(list, index, column, const_cast<PWSTR>(ExtensionStateText(state)));
        ++column;
    }
}

/// Loads the selected domain rule into the controls.
void PreferencesForm::SelectExtensionRule(int index) {
    HWND page = pages[ExtensionPage];
    if (editingExtension && editingExtension != index) {
        CancelExtensionDomainEdit();
    }
    selectedExtension = index;
    EnableWindow(GetDlgItem(page, IDC_EXTENSION_EDIT), index > 0);
    EnableWindow(GetDlgItem(page, IDC_EXTENSION_REMOVE), index > 0);
    if (index < 0) {
        return;
    }
    for (const ExtensionOption& option : ExtensionControls) {
        ExtensionState state = ExtensionValue(settings, option, index);
        UINT style = index == 0 ? BS_AUTOCHECKBOX : BS_AUTO3STATE;
        SendDlgItemMessageW(page, option.control, BM_SETSTYLE, style, TRUE);
        UINT check = BST_INDETERMINATE;
        if (state != ExtensionState::Inherit) {
            check = state == ExtensionState::Enabled ? BST_CHECKED : BST_UNCHECKED;
        }
        CheckDlgButton(page, option.control, check);
    }
    const wchar_t* name = index == 0 ? T(TXT_DEFAULTS) : settings.extensionRules[index - 1].domain.c_str();
    SetDlgItemTextW(page, IDC_EXTENSION_SELECTED, name);
}

/// Validates and stores an edited or newly entered domain rule.
void PreferencesForm::SaveExtensionDomain() {
    HWND page = pages[ExtensionPage];
    std::wstring text = GetControlText(GetDlgItem(page, IDC_EXTENSION_DOMAIN));
    std::wstring domain = CanonicalDomain(text);
    if (domain.empty()) {
        MessageBoxW(page, T(TXT_ENTER_A_VALID_DOMAIN_FOR_EXAMPLE_WWW_YOUTUBE),
            PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        return;
    }
    HWND list = GetDlgItem(page, IDC_EXTENSION_SITES);
    for (size_t index = 0; index < settings.extensionRules.size(); ++index) {
        int row = static_cast<int>(index) + 1;
        if (row != editingExtension && settings.extensionRules[index].domain == domain) {
            if (editingExtension) {
                MessageBoxW(page, T(TXT_THE_DOMAIN_COULD_NOT_BE_EDITED), PRODUCT_NAME,
                    MB_OK | MB_ICONWARNING);
            } else {
                ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            }
            return;
        }
    }
    if (editingExtension) {
        settings.extensionRules[editingExtension - 1].domain = domain;
        ListView_SetItemText(list, editingExtension, 0, domain.data());
        SetDlgItemTextW(page, IDC_EXTENSION_SELECTED, domain.c_str());
        CancelExtensionDomainEdit();
        return;
    }
    ExtensionRule rule;
    rule.domain = domain;
    settings.extensionRules.push_back(rule);
    LVITEMW item = {};
    item.mask = LVIF_TEXT;
    item.iItem = static_cast<int>(settings.extensionRules.size());
    item.pszText = domain.data();
    ListView_InsertItem(list, &item);
    UpdateExtensionRow(item.iItem);
    ListView_SetColumnWidth(list, ARRAYSIZE(ExtensionColumns) - 1, LVSCW_AUTOSIZE_USEHEADER);
    ListView_SetItemState(list, item.iItem, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(list, item.iItem, FALSE);
    SetDlgItemTextW(page, IDC_EXTENSION_DOMAIN, L"");
}

/// Starts editing the domain of the selected rule.
void PreferencesForm::EditExtensionDomain() {
    HWND page = pages[ExtensionPage];
    if (selectedExtension <= 0) {
        return;
    }
    editingExtension = selectedExtension;
    HWND domain = GetDlgItem(page, IDC_EXTENSION_DOMAIN);
    SetWindowTextW(domain, settings.extensionRules[editingExtension - 1].domain.c_str());
    SetDlgItemTextW(page, IDC_EXTENSION_ADD, T(TXT_SAVE));
    SetFocus(domain);
    SendMessageW(domain, EM_SETSEL, 0, -1);
}

/// Cancels the pending edit to a domain rule.
void PreferencesForm::CancelExtensionDomainEdit() {
    HWND page = pages[ExtensionPage];
    editingExtension = 0;
    SetDlgItemTextW(page, IDC_EXTENSION_ADD, T(TXT_ADD));
    SetDlgItemTextW(page, IDC_EXTENSION_DOMAIN, L"");
}

/// Deletes the selected domain exception.
void PreferencesForm::RemoveExtensionRule() {
    if (selectedExtension <= 0) {
        return;
    }
    int index = selectedExtension;
    settings.extensionRules.erase(settings.extensionRules.begin() + index - 1);
    selectedExtension = -1;
    HWND list = GetDlgItem(pages[ExtensionPage], IDC_EXTENSION_SITES);
    ListView_DeleteItem(list, index);
    ListView_SetColumnWidth(list, ARRAYSIZE(ExtensionColumns) - 1, LVSCW_AUTOSIZE_USEHEADER);
    ListView_SetItemState(list, index - 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    UpdatePersonalList();
}

/// Returns whether the personal filter-list option is enabled.
bool PreferencesForm::HasPersonalList() const {
    if (settings.customFiltersEnabled) {
        return true;
    }
    for (const ExtensionRule& rule : settings.extensionRules) {
        if (rule.personal == ExtensionState::Enabled) {
            return true;
        }
    }
    return false;
}

/// Updates the controls available for the personal filter list.
void PreferencesForm::UpdatePersonalList() {
    HWND page = pages[ExtensionPage];
    bool enabled = HasPersonalList();
    EnableWindow(GetDlgItem(page, IDC_CUSTOM_FILTER_URL_LABEL), enabled);
    EnableWindow(GetDlgItem(page, IDC_CUSTOM_FILTER_URL), enabled);
}

/// Validates the address supplied for the personal filter list.
bool PreferencesForm::ValidateFilterUrl(const std::wstring& address) const {
    return !HasPersonalList()
        || address.starts_with(L"https://")
        || address.starts_with(L"http://");
}

/// Refreshes the controls showing the application's default extension settings.
void PreferencesForm::RefreshExtensionDefaults() {
    if (!pages[ExtensionPage]) {
        return;
    }
    UpdateExtensionRow(0);
    if (selectedExtension == 0) {
        SelectExtensionRule(0);
    }
    UpdatePersonalList();
}

/// Updates labels and rule state text for the current language.
void PreferencesForm::RefreshExtensionsLanguage() {
    HWND page = pages[ExtensionPage];
    SetDlgItemTextW(page, IDC_EXTENSION_DOMAIN_LABEL, T(TXT_DOMAIN));
    SetDlgItemTextW(page, IDC_EXTENSION_ADD, T(editingExtension ? TXT_SAVE : TXT_ADD));
    SetDlgItemTextW(page, IDC_EXTENSION_EDIT, T(TXT_EDIT));
    SetDlgItemTextW(page, IDC_EXTENSION_REMOVE, T(TXT_REMOVE));
    SetDlgItemTextW(page, IDC_EXTENSION_UBLOCK, T(TXT_UBLOCK_ORIGIN));
    SetDlgItemTextW(page, IDC_EXTENSION_PERSONAL, T(TXT_PERSONAL_FILTER_LIST));
    SetDlgItemTextW(page, IDC_CUSTOM_FILTER_URL_LABEL, T(TXT_ADDRESS));
    SetDlgItemTextW(page, IDC_EXTENSION_ENHANCER, T(TXT_ENHANCER_FOR_YOUTUBE));
    SetDlgItemTextW(page, IDC_EXTENSION_SHORTS, T(TXT_YOUTUBE_SHORTS_BLOCK));
    SetDlgItemTextW(page, IDC_EXTENSION_SEARCHLINKFIX, T(TXT_GOOGLE_SEARCH_LINK_FIX));
    SetDlgItemTextW(page, IDC_SITE_JAVASCRIPT, T(TXT_ENABLE_JAVASCRIPT));
    SetDlgItemTextW(page, IDC_SITE_COOKIES, T(TXT_ENABLE_COOKIES));
    SetDlgItemTextW(page, IDC_SITE_TEXT_ONLY, T(TXT_TEXT_ONLY));
    SetDlgItemTextW(page, IDC_EXTENSION_INHERIT_HINT, T(TXT_A_FILLED_BOX_INHERITS_THE_SETTING_FROM_THE));
    HWND list = GetDlgItem(page, IDC_EXTENSION_SITES);
    int count = ListView_GetItemCount(list);
    if (!count) {
        return;
    }
    for (int index = 0; index < ARRAYSIZE(ExtensionColumns); ++index) {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT;
        column.pszText = const_cast<PWSTR>(T(ExtensionColumns[index]));
        ListView_SetColumn(list, index, &column);
    }
    ListView_SetItemText(list, 0, 0, const_cast<PWSTR>(T(TXT_DEFAULTS)));
    for (int index = 0; index < count; ++index) {
        UpdateExtensionRow(index);
    }
    SelectExtensionRule(selectedExtension);
}

/// Handles commands from the extension settings controls.
bool PreferencesForm::HandleExtensionCommand(WPARAM command) {
    if (HIWORD(command) != BN_CLICKED) {
        return false;
    }
    int control = LOWORD(command);
    if (control == IDC_EXTENSION_ADD) {
        SaveExtensionDomain();
        return true;
    }
    if (control == IDC_EXTENSION_EDIT) {
        EditExtensionDomain();
        return true;
    }
    if (control == IDC_EXTENSION_REMOVE) {
        RemoveExtensionRule();
        return true;
    }
    for (const ExtensionOption& option : ExtensionControls) {
        if (option.general && control == option.general) {
            settings.*option.value = IsDlgButtonChecked(pages[GeneralPage], control) == BST_CHECKED;
            if (pages[ExtensionPage]) {
                UpdateExtensionRow(0);
                if (selectedExtension == 0) {
                    SelectExtensionRule(0);
                }
            }
            return true;
        }
        if (control != option.control || selectedExtension < 0) {
            continue;
        }
        ExtensionState state = ReadExtensionCheck(pages[ExtensionPage], control);
        if (selectedExtension == 0) {
            bool enabled = state == ExtensionState::Enabled;
            settings.*option.value = enabled;
            if (option.general && pages[GeneralPage]) {
                CheckDlgButton(pages[GeneralPage], option.general, enabled ? BST_CHECKED : BST_UNCHECKED);
            }
        } else {
            settings.extensionRules[selectedExtension - 1].*option.overrideValue = state;
        }
        UpdateExtensionRow(selectedExtension);
        UpdatePersonalList();
        return true;
    }
    return false;
}

/// Handles native selection and editing notifications from the domain list.
void PreferencesForm::HandleExtensionNotification(const NMHDR& notification) {
    if (notification.idFrom != IDC_EXTENSION_SITES) {
        return;
    }
    if (notification.code == LVN_ITEMCHANGED) {
        const NMLISTVIEW& change = reinterpret_cast<const NMLISTVIEW&>(notification);
        if (change.uNewState & LVIS_SELECTED) {
            SelectExtensionRule(change.iItem);
        }
    } else if (notification.code == NM_DBLCLK) {
        const NMITEMACTIVATE& click = reinterpret_cast<const NMITEMACTIVATE&>(notification);
        if (click.iItem > 0) {
            EditExtensionDomain();
        }
    } else if (notification.code == LVN_KEYDOWN) {
        const NMLVKEYDOWN& key = reinterpret_cast<const NMLVKEYDOWN&>(notification);
        if (key.wVKey == VK_F2) {
            EditExtensionDomain();
        }
    }
}

/// Routes input intended for the extension settings page.
bool PreferencesForm::TranslateExtensionMessage(const MSG& message) {
    HWND page = pages[ExtensionPage];
    if (!page || message.message != WM_KEYDOWN) {
        return false;
    }
    if (message.wParam == VK_RETURN
            && message.hwnd == GetDlgItem(page, IDC_EXTENSION_SITES)
            && selectedExtension > 0) {
        EditExtensionDomain();
        return true;
    }
    if (editingExtension && message.hwnd == GetDlgItem(page, IDC_EXTENSION_DOMAIN)) {
        if (message.wParam == VK_RETURN) {
            SendMessageW(page, WM_COMMAND, IDC_EXTENSION_ADD, 0);
            return true;
        }
        if (message.wParam == VK_ESCAPE) {
            CancelExtensionDomainEdit();
            return true;
        }
    }
    return false;
}

/// Increases the horizontal scroll range to fit a new list entry.
static void ExtendListForText(HWND list, const std::wstring& text) {
    HDC dc = GetDC(list);
    if (!dc) {
        return;
    }
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(list, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, font);
    SIZE textSize = {};
    if (GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &textSize)) {
        LRESULT extent = SendMessageW(list, LB_GETHORIZONTALEXTENT, 0, 0);
        LONG width = textSize.cx + GetSystemMetrics(SM_CXEDGE) * 2;
        if (width > extent) {
            SendMessageW(list, LB_SETHORIZONTALEXTENT, width, 0);
        }
    }
    SelectObject(dc, previous);
    ReleaseDC(list, dc);
}

/// Adds an entry to the list and accounts for its display width.
static void AddListText(HWND list, const std::wstring& text) {
    if (SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str())) < 0) {
        OutputDebugStringW(PRODUCT_NAME L": adding an item to the domain groups list failed.\n");
    }
}

/// Initializes the domain groups page with the current settings.
bool PreferencesForm::InitializeGroupsPage() {
    HWND page = pages[GroupsPage];
    groupNames = GetDlgItem(page, IDC_DOMAIN_GROUPS_LIST);
    groupDomains = GetDlgItem(page, IDC_GROUP_DOMAINS_LIST);
    selectedGroup = -1;
    if (!InstallBrowserEditHandler(GetDlgItem(page, IDC_GROUP_NAME))
            || !InstallBrowserEditHandler(GetDlgItem(page, IDC_GROUP_DOMAIN))) {
        return false;
    }
    RefreshGroupsLanguage();
    return true;
}

/// Updates captions for the current interface language.
void PreferencesForm::RefreshGroupsLanguage() const {
    HWND page = pages[GroupsPage];
    SetDlgItemTextW(page, IDC_DOMAIN_GROUPS_LABEL, T(TXT_DOMAIN_GROUPS_TAB));
    SetDlgItemTextW(page, IDC_GROUP_DOMAINS_LABEL, T(TXT_ALLOWED_DOMAINS));
    SetDlgItemTextW(page, IDC_GROUP_ADD, T(TXT_ADD));
    SetDlgItemTextW(page, IDC_GROUP_RENAME, T(TXT_RENAME_GROUP));
    SetDlgItemTextW(page, IDC_GROUP_REMOVE, T(TXT_REMOVE));
    SetDlgItemTextW(page, IDC_GROUP_DOMAIN_ADD, T(TXT_ADD));
    SetDlgItemTextW(page, IDC_GROUP_DOMAIN_REMOVE, T(TXT_REMOVE));
    SetDlgItemTextW(page, IDC_DOMAIN_GROUPS_HINT, T(TXT_EXCEPTIONS_APPLY_ONLY_BETWEEN_DOMAINS_IN_THE_SAME));
}

/// Aligns the domain group page controls using current metrics.
void PreferencesForm::LayoutGroupsPage() const {
    HWND page = pages[GroupsPage];
    HWND reference = GetDlgItem(page, IDC_GROUP_ADD);
    for (int id : GroupButtons) {
        if (id != IDC_GROUP_ADD) {
            AlignControlBaseline(GetDlgItem(page, id), reference);
        }
    }
    HWND groupsLabel = GetDlgItem(page, IDC_DOMAIN_GROUPS_LABEL);
    AlignControlBaseline(GetDlgItem(page, IDC_GROUP_DOMAINS_LABEL), groupsLabel);
    HWND name = GetDlgItem(page, IDC_GROUP_NAME);
    HWND domainEdit = GetDlgItem(page, IDC_GROUP_DOMAIN);
    UpdateEditMetrics(name);
    UpdateEditMetrics(domainEdit);
    AlignControlBaseline(domainEdit, name);
    if (!SendMessageW(groupNames, LB_GETCOUNT, 0, 0)) {
        return;
    }
    SendMessageW(groupNames, LB_SETHORIZONTALEXTENT, 0, 0);
    SendMessageW(groupDomains, LB_SETHORIZONTALEXTENT, 0, 0);
    for (const DomainGroup& group : settings.domainGroups) {
        ExtendListForText(groupNames, group.name);
    }
    if (selectedGroup >= 0) {
        for (const std::wstring& domain : settings.domainGroups[selectedGroup].domains) {
            ExtendListForText(groupDomains, domain);
        }
    }
}

/// Rebuilds the list of groups and restores the requested selection.
void PreferencesForm::RefreshGroups(int index) {
    SendMessageW(groupNames, LB_RESETCONTENT, 0, 0);
    SendMessageW(groupNames, LB_SETHORIZONTALEXTENT, 0, 0);
    for (const DomainGroup& group : settings.domainGroups) {
        AddListText(groupNames, group.name);
        ExtendListForText(groupNames, group.name);
    }
    SendMessageW(groupNames, LB_SETCURSEL, index, 0);
    SelectGroup(index);
}

/// Loads the selected group's name and member domains into the page.
void PreferencesForm::SelectGroup(int index) {
    HWND page = pages[GroupsPage];
    selectedGroup = index;
    SendMessageW(groupDomains, LB_RESETCONTENT, 0, 0);
    SendMessageW(groupDomains, LB_SETHORIZONTALEXTENT, 0, 0);
    SetDlgItemTextW(page, IDC_GROUP_DOMAIN, L"");
    if (index >= 0) {
        const DomainGroup& group = settings.domainGroups[index];
        SetDlgItemTextW(page, IDC_GROUP_NAME, group.name.c_str());
        for (const std::wstring& domain : group.domains) {
            AddListText(groupDomains, domain);
            ExtendListForText(groupDomains, domain);
        }
    } else {
        SetDlgItemTextW(page, IDC_GROUP_NAME, L"");
    }
    UpdateGroupActions();
}

/// Updates the available domain group commands for the current selection.
void PreferencesForm::UpdateGroupActions() const {
    HWND page = pages[GroupsPage];
    bool hasGroup = selectedGroup >= 0;
    EnableWindow(GetDlgItem(page, IDC_GROUP_RENAME), hasGroup);
    EnableWindow(GetDlgItem(page, IDC_GROUP_REMOVE), hasGroup);
    EnableWindow(GetDlgItem(page, IDC_GROUP_DOMAIN), hasGroup);
    EnableWindow(GetDlgItem(page, IDC_GROUP_DOMAIN_ADD), hasGroup);
    bool hasDomain = SendMessageW(groupDomains, LB_GETCURSEL, 0, 0) != LB_ERR;
    EnableWindow(GetDlgItem(page, IDC_GROUP_DOMAIN_REMOVE), hasDomain);
}

/// Applies the edited name to the selected group or creates a new group.
void PreferencesForm::EditGroup(bool rename) {
    HWND page = pages[GroupsPage];
    if (rename && selectedGroup < 0) {
        return;
    }
    std::wstring text = GetControlText(GetDlgItem(page, IDC_GROUP_NAME));
    size_t first = text.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
        MessageBoxW(page, T(TXT_EACH_GROUP_MUST_HAVE_A_NAME_AND_AT), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        return;
    }
    size_t last = text.find_last_not_of(L" \t\r\n");
    std::wstring name = text.substr(first, last - first + 1);
    int index;
    if (rename) {
        index = selectedGroup;
    } else {
        index = static_cast<int>(settings.domainGroups.size());
    }
    for (int other = 0; other < static_cast<int>(settings.domainGroups.size()); ++other) {
        if (other != index) {
            const wchar_t* otherName = settings.domainGroups[other].name.c_str();
            int result = CompareStringOrdinal(name.c_str(), -1, otherName, -1, TRUE);
            if (result == CSTR_EQUAL) {
                MessageBoxW(page, T(TXT_GROUP_NAMES_MUST_BE_UNIQUE), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
                return;
            }
        }
    }
    if (rename) {
        settings.domainGroups[index].name = name;
    } else {
        settings.domainGroups.push_back(DomainGroup{ name, {} });
    }
    RefreshGroups(index);
    if (!rename) {
        SetFocus(GetDlgItem(page, IDC_GROUP_DOMAIN));
    }
}

/// Removes the currently selected domain group.
void PreferencesForm::RemoveGroup() {
    if (selectedGroup >= 0) {
        settings.domainGroups.erase(settings.domainGroups.begin() + selectedGroup);
        RefreshGroups(std::min(selectedGroup, static_cast<int>(settings.domainGroups.size()) - 1));
    }
}

/// Validates and adds a domain to the selected group.
void PreferencesForm::AddGroupDomain() {
    HWND page = pages[GroupsPage];
    if (selectedGroup < 0) {
        return;
    }
    std::wstring domain = CanonicalGroupDomain(GetControlText(GetDlgItem(page, IDC_GROUP_DOMAIN)));
    if (domain.empty()) {
        MessageBoxW(page, T(TXT_ENTER_A_VALID_DOMAIN), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        return;
    }
    std::vector<std::wstring>& members = settings.domainGroups[selectedGroup].domains;
    std::vector<std::wstring>::iterator existing = std::find(members.begin(), members.end(), domain);
    int index = static_cast<int>(existing - members.begin());
    if (existing == members.end()) {
        members.push_back(domain);
        AddListText(groupDomains, domain);
        ExtendListForText(groupDomains, domain);
    }
    SendMessageW(groupDomains, LB_SETCURSEL, index, 0);
    SetDlgItemTextW(page, IDC_GROUP_DOMAIN, L"");
    UpdateGroupActions();
    SetFocus(GetDlgItem(page, IDC_GROUP_DOMAIN));
}

/// Removes the selected domain from its group.
void PreferencesForm::RemoveGroupDomain() {
    LRESULT index = SendMessageW(groupDomains, LB_GETCURSEL, 0, 0);
    if (selectedGroup >= 0 && index != LB_ERR) {
        std::vector<std::wstring>& members = settings.domainGroups[selectedGroup].domains;
        members.erase(members.begin() + index);
        SelectGroup(selectedGroup);
        LRESULT next = std::min(index, static_cast<LRESULT>(members.size()) - 1);
        SendMessageW(groupDomains, LB_SETCURSEL, next, 0);
        UpdateGroupActions();
    }
}

/// Dispatches controls and commands on the domain groups page.
bool PreferencesForm::HandleGroupCommand(WPARAM command) {
    if (HIWORD(command) == LBN_SELCHANGE) {
        if (LOWORD(command) == IDC_DOMAIN_GROUPS_LIST) {
            SelectGroup(static_cast<int>(SendMessageW(groupNames, LB_GETCURSEL, 0, 0)));
            return true;
        }
        if (LOWORD(command) == IDC_GROUP_DOMAINS_LIST) {
            UpdateGroupActions();
            return true;
        }
    }
    if (HIWORD(command) != BN_CLICKED) {
        return false;
    }
    switch (LOWORD(command)) {
        case IDC_GROUP_ADD:
            EditGroup(false);
            return true;
        case IDC_GROUP_RENAME:
            EditGroup(true);
            return true;
        case IDC_GROUP_REMOVE:
            RemoveGroup();
            return true;
        case IDC_GROUP_DOMAIN_ADD:
            AddGroupDomain();
            return true;
        case IDC_GROUP_DOMAIN_REMOVE:
            RemoveGroupDomain();
            return true;
        default:
            return false;
    }
}

/// Validates the staged names and member domains before saving.
bool PreferencesForm::ValidateGroups() {
    for (int index = 0; index < static_cast<int>(settings.domainGroups.size()); ++index) {
        if (!HasGroupSource(settings.domainGroups[index])) {
            SelectPage(GroupsPage);
            SendMessageW(groupNames, LB_SETCURSEL, index, 0);
            SelectGroup(index);
            return false;
        }
    }
    return true;
}

/// Returns the container selected on the proxy and history pages.
BrowserContainer& PreferencesForm::Target() const {
    return *container;
}

/// Opens the name and connection dialog with the browser's current default connection settings.
BrowserContainer* ContainerForm::Show(HWND owner, HINSTANCE instance) {
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_CONTAINER, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_THE_PREFERENCES_EDITOR_COULD_NOT_BE_INITIALIZED),
            PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return nullptr;
    }
    INT_PTR result = DialogBoxIndirectParamW(instance, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (result == -1) {
        MessageBoxW(owner, T(TXT_THE_PREFERENCES_EDITOR_COULD_NOT_BE_INITIALIZED),
            PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
    return created;
}

/// Trims only the edges, retaining the user's spacing within the container name.
std::wstring ContainerForm::Name(HWND window) const {
    std::wstring name = GetControlText(GetDlgItem(window, IDC_CONTAINER_NAME));
    size_t first = name.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos || name.find_first_of(L"\t\r\n") != std::wstring::npos) {
        return {};
    }
    return name.substr(first, name.find_last_not_of(L" \t\r\n") - first + 1);
}

/// Prevents empty and indistinguishable names in the container list.
void ContainerForm::UpdateName(HWND window) const {
    std::wstring name = Name(window);
    bool available = !name.empty();
    for (const BrowserContainer& entry : GetBrowserProfile().containers) {
        if (!_wcsicmp(entry.name.c_str(), name.c_str())) {
            available = false;
            break;
        }
    }
    EnableWindow(GetDlgItem(window, IDOK), available);
}

/// Validates the selected route and saves the identity before creating a tab.
bool ContainerForm::Accept(HWND window) {
    if (!IsWindowEnabled(GetDlgItem(window, IDOK))) {
        return false;
    }
    BrowserSettings settings = GetBrowserSettings();
    ReadProxyPage(window, settings);
    std::wstring error;
    if (!ValidateBrowserSettings(settings, error)) {
        MessageBoxW(window, error.c_str(), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        return false;
    }
    created = GetBrowserProfile().AddContainer(Name(window), settings);
    if (!created) {
        MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
    return created != nullptr;
}

/// Uses the same proxy controls and native text alignment as the Preferences connection page.
INT_PTR CALLBACK ContainerForm::DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    ContainerForm* form = reinterpret_cast<ContainerForm*>(GetWindowLongPtrW(window, DWLP_USER));
    if (message == WM_INITDIALOG) {
        form = reinterpret_cast<ContainerForm*>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, lParam);
        SetWindowTextW(window, T(TXT_NEW_CONTAINER));
        SetDlgItemTextW(window, IDC_CONTAINER_LABEL, T(TXT_NAME));
        SetDlgItemTextW(window, IDOK, T(TXT_OK));
        SetDlgItemTextW(window, IDCANCEL, T(TXT_CANCEL));
        HWND name = GetDlgItem(window, IDC_CONTAINER_NAME);
        SetWindowPos(GetDlgItem(window, IDC_CONTAINER_LABEL), HWND_BOTTOM, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SendMessageW(name, EM_SETLIMITTEXT, 128, 0);
        if (!InstallBrowserEditHandler(name) || !InitializeProxyPage(window, GetBrowserSettings())) {
            EndDialog(window, -1);
            return TRUE;
        }
        form->UpdateName(window);
    } else if (!form) {
        return FALSE;
    }
    if (message == WM_INITDIALOG
            || message == WM_DPICHANGED
            || message == WM_THEMECHANGED
            || message == WM_SETTINGCHANGE) {
        HWND name = GetDlgItem(window, IDC_CONTAINER_NAME);
        UpdateEditMetrics(name);
        AlignSettingsControl(name, GetDlgItem(window, IDC_CONTAINER_LABEL));
        LayoutProxyPage(window);
        return message == WM_INITDIALOG;
    }
    if (message == WM_COMMAND) {
        int control = LOWORD(wParam);
        if (control == IDCANCEL || control == IDOK && form->Accept(window)) {
            EndDialog(window, control);
        } else if (control == IDC_CONTAINER_NAME && HIWORD(wParam) == EN_CHANGE) {
            form->UpdateName(window);
        } else if (control == IDC_PROXY_PROTOCOL && HIWORD(wParam) == CBN_DROPDOWN) {
            UpdateComboBoxDropDownSize(GetDlgItem(window, control));
        } else if (HIWORD(wParam) == BN_CLICKED
                || control == IDC_PROXY_RULES && HIWORD(wParam) == EN_CHANGE) {
            UpdateProxyControls(window);
        }
        return TRUE;
    }
    return FALSE;
}
