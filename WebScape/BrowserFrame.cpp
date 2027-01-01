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
#include "BrowserFrame.h"
#include "BrowserDialogs.h"
#include "BookmarksForm.h"
#include "BrowserForm.h"
#include "DownloadsForm.h"
#include "PageInfoForm.h"
#include "NetworkRules.h"
#include "NativeAddress.h"
#include "BrowserPresets.h"
#include "TabControl.h"
#include "StatusIndicators.h"
#include "WebScape.h"
#include "resource.h"
#include "PreferencesForm.h"
#include "SettingsStorage.h"
#include "ContentPolicy.h"
#include "SessionCookies.h"
#include "BrowserProfile.h"
#include <commctrl.h>
#include <shlobj.h>
#include <uxtheme.h>
#include <windowsx.h>
#include <utility>
#include <algorithm>
#include <cstdlib>
#include <wincodec.h>
#include <wrl/event.h>
#include "SystemDialogTemplate.h"
#include "ModernPrintDialog.h"

using Microsoft::WRL::ComPtr;

struct BookmarkMenuWheelState {
    HWND owner = nullptr;
    HHOOK hook = nullptr;
    HMENU menu = nullptr;
    int delta = 0;
};

static constexpr UINT_PTR INACTIVE_STATUS_TIMER = 1;
static constexpr UINT INACTIVE_STATUS_INTERVAL = 1000;
static constexpr size_t BookmarkMenuTitleLimit = 80;
static constexpr ULONG_PTR BookmarkMenuData = 0x5753424D;
static constexpr UINT NativeMenuButtonDown = 0x01ED;
static constexpr UINT NativeMenuButtonUp = 0x01EF;
static constexpr UINT NativeMenuScrollUp = 0xFFFFFFFD;
static constexpr UINT NativeMenuScrollDown = 0xFFFFFFFC;
static thread_local BookmarkMenuWheelState bookmarkMenuWheel;
static std::vector<BrowserFrame*> Frames;
static PreferencesForm preferencesForm;

typedef int(WINAPI* GetSystemMetricsForDpiProc)(int metric, UINT dpi);
typedef BOOL(WINAPI* SystemParametersInfoForDpiProc)(UINT action, UINT size, PVOID data, UINT flags,
    UINT dpi);

/// Scales a Windows font from the system DPI to a target DPI.
static void ScaleUiFont(LOGFONTW& font, UINT dpi, UINT systemDpi) {
    font.lfHeight = MulDiv(font.lfHeight, dpi, systemDpi);
    font.lfWidth = MulDiv(font.lfWidth, dpi, systemDpi);
}

/// Reads a native system metric for the requested DPI.
int GetUiSystemMetric(int metric, UINT dpi) {
    static const GetSystemMetricsForDpiProc getMetric =
        reinterpret_cast<GetSystemMetricsForDpiProc>(GetProcAddress(GetModuleHandleW(L"user32.dll"),
            "GetSystemMetricsForDpi"));
    if (getMetric) {
        return getMetric(metric, dpi);
    }
    return MulDiv(GetSystemMetrics(metric), dpi, GetSystemDialogDpi(nullptr));
}

/// Obtains Windows nonclient size and font metrics for the requested DPI.
bool GetUiNonClientMetrics(UINT dpi, NONCLIENTMETRICSW& metrics) {
    metrics = NONCLIENTMETRICSW{};
    metrics.cbSize = sizeof(metrics);
    static const SystemParametersInfoForDpiProc getMetrics =
        reinterpret_cast<SystemParametersInfoForDpiProc>(GetProcAddress(GetModuleHandleW(L"user32.dll"),
            "SystemParametersInfoForDpi"));
    if (getMetrics) {
        return getMetrics(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi) != FALSE;
    }
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
        return false;
    }
    UINT systemDpi = GetSystemDialogDpi(nullptr);
    int* sizes[] = {
        &metrics.iBorderWidth,
        &metrics.iScrollWidth,
        &metrics.iScrollHeight,
        &metrics.iCaptionWidth,
        &metrics.iCaptionHeight,
        &metrics.iSmCaptionWidth,
        &metrics.iSmCaptionHeight,
        &metrics.iMenuWidth,
        &metrics.iMenuHeight,
        &metrics.iPaddedBorderWidth
    };
    for (int* size : sizes) {
        *size = MulDiv(*size, dpi, systemDpi);
    }
    ScaleUiFont(metrics.lfCaptionFont, dpi, systemDpi);
    ScaleUiFont(metrics.lfSmCaptionFont, dpi, systemDpi);
    ScaleUiFont(metrics.lfMenuFont, dpi, systemDpi);
    ScaleUiFont(metrics.lfStatusFont, dpi, systemDpi);
    ScaleUiFont(metrics.lfMessageFont, dpi, systemDpi);
    return true;
}

/// Converts an existing icon to a premultiplied bitmap for a native menu.
static HBITMAP LoadMenuImage(HICON icon, int width, int height) {
    if (!icon) {
        return nullptr;
    }
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    ComPtr<IWICBitmap> image;
    if (SUCCEEDED(result)) {
        result = factory->CreateBitmapFromHICON(icon, &image);
    }
    ComPtr<IWICFormatConverter> converter;
    if (SUCCEEDED(result)) {
        result = factory->CreateFormatConverter(&converter);
    }
    if (SUCCEEDED(result)) {
        result = converter->Initialize(image.Get(), GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    }
    if (FAILED(result)) {
        return nullptr;
    }
    BITMAPINFO information = {};
    information.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    information.bmiHeader.biWidth = width;
    information.bmiHeader.biHeight = -height;
    information.bmiHeader.biPlanes = 1;
    information.bmiHeader.biBitCount = 32;
    information.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &information, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (bitmap) {
        result = converter->CopyPixels(nullptr, width * 4, width * height * 4, static_cast<BYTE*>(pixels));
        if (FAILED(result)) {
            DeleteObject(bitmap);
            return nullptr;
        }
    }
    return bitmap;
}

/// Uses the tab's protocol icon for history entries without a site image.
HBITMAP LoadHistoryImage(const std::wstring& address, int size) {
    int index = APPLICATION_ICON_INDEX;
    const NativeService* service = NativeText::FindService(address);
    if (service) {
        index = NativeText::IsFileService(service->protocol) ? FtpPageIconIndex : GopherPageIconIndex;
    }
    HICON icon = LoadApplicationIcon(GetModuleHandleW(nullptr), index, size, size);
    return LoadMenuImage(icon, size, size);
}

static constexpr UINT PRINT_COMPLETE_MESSAGE = WM_APP + 62;
static constexpr UINT MODERN_PRINT_COMPLETE_MESSAGE = WM_APP + 63;
static constexpr UINT_PTR INFORMATION_FORM_SUBCLASS_ID = 0xCC20;

/// Finds the native menu represented by the bookmark popup window.
static HMENU BookmarkPopupMenu(HWND popup) {
    if (!popup || GetWindowThreadProcessId(popup, nullptr) != GetCurrentThreadId()) {
        return nullptr;
    }
    MENUBARINFO bar = {};
    bar.cbSize = sizeof(bar);
    if (!GetMenuBarInfo(popup, OBJID_CLIENT, 0, &bar) || !bar.hMenu) {
        return nullptr;
    }
    MENUINFO menu = {};
    menu.cbSize = sizeof(menu);
    menu.fMask = MIM_MENUDATA;
    if (GetMenuInfo(bar.hMenu, &menu) && menu.dwMenuData == BookmarkMenuData) {
        return bar.hMenu;
    }
    return nullptr;
}

/// Scrolls the current native bookmark menu in response to the mouse wheel.
static void ScrollBookmarkMenu(HWND popup, int delta) {
    HMENU menu = BookmarkPopupMenu(popup);
    if (!menu) {
        return;
    }
    RECT viewport = {};
    RECT firstItem = {};
    RECT lastItem = {};
    int count = GetMenuItemCount(menu);
    if (count < 2
            || !GetClientRect(popup, &viewport)
            || !GetMenuItemRect(nullptr, menu, 0, &firstItem)
            || !GetMenuItemRect(nullptr, menu, count - 1, &lastItem)
            || lastItem.bottom - firstItem.top <= viewport.bottom - viewport.top) {
        return;
    }
    if (bookmarkMenuWheel.menu != menu) {
        bookmarkMenuWheel.menu = menu;
        bookmarkMenuWheel.delta = 0;
    }
    bookmarkMenuWheel.delta += delta;
    int turns = bookmarkMenuWheel.delta / WHEEL_DELTA;
    bookmarkMenuWheel.delta %= WHEEL_DELTA;
    if (!turns) {
        return;
    }
    UINT rows = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &rows, 0);
    if (rows == WHEEL_PAGESCROLL) {
        MapWindowPoints(popup, nullptr, reinterpret_cast<POINT*>(&viewport), 2);
        LONG x = (viewport.left + viewport.right) / 2;
        int first = MenuItemFromPoint(nullptr, menu, POINT{ x, viewport.top });
        int lastVisible = MenuItemFromPoint(nullptr, menu, POINT{ x, viewport.bottom - 1 });
        if (first >= 0 && lastVisible >= first) {
            rows = static_cast<UINT>(lastVisible - first + 1);
        } else {
            rows = 1;
        }
    }
    UINT distance = std::min(static_cast<UINT>(std::abs(turns)) * std::min(rows, static_cast<UINT>(count)),
        static_cast<UINT>(count));
    UINT arrow = turns > 0 ? NativeMenuScrollUp : NativeMenuScrollDown;
    for (UINT row = 0; row < distance; ++row) {
        SendMessageW(popup, NativeMenuButtonDown, arrow, 0);
        SendMessageW(popup, NativeMenuButtonUp, arrow, 0);
    }
}

/// Intercepts wheel input associated with the active bookmark menu.
static LRESULT CALLBACK FilterBookmarkMenuWheel(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && wParam == WM_MOUSEWHEEL) {
        const MSLLHOOKSTRUCT& input = *reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        HWND popup = WindowFromPoint(input.pt);
        if (BookmarkPopupMenu(popup)
            && PostMessageW(bookmarkMenuWheel.owner, BookmarkMenuWheelMessage,
                reinterpret_cast<WPARAM>(popup), GET_WHEEL_DELTA_WPARAM(input.mouseData))) {
            return 1;
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

/// Installs wheel handling while the bookmark menu is active.
static void StartBookmarkMenuWheel(HWND owner) {
    if (bookmarkMenuWheel.hook) {
        return;
    }
    bookmarkMenuWheel.hook = SetWindowsHookExW(WH_MOUSE_LL, FilterBookmarkMenuWheel,
        GetModuleHandleW(nullptr), 0);
    if (bookmarkMenuWheel.hook) {
        bookmarkMenuWheel.owner = owner;
    } else {
        OutputDebugStringW(PRODUCT_NAME L": installing bookmark menu scrolling failed.\n");
    }
}

/// Removes the bookmark-menu wheel hook and clears its state.
static void StopBookmarkMenuWheel(HWND owner) {
    if (bookmarkMenuWheel.owner == owner) {
        UnhookWindowsHookEx(bookmarkMenuWheel.hook);
        bookmarkMenuWheel = BookmarkMenuWheelState{};
    }
}

/// Initializes the browser frame and its uncreated window controls.
BrowserFrame::BrowserFrame()
        : window(nullptr),
        tabs(nullptr),
        status(nullptr),
        favorites(nullptr),
        mainMenu(nullptr),
        instance(nullptr),
        font(nullptr),
        statusFont(nullptr),
        images(nullptr),
        selected(-1) {
    LoadInformationWindowPositions(informationSettings);
}

/// Releases the browser frame's controls and owned resources.
BrowserFrame::~BrowserFrame() {
    DeleteObject(font);
    DeleteObject(statusFont);
    if (images) {
        ImageList_Destroy(images);
    }
    if (fullScreen && mainMenu) {
        DestroyMenu(mainMenu);
    }
    DeleteObject(preferencesImage);
    DeleteObject(addImage);
    DeleteObject(manageImage);
    for (HBITMAP image : bookmarkImages) {
        DeleteObject(image);
    }
    CloseInformationForms();
}

/// Registers the native browser frame window class.
bool BrowserFrame::Register(HINSTANCE module) {
    if (!BrowserForm::Register(module)) {
        return false;
    }
    WNDCLASSEXW definition = {};
    definition.cbSize = sizeof(definition);
    definition.lpfnWndProc = WindowProc;
    definition.hInstance = module;
    definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    definition.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    definition.lpszClassName = BrowserFrameClassName;
    return RegisterClassExW(&definition) != 0;
}

/// Opens a new browser frame for the supplied target.
bool BrowserFrame::CreateNew(HINSTANCE instance, const std::wstring& target, int showCommand,
        BrowserContainer* scope) {
    ComPtr<BrowserFrame> frame = Microsoft::WRL::Make<BrowserFrame>();
    if (!frame) {
        return false;
    }
    frame->initialContainer = scope;
    return frame->Create(instance, target, showCommand);
}

/// Opens the first browser frame with its startup configuration.
bool BrowserFrame::CreateInitial(HINSTANCE instance, const std::wstring& target, int showCommand) {
    const BrowserSettings& settings = GetBrowserSettings();
    std::vector<BrowserSession> saved = GetBrowserProfile().windows;
    bool opened = false;
    for (BrowserSession& session : saved) {
        ComPtr<BrowserFrame> frame = Microsoft::WRL::Make<BrowserFrame>();
        if (!frame) {
            MessageBoxW(nullptr, T(TXT_SAVED_TABS_COULD_NOT_BE_RESTORED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            return opened;
        }
        frame->closedTabs = std::move(session.closedTabs);
        if (!settings.restoreTabs) {
            return frame->Create(instance, target, showCommand);
        }
        if (session.tabs.empty() || !opened && !target.empty() && target != InitialPage) {
            BrowserTabState requested;
            requested.containerId = GetBrowserProfile().standard.id;
            requested.address = !opened && !target.empty() ? target : InitialPage;
            session.tabs.push_back(std::move(requested));
            session.selected = static_cast<int>(session.tabs.size()) - 1;
        }
        if (!frame->Create(instance, session.tabs.front().address, showCommand, &session)) {
            return opened;
        }
        opened = true;
    }
    return opened || CreateNew(instance, target, showCommand);
}

/// Saves open tabs according to the startup preference and retains the recently closed tabs.
bool BrowserFrame::SaveOpenTabs(bool closing) {
    BrowserProfile& profile = GetBrowserProfile();
    profile.restoreTabs = GetBrowserSettings().restoreTabs;
    profile.domainGroups = GetBrowserSettings().domainGroups;
    profile.windows.clear();
    if (profile.restoreTabs) {
        for (BrowserFrame* frame : Frames) {
            if (closing && Frames.size() > 1 && frame == this) {
                continue;
            }
            BrowserSession session;
            for (size_t index = 0; index < frame->pages.size(); ++index) {
                BrowserTabState state = frame->pages[index]->GetSessionState();
                if (state.address.empty()) {
                    continue;
                }
                if (static_cast<int>(index) <= frame->selected) {
                    session.selected = static_cast<int>(session.tabs.size());
                }
                session.tabs.push_back(std::move(state));
            }
            session.closedTabs = RecentClosedTabs(frame->closedTabs);
            if (!session.tabs.empty() || !session.closedTabs.empty()) {
                profile.windows.push_back(std::move(session));
            }
        }
    } else if (!closedTabs.empty()) {
        BrowserSession session;
        session.closedTabs = RecentClosedTabs(closedTabs);
        profile.windows.push_back(std::move(session));
    }
    return profile.Save();
}

/// Displays the native frame and restored tab headers before starting WebView.
bool BrowserFrame::Create(HINSTANCE module, const std::wstring& target, int showCommand,
        const BrowserSession* session) {
    instance = module;
    initialSession = session;
    initialTarget = target;
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    HWND created = CreateWindowExW(0, BrowserFrameClassName, PRODUCT_NAME, style,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, nullptr, nullptr, instance, this);
    initialSession = nullptr;
    if (!created) {
        return false;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!AttachWindowPlacement(placement, window, "MainForm")) {
        MessageBoxW(window, T(TXT_THE_MAIN_WINDOW_POSITION_COULD_NOT_BE_RESTORED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        DestroyWindow(window);
        return false;
    }
    startupComplete = true;
    if (showCommand != SW_HIDE) {
        placement.Show();
    }
    tabStrip.UpdateWidth();
    pages[selected]->SetVisible(!IsIconic(window));
    UpdateWindow(window);
    if (!StartTab(selected)) {
        DestroyWindow(window);
        return false;
    }
    if (!pendingTargets.empty()) {
        PostMessageW(window, BrowserOpenRequestsMessage, 0, 0);
    }
    return true;
}

/// Removes a tab whose browser failed to initialize after the frame was displayed.
void BrowserFrame::HandleStartupFailure(HWND page) {
    if (ResolvePendingPopup(page, false)) {
        return;
    }
    for (size_t index = 0; index < pages.size(); ++index) {
        if (pages[index]->GetWindow() == page) {
            if (pages.size() == 1) {
                DestroyWindow(window);
            } else {
                CloseTab(static_cast<int>(index), TabCloseReason::StartupFailure);
            }
            return;
        }
    }
}

/// Returns the browser frame's native window handle.
HWND BrowserFrame::GetWindow() const {
    return window;
}

/// Connects the native window procedure to its browser frame instance.
LRESULT CALLBACK BrowserFrame::WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    BrowserFrame* frame = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* creation = reinterpret_cast<CREATESTRUCTW*>(lParam);
        frame = static_cast<BrowserFrame*>(creation->lpCreateParams);
        frame->window = handle;
        frame->AddRef();
        SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(frame));
        Frames.push_back(frame);
    }
    if (!frame) {
        return DefWindowProcW(handle, message, wParam, lParam);
    }
    LRESULT result = frame->HandleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        frame->FinishBookmarkLoad();
        bool failedStartup = !frame->startupComplete;
        Frames.erase(std::find(Frames.begin(), Frames.end(), frame));
        SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
        frame->window = nullptr;
        frame->Release();
        if (Frames.empty()) {
            PostQuitMessage(failedStartup ? 1 : 0);
        }
    }
    return result;
}

/// Creates a browser tab for the supplied target.
bool BrowserFrame::AddTab(const std::wstring& target, BrowserForm* supplied,
        ICoreWebView2Environment* sharedEnvironment, bool activate, bool deferInitialization,
        int restoreIndex, BrowserContainer* scope) {
    ComPtr<BrowserForm> page = supplied;
    if (!page) {
        BrowserContainer& targetContainer = scope ? *scope : GetBrowserProfile().standard;
        page = Microsoft::WRL::Make<BrowserForm>(targetContainer);
    }
    if (!page) {
        return false;
    }
    ICoreWebView2Environment* environment = sharedEnvironment;
    if (!environment) {
        environment = SharedEnvironment(window, &page->container);
    }
    if (!page->Create(instance, target, SW_HIDE, environment, tabs, status, deferInitialization)) {
        return false;
    }
    if (!InsertTab(page.Get(), activate, restoreIndex)) {
        DestroyWindow(page->GetWindow());
        return false;
    }
    return true;
}

/// Inserts the browser tab and its header into the frame.
bool BrowserFrame::InsertTab(BrowserForm* page, bool activate, int restoreIndex) {
    int count = static_cast<int>(pages.size());
    if (restoreIndex >= 0
            && selected >= 0
            && &pages[selected]->container == &page->container
            && IsBlankPage(pages[selected]->GetAddress())) {
        ComPtr<BrowserForm> blank = pages[selected];
        pages[selected] = page;
        tabStrip.Reset();
        int index = std::min(restoreIndex, count - 1);
        MoveTab(selected, index);
        selected = -1;
        SelectTab(index, true);
        DestroyWindow(blank->GetWindow());
        return true;
    }
    std::wstring caption = tabStrip.Caption(page->GetTitle(), 16, false);
    TCITEMW item = {};
    item.mask = TCIF_TEXT | TCIF_IMAGE;
    item.iImage = 0;
    item.pszText = caption.data();
    int position = restoreIndex < 0 ? count : std::min(restoreIndex, count);
    int index = TabCtrl_InsertItem(tabs, position, &item);
    if (index == -1) {
        return false;
    }
    tabStrip.Reset();
    pages.emplace(pages.begin() + index, page);
    if (!startupComplete) {
        return true;
    }
    if (selected >= index) {
        ++selected;
    }
    UpdateIcons();
    if (activate || selected < 0) {
        SelectTab(index, true);
    } else {
        Layout();
    }
    return true;
}

/// Adds a WebView-created popup tab to the frame.
bool BrowserFrame::AddPopup(HWND root, BrowserForm* browser, ICoreWebView2Environment* environment,
    bool activate, bool waitForContent) {
    wchar_t name[128] = {};
    GetClassNameW(root, name, ARRAYSIZE(name));
    if (wcscmp(name, BrowserFrameClassName) != 0) {
        return false;
    }
    BrowserFrame* frame = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(root, GWLP_USERDATA));
    if (!waitForContent) {
        return frame->AddTab(L"", browser, environment, activate);
    }
    if (!browser->Create(frame->instance, L"", SW_HIDE, environment, frame->tabs, frame->status, true)) {
        return false;
    }
    ComPtr<BrowserForm> page = browser;
    frame->pendingPopups.push_back(PendingBrowserPopup{ page, activate });
    if (!browser->Start(environment)) {
        frame->ResolvePendingPopup(browser->GetWindow(), false);
        return false;
    }
    return true;
}

/// Completes a pending popup once its navigation outcome is known.
bool BrowserFrame::ResolvePendingPopup(HWND page, bool show) {
    std::vector<PendingBrowserPopup>::iterator found = pendingPopups.begin();
    while (found != pendingPopups.end() && found->page->GetWindow() != page) {
        ++found;
    }
    if (found == pendingPopups.end()) {
        return false;
    }
    PendingBrowserPopup popup = *found;
    pendingPopups.erase(found);
    if (!show || !InsertTab(popup.page.Get(), popup.activate)) {
        DestroyWindow(page);
    }
    return true;
}

/// Opens the address in the selected blank tab or creates a tab in the requested frame.
bool BrowserFrame::OpenTab(HWND root, const std::wstring& target, bool activate,
        BrowserContainer* scope, const std::wstring& searchText, BrowserForm* supplied) {
    for (BrowserFrame* frame : Frames) {
        if (frame->window == root) {
            if (!scope) {
                scope = &frame->ActiveContainer();
            }
            BrowserForm* page;
            if (!supplied
                    && frame->selected >= 0
                    && &frame->pages[frame->selected]->container == scope
                    && !IsBlankPage(target)
                    && IsBlankPage(frame->pages[frame->selected]->GetAddress())) {
                page = frame->pages[frame->selected].Get();
                page->Navigate(target);
            } else {
                if (!frame->AddTab(target, supplied, nullptr, activate, false, -1, scope)) {
                    return false;
                }
                page = frame->pages.back().Get();
            }
            if (!searchText.empty()) {
                page->SetConfirmedSearch(searchText);
            }
            return true;
        }
    }
    return false;
}

/// Starts the browser control for the selected tab.
bool BrowserFrame::StartTab(int index) {
    if (index < 0 || index >= static_cast<int>(pages.size())) {
        return false;
    }
    return pages[index]->Start(SharedEnvironment(window, &pages[index]->container));
}

/// Starts the browser controls for the tabs restored from the saved session.
void BrowserFrame::StartRestoredTabs() {
    if (closePending || !restorePending || selected < 0 || !pages[selected]->HasFinishedNavigation()) {
        return;
    }
    restorePending = false;
    std::vector<ComPtr<BrowserForm>> restored = pages;
    for (const ComPtr<BrowserForm>& page : restored) {
        page->Start(SharedEnvironment(window, &page->container));
    }
}

/// Activates the requested tab and updates the frame controls.
void BrowserFrame::SelectTab(int index, bool layout) {
    if (index < 0 || index >= static_cast<int>(pages.size()) || index == selected) {
        return;
    }
    ComPtr<BrowserForm> previous;
    if (selected >= 0) {
        previous = pages[selected];
    } else {
        previous = nullptr;
    }
    if (previous) {
        previous->ExitFullScreenElement();
    }
    ComPtr<BrowserForm> page = pages[index];
    BrowserContainer& scope = page->container;
    if (displayedContainer != &scope) {
        layout = true;
        if (displayedContainer) {
            historyForm.Close();
            findSession->find.Close();
            findSession.emplace();
        }
        displayedContainer = &scope;
        bookmarks.history = &scope.visits;
        bookmarksForm.SelectContainer(bookmarks.history);
    }
    selected = index;
    exceptions.SetSite(page->GetNetworkPageHost());
    UpdateBookmarkStatus();
    if (TabCtrl_GetCurSel(tabs) != index) {
        TabCtrl_SetCurSel(tabs, index);
    }
    if (GetBrowserSettings().boldActiveTab) {
        if (previous) {
            UpdateTabCaptions(previous->GetWindow());
        }
        UpdateTabCaptions(page->GetWindow());
    }
    UpdateFullScreen();
    if (layout || fullScreen) {
        Layout();
    }
    page->SetVisible(!IsIconic(window));
    if (informationSearchWindow == window) {
        UpdateFindTarget(window);
    }
    if (previous) {
        previous->SetVisible(false);
    }
    if (startupComplete) {
        StartTab(index);
        if (page->HasFinishedNavigation()) {
            StartRestoredTabs();
        }
    }
    if (IsWindowVisible(window) && GetActiveWindow() == window) {
        SetFocus(page->GetWindow());
    }
    UpdateWindowTitle();
    UpdateMenu();
}

/// Opens the native context menu for the tab at the given point in the tab strip.
bool BrowserFrame::ShowTabContextMenu(POINT point) {
    TCHITTESTINFO hit = {};
    hit.pt = point;
    int index = TabCtrl_HitTest(tabs, &hit);
    if (index < 0 || index >= static_cast<int>(pages.size())) {
        return false;
    }
    ComPtr<BrowserFrame> lifetime(this);
    ComPtr<BrowserForm> page = pages[index];
    std::wstring title = page->GetTitle();
    std::wstring address = page->GetAddress();
    UINT command = tabStrip.ShowContextMenu(point, title, address);
    if (command == ID_TAB_CLOSE && window) {
        for (size_t tab = 0; tab < pages.size(); ++tab) {
            if (pages[tab].Get() == page.Get()) {
                CloseTab(static_cast<int>(tab));
                break;
            }
        }
    }
    return true;
}

/// Confirms closing the frame while downloads would be interrupted.
bool BrowserFrame::ConfirmDownloadClose(HWND closing) const {
    if (!GetDownloadsForm().HasActiveDownloads()) {
        return true;
    }
    for (const BrowserFrame* frame : Frames) {
        if (frame->window == closing) {
            continue;
        }
        for (const ComPtr<BrowserForm>& page : frame->pages) {
            if (page->GetWindow() != closing && page->GetWebView()) {
                return true;
            }
        }
        for (const PendingBrowserPopup& popup : frame->pendingPopups) {
            if (popup.page->GetWindow() != closing && popup.page->GetWebView()) {
                return true;
            }
        }
    }
    return MessageBoxW(window, T(TXT_INTERRUPT_ACTIVE_DOWNLOADS), PRODUCT_NAME,
        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

/// Closes a tab and retains the state needed to reopen it.
void BrowserFrame::CloseTab(int index, TabCloseReason reason) {
    if (index < 0 || index >= static_cast<int>(pages.size())) {
        return;
    }
    bool remember = reason != TabCloseReason::StartupFailure;
    if (remember && !ConfirmDownloadClose(pages[index]->GetWindow())) {
        return;
    }
    int first = tabStrip.BeginClose(index, reason == TabCloseReason::HeaderClick);
    if (pages.size() == 1) {
        ComPtr<BrowserForm> previous = pages.front();
        ComPtr<BrowserForm> replacement = Microsoft::WRL::Make<BrowserForm>();
        ICoreWebView2Environment* environment = SharedEnvironment(window, &GetBrowserProfile().standard);
        if (!replacement
                || !replacement->Create(instance, InitialPage, SW_HIDE, environment, tabs, status)) {
            MessageBoxW(window, T(TXT_A_NEW_BLANK_TAB_COULD_NOT_BE_CREATED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            return;
        }
        if (remember) {
            RememberClosedTab(*previous.Get(), index);
        }
        pages.front() = replacement;
        selected = -1;
        UpdateIcon(0);
        UpdateTabCaptions();
        SelectTab(0, true);
        RedrawWindow(window, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
        DestroyWindow(previous->GetWindow());
        return;
    }
    if (remember) {
        RememberClosedTab(*pages[index].Get(), index);
    }
    bool closingSelected = selected == index;
    if (closingSelected) {
        int next = index + 1 < static_cast<int>(pages.size()) ? index + 1 : index - 1;
        SelectTab(next);
    }
    DestroyWindow(pages[index]->GetWindow());
    pages.erase(pages.begin() + index);
    if (selected > index) {
        --selected;
    }
    TabCtrl_DeleteItem(tabs, index);
    TabCtrl_SetCurSel(tabs, selected);
    UpdateIcons();
    Layout();
    tabStrip.FinishClose(first, closingSelected);
    UpdateMenu();
}

/// Reorders the dragged tab and its corresponding browser page.
void BrowserFrame::MoveTab(int from, int index) {
    int first = std::min(from, index);
    int last = std::max(from, index);
    int middle = from < index ? first + 1 : last;
    std::rotate(pages.begin() + first, pages.begin() + middle, pages.begin() + last + 1);
    int previous = selected;
    if (selected == from) {
        selected = index;
    } else if (selected >= first && selected <= last) {
        selected += from < index ? -1 : 1;
    }
    if (selected != previous) {
        TabCtrl_SetCurSel(tabs, selected);
    }
    UpdateTabCaptions();
    for (int position = first; position <= last; ++position) {
        UpdateIcon(position);
    }
}

/// Stores only tabs that can return to a real page.
void BrowserFrame::RememberClosedTab(const BrowserForm& page, int index) {
    ClosedTab saved;
    saved.index = index;
    page.SaveClosedTab(saved);
    if (!saved.state.address.empty() && !IsBlankPage(saved.state.address)) {
        closedTabs.push_back(std::move(saved));
    }
}

/// Lists the most recently closed tabs in the same order used for restoration.
std::vector<HistoryEntry> BrowserFrame::ClosedTabEntries() const {
    std::vector<HistoryEntry> entries;
    size_t limit = GetBrowserSettings().historyMenuLimit;
    for (size_t index = closedTabs.size(); index > 0 && entries.size() < limit; --index) {
        const BrowserTabState& saved = closedTabs[index - 1].state;
        if (saved.containerId != ActiveContainer().id) {
            continue;
        }
        HistoryEntry entry;
        entry.address = saved.address;
        entry.title = saved.title.empty() ? saved.address : saved.title;
        entry.icon = saved.favicon;
        entries.push_back(std::move(entry));
    }
    return entries;
}

/// Maps a menu position to a closure in this container, skipping other containers' tabs.
size_t BrowserFrame::ClosedTabIndex(size_t offset) const {
    for (size_t index = closedTabs.size(); index > 0; --index) {
        if (closedTabs[index - 1].state.containerId == ActiveContainer().id) {
            if (!offset) {
                return index - 1;
            }
            --offset;
        }
    }
    return closedTabs.size();
}

/// Restores a selected closed tab in its original position.
bool BrowserFrame::ReopenTab(size_t offset) {
    size_t position = ClosedTabIndex(offset);
    if (position == closedTabs.size()) {
        return false;
    }
    const ClosedTab& closed = closedTabs[position];
    BrowserContainer* scope = &ActiveContainer();
    ComPtr<BrowserForm> page = Microsoft::WRL::Make<BrowserForm>(*scope);
    if (page) {
        page->RestoreSessionState(closed.state, &closed);
    }
    ExitFullScreen();
    if (!page || !AddTab(closed.state.address, page.Get(), nullptr, true, false, closed.index)) {
        MessageBoxW(window, T(TXT_THE_CLOSED_TAB_COULD_NOT_BE_RESTORED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    closedTabs.erase(closedTabs.begin() + position);
    UpdateMenu();
    return true;
}

/// Queues paths or addresses received from another instance.
LRESULT BrowserFrame::QueueOpenRequests(const COPYDATASTRUCT* request) {
    if (!request
            || request->dwData != BrowserOpenRequestIdentifier
            || !request->lpData
            || request->cbData < sizeof(wchar_t)
            || request->cbData % sizeof(wchar_t)) {
        return FALSE;
    }
    const wchar_t* cursor = static_cast<const wchar_t*>(request->lpData);
    const wchar_t* end = cursor + request->cbData / sizeof(wchar_t);
    if (end[-1] != L'\0') {
        return FALSE;
    }
    while (cursor < end && *cursor) {
        const wchar_t* terminator = std::find(cursor, end, L'\0');
        pendingTargets.emplace_back(cursor, terminator);
        cursor = terminator + 1;
    }
    if (closePending) {
        closePending = false;
        ShowWindow(window, SW_SHOWNA);
        StartRestoredTabs();
    }
    PostMessageW(window, BrowserOpenRequestsMessage, 0, 0);
    return TRUE;
}

/// Opens the queued addresses after the current message has completed.
void BrowserFrame::OpenPendingRequests() {
    if (!startupComplete) {
        return;
    }
    std::vector<std::wstring> targets;
    targets.swap(pendingTargets);
    if (!targets.empty()) {
        ExitFullScreen();
        for (const std::wstring& target : targets) {
            if (!OpenTab(window, target, true, &GetBrowserProfile().standard)) {
                MessageBoxW(window, T(TXT_THE_ADDRESS_OR_FILE_PASSED_TO_WEBSCAPE_COULD), PRODUCT_NAME,
                    MB_OK | MB_ICONERROR);
            }
        }
    }
    if (IsIconic(window)) {
        ShowWindow(window, SW_RESTORE);
    }
    SetForegroundWindow(GetLastActivePopup(window));
}

/// Opens files dropped onto the browser frame.
void BrowserFrame::OpenDroppedFiles(HDROP drop) {
    UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    std::vector<std::wstring> targets;
    for (UINT index = 0; index < count; ++index) {
        std::vector<wchar_t> path(DragQueryFileW(drop, index, nullptr, 0) + 1);
        if (!DragQueryFileW(drop, index, path.data(), static_cast<UINT>(path.size()))) {
            continue;
        }
        DWORD attributes = GetFileAttributesW(path.data());
        if (attributes == INVALID_FILE_ATTRIBUTES || attributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        std::wstring target = ImageDrag::DropTarget(path.data());
        if (!target.empty()) {
            targets.push_back(std::move(target));
        }
    }
    DragFinish(drop);
    if (!targets.empty()) {
        ExitFullScreen();
        for (const std::wstring& target : targets) {
            if (!OpenTab(window, target, true)) {
                MessageBoxW(window, T(TXT_THE_DROPPED_FILE_COULD_NOT_BE_OPENED), PRODUCT_NAME,
                    MB_OK | MB_ICONERROR);
            }
        }
    }
}

/// Sizes the full-screen browser window to the appropriate monitor.
bool BrowserFrame::ResizeFullScreen() const {
    MONITORINFO monitor = {};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) {
        return false;
    }
    return SetWindowPos(window, nullptr, monitor.rcMonitor.left, monitor.rcMonitor.top,
        monitor.rcMonitor.right - monitor.rcMonitor.left, monitor.rcMonitor.bottom - monitor.rcMonitor.top,
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED) != FALSE;
}

/// Changes the browser frame's full-screen state.
void BrowserFrame::SetFullScreen(bool enabled) {
    if (fullScreen == enabled) {
        return;
    }
    tabStrip.Reset();
    if (enabled) {
        savedPlacement.length = sizeof(savedPlacement);
        if (!GetWindowPlacement(window, &savedPlacement)) {
            MessageBoxW(window, T(TXT_THE_WINDOW_POSITION_COULD_NOT_BE_SAVED_BEFORE), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            return;
        }
        savedStyle = GetWindowLongPtrW(window, GWL_STYLE);
        savedExtendedStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
        placement.Save();
        placement.Detach();
        fullScreen = true;
        SetMenu(window, nullptr);
        LONG_PTR style = savedStyle & ~(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE | WS_MINIMIZE);
        SetWindowLongPtrW(window, GWL_STYLE, style | WS_POPUP);
        LONG_PTR extended = savedExtendedStyle
            & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
        SetWindowLongPtrW(window, GWL_EXSTYLE, extended);
        if (!ResizeFullScreen()) {
            manualFullScreen = false;
            SetFullScreen(false);
            MessageBoxW(window, T(TXT_THE_WINDOW_COULD_NOT_ENTER_FULL_SCREEN), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
        }
    } else {
        fullScreen = false;
        LONG_PTR disabled = GetWindowLongPtrW(window, GWL_STYLE) & WS_DISABLED;
        SetWindowLongPtrW(window, GWL_STYLE, savedStyle & ~WS_DISABLED | disabled);
        SetWindowLongPtrW(window, GWL_EXSTYLE, savedExtendedStyle);
        SetMenu(window, mainMenu);
        BOOL restored = SetWindowPlacement(window, &savedPlacement);
        BOOL refreshed = SetWindowPos(window, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        bool attached = AttachWindowPlacement(placement, window, "MainForm");
        if (!restored || !refreshed || !attached) {
            MessageBoxW(window, T(TXT_THE_PREVIOUS_WINDOW_STATE_COULD_NOT_BE_RESTORED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
        }
    }
    Layout();
    UpdateMenu();
}

/// Reconciles the frame's full-screen mode with the active page.
void BrowserFrame::UpdateFullScreen() {
    bool element = selected >= 0 && pages[selected]->HasFullScreenElement();
    SetFullScreen(manualFullScreen || element);
}

/// Restores the frame from full-screen mode.
void BrowserFrame::ExitFullScreen() {
    manualFullScreen = false;
    SetFullScreen(false);
    if (selected >= 0) {
        pages[selected]->ExitFullScreenElement();
    }
}

/// Switches the frame between normal and full-screen viewing.
void BrowserFrame::ToggleFullScreen() {
    if (fullScreen) {
        ExitFullScreen();
    } else {
        manualFullScreen = true;
        UpdateFullScreen();
    }
}

/// Positions the tab strip, active browser page and status bar.
void BrowserFrame::Layout() {
    RECT client = {};
    GetClientRect(window, &client);
    RECT content = {};
    if (!fullScreen) {
        SendMessageW(status, WM_SIZE, 0, 0);
        BrowserContainer& scope = ActiveContainer();
        LayoutStatusIndicators(status, true, &scope == &GetBrowserProfile().standard ? L"" : scope.name);
        SetStatusBookmark(status, pageBookmarked);
        if (selected >= 0) {
            pages[selected]->RefreshPageStatus();
        }
        RECT statusBounds = {};
        GetWindowRect(status, &statusBounds);
        int height = std::max(0L, client.bottom - statusBounds.bottom + statusBounds.top);
        SetWindowPos(tabs, nullptr, 0, 0, client.right, height, SWP_NOZORDER | SWP_NOACTIVATE);
        tabStrip.UpdateWidth();
        content = GetTabContentRect(tabs);
        MapWindowPoints(window, tabs, reinterpret_cast<POINT*>(&content), 2);
    }
    for (size_t index = 0; index < pages.size(); ++index) {
        BrowserForm* page = pages[index].Get();
        bool expanded = fullScreen && static_cast<int>(index) == selected;
        HWND parent = expanded ? window : tabs;
        if (GetParent(page->GetWindow()) != parent) {
            SetParent(page->GetWindow(), parent);
        }
        page->SetFullScreen(expanded);
        RECT bounds = expanded ? client : content;
        SetWindowPos(page->GetWindow(), nullptr, bounds.left, bounds.top,
            std::max(0L, bounds.right - bounds.left), std::max(0L, bounds.bottom - bounds.top),
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
    int show = fullScreen ? SW_HIDE : SW_SHOWNOACTIVATE;
    ShowWindow(tabs, show);
    ShowWindow(status, show);
}

/// Updates the tab caption and, for the selected tab, the frame title.
void BrowserFrame::UpdatePageTitle(HWND page) {
    UpdateTabCaptions(page);
    if (selected >= 0 && pages[selected]->GetWindow() == page) {
        UpdateWindowTitle();
    }
}

/// Refreshes tab captions after an address or title change.
void BrowserFrame::UpdateTabCaptions(HWND page) {
    for (size_t index = 0; index < pages.size(); ++index) {
        if (page && pages[index]->GetWindow() != page) {
            continue;
        }
        bool active = static_cast<int>(index) == selected;
        std::wstring caption = tabStrip.Caption(pages[index]->GetTitle(), 16, active);
        TCITEMW item = {};
        item.mask = TCIF_TEXT;
        item.pszText = caption.data();
        TabCtrl_SetItem(tabs, static_cast<int>(index), &item);
    }
}

/// Updates the native window title for the selected page.
void BrowserFrame::UpdateWindowTitle() {
    if (selected >= 0) {
        std::wstring caption = pages[selected]->GetTitle() + L" — " PRODUCT_NAME;
        SetWindowTextW(window, caption.c_str());
    }
}

/// Refreshes the icons shown by the browser frame and its tabs.
void BrowserFrame::UpdateIcons() {
    int size = MulDiv(16, GetSystemDialogDpi(tabs), USER_DEFAULT_SCREEN_DPI);
    int count = static_cast<int>(pages.size()) + 2;
    HIMAGELIST replacement = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, count, 4);
    if (!replacement || !ImageList_SetImageCount(replacement, count)) {
        if (replacement) {
            ImageList_Destroy(replacement);
        }
        OutputDebugStringW(PRODUCT_NAME L": creating the tab icon list failed.\n");
        return;
    }
    const int pendingIcon = UsesDarkAppTheme() ? DarkGrayGlobeIconIndex : WhiteGlobeIconIndex;
    const int iconIndices[] = { pendingIcon, APPLICATION_ICON_INDEX };
    for (int index = 0; index < ARRAYSIZE(iconIndices); ++index) {
        HICON icon = LoadApplicationIcon(instance, iconIndices[index], size, size);
        int added;
        if (icon) {
            added = ImageList_ReplaceIcon(replacement, index, icon);
        } else {
            added = -1;
        }
        if (added == -1) {
            ImageList_Destroy(replacement);
            OutputDebugStringW(PRODUCT_NAME L": loading a fallback tab icon failed.\n");
            return;
        }
    }
    TabCtrl_SetImageList(tabs, replacement);
    if (images) {
        ImageList_Destroy(images);
    }
    images = replacement;
    for (int index = 0; index < static_cast<int>(pages.size()); ++index) {
        UpdateIcon(index);
    }
}

/// Resolves the tab image without replacing either of the two shared fallback icons.
int BrowserFrame::TabImage(const BrowserForm& page, int slot) const {
    if (!page.HasPageIcon()) {
        return 0;
    }
    int size = MulDiv(16, GetSystemDialogDpi(tabs), USER_DEFAULT_SCREEN_DPI);
    HBITMAP bitmap = page.GetFaviconBitmap(size);
    if (bitmap) {
        BOOL replaced = ImageList_Replace(images, slot, bitmap, nullptr);
        DeleteObject(bitmap);
        if (replaced) {
            return slot;
        }
    }
    if (!page.CanUseDefaultPageIcon()) {
        return 0;
    }
    int iconIndex = FeedPageIconIndex;
    if (!IsFeedContent(page.GetPageContent())) {
        const NativeService* service = NativeText::FindService(page.GetAddress());
        if (!service) {
            return 1;
        }
        iconIndex = NativeText::IsFileService(service->protocol) ? FtpPageIconIndex : GopherPageIconIndex;
    }
    HICON icon = LoadApplicationIcon(instance, iconIndex, size, size);
    if (icon && ImageList_ReplaceIcon(images, slot, icon) != -1) {
        return slot;
    }
    return 0;
}

/// Updates one tab icon when its page or favicon changes.
void BrowserFrame::UpdateIcon(int index) {
    if (!images) {
        return;
    }
    TCITEMW item = {};
    item.mask = TCIF_IMAGE;
    item.iImage = TabImage(*pages[index].Get(), index + 2);
    TabCtrl_SetItem(tabs, index, &item);
}

/// Recalculates the frame's fonts and control sizes for the current display.
void BrowserFrame::UpdateMetrics() {
    ApplyBrowserWindowIcons(window);
    if (commandMenuDpi != GetSystemDialogDpi(window)) {
        UpdateCommandIcons();
    }
    UINT dpi = GetSystemDialogDpi(window);
    NONCLIENTMETRICSW metrics = {};
    metrics.cbSize = sizeof(metrics);
    if (!GetUiNonClientMetrics(dpi, metrics)) {
        return;
    }
    HFONT replacement = CreateFontIndirectW(&metrics.lfMessageFont);
    HFONT replacementStatus = CreateFontIndirectW(&metrics.lfStatusFont);
    if (!replacement || !replacementStatus) {
        if (replacement) {
            DeleteObject(replacement);
        }
        if (replacementStatus) {
            DeleteObject(replacementStatus);
        }
        return;
    }
    SendMessageW(tabs, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(status, WM_SETFONT, reinterpret_cast<WPARAM>(replacementStatus), TRUE);
    bool refreshPages = font != nullptr;
    if (refreshPages) {
        DeleteObject(font);
        DeleteObject(statusFont);
    }
    font = replacement;
    statusFont = replacementStatus;
    tabStrip.SetBoldActiveTab(GetBrowserSettings().boldActiveTab);
    HDC dc = GetDC(tabs);
    HGDIOBJ previous = SelectObject(dc, font);
    TEXTMETRICW text = {};
    GetTextMetricsW(dc, &text);
    SelectObject(dc, previous);
    ReleaseDC(tabs, dc);
    int padding = 3 * GetUiSystemMetric(SM_CXEDGE, dpi);
    TabCtrl_SetPadding(tabs, padding, GetUiSystemMetric(SM_CYEDGE, dpi));
    tabStrip.SetHeight(text.tmHeight + 4 * GetUiSystemMetric(SM_CYEDGE, dpi));
    UpdateIcons();
    if (refreshPages) {
        for (const ComPtr<BrowserForm>& page : pages) {
            SendMessageW(page->GetWindow(), WM_SETTINGCHANGE, 0, 0);
        }
    }
    UpdateWindowTitle();
    Layout();
}

/// Refreshes the status indicators of the active browser frame.
void BrowserFrame::UpdateIdleStatus() {
    GetDownloadsForm().UpdateStatus();
    preferencesForm.UpdateHistoryButtons();
    bool inactive = GetActiveWindow() == nullptr;
    for (BrowserFrame* frame : Frames) {
        if (!frame->status) {
            continue;
        }
        UpdateStatusIndicators(frame->status);
        frame->historyForm.UpdateStatus();
        frame->bookmarksForm.UpdateStatus();
        if (!inactive && frame->selected >= 0) {
            frame->pages[frame->selected]->RestoreInputCaret();
        }
        if (inactive == frame->inactiveStatusTimer) {
            continue;
        }
        if (inactive) {
            frame->inactiveStatusTimer =
                SetTimer(frame->window, INACTIVE_STATUS_TIMER, INACTIVE_STATUS_INTERVAL, nullptr) != 0;
            if (!frame->inactiveStatusTimer) {
                OutputDebugStringW(PRODUCT_NAME L": scheduling inactive keyboard indicators failed.\n");
            }
        } else {
            KillTimer(frame->window, INACTIVE_STATUS_TIMER);
            frame->inactiveStatusTimer = false;
        }
    }
}

/// Checks the shortcut state of the frame that owns this tab.
bool BrowserFrame::ClosingTabs(HWND owner) {
    for (BrowserFrame* frame : Frames) {
        if (frame->window == owner) {
            return frame->tabStrip.ClosingTabs(owner);
        }
    }
    return false;
}

/// Routes keyboard input to the appropriate dialog, control or browser command.
bool BrowserFrame::Translate(MSG& message) {
    if (PageInfoForm::Translate(message)
            || preferencesForm.Translate(message)
            || GetDownloadsForm().Translate(message)) {
        return true;
    }
    for (BrowserFrame* frame : Frames) {
        if (frame->tabStrip.CloseShortcutReleased() && frame->selected >= 0) {
            frame->pages[frame->selected]->ResumeWebDialogs();
        }
        if (message.message == WM_KEYDOWN
            && message.wParam == VK_BACK
            && GetKeyState(VK_CONTROL) >= 0
            && GetKeyState(VK_SHIFT) >= 0
            && GetKeyState(VK_MENU) >= 0
            && GetKeyState(VK_LWIN) >= 0
            && GetKeyState(VK_RWIN) >= 0
            && frame->selected >= 0
            && (message.hwnd == frame->window
                || message.hwnd == frame->tabs
                || message.hwnd == frame->pages[frame->selected]->GetWindow())) {
            if (!(HIWORD(message.lParam) & KF_REPEAT)) {
                frame->Execute(ID_NAV_BACK);
            }
            return true;
        }
        bool keyDown = message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN;
        if (keyDown
                && message.wParam != VK_F5
                && frame->selected >= 0
                && frame->bookmarksForm.GetWindow()
                && GetAncestor(message.hwnd, GA_ROOT) == frame->bookmarksForm.GetWindow()
                && frame->pages[frame->selected]->TranslateNavigationKey(message)) {
            return true;
        }
        if (keyDown
                && (message.wParam == VK_LEFT || message.wParam == VK_RIGHT || message.wParam == VK_UP)
                && (HIWORD(message.lParam) & KF_ALTDOWN || GetKeyState(VK_MENU) < 0)
                && GetKeyState(VK_CONTROL) >= 0
                && GetAncestor(message.hwnd, GA_ROOT) == frame->window) {
            if (message.wParam == VK_UP) {
                if (!(HIWORD(message.lParam) & KF_REPEAT)) {
                    frame->Execute(ID_NAV_UP);
                }
            } else {
                frame->Execute(message.wParam == VK_LEFT ? ID_NAV_BACK : ID_NAV_FORWARD);
            }
            return true;
        }
        if (keyDown
                && message.wParam == VK_F11
                && GetAncestor(message.hwnd, GA_ROOT) == frame->window
                && GetKeyState(VK_CONTROL) >= 0
                && GetKeyState(VK_MENU) >= 0) {
            if (!(message.lParam & 0x40000000)) {
                frame->ToggleFullScreen();
            }
            return true;
        }
        if (message.message == WM_MOUSEWHEEL
                && GetAncestor(message.hwnd, GA_ROOT) == frame->window
                && ScrollTabHeaders(frame->window, frame->tabs, message.wParam, message.lParam)) {
            return true;
        }
        if (frame->TranslateInformationMessage(message) || frame->bookmarksForm.Translate(message)) {
            return true;
        }
        if (frame->exceptions.Translate(message)) {
            return true;
        }
        if (frame->networkLog.Translate(message) || frame->historyForm.Translate(message)) {
            return true;
        }
        if (GetAncestor(message.hwnd, GA_ROOT) == frame->window
                && TranslateAcceleratorW(frame->window, frame->accelerators, &message)) {
            return true;
        }
    }
    return false;
}

/// Subclasses the tab strip to handle native tab interactions.
LRESULT CALLBACK BrowserFrame::TabsProc(HWND control, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    BrowserFrame* frame = reinterpret_cast<BrowserFrame*>(reference);
    if (message == WM_RBUTTONUP
            && frame->ShowTabContextMenu(POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) })) {
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(control, TabsProc, subclass);
    }
    bool closeOnDoubleClick = GetBrowserSettings().closeTabsOnDoubleClick;
    return frame->tabStrip.HandleMessage(message, wParam, lParam, closeOnDoubleClick);
}

/// Recognizes the same commands in the File and link menus.
bool BrowserFrame::IsContainerCommand(UINT command) {
    return command == ID_ADD_CONTAINER || command > ContainerFirst && command < ContainerLimit;
}

/// Lists Default first, followed by the other containers in creation order.
void BrowserFrame::FillContainerMenu(HMENU popup) {
    while (GetMenuItemCount(popup) > 0) {
        if (!DeleteMenu(popup, 0, MF_BYPOSITION)) {
            return;
        }
    }
    UINT command = ContainerFirst + 1;
    for (const BrowserContainer& entry : GetBrowserProfile().containers) {
        if (command >= ContainerLimit) {
            break;
        }
        std::wstring caption;
        for (wchar_t character : entry.name) {
            if (character == L'&') {
                caption += L'&';
            }
            caption += character;
        }
        AppendMenuW(popup, MF_STRING, command++, caption.c_str());
    }
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    if (command < ContainerLimit) {
        AppendMenuW(popup, MF_STRING, ID_ADD_CONTAINER, T(TXT_ADD_CONTAINER));
    }
}

/// Updates the cache total when the list of containers changes.
static void UpdateCacheProfiles() {
    std::vector<std::wstring> directories;
    for (const BrowserContainer& scope : GetBrowserProfile().containers) {
        directories.push_back(scope.directory);
    }
    GetBrowserCacheMonitor().SetProfiles(std::move(directories));
}

/// Creates a fresh tab without changing the container of the source tab.
void BrowserFrame::OpenContainer(HWND root, UINT command, const std::wstring& target) {
    BrowserFrame* frame = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(root, GWLP_USERDATA));
    if (!frame) {
        return;
    }
    BrowserProfile& profile = GetBrowserProfile();
    BrowserContainer* scope = nullptr;
    if (command == ID_ADD_CONTAINER) {
        ContainerForm dialog;
        scope = dialog.Show(root, frame->instance);
        if (scope) {
            UpdateCacheProfiles();
            if (preferencesForm.Owner()) {
                preferencesForm.RefreshContainers();
            }
        }
    } else {
        UINT index = ContainerFirst;
        for (BrowserContainer& entry : profile.containers) {
            if (++index == command) {
                scope = &entry;
                break;
            }
        }
    }
    if (scope) {
        frame->ExitFullScreen();
        if (!frame->AddTab(target, nullptr, nullptr, true, false, -1, scope)) {
            MessageBoxW(root, T(TXT_A_NEW_BLANK_TAB_COULD_NOT_BE_CREATED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
        }
    }
}

/// Executes a command from the browser frame or its menu.
void BrowserFrame::Execute(UINT command) {
    if (IsContainerCommand(command)) {
        OpenContainer(window, command, InitialPage);
        return;
    }
    if (PageStyles::IsCommand(command)) {
        BrowserForm* tab = selected >= 0 ? pages[selected].Get() : nullptr;
        if (tab && tab->GetPageStyles()) {
            tab->GetPageStyles()->Choose(command);
        }
        return;
    }
    if (command == ID_HISTORY_OPEN
            || command >= HistoryForm::FirstRecent && command < HistoryForm::FirstClosed) {
        std::wstring target = historyForm.Address(command);
        if (selected >= 0 && !target.empty()) {
            pages[selected]->Navigate(target);
        }
        return;
    }
    if (command >= HistoryForm::FirstClosed && command < HistoryForm::RestoreAll) {
        ReopenTab(command - HistoryForm::FirstClosed);
        return;
    }
    if (command == HistoryForm::RestoreAll) {
        UINT limit = GetBrowserSettings().historyMenuLimit;
        for (UINT index = 0; index < limit; ++index) {
            if (!ReopenTab()) {
                break;
            }
        }
        return;
    }
    const wchar_t* engine = SearchEngineCommand(command);
    if (engine) {
        BrowserSettings& settings = GetBrowserSettings();
        if (settings.searchEngine == engine) {
            return;
        }
        std::wstring previous = settings.searchEngine;
        settings.searchEngine = engine;
        if (!SaveBrowserSettings()) {
            settings.searchEngine = std::move(previous);
            MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        } else {
            preferencesForm.RefreshSearchEngine();
        }
        return;
    }
    switch (command) {
        case ID_VIEW_FULLSCREEN:
            ToggleFullScreen();
            return;
        case ID_VIEW_EXITFULLSCREEN:
            ExitFullScreen();
            return;
        case ID_NAV_ADDRESS:
        case ID_SEARCH_FOCUS:
            ExitFullScreen();
            break;
        case ID_BOOKMARK_ADD:
            AddBookmark();
            return;
        case ID_BOOKMARK_ADD_ALL:
            AddAllBookmarks();
            return;
        case ID_BOOKMARK_MANAGE:
            ManageBookmarks();
            return;
        case ID_BOOKMARK_REMOVE:
            RemoveBookmark();
            return;
        case ID_TOOLS_NETWORKLOG:
            networkLog.Show(window, instance, GetSettingsStorage());
            if (networkLog.GetWindow()) {
                ConnectInformationForm(networkLog.GetWindow());
                UpdateFindTarget(networkLog.GetWindow());
            }
            return;
        case ID_TOOLS_NETWORK_EXCEPTIONS:
            if (selected >= 0) {
                exceptions.Show(window, instance, pages[selected]->GetNetworkPageHost());
            } else {
                exceptions.Show(window, instance, L"");
            }
            return;
        case ID_TOOLS_UPDATE_FILTERS:
            RequestContentFilterUpdate();
            return;
        case ID_TOOLS_ENHANCER:
            OpenTab(window, EnhancerOptionsUrl(ActiveContainer().id), true);
            return;
        case IDC_CLEAR_ADDRESS_HISTORY:
        case IDC_CLEAR_SEARCH_HISTORY:
        case IDC_CLEAR_DOWNLOAD_HISTORY:
        case IDC_CLEAR_BROWSING_HISTORY:
        case IDC_CLEAR_BROWSER_CACHE:
        case IDC_CLEAR_COOKIES:
        case IDC_CLEAR_FORM_AUTOFILL:
            if (preferencesForm.Owner() == window) {
                ClearData(std::vector<int>{ static_cast<int>(command) }, preferencesForm.Target());
            }
            return;
        case ID_HISTORY_SHOW_ALL:
            historyForm.Show(window, instance, ActiveContainer().visits);
            return;
        case ID_CLEAR_DATA:
            ShowClearData();
            return;
        case ID_TOOLS_PREFERENCES:
            OpenPreferences();
            return;
        case ID_TOOLS_JAVASCRIPT:
        case ID_TOOLS_COOKIES:
        case ID_TOOLS_TEXT_ONLY:
            ToggleProtection(command);
            return;
        case ID_FILE_NEW:
            CreateNew(instance, InitialPage, SW_SHOWNORMAL);
            return;
        case ID_TAB_NEW:
            ExitFullScreen();
            AddTab(InitialPage);
            return;
        case ID_TAB_CLOSE:
            CloseTab(selected);
            return;
        case ID_EDIT_FIND:
        case ID_EDIT_FIND_NEXT:
        case ID_EDIT_FIND_PREVIOUS:
            UpdateFindTarget(window, command);
            return;
        case ID_TAB_REOPEN:
            ReopenTab();
            return;
        case ID_TAB_NEXT:
        case ID_TAB_PREVIOUS:
            if (!pages.empty()) {
                int step = command == ID_TAB_NEXT ? 1 : static_cast<int>(pages.size()) - 1;
                SelectTab((selected + step) % static_cast<int>(pages.size()));
            }
            return;
        case ID_FILE_OFFLINE:
            SetWorkingOffline(!IsWorkingOffline());
            UpdateMenu();
            return;
        case ID_FILE_EXIT:
            PostMessageW(window, WM_CLOSE, 0, 0);
            return;
        case ID_HELP_ABOUT:
        case ID_HELP_CONTENTS:
            ShowInformationWindow(command == ID_HELP_CONTENTS);
            return;
    }
    if (selected >= 0) {
        SendMessageW(pages[selected]->GetWindow(), WM_COMMAND, command, 0);
    }
}

/// Shows a menu destination in the left status field until the selection moves away.
void BrowserFrame::UpdateMenuLink(HMENU menu, WPARAM selection) {
    std::wstring target;
    if (menu && !(HIWORD(selection) & (MF_POPUP | MF_SEPARATOR | MF_DISABLED | MF_GRAYED | MF_SYSMENU))) {
        UINT command = LOWORD(selection);
        bool feedMenu = menu == viewFeedMenu || menu == GetSubMenu(favorites, BookmarkFeedsPosition);
        if (feedMenu && command && command <= menuFeeds.size()) {
            target = menuFeeds[command - 1].url;
        } else if (command == ID_BOOKMARK_MANAGE) {
            target = bookmarks.HighlightedAddress(menu);
        } else {
            target = historyForm.Address(command);
        }
    }
    if (!menuLinkVisible && target.empty()) {
        return;
    }
    menuLinkVisible = !target.empty();
    BrowserForm* tab = selected >= 0 ? pages[selected].Get() : nullptr;
    ConnectionStatus* connection = tab ? tab->GetConnectionStatus() : nullptr;
    if (connection) {
        connection->SetHoveredLink(target);
    } else {
        SetStatusLink(status, target);
    }
}

/// Refreshes the contents of the native submenu being opened.
void BrowserFrame::RefreshMenuPopup(HMENU popup) {
    if (UpdateSearchEngineMenu(popup, GetBrowserSettings().searchEngine)) {
        return;
    }
    if (popup == GetSubMenu(GetSubMenu(mainMenu, 0), 1)) {
        FillContainerMenu(popup);
    } else if (popup == favorites) {
        UpdateBookmarks();
        UpdateFeedMenu(popup, BookmarkFeedsPosition);
    } else if (selected >= 0 && popup == GetSubMenu(mainMenu, 1)) {
        pages[selected]->UpdateEditMenu(popup);
    } else if (popup == GetSubMenu(mainMenu, 2)) {
        UpdateMenu();
        PageStyles::UpdateMenu(popup, selected >= 0 ? pages[selected]->GetPageStyles() : nullptr);
        UpdateFeedMenu(popup, ViewFeedsPosition);
    } else if (popup == GetSubMenu(mainMenu, 3)) {
        UpdateMenu();
        historyForm.UpdateMenu(window, popup, &ActiveContainer().visits, ClosedTabEntries());
    } else if (popup == GetSubMenu(mainMenu, 0)) {
        UpdateMenu();
    } else if (popup == GetSubMenu(mainMenu, 5)) {
        UpdateMenu();
        if (selected >= 0) {
            pages[selected]->UpdateAudioMenu(popup);
        }
    } else if (popup == GetSubMenu(mainMenu, 6)) {
        if (selected >= 0) {
            pages[selected]->UpdateScreenshotMenu(popup);
        }
        bool ready = selected >= 0 && pages[selected]->HasLoadedPage();
        EnableMenuItem(popup, ID_TOOLS_PAGE_INFO, MF_BYCOMMAND | (ready ? MF_ENABLED : MF_GRAYED));
        UINT devTools = selected >= 0 && pages[selected]->CanOpenDevTools() ? MF_ENABLED : MF_GRAYED;
        EnableMenuItem(popup, ID_TOOLS_DEVTOOLS, MF_BYCOMMAND | devTools);
    } else {
        UpdateBookmarkPopup(popup);
    }
}

/// Dispatches native window messages to the browser frame.
LRESULT BrowserFrame::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleStatusContextMenu(status, message, wParam, lParam)) {
        return TRUE;
    }
    if (HandleInformationMessage(message, wParam, lParam)) {
        return 0;
    }
    switch (message) {
        case findVisibilityChangedMessage:
            UpdateInformationWindowsTopmost(window);
            return findSession->pageFind.AttachForm(ActiveContainer().findHistory);
        case WM_CREATE:
            accelerators = LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDR_ACCELERATORS));
            if (!accelerators) {
                return -1;
            }
            DragAcceptFiles(window, TRUE);
            bookmarkThread = CreateThread(nullptr, 0, ReadBookmarks, this, 0, nullptr);
            if (!bookmarkThread) {
                OutputDebugStringW(PRODUCT_NAME L": could not start loading bookmarks in the background.\n");
                PostMessageW(window, BookmarksReadyMessage, 0, 0);
            }
            status = CreateWindowExW(0, STATUSCLASSNAMEW, L"",
                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | CCS_NODIVIDER | SBARS_TOOLTIPS,
                0, 0, 0, 0,
                window, nullptr, instance, nullptr);
            if (!status || !InstallFlatStatusBarHandler(status)) {
                return -1;
            }
            GetBrowserCacheMonitor().Watch(status);
            UpdateCacheProfiles();
            tabs = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN
                | WS_CLIPSIBLINGS | TCS_FIXEDWIDTH | TCS_FORCELABELLEFT | TCS_FOCUSNEVER | TCS_TOOLTIPS,
                0, 0, 0, 0, window, reinterpret_cast<HMENU>(IDC_TABS), instance, nullptr);
            if (!tabStrip.Install(tabs, TabsProc, this) || !InitializeMenu()) {
                return -1;
            }
            if (initialSession) {
                restorePending = true;
                pages.reserve(initialSession->tabs.size());
                for (const BrowserTabState& state : initialSession->tabs) {
                    BrowserContainer* scope = GetBrowserProfile().FindContainer(state.containerId);
                    if (!scope) {
                        return -1;
                    }
                    ComPtr<BrowserForm> page = Microsoft::WRL::Make<BrowserForm>(*scope);
                    if (!page) {
                        return -1;
                    }
                    page->RestoreSessionState(state);
                    if (!AddTab(state.address, page.Get(), nullptr, false, true)) {
                        return -1;
                    }
                }
            } else if (!AddTab(initialTarget, nullptr, nullptr, false, true, -1, initialContainer)) {
                return -1;
            }
            SelectTab(initialSession ? initialSession->selected : 0);
            if (selected < 0) {
                return -1;
            }
            UpdateMetrics();
            return 0;
        case PreferencesAppliedMessage:
            SettingsChanged();
            return 0;
        case BOOKMARKS_CHANGED:
            BookmarksChanged();
            PrepareBookmarkFind();
            return 0;
        case PageFindChangedMessage:
            if (informationSearchWindow == window
                    && selected >= 0
                    && pages[selected]->GetWindow() == reinterpret_cast<HWND>(wParam)) {
                UpdateFindTarget(window);
            }
            return 0;
        case BrowserAddressChangedMessage:
            if (selected >= 0 && pages[selected]->GetWindow() == reinterpret_cast<HWND>(wParam)) {
                UpdateBookmarkStatus();
            }
            return 0;
        case WM_ENTERMENULOOP:
            StartBookmarkMenuWheel(window);
            break;
        case WM_EXITMENULOOP:
            StopBookmarkMenuWheel(window);
            break;
        case BookmarkMenuWheelMessage:
            if (bookmarkMenuWheel.owner == window) {
                ScrollBookmarkMenu(reinterpret_cast<HWND>(wParam), static_cast<short>(lParam));
            }
            return 0;
        case PageZoomChangedMessage:
        case PageStylesChangedMessage:
            if (message == PageZoomChangedMessage) {
                for (BrowserFrame* frame : Frames) {
                    for (const ComPtr<BrowserForm>& page : frame->pages) {
                        page->RefreshZoom();
                    }
                }
            }
            if ((message == PageZoomChangedMessage || wParam) && !GetBrowserProfile().Save()) {
                MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME,
                    MB_OK | MB_ICONERROR);
            }
            if (selected >= 0) {
                pages[selected]->RefreshPageStatus();
            }
            return 0;
        case WM_MENUSELECT:
            UpdateMenuLink(reinterpret_cast<HMENU>(lParam), wParam);
            break;
        case WM_INITMENUPOPUP:
            RefreshMenuPopup(reinterpret_cast<HMENU>(wParam));
            return 0;
        case WM_MENUCOMMAND:
            SelectMenuItem(reinterpret_cast<HMENU>(lParam), static_cast<UINT>(wParam));
            return 0;
        case BROWSER_NAVIGATION_FINISHED:
            if (selected >= 0 && pages[selected]->GetWindow() == reinterpret_cast<HWND>(wParam)) {
                StartRestoredTabs();
            }
            return 0;
        case BrowserInitializationMessage:
            if (FAILED(static_cast<HRESULT>(lParam))) {
                HandleStartupFailure(reinterpret_cast<HWND>(wParam));
            }
            return 0;
        case BookmarksReadyMessage:
            if (LoadBookmarks()) {
                UpdateBookmarkStatus();
                const wchar_t* error = PrepareBookmarkMenu();
                if (error) {
                    OutputDebugStringW(error);
                }
            }
            return 0;
        case BrowserPopupResolvedMessage:
            ResolvePendingPopup(reinterpret_cast<HWND>(wParam), lParam != 0);
            return 0;
        case WM_COPYDATA:
            return QueueOpenRequests(reinterpret_cast<const COPYDATASTRUCT*>(lParam));
        case BrowserOpenRequestsMessage:
            OpenPendingRequests();
            return 0;
        case WM_DROPFILES:
            OpenDroppedFiles(reinterpret_cast<HDROP>(wParam));
            return 0;
        case WM_COMMAND:
            Execute(LOWORD(wParam));
            return 0;
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(lParam)->hwndFrom == status
                    && reinterpret_cast<NMHDR*>(lParam)->code == NM_DBLCLK) {
                DWORD_PTR part = reinterpret_cast<NMMOUSE*>(lParam)->dwItemSpec;
                if (part == StatusCachePart) {
                    ClearData(std::vector<int>{ IDC_CLEAR_BROWSER_CACHE }, ActiveContainer());
                    return TRUE;
                }
                if (part == StatusContainerPart && &ActiveContainer() != &GetBrowserProfile().standard) {
                    OpenPreferences(true);
                    return TRUE;
                }
            }
            if (reinterpret_cast<NMHDR*>(lParam)->hwndFrom == tabs
                    && reinterpret_cast<NMHDR*>(lParam)->code == TCN_SELCHANGE) {
                SelectTab(TabCtrl_GetCurSel(tabs));
            }
            return 0;
        case TabWidthChangedMessage:
            UpdateTabCaptions();
            return TRUE;
        case TabMoveMessage:
            MoveTab(static_cast<int>(wParam), static_cast<int>(lParam));
            return TRUE;
        case tabCloseMessage:
        case tabDoubleClickMessage:
            if (message == tabCloseMessage || GetBrowserSettings().closeTabsOnDoubleClick) {
                CloseTab(static_cast<int>(wParam), TabCloseReason::HeaderClick);
            }
            return TRUE;
        case NETWORK_EXCEPTION_SITE_CHANGED:
            if (selected >= 0 && pages[selected]->GetWindow() == reinterpret_cast<HWND>(wParam)) {
                exceptions.SetSite(pages[selected]->GetNetworkPageHost());
            }
            return 0;
        case NETWORK_EXCEPTIONS_CHANGED:
            for (BrowserFrame* frame : Frames) {
                frame->exceptions.Refresh();
                for (const ComPtr<BrowserForm>& page : frame->pages) {
                    page->ApplySettings();
                }
            }
            return 0;
        case BrowserFaviconChangedMessage:
            for (int index = 0; index < static_cast<int>(pages.size()); ++index) {
                if (pages[index]->GetWindow() == reinterpret_cast<HWND>(wParam)) {
                    pages[index]->UpdateHistoryIcon();
                    UpdateIcon(index);
                    break;
                }
            }
            return 0;
        case BrowserTitleChangedMessage:
            UpdatePageTitle(reinterpret_cast<HWND>(wParam));
            return 0;
        case BrowserFullScreenChangedMessage:
            if (selected >= 0 && pages[selected]->GetWindow() == reinterpret_cast<HWND>(wParam)) {
                SetFullScreen(manualFullScreen || lParam != 0);
            }
            return 0;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                Layout();
            }
            if (selected >= 0) {
                pages[selected]->SetVisible(wParam != SIZE_MINIMIZED);
            }
            return 0;
        case WM_TIMER:
            if (wParam == INACTIVE_STATUS_TIMER) {
                UpdateIdleStatus();
                return 0;
            }
            break;
        case WM_ENABLE:
            if (wParam && selected >= 0) {
                pages[selected]->ResumeWebDialogs();
            }
            break;
        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE) {
                UpdateFindTarget(window);
            }
            UpdateIdleStatus();
            break;
        case WM_ACTIVATEAPP:
        case WM_ENTERIDLE:
            UpdateIdleStatus();
            break;
        case WM_SETFOCUS:
            if (selected >= 0) {
                SetFocus(pages[selected]->GetWindow());
            }
            return 0;
        case WM_DPICHANGED:
            tabStrip.Reset();
            if (fullScreen) {
                if (!ResizeFullScreen()) {
                    OutputDebugStringW(PRODUCT_NAME L": resizing fullscreen after a DPI change failed.\n");
                }
            } else {
                SetWindowPos(window, nullptr, reinterpret_cast<RECT*>(lParam)->left,
                    reinterpret_cast<RECT*>(lParam)->top,
                    reinterpret_cast<RECT*>(lParam)->right - reinterpret_cast<RECT*>(lParam)->left,
                    reinterpret_cast<RECT*>(lParam)->bottom - reinterpret_cast<RECT*>(lParam)->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
            }
            UpdateMetrics();
            return 0;
        case WM_DISPLAYCHANGE:
            if (fullScreen && !ResizeFullScreen()) {
                OutputDebugStringW(PRODUCT_NAME L": resizing fullscreen after a display change failed.\n");
            }
            return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            UpdateMetrics();
            return 0;
        case SessionCookiesSavedMessage:
            if (FAILED(static_cast<HRESULT>(lParam))) {
                MessageBoxW(window, T(TXT_THE_SIGN_IN_SESSION_COULD_NOT_BE_SAVED), PRODUCT_NAME,
                    MB_OK | MB_ICONERROR);
            }
            if (closePending) {
                DestroyWindow(window);
            }
            return 0;
        case WM_CLOSE:
            if (closePending
                    || preferencesForm.Owner() == window && !preferencesForm.Close()
                    || !bookmarksForm.Close()
                    || !ConfirmDownloadClose(window)) {
                return 0;
            }
            if (!SaveOpenTabs(true)) {
                MessageBoxW(window, T(TXT_OPEN_TABS_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            }
            if (Frames.size() > 1 || SaveSessionCookiesBeforeClose(window)) {
                DestroyWindow(window);
            } else {
                closePending = true;
                ShowWindow(window, SW_HIDE);
            }
            return 0;
        case WM_DESTROY:
            StopBookmarkMenuWheel(window);
            if (preferencesForm.Owner() == window) {
                preferencesForm.Close(false);
            }
            tabStrip.Reset();
            bookmarksForm.Close(false);
            CloseInformationForms();
            networkLog.Close();
            historyForm.Close();
            exceptions.Close();
            for (const ComPtr<BrowserForm>& page : pages) {
                DestroyWindow(page->GetWindow());
            }
            selected = -1;
            pages.clear();
            for (const PendingBrowserPopup& popup : pendingPopups) {
                DestroyWindow(popup.page->GetWindow());
            }
            pendingPopups.clear();
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

/// Refreshes enabled and checked menu states for the active tab.
void BrowserFrame::UpdateMenu() {
    const BrowserSettings& settings = GetBrowserSettings();
    HMENU menu = mainMenu;
    CheckMenuItem(menu, ID_FILE_OFFLINE, MF_BYCOMMAND | (IsWorkingOffline() ? MF_CHECKED : MF_UNCHECKED));
    UINT reopen;
    if (ClosedTabIndex(0) == closedTabs.size()) {
        reopen = MF_GRAYED;
    } else {
        reopen = MF_ENABLED;
    }
    EnableMenuItem(menu, ID_TAB_REOPEN, MF_BYCOMMAND | reopen);
    CheckMenuItem(menu, ID_VIEW_FULLSCREEN, MF_BYCOMMAND | (fullScreen ? MF_CHECKED : MF_UNCHECKED));
    std::wstring host = CurrentWebHost();
    UINT available;
    if (host.empty()) {
        available = MF_GRAYED;
    } else {
        available = MF_ENABLED;
    }
    bool scripts = settings.SiteEnabled(host, &ExtensionRule::javaScript, settings.javaScript);
    bool cookies = settings.SiteEnabled(host, &ExtensionRule::cookies, settings.cookies);
    EnableMenuItem(menu, ID_TOOLS_JAVASCRIPT, MF_BYCOMMAND | available);
    EnableMenuItem(menu, ID_TOOLS_COOKIES, MF_BYCOMMAND | available);
    LocalizeSiteMenu(GetSubMenu(menu, 5), scripts, cookies);
    bool text = !host.empty() && settings.SiteEnabled(host, &ExtensionRule::textOnly, settings.textOnly);
    EnableMenuItem(menu, ID_TOOLS_TEXT_ONLY, MF_BYCOMMAND | available);
    CheckMenuItem(menu, ID_TOOLS_TEXT_ONLY, MF_BYCOMMAND | (text ? MF_CHECKED : MF_UNCHECKED));
}

/// Opens the browser Preferences window.
void BrowserFrame::OpenPreferences(bool proxyPage) const {
    if (!preferencesForm.Show(window, instance, ActiveContainer(), proxyPage)) {
        MessageBoxW(window, T(TXT_THE_PREFERENCES_EDITOR_COULD_NOT_BE_INITIALIZED),
            PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Refreshes the data removal controls in the open preferences window.
void BrowserFrame::BrowsingDataChanged() {
    preferencesForm.BrowsingDataChanged();
}

/// Remeasures the disk cache after complete or partial removal and reports any clearing error.
HRESULT BrowserFrame::ClearDataCallback::operator()(HRESULT result) const {
    if (temporary && temporary->GetWindow()) {
        PostMessageW(temporary->GetWindow(), WM_CLOSE, 0, 0);
    }
    if (cache && (SUCCEEDED(result) || result == E_ABORT)) {
        GetBrowserCacheMonitor().Refresh();
    }
    if (FAILED(result)) {
        preferencesForm.ReportClearError(control, result);
    }
    return S_OK;
}

/// Clears the selected data using only the WebView attached to the requested container.
HRESULT BrowserFrame::ClearProfileData(const std::vector<UINT>& controls, BrowserForm& page, bool temporary) {
    COREWEBVIEW2_BROWSING_DATA_KINDS kinds = {};
    for (UINT control : controls) {
        switch (control) {
            case IDC_CLEAR_COOKIES: {
                HRESULT result = ClearBrowserCookies(page.container.directory, page.GetWebView());
                if (FAILED(result)) {
                    preferencesForm.ReportClearError(control, result);
                }
                break;
            }
            case IDC_CLEAR_BROWSING_HISTORY:
                kinds |= COREWEBVIEW2_BROWSING_DATA_KINDS_BROWSING_HISTORY;
                break;
            case IDC_CLEAR_DOWNLOAD_HISTORY:
                kinds |= COREWEBVIEW2_BROWSING_DATA_KINDS_DOWNLOAD_HISTORY;
                break;
            case IDC_CLEAR_BROWSER_CACHE:
                kinds |= COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE;
                break;
            case IDC_CLEAR_FORM_AUTOFILL:
                kinds |= COREWEBVIEW2_BROWSING_DATA_KINDS_GENERAL_AUTOFILL;
                break;
        }
    }
    if (!kinds) {
        return S_FALSE;
    }
    ComPtr<ICoreWebView2_13> browser;
    HRESULT query = page.GetWebView()->QueryInterface(IID_PPV_ARGS(&browser));
    if (FAILED(query)) {
        return query;
    }
    ComPtr<ICoreWebView2Profile> profile;
    HRESULT result = browser->get_Profile(&profile);
    ComPtr<ICoreWebView2Profile2> data;
    if (SUCCEEDED(result)) {
        result = profile.As(&data);
    }
    if (FAILED(result)) {
        return result;
    }
    if (kinds & COREWEBVIEW2_BROWSING_DATA_KINDS_GENERAL_AUTOFILL) {
        result = FormHistory::Clear(profile.Get());
        if (FAILED(result)) {
            preferencesForm.ReportClearError(IDC_CLEAR_FORM_AUTOFILL, result);
            kinds &= ~COREWEBVIEW2_BROWSING_DATA_KINDS_GENERAL_AUTOFILL;
            if (!kinds) {
                return S_FALSE;
            }
        }
    }
    bool cache = kinds & COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE;
    ClearDataCallback cleared = { controls.front(), cache, nullptr };
    if (temporary) {
        cleared.temporary = &page;
    }
    ComPtr<ICoreWebView2ClearBrowsingDataCompletedHandler> callback =
        Microsoft::WRL::Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>(cleared);
    if (!callback) {
        return E_OUTOFMEMORY;
    }
    return data->ClearBrowsingData(kinds, callback.Get());
}

/// Saves the confirmed selection and uses the same removal commands as the History page.
void BrowserFrame::ShowClearData() {
    ClearDataForm form;
    BrowserSettings& settings = GetBrowserSettings();
    DWORD selection = settings.clearDataSelection;
    std::vector<int> controls;
    if (!form.Show(window, selection, controls, true)) {
        return;
    }
    if (selection != settings.clearDataSelection) {
        DWORD previous = settings.clearDataSelection;
        settings.clearDataSelection = selection;
        if (!SaveBrowserSettings()) {
            settings.clearDataSelection = previous;
            MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        }
    }
    for (BrowserContainer& scope : GetBrowserProfile().containers) {
        ClearData(controls, scope);
    }
    preferencesForm.UpdateHistoryButtons();
}

/// Clears local records and returns whether the WebView profile also needs to be updated.
bool BrowserFrame::ClearStoredData(UINT control, BrowserContainer& scope) {
    if (control == IDC_CLEAR_BROWSER_CACHE) {
        GopherClient::ClearPageCache(scope.id);
    }
    if (control == IDC_CLEAR_DOWNLOAD_HISTORY) {
        if (!GetDownloadsForm().ClearHistory(scope.id)) {
            preferencesForm.ReportClearError(control, E_FAIL);
            return false;
        }
    } else {
        bool browsing = control == IDC_CLEAR_BROWSING_HISTORY;
        bool combo = control == IDC_CLEAR_ADDRESS_HISTORY || control == IDC_CLEAR_SEARCH_HISTORY;
        if (combo) {
            BrowserProfile& profile = GetBrowserProfile();
            std::vector<std::wstring>& entries = control == IDC_CLEAR_ADDRESS_HISTORY
                ? scope.addressHistory
                : scope.searchHistory;
            std::vector<std::wstring> previous;
            previous.swap(entries);
            if (control == IDC_CLEAR_SEARCH_HISTORY) {
                for (BrowserSession& session : profile.windows) {
                    for (ClosedTab& tab : session.closedTabs) {
                        if (tab.state.containerId == scope.id) {
                            tab.search.clear();
                        }
                    }
                }
            }
            if (!profile.Save()) {
                previous.swap(entries);
                preferencesForm.ReportClearError(control, profile.Error());
                return false;
            }
        }
        if (browsing
            && (!LoadBookmarks()
                || !bookmarks.RetainVisits(scope.visits)
                || !scope.visits.Clear())) {
            preferencesForm.ReportClearError(control, E_FAIL);
            return false;
        }
        for (BrowserFrame* frame : Frames) {
            if (browsing) {
                for (size_t index = frame->closedTabs.size(); index > 0; --index) {
                    if (frame->closedTabs[index - 1].state.containerId == scope.id) {
                        frame->closedTabs.erase(frame->closedTabs.begin() + index - 1);
                    }
                }
                frame->UpdateMenu();
            } else if (control == IDC_CLEAR_SEARCH_HISTORY) {
                for (ClosedTab& tab : frame->closedTabs) {
                    if (tab.state.containerId == scope.id) {
                        tab.search.clear();
                    }
                }
            }
            for (const ComPtr<BrowserForm>& page : frame->pages) {
                if (&page->container == &scope) {
                    page->ClearHistory(control);
                }
            }
            for (const PendingBrowserPopup& popup : frame->pendingPopups) {
                if (&popup.page->container == &scope) {
                    popup.page->ClearHistory(control);
                }
            }
        }
        if (combo) {
            return false;
        }
        if (browsing && !SaveOpenTabs(false)) {
            preferencesForm.ReportClearError(control, GetBrowserProfile().Error());
        }
    }
    return true;
}

/// Uses a single WebView for all selected categories in this container.
void BrowserFrame::ClearData(const std::vector<int>& controls, BrowserContainer& scope) {
    std::vector<UINT> profileControls;
    for (int control : controls) {
        if (ClearStoredData(control, scope)) {
            profileControls.push_back(control);
        }
    }
    if (profileControls.empty()) {
        return;
    }
    BrowserForm* pending = nullptr;
    for (BrowserFrame* frame : Frames) {
        for (const ComPtr<BrowserForm>& page : frame->pages) {
            if (&page->container != &scope) {
                continue;
            }
            if (page->GetWebView()) {
                HRESULT result = ClearProfileData(profileControls, *page.Get());
                if (FAILED(result)) {
                    preferencesForm.ReportClearError(profileControls.front(), result);
                }
                return;
            }
            pending = page.Get();
        }
    }
    if (pending) {
        if (!pending->RequestProfileClear(profileControls)) {
            preferencesForm.ReportClearError(profileControls.front(), E_FAIL);
        }
        return;
    }
    ComPtr<BrowserForm> temporary = Microsoft::WRL::Make<BrowserForm>(scope);
    if (!temporary
            || !temporary->Create(instance, InitialPage, SW_HIDE, nullptr, tabs, status, true)
            || !temporary->RequestProfileClear(profileControls, true)) {
        preferencesForm.ReportClearError(profileControls.front(), E_FAIL);
    }
}

/// Returns the exact host of the selected web page for the View and Options menus.
std::wstring BrowserFrame::CurrentWebHost() const {
    if (selected < 0) {
        return {};
    }
    std::wstring address = pages[selected]->GetAddress();
    if (!address.starts_with(L"https://") && !address.starts_with(L"http://")) {
        return {};
    }
    return CanonicalDomain(address);
}

/// Toggles one option and removes its override when the inherited value applies again.
void BrowserFrame::ToggleProtection(UINT command) const {
    std::wstring host = CurrentWebHost();
    if (host.empty()) {
        return;
    }
    BrowserSettings& settings = GetBrowserSettings();
    ExtensionState ExtensionRule::*option = &ExtensionRule::javaScript;
    bool fallback = settings.javaScript;
    if (command == ID_TOOLS_COOKIES) {
        option = &ExtensionRule::cookies;
        fallback = settings.cookies;
    } else if (command == ID_TOOLS_TEXT_ONLY) {
        option = &ExtensionRule::textOnly;
        fallback = settings.textOnly;
    }
    bool enabled = settings.SiteEnabled(host, option, fallback);
    bool inherited = settings.SiteEnabled(ParentDomain(host), option, fallback);
    ExtensionState state = ExtensionState::Inherit;
    if (enabled == inherited) {
        state = inherited ? ExtensionState::Disabled : ExtensionState::Enabled;
    }
    std::vector<ExtensionRule> previous = settings.extensionRules;
    settings.SetSiteOption(host, option, state);
    if (!SaveBrowserSettings()) {
        settings.extensionRules.swap(previous);
        MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    preferencesForm.RefreshBrowserOptions(host, option, state);
    if (command == ID_TOOLS_TEXT_ONLY) {
        pages[selected]->RequestTextModeReload(!enabled);
    }
    SettingsChanged();
}

/// Applies settings changes to the open browser frames and dialogs.
void BrowserFrame::SettingsChanged() {
    AppLanguage language = GetBrowserSettings().language;
    bool languageChanged = language != GetApplicationLanguage();
    if (languageChanged) {
        SetApplicationLanguage(language);
        preferencesForm.RefreshLanguage();
        GetDownloadsForm().RefreshLanguage();
    }
    for (BrowserFrame* frame : Frames) {
        if (languageChanged) {
            frame->RefreshLanguage();
        }
        frame->tabStrip.SetBoldActiveTab(GetBrowserSettings().boldActiveTab);
        frame->UpdateMenu();
        for (const ComPtr<BrowserForm>& page : frame->pages) {
            page->ApplySettings();
        }
    }
}

/// Enables positional notifications for the native menu and bookmark submenus.
static bool ConfigureMenuNotifications(HMENU menu, bool bookmarks = false) {
    MENUINFO menuInformation = {};
    menuInformation.cbSize = sizeof(menuInformation);
    menuInformation.fMask = MIM_STYLE | MIM_APPLYTOSUBMENUS;
    menuInformation.dwStyle = MNS_NOTIFYBYPOS;
    if (bookmarks) {
        menuInformation.fMask |= MIM_MENUDATA;
        menuInformation.dwMenuData = BookmarkMenuData;
    }
    return SetMenuInfo(menu, &menuInformation) != FALSE;
}

/// Builds and initializes the browser frame's main menu.
bool BrowserFrame::InitializeMenu() {
    HMENU menu = CreateBrowserMenu();
    if (!menu) {
        return false;
    }
    FillContainerMenu(GetSubMenu(GetSubMenu(menu, 0), 1));
    HMENU view = GetSubMenu(menu, 2);
    HMENU feedMenu = GetSubMenu(view, ViewFeedsPosition);
    HMENU bookmarkMenu = GetSubMenu(menu, 4);
    if (!ConfigureMenuNotifications(menu)
            || !ConfigureMenuNotifications(feedMenu, true)
            || !ConfigureMenuNotifications(bookmarkMenu, true)
            || !fullScreen && !SetMenu(window, menu)) {
        DestroyMenu(menu);
        return false;
    }
    if (mainMenu) {
        DestroyMenu(mainMenu);
    }
    mainMenu = menu;
    UpdateCommandIcons();
    favorites = bookmarkMenu;
    viewFeedMenu = feedMenu;
    bookmarkMenuReady = false;
    pendingBookmarkPopups.clear();
    bookmarkMenuChildren.clear();
    populatedFolders.clear();
    return true;
}

/// Assigns the native command bitmaps after a menu or DPI change.
void BrowserFrame::UpdateCommandIcons() {
    UINT dpi = GetSystemDialogDpi(window);
    bool preferences = UpdateCommandIcon(ID_TOOLS_PREFERENCES, PreferencesIconIndex, preferencesImage, dpi);
    bool add = UpdateCommandIcon(ID_BOOKMARK_ADD, AddBookmarkIconIndex, addImage, dpi);
    bool manage = UpdateCommandIcon(ID_BOOKMARK_MANAGE, ManageBookmarksIconIndex, manageImage, dpi);
    if (preferences && add && manage) {
        commandMenuDpi = dpi;
    } else {
        commandMenuDpi = 0;
        OutputDebugStringW(PRODUCT_NAME L": setting command menu icons failed.\n");
    }
}

/// Reuses a command bitmap when the menu is recreated at the same DPI.
bool BrowserFrame::UpdateCommandIcon(UINT command, int iconIndex, HBITMAP& image, UINT dpi) const {
    HBITMAP replacement = image;
    if (commandMenuDpi != dpi) {
        int width = GetUiSystemMetric(SM_CXSMICON, dpi);
        int height = GetUiSystemMetric(SM_CYSMICON, dpi);
        HICON icon = LoadApplicationIcon(instance, iconIndex, width, height);
        replacement = LoadMenuImage(icon, width, height);
        if (!replacement) {
            return false;
        }
    }
    MENUITEMINFOW entry = {};
    entry.cbSize = sizeof(entry);
    entry.fMask = MIIM_BITMAP;
    entry.hbmpItem = replacement;
    if (!SetMenuItemInfoW(mainMenu, command, FALSE, &entry)) {
        if (replacement != image) {
            DeleteObject(replacement);
        }
        return false;
    }
    if (replacement != image) {
        DeleteObject(image);
        image = replacement;
    }
    return true;
}

/// Applies the current language to the frame and participating windows.
void BrowserFrame::RefreshLanguage() {
    if (InitializeMenu()) {
        if (!fullScreen) {
            DrawMenuBar(window);
        }
    } else {
        OutputDebugStringW(PRODUCT_NAME L": localizing the main menu failed.\n");
    }
    for (const ComPtr<BrowserForm>& page : pages) {
        page->RefreshLanguage();
    }
    UpdateTabCaptions();
    UpdateWindowTitle();
    RefreshInformation();
    findSession->find.RefreshLanguage();
    networkLog.RefreshLanguage();
    historyForm.RefreshLanguage();
    exceptions.RefreshLanguage();
    bookmarksForm.RefreshLanguage();
    Layout();
}

/// Dispatches a native menu selection to its command or bookmark.
void BrowserFrame::SelectMenuItem(HMENU menu, UINT position) {
    MENUITEMINFOW item = {};
    item.cbSize = sizeof(item);
    item.fMask = MIIM_ID | MIIM_DATA | MIIM_SUBMENU | MIIM_FTYPE;
    if (!GetMenuItemInfoW(menu, position, TRUE, &item) || item.hSubMenu || item.fType & MFT_SEPARATOR) {
        return;
    }
    if (menu == viewFeedMenu || menu == GetSubMenu(favorites, BookmarkFeedsPosition)) {
        if (position >= menuFeeds.size()) {
            return;
        }
        const PageFeed& feed = menuFeeds[position];
        if (menu != viewFeedMenu) {
            PageContent content = PageContent::Feed;
            if (selected >= 0 && pages[selected]->GetPageContent() == PageContent::Podcast) {
                std::wstring address = pages[selected]->GetAddress();
                if (feed.url == address.substr(0, address.find(L'#'))) {
                    content = PageContent::Podcast;
                }
            }
            AddBookmark(feed.url, feed.title, content);
        } else if (!OpenTab(window, feed.url, true)) {
            MessageBoxW(window, T(TXT_THE_FILE_OR_ADDRESS_COULD_NOT_BE_OPENED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
        }
        return;
    }
    if (item.dwItemData) {
        const Bookmark* bookmark = bookmarks.Find(static_cast<unsigned int>(item.dwItemData));
        if (bookmark && !bookmark->url.empty()) {
            bool activate = GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_SHIFT) < 0;
            OpenTab(window, bookmark->url, activate);
        }
    } else {
        Execute(item.wID);
    }
}

/// Shortens a bookmark caption to fit the main menu.
static std::wstring BookmarkMenuTitle(const std::wstring& title) {
    size_t length = 0;
    size_t ellipsisPosition = 0;
    for (size_t count = 0; count < BookmarkMenuTitleLimit && length < title.size(); ++count) {
        ellipsisPosition = length;
        if (IS_HIGH_SURROGATE(title[length])
                && length + 1 < title.size()
                && IS_LOW_SURROGATE(title[length + 1])) {
            ++length;
        }
        ++length;
    }
    bool shorten = length < title.size();
    size_t end = shorten ? ellipsisPosition : length;
    std::wstring caption;
    for (size_t index = 0; index < end; ++index) {
        wchar_t character = title[index];
        if (character == L'&') {
            caption += L'&';
        }
        caption += character < L' ' ? L' ' : character;
    }
    if (shorten) {
        caption += L'\u2026';
    }
    return caption;
}

/// Keeps the menu destinations stable until the user finishes choosing a feed.
void BrowserFrame::UpdateFeedMenu(HMENU parent, UINT slot) {
    HMENU menu = GetSubMenu(parent, slot);
    EnableMenuItem(parent, slot, MF_BYPOSITION | MF_GRAYED);
    menuFeeds.clear();
    for (int count = GetMenuItemCount(menu); count > 0; --count) {
        if (!DeleteMenu(menu, count - 1, MF_BYPOSITION)) {
            OutputDebugStringW(PRODUCT_NAME L": clearing the feed menu failed.\n");
            return;
        }
    }
    if (!PrepareBookmarkImages(GetSystemDialogDpi(window))) {
        OutputDebugStringW(T(TXT_BOOKMARK_ICONS_COULD_NOT_BE_LOADED));
    }
    bool adding = parent == favorites;
    if (selected < 0 || adding && !bookmarkMenuReady) {
        return;
    }
    bool full = adding && !bookmarks.HasRoom(0);
    menuFeeds = pages[selected]->GetFeeds();
    for (UINT position = 0; position < menuFeeds.size(); ++position) {
        const PageFeed& feed = menuFeeds[position];
        std::wstring caption = BookmarkMenuTitle(feed.title);
        MENUITEMINFOW entry = {};
        entry.cbSize = sizeof(entry);
        entry.fMask = MIIM_STRING | MIIM_ID | MIIM_STATE | MIIM_BITMAP;
        entry.wID = position + 1;
        entry.dwTypeData = caption.data();
        entry.hbmpItem = bookmarkImages[FeedItemImage];
        if (adding && bookmarks.Contains(feed.url)) {
            entry.fState = MFS_CHECKED | MFS_GRAYED;
        } else if (full) {
            entry.fState = MFS_GRAYED;
        }
        if (!InsertMenuItemW(menu, position, TRUE, &entry)) {
            OutputDebugStringW(PRODUCT_NAME L": adding a feed to the menu failed.\n");
            return;
        }
    }
    if (!menuFeeds.empty()) {
        EnableMenuItem(parent, slot, MF_BYPOSITION | MF_ENABLED);
    }
}

/// Inserts the native submenu associated with a bookmark folder.
bool BrowserFrame::InsertBookmarkPopup(HMENU menu, UINT position, MENUITEMINFOW& entry, bool hasChildren) {
    HMENU submenu = CreatePopupMenu();
    if (!submenu) {
        return false;
    }
    entry.fMask |= MIIM_SUBMENU;
    entry.hSubMenu = submenu;
    if (!ConfigureMenuNotifications(submenu, true)
            || hasChildren && !AppendMenuW(submenu, MF_STRING | MF_GRAYED, 0, L"")
            || !InsertMenuItemW(menu, position, TRUE, &entry)) {
        DestroyMenu(submenu);
        return false;
    }
    if (hasChildren) {
        pendingBookmarkPopups.emplace(submenu, static_cast<unsigned int>(entry.dwItemData));
    }
    return true;
}

/// Adds the requested level of the bookmark tree to the menu.
bool BrowserFrame::AppendBookmarkItems(HMENU menu, unsigned int folder) {
    const std::vector<const Bookmark*>& items = bookmarkMenuChildren.at(folder);
    size_t count = std::min(items.size(), BookmarkFolderCapacity(folder));
    UINT position = static_cast<UINT>(GetMenuItemCount(menu));
    for (size_t index = 0; index < count; ++index) {
        const Bookmark& item = *items[index];
        std::wstring caption = BookmarkMenuTitle(item.Label());
        MENUITEMINFOW entry = {};
        entry.cbSize = sizeof(entry);
        entry.fMask = MIIM_STRING | MIIM_ID | MIIM_DATA | MIIM_BITMAP;
        entry.wID = ID_BOOKMARK_MANAGE;
        entry.dwTypeData = caption.data();
        entry.dwItemData = item.id;
        entry.hbmpItem = bookmarkImages[item.Icon(populatedFolders)];
        if (item.folder) {
            bool hasChildren = bookmarkMenuChildren.contains(item.id);
            if (!InsertBookmarkPopup(menu, position, entry, hasChildren)) {
                return false;
            }
        } else if (!InsertMenuItemW(menu, position, TRUE, &entry)) {
            return false;
        }
        ++position;
    }
    return true;
}

/// Refreshes the contents of the bookmark submenu being opened.
void BrowserFrame::UpdateBookmarkPopup(HMENU menu) {
    if (!bookmarkMenuReady || bookmarkMenuRevision != bookmarks.Revision()) {
        return;
    }
    std::unordered_map<HMENU, unsigned int>::iterator found = pendingBookmarkPopups.find(menu);
    if (found == pendingBookmarkPopups.end()) {
        return;
    }
    unsigned int folder = found->second;
    pendingBookmarkPopups.erase(found);
    if (!DeleteMenu(menu, 0, MF_BYPOSITION) || !AppendBookmarkItems(menu, folder)) {
        bookmarkMenuReady = false;
        EndMenu();
        MessageBoxW(window, T(TXT_THE_BOOKMARKS_MENU_COULD_NOT_BE_CREATED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
    }
}

/// Updates the bookmark indicator for the active tab's full address.
void BrowserFrame::UpdateBookmarkStatus() {
    pageBookmarked = selected >= 0 && bookmarks.Contains(pages[selected]->GetAddress());
    SetStatusBookmark(status, pageBookmarked);
}

/// Saves a detected icon once and notifies all open bookmark trees without rebuilding them.
void BrowserFrame::UpdateBookmarkContent(HWND owner, const std::wstring& address, PageContent content) {
    if (content == PageContent::Unknown || address.empty()) {
        return;
    }
    for (BrowserFrame* frame : Frames) {
        if (frame->window != owner) {
            continue;
        }
        frame->FinishBookmarkLoad();
        if (frame->bookmarks.Contains(address)
                && frame->bookmarks.Load()
                && frame->bookmarks.UpdateContent(address, content)) {
            frame->BookmarksChanged();
            break;
        }
    }
    for (BrowserFrame* frame : Frames) {
        frame->bookmarksForm.UpdateContent(address, content);
    }
}

/// Invalidates bookmark menus and refreshes bookmark indicators across browser windows.
void BrowserFrame::BookmarksChanged() {
    bool removed = false;
    for (BrowserContainer& scope : GetBrowserProfile().containers) {
        BookmarkVisitIndex& retained = scope.visits.retained;
        for (BookmarkVisitIndex::iterator item = retained.begin(); item != retained.end();) {
            if (!bookmarks.Contains(item->first)) {
                item = retained.erase(item);
                removed = true;
            } else {
                ++item;
            }
        }
    }
    if (removed && !GetBrowserProfile().Save()) {
        MessageBoxW(window, T(TXT_THE_BOOKMARK_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
    for (BrowserFrame* frame : Frames) {
        frame->bookmarkMenuReady = false;
        if (frame != this && !frame->LoadBookmarks()) {
            frame->pageBookmarked = false;
            SetStatusBookmark(frame->status, false);
        } else {
            frame->UpdateBookmarkStatus();
        }
    }
}

/// Reads only the bookmark XML on the worker, leaving window controls on their owning thread.
DWORD WINAPI BrowserFrame::ReadBookmarks(void* context) {
    BrowserFrame* frame = static_cast<BrowserFrame*>(context);
    HRESULT result = RoInitialize(RO_INIT_MULTITHREADED);
    if (SUCCEEDED(result)) {
        try {
            frame->preparedBookmarks.Load(false);
        } catch (const std::exception& error) {
            OutputDebugStringA(error.what());
        }
        RoUninitialize();
    } else {
        OutputDebugStringW(PRODUCT_NAME L": could not initialize WinRT to read bookmarks.\n");
    }
    PostMessageW(frame->window, BookmarksReadyMessage, 0, 0);
    return 0;
}

/// Takes ownership of the prepared collection once, including when a bookmark command arrives early.
void BrowserFrame::FinishBookmarkLoad() {
    if (bookmarkThread) {
        WaitForSingleObject(bookmarkThread, INFINITE);
        CloseHandle(bookmarkThread);
        bookmarkThread = nullptr;
        bookmarks = std::move(preparedBookmarks);
        bookmarks.history = &ActiveContainer().visits;
    }
}

/// Checks the prepared file identity before using bookmarks that another window may have changed.
bool BrowserFrame::LoadBookmarks() {
    FinishBookmarkLoad();
    return bookmarks.Load();
}

/// Updates the bookmark menu after the bookmark collection changes.
void BrowserFrame::UpdateBookmarks() {
    if (!LoadBookmarks()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    std::wstring address = selected >= 0 ? pages[selected]->GetAddress() : L"";
    UpdateBookmarkStatus();
    bool canAdd = !address.empty() && address != InitialPage && bookmarks.HasRoom(0);
    EnableMenuItem(favorites, ID_BOOKMARK_ADD, MF_BYCOMMAND | (canAdd ? MF_ENABLED : MF_GRAYED));
    bool canAddAll = canAdd;
    if (!canAddAll && bookmarks.HasRoom(0)) {
        for (const Microsoft::WRL::ComPtr<BrowserForm>& page : pages) {
            std::wstring target = page->GetAddress();
            if (!target.empty() && !IsBlankPage(target)) {
                canAddAll = true;
                break;
            }
        }
    }
    EnableMenuItem(favorites, ID_BOOKMARK_ADD_ALL, MF_BYCOMMAND | (canAddAll ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(favorites, ID_BOOKMARK_REMOVE, MF_BYCOMMAND | (pageBookmarked ? MF_ENABLED : MF_GRAYED));
    const wchar_t* error = PrepareBookmarkMenu();
    if (error) {
        EndMenu();
        MessageBoxW(window, error, PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Rebuilds bookmark menu images for the new DPI and keeps the previous set if loading fails.
bool BrowserFrame::PrepareBookmarkImages(UINT dpi) {
    if (bookmarkDpi == dpi) {
        return true;
    }
    int width = GetUiSystemMetric(SM_CXSMICON, dpi);
    int height = GetUiSystemMetric(SM_CYSMICON, dpi);
    HBITMAP replacements[ARRAYSIZE(bookmarkImages)] = {};
    for (size_t index = 0; index < ARRAYSIZE(bookmarkImages); ++index) {
        int iconIndex = index == FeedItemImage ? FeedPageIconIndex : BookmarkMenuIconIndices[index];
        HICON icon = LoadApplicationIcon(instance, iconIndex, width, height);
        replacements[index] = LoadMenuImage(icon, width, height);
        if (!replacements[index]) {
            for (HBITMAP image : replacements) {
                DeleteObject(image);
            }
            return false;
        }
    }
    for (size_t index = 0; index < ARRAYSIZE(bookmarkImages); ++index) {
        DeleteObject(bookmarkImages[index]);
        bookmarkImages[index] = replacements[index];
    }
    bookmarkDpi = dpi;
    bookmarkMenuReady = false;
    return true;
}

/// Prepares the root entries and bitmaps, keeping nested folders lazy until the user opens them.
const wchar_t* BrowserFrame::PrepareBookmarkMenu() {
    UINT dpi = GetSystemDialogDpi(window);
    if (bookmarkMenuReady && bookmarkMenuRevision == bookmarks.Revision() && bookmarkDpi == dpi) {
        return nullptr;
    }
    bookmarkMenuReady = false;
    pendingBookmarkPopups.clear();
    bookmarkMenuChildren = bookmarks.IndexChildren(&populatedFolders);
    int commands = static_cast<int>(BookmarkRootReservedItems);
    for (int count = GetMenuItemCount(favorites); count > commands; --count) {
        if (!DeleteMenu(favorites, count - 1, MF_BYPOSITION)) {
            return T(TXT_THE_BOOKMARKS_MENU_COULD_NOT_BE_CREATED);
        }
    }
    if (!PrepareBookmarkImages(dpi)) {
        return T(TXT_BOOKMARK_ICONS_COULD_NOT_BE_LOADED);
    }
    BookmarkChildren::const_iterator root = bookmarkMenuChildren.find(0);
    bool separate = root != bookmarkMenuChildren.end() && root->second.size() < BookmarkFolderCapacity(0);
    if (root != bookmarkMenuChildren.end()
        && (separate && !AppendMenuW(favorites, MF_SEPARATOR, 0, nullptr)
            || !AppendBookmarkItems(favorites, 0))) {
        return T(TXT_THE_BOOKMARKS_MENU_COULD_NOT_BE_CREATED);
    }
    bookmarkMenuRevision = bookmarks.Revision();
    bookmarkMenuReady = true;
    return nullptr;
}

/// Returns the identity of the selected tab or the ordinary profile before the first selection.
BrowserContainer& BrowserFrame::ActiveContainer() const {
    if (selected >= 0) {
        return pages[selected]->container;
    }
    return GetBrowserProfile().standard;
}

/// Shares a WebView environment only with tabs using the same profile and proxy.
ICoreWebView2Environment* BrowserFrame::SharedEnvironment(HWND owner, BrowserContainer* scope) {
    if (!scope) {
        BrowserFrame* frame = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
        if (!frame) {
            return nullptr;
        }
        scope = &frame->ActiveContainer();
    }
    for (BrowserFrame* frame : Frames) {
        for (const ComPtr<BrowserForm>& page : frame->pages) {
            if (&page->container == scope && page->GetEnvironment()) {
                return page->GetEnvironment();
            }
        }
    }
    return nullptr;
}

/// Opens the bookmarks manager from the browser frame.
void BrowserFrame::ManageBookmarks() {
    if (!LoadBookmarks()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    bookmarksForm.Show(window, instance, bookmarks);
    if (bookmarksForm.GetWindow()) {
        ConnectInformationForm(bookmarksForm.GetWindow());
        UpdateFindTarget(bookmarksForm.GetWindow());
    }
}

/// Opens the selected context target or bookmarks that target independently of the current page.
void BrowserFrame::OpenContextTarget(HWND root, ContextAction action, const std::wstring& address,
        const std::wstring& title) {
    BrowserFrame* frame = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(root, GWLP_USERDATA));
    if (!frame) {
        return;
    }
    if (action == ContextAction::Bookmark) {
        frame->AddBookmark(address, title, PageContent::Unknown);
        return;
    }
    bool opened;
    if (action == ContextAction::Window) {
        opened = CreateNew(frame->instance, address, SW_SHOWNORMAL, &frame->ActiveContainer());
    } else {
        opened = OpenTab(root, address, true);
    }
    if (!opened) {
        MessageBoxW(root, T(TXT_THE_FILE_OR_ADDRESS_COULD_NOT_BE_OPENED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Adds a bookmark for the current page.
void BrowserFrame::AddBookmark() {
    if (selected >= 0) {
        BrowserForm* page = pages[selected].Get();
        AddBookmark(page->GetAddress(), page->GetTitle(), page->GetPageContent());
    }
}

/// Adds the selected page or feed using the same duplicate check and storage.
void BrowserFrame::AddBookmark(const std::wstring& address, const std::wstring& title, PageContent content) {
    if (address.empty() || address == InitialPage) {
        return;
    }
    if (!LoadBookmarks()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    if (bookmarks.Contains(address)) {
        MessageBoxW(window, T(TXT_THIS_ADDRESS_IS_ALREADY_BOOKMARKED), PRODUCT_NAME,
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!bookmarks.HasRoom(0)) {
        MessageBoxW(window, T(TXT_BOOKMARK_FOLDER_LIMIT), T(TXT_BOOKMARKS), MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!bookmarks.Add(address, title, content)) {
        MessageBoxW(window, T(TXT_THE_BOOKMARK_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    } else {
        BookmarksChanged();
        SendMessageW(status, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(T(TXT_PAGE_BOOKMARKED)));
    }
}

/// Adds all open pages in this window to the root of the bookmark tree.
void BrowserFrame::AddAllBookmarks() {
    if (!LoadBookmarks()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    std::vector<Bookmark> tabsToAdd;
    for (const Microsoft::WRL::ComPtr<BrowserForm>& page : pages) {
        std::wstring address = page->GetAddress();
        if (!address.empty() && !IsBlankPage(address)) {
            Bookmark tab{ address, page->GetTitle() };
            tab.content = page->GetPageContent();
            tabsToAdd.push_back(std::move(tab));
        }
    }
    bool folderFull = false;
    size_t count = bookmarks.Items().size();
    if (!bookmarks.AddTabs(tabsToAdd, folderFull)) {
        if (folderFull) {
            MessageBoxW(window, T(TXT_BOOKMARK_FOLDER_LIMIT), T(TXT_BOOKMARKS), MB_OK | MB_ICONINFORMATION);
        } else {
            MessageBoxW(window, T(TXT_THE_BOOKMARK_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        }
        return;
    }
    if (bookmarks.Items().size() != count) {
        BookmarksChanged();
    }
}

/// Removes the bookmark for the current page, if present.
void BrowserFrame::RemoveBookmark() {
    if (selected < 0) {
        return;
    }
    if (!LoadBookmarks()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    std::wstring address = pages[selected]->GetAddress();
    if (!bookmarks.Contains(address)) {
        return;
    }
    int answer = MessageBoxW(window, T(TXT_REMOVE_THIS_BOOKMARK), PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION);
    if (answer != IDYES) {
        return;
    }
    if (!bookmarks.Remove(address)) {
        MessageBoxW(window, T(TXT_THE_BOOKMARK_COULD_NOT_BE_REMOVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    BookmarksChanged();
}

/// Adds previously used search text to the Find combo box.
static void AppendFindHistory(HWND combo, const std::vector<std::wstring>& history) {
    LRESULT count = SendMessageW(combo, CB_GETCOUNT, 0, 0);
    if (count < 0 || count >= static_cast<LRESULT>(BrowserHistoryLimit) || history.empty()) {
        return;
    }
    std::vector<std::wstring> missing = history;
    for (LRESULT index = 0; index < count; ++index) {
        LRESULT length = SendMessageW(combo, CB_GETLBTEXTLEN, index, 0);
        if (length <= 0) {
            continue;
        }
        std::wstring text(static_cast<size_t>(length) + 1, L'\0');
        if (SendMessageW(combo, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(text.data())) != CB_ERR) {
            text.resize(static_cast<size_t>(length));
            std::erase(missing, text);
        }
    }
    for (const std::wstring& text : missing) {
        if (count == static_cast<LRESULT>(BrowserHistoryLimit)) {
            break;
        }
        LRESULT index = SendMessageW(combo, CB_INSERTSTRING, static_cast<WPARAM>(-1),
            reinterpret_cast<LPARAM>(text.c_str()));
        if (index < 0) {
            OutputDebugStringW(PRODUCT_NAME L": restoring a Find history entry failed.\n");
            break;
        }
        ++count;
    }
}

/// Saves new Find queries and restores the list when needed.
static LRESULT CALLBACK FindHistoryComboProc(HWND combo, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(combo, FindHistoryComboProc, subclass);
    }
    LRESULT result = DefSubclassProc(combo, message, wParam, lParam);
    if (message == CB_ADDSTRING && result == 0) {
        const wchar_t* text = reinterpret_cast<const wchar_t*>(lParam);
        if (text && *text) {
            *reinterpret_cast<bool*>(reference) = true;
            RememberBrowserHistory(*reinterpret_cast<std::vector<std::wstring>*>(subclass), text);
        }
    } else if (message == WM_SETTEXT) {
        AppendFindHistory(combo, *reinterpret_cast<std::vector<std::wstring>*>(subclass));
    }
    return result;
}

/// Connects browser placement and search history to the shared Find form.
bool AttachFindForm(HWND dialog, bool& hasQuery, std::vector<std::wstring>& history) {
    HWND input = GetWindow(GetDlgItem(dialog, IDC_FIND_TEXT), GW_CHILD);
    if (!InstallBrowserEditMenu(input)) {
        return false;
    }
    if (!ManageFindPlacement(dialog)) {
        return false;
    }
    HWND combo = GetDlgItem(dialog, IDC_FIND_TEXT);
    UINT_PTR id = reinterpret_cast<UINT_PTR>(&history);
    if (SetWindowSubclass(combo, FindHistoryComboProc, id, reinterpret_cast<DWORD_PTR>(&hasQuery))) {
        AppendFindHistory(combo, history);
    } else {
        OutputDebugStringW(PRODUCT_NAME L": attaching Find history failed.\n");
    }
    return true;
}

/// Creates or activates the independent Help or About form using the application's current preferences.
void BrowserFrame::ShowInformationWindow(bool showHelp) {
    BrowserFrame* owner = this;
    for (BrowserFrame* frame : Frames) {
        if (frame->about.GetWindow() || frame->help.GetWindow()) {
            owner = frame;
            break;
        }
    }
    if (showHelp) {
        owner->help.Show(owner->window);
    } else {
        AppLanguage language = static_cast<AppLanguage>(GetApplicationLanguage());
        owner->about.Show(owner->window, owner->instance, owner->informationSettings,
            owner->aboutPlacement, language, false);
    }
    HWND dialog;
    if (showHelp) {
        dialog = owner->help.GetWindow();
    } else {
        dialog = owner->about.GetWindow();
    }
    if (!dialog) {
        MessageBoxW(owner->window, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    owner->ConnectInformationForm(dialog);
    owner->UpdateFindTarget(dialog);
}

/// Attaches the shared keyboard and message handling to an information window.
void BrowserFrame::ConnectInformationForm(HWND dialog) {
    if (dialog == nullptr) {
        return;
    }
    BOOL attached = SetWindowSubclass(dialog, InformationFormProc, INFORMATION_FORM_SUBCLASS_ID,
        reinterpret_cast<DWORD_PTR>(this));
    if (!attached) {
        OutputDebugStringW(PRODUCT_NAME L": attaching information-form commands failed.\n");
    }
}

/// Updates the open About and Help windows for the selected language.
void BrowserFrame::RefreshInformation() {
    AppLanguage language = static_cast<AppLanguage>(GetApplicationLanguage());
    help.RefreshLanguage();
    about.Refresh(language);
    UpdateFindTarget(informationSearchWindow);
}

/// Keeps the same Find dialog and switches its target to the last active document.
void BrowserFrame::UpdateFindTarget(HWND dialog, UINT command) {
    if (informationClosing) {
        return;
    }
    if (dialog) {
        informationSearchWindow = dialog;
    } else {
        informationSearchWindow = window;
    }
    if (informationSearchWindow == bookmarksForm.GetWindow()) {
        findSession->pageFind.SetEdit(bookmarksForm.GetFindTarget());
        PrepareBookmarkFind();
        return;
    }
    if (informationSearchWindow != window) {
        findSession->pageFind.SetEdit(InformationTextTarget());
        return;
    }
    if (!command && !findSession->find.GetWindow() && !findSession->pageFind.Active()) {
        return;
    }
    BrowserForm* tab;
    if (selected >= 0) {
        tab = pages[selected].Get();
    } else {
        tab = nullptr;
    }
    findSession->pageFind.SetPage(window, tab, command);
}

/// Starts the saved-tree search task only after the shared Find dialog is visible for bookmarks.
void BrowserFrame::PrepareBookmarkFind() {
    if (informationSearchWindow
            && informationSearchWindow == bookmarksForm.GetWindow()
            && IsWindowVisible(findSession->find.GetWindow())) {
        bookmarksForm.PrepareFind();
    }
}

/// Uses the last selected information form while Find has focus.
HWND BrowserFrame::InformationTextTarget() {
    if (informationSearchWindow && informationSearchWindow == networkLog.GetWindow()) {
        return GetDlgItem(informationSearchWindow, IDC_NETWORKLOG_TEXT);
    }
    if (informationSearchWindow != nullptr
        && (informationSearchWindow == about.GetWindow()
            || informationSearchWindow == help.GetWindow())) {
        return GetDlgItem(informationSearchWindow, ID_INFO_TEXT);
    }
    return nullptr;
}

/// Routes keyboard input through Find or the active information dialog.
bool BrowserFrame::TranslateInformationMessage(MSG& message) {
    HWND root = GetAncestor(message.hwnd, GA_ROOT);
    if (root != nullptr
            && root == findSession->find.GetWindow()
            && message.message == WM_KEYDOWN
            && message.wParam == VK_F1) {
        ShowInformationWindow(true);
        return true;
    }
    bool report = root && (root == about.GetWindow() || root == help.GetWindow());
    if (report || root && root == bookmarksForm.GetWindow()) {
        if (message.message == WM_KEYDOWN && GetKeyState(VK_MENU) >= 0) {
            bool control = GetKeyState(VK_CONTROL) < 0;
            UINT command = 0;
            if (control && message.wParam == L'F') {
                command = ID_EDIT_FIND;
            } else if (message.wParam == VK_F3) {
                command = GetKeyState(VK_SHIFT) < 0 ? ID_EDIT_FIND_PREVIOUS : ID_EDIT_FIND_NEXT;
            } else if (report && control && message.wParam == L'P') {
                command = ID_FILE_PRINT;
            }
            if (command) {
                UpdateFindTarget(root);
                HandleInformationCommand(command);
                return true;
            }
        }
    }
    if (findSession->pageFind.Translate(message)) {
        return true;
    }
    return report && IsDialogMessageW(root, &message);
}

/// Reveals the matching form beneath search without changing keyboard focus or topmost settings.
static void RevealFindTarget(HWND target, HWND search) {
    if (IsIconic(target)) {
        ShowWindow(target, SW_SHOWNOACTIVATE);
    }
    SetWindowPos(search, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    HWND after = search;
    if (GetWindowLongPtrW(search, GWL_EXSTYLE) & WS_EX_TOPMOST
            && !(GetWindowLongPtrW(target, GWL_EXSTYLE) & WS_EX_TOPMOST)) {
        after = HWND_TOP;
    }
    SetWindowPos(target, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

/// Handles Find matches and print completion notifications for the information windows.
bool BrowserFrame::HandleInformationMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == findMatchMessage) {
        HWND target = reinterpret_cast<HWND>(wParam);
        if (findSession->find.GetWindow() != nullptr
            && (target == help.GetWindow()
                || target == about.GetWindow()
                || target == bookmarksForm.GetWindow())) {
            RevealFindTarget(target, findSession->find.GetWindow());
        }
        return true;
    }
    if (message == PRINT_COMPLETE_MESSAGE) {
        CompletePrint(reinterpret_cast<PrintJob*>(lParam));
        return true;
    }
    if (message == MODERN_PRINT_COMPLETE_MESSAGE) {
        CompleteModernPrint(reinterpret_cast<ModernPrintDialog*>(lParam));
        return true;
    }
    return false;
}

/// Dispatches information window commands such as Find and Print.
void BrowserFrame::HandleInformationCommand(UINT command) {
    HWND edit = InformationTextTarget();
    switch (command) {
        case ID_EDIT_COPY:
            SendMessageW(edit, WM_COPY, 0, 0);
            break;
        case ID_EDIT_SELECTALL:
            SendMessageW(edit, EM_SETSEL, 0, -1);
            break;
        case ID_EDIT_FIND:
            ShowInformationFind(findSession->find, window);
            break;
        case ID_EDIT_FIND_NEXT:
            findSession->find.FindNext(window, false);
            break;
        case ID_EDIT_FIND_PREVIOUS:
            findSession->find.FindNext(window, true);
            break;
        case ID_FILE_PAGE_SETUP:
            SetupInformationPage();
            break;
        case ID_FILE_PRINT:
            PrintInformationReport();
            break;
    }
    PrepareBookmarkFind();
}

/// Opens page setup for printing the displayed text.
void BrowserFrame::SetupInformationPage() {
    if (informationClosing || printThread || modernPrint || printDialogOpen || !InformationTextTarget()) {
        return;
    }
    wchar_t error[512] = {};
    printDialogOpen = true;
    printSettings.PageSetup(informationSearchWindow, T(TXT_PRINT_FAILED), error, ARRAYSIZE(error));
    printDialogOpen = false;
    if (*error) {
        MessageBoxW(informationSearchWindow, error, PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Starts printing the current information report.
void BrowserFrame::PrintInformationReport() {
    if (informationClosing || printThread || modernPrint || printDialogOpen) {
        return;
    }
    HWND edit = InformationTextTarget();
    if (edit == nullptr) {
        return;
    }
    HWND dialog = GetParent(edit);
    wchar_t title[MAX_PATH] = {};
    GetWindowTextW(dialog, title, ARRAYSIZE(title));
    if (UseModernPrintDialog() && !IsUserAnAdmin()) {
        PrintJob* snapshot = CapturePrintJob(window, edit, title, printSettings.GetMargins());
        if (snapshot == nullptr) {
            MessageBoxW(dialog, T(TXT_PRINT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            return;
        }
        modernPrint = CreateModernPrint(snapshot, printSettings, MODERN_PRINT_COMPLETE_MESSAGE);
        if (modernPrint == nullptr) {
            MessageBoxW(dialog, T(TXT_PRINT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            return;
        }
        HRESULT result = ShowModernPrint(modernPrint, dialog);
        if (SUCCEEDED(result)) {
            return;
        }
        if (modernPrint != nullptr) {
            CloseModernPrint(modernPrint);
            modernPrint = nullptr;
        }
        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED) || informationClosing || !IsWindow(dialog)) {
            return;
        }
    }
    wchar_t error[512] = {};
    printDialogOpen = true;
    PrintJob* job = ChooseReportPrinter(dialog, edit, title, printSettings, error, ARRAYSIZE(error));
    printDialogOpen = false;
    if (job == nullptr) {
        if (*error) {
            MessageBoxW(dialog, error, PRODUCT_NAME, MB_OK | MB_ICONERROR);
        }
        return;
    }
    job->target = window;
    activePrintJob = job;
    printThread = CreateThread(nullptr, 0, PrintInformationDocument, job, 0, nullptr);
    if (printThread == nullptr) {
        FreePrintJob(job);
        activePrintJob = nullptr;
        MessageBoxW(dialog, T(TXT_PRINT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Handles completed report printing and releases its job.
void BrowserFrame::CompletePrint(PrintJob* job) {
    if (job != activePrintJob) {
        return;
    }
    WaitForSingleObject(printThread, INFINITE);
    CloseHandle(printThread);
    printThread = nullptr;
    bool failed = !job->success && !job->canceled;
    FreePrintJob(job);
    activePrintJob = nullptr;
    if (failed && !informationClosing) {
        MessageBoxW(window, T(TXT_PRINT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Handles completion of the modern print dialog.
void BrowserFrame::CompleteModernPrint(ModernPrintDialog* completed) {
    if (completed != modernPrint) {
        ReleaseModernPrint(completed);
        return;
    }
    bool failed = CloseModernPrint(modernPrint);
    modernPrint = nullptr;
    ReleaseModernPrint(completed);
    if (failed && !informationClosing) {
        MessageBoxW(window, T(TXT_PRINT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Prints the prepared report on a worker thread and posts its result.
DWORD WINAPI BrowserFrame::PrintInformationDocument(void* parameter) {
    PrintJob* job = static_cast<PrintJob*>(parameter);
    job->success = PrintReportPages(job);
    PostMessageW(job->target, PRINT_COMPLETE_MESSAGE, 0, reinterpret_cast<LPARAM>(job));
    return 0;
}

/// Closes active printing resources when the information windows are closed.
void BrowserFrame::CloseInformationPrinting() {
    informationClosing = true;
    findSession->pageFind.SetEdit(nullptr);
    findSession->find.Close();
    if (modernPrint != nullptr) {
        CloseModernPrint(modernPrint);
        modernPrint = nullptr;
    }
    if (printThread != nullptr) {
        InterlockedExchange(&activePrintJob->canceled, 1);
        CancelDC(activePrintJob->printer);
        WaitForSingleObject(printThread, INFINITE);
        CloseHandle(printThread);
        FreePrintJob(activePrintJob);
        printThread = nullptr;
        activePrintJob = nullptr;
    }
    if (window != nullptr) {
        MSG pending = {};
        while (PeekMessageW(&pending, window, MODERN_PRINT_COMPLETE_MESSAGE,
                MODERN_PRINT_COMPLETE_MESSAGE, PM_REMOVE)) {
            ReleaseModernPrint(reinterpret_cast<ModernPrintDialog*>(pending.lParam));
        }
        while (PeekMessageW(&pending, window, PRINT_COMPLETE_MESSAGE,
                PRINT_COMPLETE_MESSAGE, PM_REMOVE)) {
            OutputDebugStringW(L"Discarded a completed print notification during shutdown.\r\n");
        }
    }
}

/// Closes the associated Help, About and Find windows.
void BrowserFrame::CloseInformationForms() {
    CloseInformationPrinting();
    about.Close();
    help.Close();
    informationSearchWindow = nullptr;
}

/// Handles commands and lifecycle messages for an information window.
LRESULT CALLBACK BrowserFrame::InformationFormProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    BrowserFrame* information = reinterpret_cast<BrowserFrame*>(reference);
    if (information->HandleInformationMessage(message, wParam, lParam)) {
        return 0;
    }
    if (message == WM_ACTIVATE && LOWORD(wParam) != WA_INACTIVE) {
        information->UpdateFindTarget(dialog);
    }
    if (message == WM_HELP) {
        information->ShowInformationWindow(true);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        UINT command = LOWORD(wParam);
        if (command == IDC_NETWORKLOG_TEXT && HIWORD(wParam) == EN_SETFOCUS) {
            information->UpdateFindTarget(dialog);
        }
        if (command == ID_HELP_CONTENTS) {
            information->ShowInformationWindow(true);
            return 0;
        }
        if (command == ID_FILE_PRINT
                || command == ID_FILE_PAGE_SETUP
                || command == ID_EDIT_FIND
                || command == ID_EDIT_FIND_NEXT
                || command == ID_EDIT_FIND_PREVIOUS) {
            information->UpdateFindTarget(dialog);
            information->HandleInformationCommand(command);
            return 0;
        }
    }
    if (message == WM_NCDESTROY) {
        bool report = dialog == information->help.GetWindow() || dialog == information->about.GetWindow();
        RemoveWindowSubclass(dialog, InformationFormProc, subclass);
        LRESULT result = DefSubclassProc(dialog, message, wParam, lParam);
        if (information->informationSearchWindow == dialog) {
            if (report && !information->help.GetWindow() && !information->about.GetWindow()) {
                information->findSession->find.Close();
            }
            HWND active = GetActiveWindow();
            if (!active
                || active != information->help.GetWindow()
                    && active != information->about.GetWindow()
                    && active != information->networkLog.GetWindow()
                    && active != information->bookmarksForm.GetWindow()) {
                active = information->window;
            }
            information->UpdateFindTarget(active);
        }
        return result;
    }
    return DefSubclassProc(dialog, message, wParam, lParam);
}

/// Saves captured Help placement through the application's established settings backend.
static void SaveHelpWindowState(PersistWindowState* sender, const PersistWindowStateEventArgs&,
        void* context) {
    AppSettings* settings = static_cast<AppSettings*>(context);
    if (settings != nullptr) {
        settings->helpWindowState = sender->GetState();
        SaveInformationWindowPositions(*settings);
    }
}

/// Applies the application icons to the natively themed Help window.
void ApplyHelpFormStyle(HWND window) {
    const int ids[] = { ID_INFO_TEXT, ID_INFO_CLOSE, ID_INFO_SIZE_GRIP };
    for (int id : ids) {
        SetWindowTheme(GetDlgItem(window, id), nullptr, nullptr);
    }
    ApplyInformationFormIcons(window, GetModuleHandleW(nullptr));
}

/// Loads the Help template with the application's effective initial dialog font.
DLGTEMPLATE* LoadHelpFormTemplate(HINSTANCE instance, HWND owner) {
    return LoadSystemDialogTemplate(instance, IDD_HELP, owner);
}

/// Handles application-specific Help messages without changing the shared form's lifetime.
INT_PTR HandleHelpFormMessage(HWND, HWND owner, PersistWindowState& placement, UINT message, WPARAM wParam,
        LPARAM) {
    if (message == WM_HELP) {
        SendMessageW(owner, WM_COMMAND, ID_HELP_CONTENTS, 0);
        return TRUE;
    }
    if (message == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_SCREENSAVE && ShouldInhibitScreenSaver()) {
        return TRUE;
    }
    if (message == WM_NCDESTROY) {
        ResetInformationWordBreak();
        placement.SetSavedHandler(nullptr);
    }
    return FALSE;
}

/// Synchronizes the Find target when Help is shown or closed.
void HelpFormVisibilityChanged(HWND window, HWND owner) {
    BrowserFrame* form = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    if (form != nullptr) {
        form->UpdateFindTarget(window ? window : form->informationSearchWindow);
    }
}

/// Updates the Help captions and text from the owning application's current preferences.
void RefreshHelpForm(HWND window, HWND owner) {
    if (!GetWindowLongPtrW(owner, GWLP_USERDATA)) {
        return;
    }
    AppLanguage language = static_cast<AppLanguage>(GetApplicationLanguage());
    std::wstring title = std::wstring(PRODUCT_NAME) + L" — " + GetLocalizedText(language, TXT_HELP);
    SetWindowTextW(window, title.c_str());
    std::wstring text = InformationHelpText(language, true);
    SetDlgItemTextW(window, ID_INFO_TEXT, text.c_str());
    SetDlgItemTextW(window, ID_INFO_CLOSE, Mnemonic(language, TXT_CLOSE).c_str());
}

/// Attaches the application's Help text behavior and persisted placement.
bool InitializeHelpForm(HWND window, HWND owner, PersistWindowState& placement) {
    BrowserFrame* form = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    if (form == nullptr) {
        return false;
    }
    HWND text = GetDlgItem(window, ID_INFO_TEXT);
    SendMessageW(text, EM_SETWORDBREAKPROC, 0, reinterpret_cast<LPARAM>(InformationWordBreakProc));
    if (!SetWindowSubclass(text, InformationTextSubclassProc, INFORMATION_TEXT_SUBCLASS_ID, 0)) {
        return false;
    }
    RefreshHelpForm(window, owner);
    SendMessageW(text, EM_SETSEL, 0, 0);
    placement.SetSavingOptions(PersistWindowStateSavingOptions::None);
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(false);
    placement.SetUseWindowsDefaultSize(false);
    placement.Load(form->informationSettings.helpWindowState);
    placement.SetDisableSaveSize(false);
    placement.SetDisableSaveWindowState(false);
    placement.SetSavedHandler(SaveHelpWindowState, &form->informationSettings);
    const PersistWindowStateData& saved = placement.GetState();
    bool defaultPosition = saved.x == CW_USEDEFAULT || saved.y == CW_USEDEFAULT;
    if (defaultPosition && !PositionInformationWindowByWindowsDefault(window)
            || !placement.Attach(window, "HelpForm")) {
        return false;
    }
    UpdateInformationWindowsTopmost(owner);
    return true;
}
