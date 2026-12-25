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
#include "BrowserFrame.h"
#include "BrowserDialogs.h"
#include "BookmarksForm.h"
#include "BrowserForm.h"
#include "DownloadsForm.h"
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
bool BrowserFrame::CreateNew(HINSTANCE instance, const std::wstring& target, int showCommand) {
    ComPtr<BrowserFrame> frame = Microsoft::WRL::Make<BrowserFrame>();
    return frame && frame->Create(instance, target, showCommand);
}

/// Opens the first browser frame with its startup configuration.
bool BrowserFrame::CreateInitial(HINSTANCE instance, const std::wstring& target, int showCommand) {
    const BrowserSettings& settings = GetBrowserSettings();
    if (!settings.restoreTabs || GetBrowserProfile().windows.empty()) {
        return CreateNew(instance, target, showCommand);
    }
    std::vector<BrowserSession> saved = GetBrowserProfile().windows;
    bool opened = false;
    for (BrowserSession& session : saved) {
        if (session.tabs.empty()) {
            continue;
        }
        ComPtr<BrowserFrame> frame = Microsoft::WRL::Make<BrowserFrame>();
        if (!frame) {
            MessageBoxW(nullptr, T(TXT_SAVED_TABS_COULD_NOT_BE_RESTORED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            return opened;
        }
        if (!opened && !target.empty() && target != InitialPage) {
            BrowserTabState requested;
            requested.address = target;
            requested.zoomFactor = session.tabs[session.selected].zoomFactor;
            session.tabs.push_back(requested);
            session.selected = static_cast<int>(session.tabs.size()) - 1;
        }
        if (!frame->Create(instance, session.tabs.front().address, showCommand, &session)) {
            return opened;
        }
        opened = true;
    }
    return opened || CreateNew(instance, target, showCommand);
}

/// Saves open browser windows and tabs for later session restoration.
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
                session.tabs.push_back(state);
            }
            if (!session.tabs.empty()) {
                profile.windows.push_back(session);
            }
        }
    }
    return profile.Save();
}

/// Creates the browser frame and initializes its native controls.
bool BrowserFrame::Create(HINSTANCE module, const std::wstring& target, int showCommand,
    const BrowserSession* session) {
    instance = module;
    initialSession = session;
    initialTarget = target;
    initialShowCommand = showCommand;
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    HWND created = CreateWindowExW(0, BrowserFrameClassName, PRODUCT_NAME, style,
        CW_USEDEFAULT, CW_USEDEFAULT, 1120, 760, nullptr, nullptr, instance, this);
    initialSession = nullptr;
    return created != nullptr;
}

/// Completes deferred startup after the browser frame is ready.
void BrowserFrame::FinishStartup(HWND page, HRESULT result) {
    if (FAILED(result)) {
        if (ResolvePendingPopup(page, false)) {
            return;
        }
        if (!startupComplete) {
            DestroyWindow(window);
        } else {
            for (size_t index = 0; index < pages.size(); ++index) {
                if (pages[index]->GetWindow() == page) {
                    if (pages.size() == 1) {
                        DestroyWindow(window);
                    } else {
                        CloseTab(static_cast<int>(index), TabCloseReason::StartupFailure);
                    }
                    break;
                }
            }
        }
        return;
    }
    if (startupComplete || selected < 0 || pages[selected]->GetWindow() != page) {
        return;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultSize(false);
    if (!AttachWindowPlacement(placement, window, "MainForm")) {
        MessageBoxW(window, T(TXT_THE_MAIN_WINDOW_POSITION_COULD_NOT_BE_RESTORED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        DestroyWindow(window);
        return;
    }
    startupComplete = true;
    if (initialShowCommand != SW_HIDE) {
        placement.Show();
    }
    tabStrip.UpdateWidth();
    pages[selected]->SetVisible(!IsIconic(window));
    UpdateWindow(window);
    if (!pendingTargets.empty()) {
        PostMessageW(window, BrowserOpenRequestsMessage, 0, 0);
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
        ICoreWebView2Environment* sharedEnvironment, bool activate, bool deferInitialization, int position) {
    ComPtr<BrowserForm> page = supplied;
    if (!page) {
        page = Microsoft::WRL::Make<BrowserForm>();
    }
    if (!page) {
        return false;
    }
    if (!supplied && selected >= 0) {
        page->SetZoomFactor(pages[selected]->ZoomFactor());
    }
    ICoreWebView2Environment* environment = sharedEnvironment;
    if (!environment && selected >= 0) {
        environment = pages[selected]->GetEnvironment();
    }
    if (!page->Create(instance, target, SW_HIDE, environment, tabs, status, deferInitialization)) {
        return false;
    }
    if (!InsertTab(page.Get(), activate, position)) {
        DestroyWindow(page->GetWindow());
        return false;
    }
    if (pages[selected].Get() == page.Get()
            && target == InitialPage
            && !supplied
            && IsWindowVisible(window)
            && GetActiveWindow() == window) {
        SendMessageW(page->GetWindow(), WM_COMMAND, ID_NAV_ADDRESS, 0);
    }
    return true;
}

/// Inserts the browser tab and its header into the frame.
bool BrowserFrame::InsertTab(BrowserForm* page, bool activate, int position) {
    std::wstring caption = tabStrip.Caption(page->GetTitle(), 16, false);
    TCITEMW item = {};
    item.mask = TCIF_TEXT | TCIF_IMAGE;
    item.iImage = 0;
    item.pszText = caption.data();
    int count = static_cast<int>(pages.size());
    if (position < 0) {
        position = count;
    }
    int index = TabCtrl_InsertItem(tabs, std::min(position, count), &item);
    if (index == -1) {
        return false;
    }
    tabStrip.Reset();
    pages.emplace(pages.begin() + index, page);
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
    if (frame->selected >= 0) {
        browser->SetZoomFactor(frame->pages[frame->selected]->ZoomFactor());
    }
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

/// Opens the supplied address in a tab owned by the requested frame.
bool BrowserFrame::OpenTab(HWND root, const std::wstring& target, bool activate,
        const std::wstring& searchText, BrowserForm* supplied) {
    for (BrowserFrame* frame : Frames) {
        if (frame->window == root) {
            if (supplied && frame->selected >= 0) {
                supplied->SetZoomFactor(frame->pages[frame->selected]->ZoomFactor());
            }
            if (!frame->AddTab(target, supplied, nullptr, activate)) {
                return false;
            }
            if (!searchText.empty()) {
                SetDlgItemTextW(frame->pages.back()->GetWindow(), IDC_SEARCH, searchText.c_str());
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
    ICoreWebView2Environment* environment = nullptr;
    for (const ComPtr<BrowserForm>& page : pages) {
        if (page->GetEnvironment()) {
            environment = page->GetEnvironment();
            break;
        }
    }
    return pages[index]->Start(environment);
}

/// Starts the browser controls for the tabs restored from the saved session.
void BrowserFrame::StartRestoredTabs() {
    if (!restorePending || selected < 0 || !pages[selected]->HasFinishedNavigation()) {
        return;
    }
    restorePending = false;
    ComPtr<ICoreWebView2Environment> environment = pages[selected]->GetEnvironment();
    std::vector<ComPtr<BrowserForm>> restored = pages;
    for (const ComPtr<BrowserForm>& page : restored) {
        page->Start(environment.Get());
    }
}

/// Activates the requested tab and updates the frame controls.
void BrowserFrame::SelectTab(int index, bool layout) {
    if (index < 0 || index >= static_cast<int>(pages.size()) || index == selected) {
        return;
    }
    ComPtr<BrowserForm> previous = selected >= 0 ? pages[selected] : nullptr;
    if (previous) {
        previous->ExitFullScreenElement();
    }
    ComPtr<BrowserForm> page = pages[index];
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
    if (previous) {
        previous->SetVisible(false);
    }
    if (!initialSession) {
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
        if (replacement) {
            replacement->SetZoomFactor(previous->ZoomFactor());
        }
        ICoreWebView2Environment* environment = previous->GetEnvironment();
        if (!replacement
                || !replacement->Create(instance, InitialPage, SW_HIDE, environment, tabs, status)) {
            MessageBoxW(window, T(TXT_A_NEW_BLANK_TAB_COULD_NOT_BE_CREATED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            return;
        }
        if (remember) {
            BrowserTabState state = previous->GetSessionState();
            if (!state.address.empty()) {
                closedTabs.push_back(ClosedTab{ std::move(state), index });
            }
        }
        pages.front() = replacement;
        selected = -1;
        UpdateIcon(replacement->GetWindow());
        UpdateTabCaptions();
        SelectTab(0, true);
        if (IsWindowVisible(window) && GetActiveWindow() == window) {
            SendMessageW(replacement->GetWindow(), WM_COMMAND, ID_NAV_ADDRESS, 0);
        }
        RedrawWindow(window, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
        DestroyWindow(previous->GetWindow());
        return;
    }
    if (remember) {
        BrowserTabState state = pages[index]->GetSessionState();
        if (!state.address.empty()) {
            closedTabs.push_back(ClosedTab{ std::move(state), index });
        }
    }
    bool closingSelected = selected == index;
    DestroyWindow(pages[index]->GetWindow());
    pages.erase(pages.begin() + index);
    TabCtrl_DeleteItem(tabs, index);
    UpdateIcons();
    if (closingSelected) {
        selected = -1;
        SelectTab(std::min(index, static_cast<int>(pages.size()) - 1), true);
    } else {
        if (selected > index) {
            --selected;
        }
        TabCtrl_SetCurSel(tabs, selected);
        Layout();
    }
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
        UpdateIcon(pages[position]->GetWindow());
    }
}

/// Restores the most recently closed tab.
void BrowserFrame::ReopenTab() {
    if (closedTabs.empty()) {
        return;
    }
    const ClosedTab& closed = closedTabs.back();
    ComPtr<BrowserForm> page = Microsoft::WRL::Make<BrowserForm>();
    if (page) {
        page->RestoreSessionState(closed.state);
    }
    ExitFullScreen();
    if (!page || !AddTab(closed.state.address, page.Get(), nullptr, true, false, closed.index)) {
        MessageBoxW(window, T(TXT_THE_CLOSED_TAB_COULD_NOT_BE_RESTORED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    closedTabs.pop_back();
    UpdateMenu();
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
            if (!AddTab(target)) {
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
        DragQueryFileW(drop, index, path.data(), static_cast<UINT>(path.size()));
        if (IsHtmlFile(path.data())) {
            std::wstring target = BuildFileTarget(path.data());
            if (!target.empty()) {
                targets.push_back(target);
            }
        }
    }
    DragFinish(drop);
    if (!targets.empty()) {
        ExitFullScreen();
        for (const std::wstring& target : targets) {
            if (!AddTab(target)) {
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
        LayoutStatusIndicators(status);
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
    const int iconIndices[] = { PendingTabIconIndex, APPLICATION_ICON_INDEX };
    for (int index = 0; index < ARRAYSIZE(iconIndices); ++index) {
        HICON icon = LoadApplicationIcon(instance, iconIndices[index], size, size);
        int added = icon ? ImageList_ReplaceIcon(replacement, index, icon) : -1;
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
    for (const ComPtr<BrowserForm>& page : pages) {
        UpdateIcon(page->GetWindow());
    }
}

/// Resolves the tab image without replacing either of the two shared fallback icons.
int BrowserFrame::TabImage(const BrowserForm& page, int slot) const {
    if (!page.HasPageIcon()) {
        return 0;
    }
    int size = MulDiv(16, GetSystemDialogDpi(tabs), USER_DEFAULT_SCREEN_DPI);
    std::wstring address = page.GetAddress();
    if (IsNativeAddress(address)) {
        bool gopher = address.starts_with(GopherPrefix)
            || address.starts_with(GeminiPrefix)
            || address.starts_with(NexPrefix)
            || address.starts_with(FingerPrefix)
            || address.starts_with(SpartanPrefix);
        if (!page.CanUseDefaultPageIcon()) {
            return 0;
        }
        int iconIndex = gopher ? GopherPageIconIndex : FtpPageIconIndex;
        HICON icon = LoadApplicationIcon(instance, iconIndex, size, size);
        if (icon && ImageList_ReplaceIcon(images, slot, icon) != -1) {
            return slot;
        }
        return 0;
    }
    HBITMAP bitmap = page.GetFaviconBitmap(size);
    if (bitmap) {
        BOOL replaced = ImageList_Replace(images, slot, bitmap, nullptr);
        DeleteObject(bitmap);
        if (replaced) {
            return slot;
        }
    }
    return page.CanUseDefaultPageIcon() ? 1 : 0;
}

/// Updates one tab icon when its page or favicon changes.
void BrowserFrame::UpdateIcon(HWND page) {
    if (!images) {
        return;
    }
    for (size_t index = 0; index < pages.size(); ++index) {
        if (pages[index]->GetWindow() != page) {
            continue;
        }
        TCITEMW item = {};
        item.mask = TCIF_IMAGE;
        item.iImage = TabImage(*pages[index].Get(), static_cast<int>(index) + 2);
        TabCtrl_SetItem(tabs, static_cast<int>(index), &item);
        return;
    }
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
    if (font) {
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
    for (const ComPtr<BrowserForm>& page : pages) {
        SendMessageW(page->GetWindow(), WM_SETTINGCHANGE, 0, 0);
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

/// Routes keyboard input to the appropriate dialog, control or browser command.
bool BrowserFrame::Translate(MSG& message) {
    if (preferencesForm.Translate(message) || GetDownloadsForm().Translate(message)) {
        return true;
    }
    for (BrowserFrame* frame : Frames) {
        for (const ComPtr<BrowserForm>& page : frame->pages) {
            if (page->TranslateFind(message)) {
                return true;
            }
        }
        bool keyDown = message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN;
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
        if (frame->bookmarksForm.Translate(message)) {
            return true;
        }
        if (frame->exceptions.Translate(message)) {
            return true;
        }
        if (frame->networkLog.Translate(message)) {
            return true;
        }
        if (frame->TranslateInformationMessage(message)) {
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

/// Executes a command from the browser frame or its menu.
void BrowserFrame::Execute(UINT command) {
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
        case ID_BOOKMARK_MANAGE:
            ManageBookmarks();
            return;
        case ID_BOOKMARK_REMOVE:
            RemoveBookmark();
            return;
        case ID_TOOLS_NETWORKLOG:
            networkLog.Show(window, instance);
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
            AddTab(EnhancerOptionsUrl());
            return;
        case IDC_CLEAR_ADDRESS_HISTORY:
        case IDC_CLEAR_SEARCH_HISTORY:
        case IDC_CLEAR_DOWNLOAD_HISTORY:
        case IDC_CLEAR_BROWSING_HISTORY:
        case IDC_CLEAR_BROWSER_CACHE:
        case IDC_CLEAR_COOKIES:
        case IDC_CLEAR_FORM_AUTOFILL:
            ClearData(command);
            return;
        case ID_TOOLS_PREFERENCES:
            OpenPreferences();
            return;
        case ID_TOOLS_JAVASCRIPT:
        case ID_TOOLS_COOKIES:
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

/// Refreshes the contents of the native submenu being opened.
void BrowserFrame::RefreshMenuPopup(HMENU popup) {
    if (UpdateSearchEngineMenu(popup, GetBrowserSettings().searchEngine)) {
        return;
    }
    if (popup == favorites) {
        UpdateBookmarks();
    } else if (selected >= 0 && popup == GetSubMenu(mainMenu, 1)) {
        pages[selected]->UpdateEditMenu(popup);
    } else if (selected >= 0 && popup == GetSubMenu(mainMenu, 2)) {
        pages[selected]->UpdateAudioMenu(popup);
    } else if (popup == GetSubMenu(mainMenu, 6)) {
        if (selected >= 0) {
            pages[selected]->UpdateScreenshotMenu(popup);
        }
        bool ready = selected >= 0 && pages[selected]->HasLoadedPage();
        EnableMenuItem(popup, ID_TOOLS_PAGE_INFO, MF_BYCOMMAND | (ready ? MF_ENABLED : MF_GRAYED));
        UINT devTools = selected >= 0 && pages[selected]->GetWebView() ? MF_ENABLED : MF_GRAYED;
        EnableMenuItem(popup, ID_TOOLS_DEVTOOLS, MF_BYCOMMAND | devTools);
    } else {
        UpdateBookmarkPopup(popup);
    }
}

/// Reveals the search target behind the Find window without activating it.
void BrowserFrame::RevealFindTarget(HWND target, HWND search) {
    ShowWindow(target, SW_SHOWNOACTIVATE);
    SetWindowPos(target, search, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

/// Dispatches native window messages to the browser frame.
LRESULT BrowserFrame::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleInformationMessage(message, wParam, lParam)) {
        return 0;
    }
    switch (message) {
        case findVisibilityChangedMessage:
            UpdateInformationWindowsTopmost(window);
            return !find.GetWindow() || AttachFindForm(find.GetWindow());
        case findMatchMessage:
            RevealFindTarget(reinterpret_cast<HWND>(wParam), reinterpret_cast<HWND>(lParam));
            return 0;
        case WM_CREATE:
            accelerators = LoadAcceleratorsW(instance, MAKEINTRESOURCEW(IDR_ACCELERATORS));
            if (!accelerators) {
                return -1;
            }
            DragAcceptFiles(window, TRUE);
            bookmarks.Load();
            status = CreateWindowExW(0, STATUSCLASSNAMEW, T(TXT_STARTING_WEBVIEW2),
                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | CCS_NODIVIDER, 0, 0, 0, 0,
                window, nullptr, instance, nullptr);
            if (!status || !InstallFlatStatusBarHandler(status)) {
                return -1;
            }
            tabs = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN
                | WS_CLIPSIBLINGS | TCS_FIXEDWIDTH | TCS_FORCELABELLEFT | TCS_FOCUSNEVER | TCS_TOOLTIPS,
                0, 0, 0, 0, window, reinterpret_cast<HMENU>(IDC_TABS), instance, nullptr);
            if (!tabStrip.Install(tabs, TabsProc, this) || !InitializeMenu()) {
                return -1;
            }
            if (initialSession) {
                restorePending = true;
                for (const BrowserTabState& state : initialSession->tabs) {
                    ComPtr<BrowserForm> page = Microsoft::WRL::Make<BrowserForm>();
                    if (!page) {
                        return -1;
                    }
                    page->RestoreSessionState(state);
                    if (!AddTab(state.address, page.Get(), nullptr, false, true)) {
                        return -1;
                    }
                }
                SelectTab(initialSession->selected);
                if (!StartTab(selected)) {
                    return -1;
                }
            } else if (!AddTab(initialTarget)) {
                return -1;
            }
            UpdateMetrics();
            return 0;
        case PreferencesAppliedMessage:
            SettingsChanged();
            return 0;
        case BOOKMARKS_CHANGED:
            BookmarksChanged();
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
            FinishStartup(reinterpret_cast<HWND>(wParam), static_cast<HRESULT>(lParam));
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
        case WM_CONTEXTMENU:
            if (reinterpret_cast<HWND>(wParam) == status) {
                ShowStatusContextMenu(window, status, POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) });
                return 0;
            }
            break;
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(lParam)->hwndFrom == status
                    && reinterpret_cast<NMHDR*>(lParam)->code == NM_RCLICK) {
                DWORD position = GetMessagePos();
                ShowStatusContextMenu(window, status,
                    POINT{ GET_X_LPARAM(position), GET_Y_LPARAM(position) });
                return TRUE;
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
            UpdateIcon(reinterpret_cast<HWND>(wParam));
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
            if (LOWORD(wParam) != WA_INACTIVE && selected >= 0) {
                pages[selected]->ResumeWebDialogs();
            }
            [[fallthrough]];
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
            UpdateMetrics();
            return 0;
        case SessionCookiesSavedMessage:
            if (FAILED(static_cast<HRESULT>(lParam))) {
                MessageBoxW(window, T(TXT_THE_SIGN_IN_SESSION_COULD_NOT_BE_SAVED), PRODUCT_NAME,
                    MB_OK | MB_ICONERROR);
            }
            if (ConfirmDownloadClose(window)) {
                DestroyWindow(window);
            }
            return 0;
        case WM_CLOSE:
            if (preferencesForm.Owner() == window && !preferencesForm.Close()) {
                return 0;
            }
            if (!bookmarksForm.Close()) {
                return 0;
            }
            if (!SaveOpenTabs(true)) {
                MessageBoxW(window, T(TXT_OPEN_TABS_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            }
            if ((Frames.size() > 1 || SaveSessionCookiesBeforeClose(window))
                    && ConfirmDownloadClose(window)) {
                DestroyWindow(window);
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
    EnableMenuItem(menu, ID_TAB_REOPEN, MF_BYCOMMAND | (closedTabs.empty() ? MF_GRAYED : MF_ENABLED));
    CheckMenuItem(menu, ID_VIEW_FULLSCREEN, MF_BYCOMMAND | (fullScreen ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, ID_TOOLS_JAVASCRIPT,
        MF_BYCOMMAND | (settings.javaScript ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, ID_TOOLS_COOKIES, MF_BYCOMMAND | (settings.cookies ? MF_CHECKED : MF_UNCHECKED));
}

/// Opens the browser Preferences window.
void BrowserFrame::OpenPreferences() const {
    if (!preferencesForm.Show(window, instance)) {
        MessageBoxW(window, T(TXT_THE_PREFERENCES_EDITOR_COULD_NOT_BE_INITIALIZED),
            PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Refreshes the data removal controls in the open preferences window.
void BrowserFrame::BrowsingDataChanged() {
    preferencesForm.BrowsingDataChanged();
}

/// Reports a failed asynchronous data removal to the corresponding preferences control.
HRESULT BrowserFrame::ClearDataCallback::operator()(HRESULT result) const {
    if (FAILED(result)) {
        preferencesForm.ReportClearError(control, result);
    }
    return S_OK;
}

/// Locates an available WebView profile and requests removal of the selected data.
HRESULT BrowserFrame::ClearProfileData(UINT control) {
    ComPtr<ICoreWebView2_13> browser;
    for (BrowserFrame* frame : Frames) {
        for (const ComPtr<BrowserForm>& page : frame->pages) {
            ICoreWebView2* view = page->GetWebView();
            if (view) {
                HRESULT result = view->QueryInterface(IID_PPV_ARGS(&browser));
                if (FAILED(result)) {
                    return result;
                }
                break;
            }
        }
        if (browser) {
            break;
        }
    }
    if (!browser) {
        return E_PENDING;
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
    COREWEBVIEW2_BROWSING_DATA_KINDS kind = COREWEBVIEW2_BROWSING_DATA_KINDS_BROWSING_HISTORY;
    if (control == IDC_CLEAR_DOWNLOAD_HISTORY) {
        kind = COREWEBVIEW2_BROWSING_DATA_KINDS_DOWNLOAD_HISTORY;
    } else if (control == IDC_CLEAR_BROWSER_CACHE) {
        kind = COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE;
    } else if (control == IDC_CLEAR_FORM_AUTOFILL) {
        result = FormHistory::Clear(profile.Get());
        if (FAILED(result)) {
            return result;
        }
        kind = COREWEBVIEW2_BROWSING_DATA_KINDS_GENERAL_AUTOFILL;
    }
    ClearDataCallback cleared = { control };
    ComPtr<ICoreWebView2ClearBrowsingDataCompletedHandler> callback =
        Microsoft::WRL::Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>(cleared);
    if (!callback) {
        return E_OUTOFMEMORY;
    }
    return data->ClearBrowsingData(kind, callback.Get());
}

/// Routes the selected removal command to the browser profile or the local history store.
void BrowserFrame::ClearData(UINT control) {
    if (control == IDC_CLEAR_COOKIES) {
        HRESULT cleared = ClearBrowserCookies();
        if (FAILED(cleared)) {
            preferencesForm.ReportClearError(control, cleared);
            return;
        }
        preferencesForm.UpdateHistoryButtons();
    }
    if (control == IDC_CLEAR_DOWNLOAD_HISTORY) {
        if (!GetDownloadsForm().ClearHistory()) {
            preferencesForm.ReportClearError(control, E_FAIL);
            return;
        }
    } else {
        bool browsing = control == IDC_CLEAR_BROWSING_HISTORY;
        bool combo = control == IDC_CLEAR_ADDRESS_HISTORY || control == IDC_CLEAR_SEARCH_HISTORY;
        if (combo) {
            BrowserProfile& profile = GetBrowserProfile();
            std::vector<std::wstring>& entries = control == IDC_CLEAR_ADDRESS_HISTORY
                ? profile.addressHistory
                : profile.searchHistory;
            std::vector<std::wstring> previous;
            previous.swap(entries);
            if (!profile.Save()) {
                previous.swap(entries);
                preferencesForm.ReportClearError(control, profile.Error());
                return;
            }
        }
        for (BrowserFrame* frame : Frames) {
            if (browsing) {
                frame->closedTabs.clear();
                frame->UpdateMenu();
            }
            for (const ComPtr<BrowserForm>& page : frame->pages) {
                page->ClearHistory(control);
            }
            for (const PendingBrowserPopup& popup : frame->pendingPopups) {
                popup.page->ClearHistory(control);
            }
        }
        if (combo || control == IDC_CLEAR_COOKIES) {
            return;
        }
        if (browsing && !SaveOpenTabs(false)) {
            preferencesForm.ReportClearError(control, GetBrowserProfile().Error());
        }
    }
    HRESULT result = ClearProfileData(control);
    if (FAILED(result)) {
        preferencesForm.ReportClearError(control, result);
    }
}

/// Saves the new cookie or JavaScript setting and synchronizes the open preferences window.
void BrowserFrame::ToggleProtection(UINT command) const {
    BrowserSettings& settings = GetBrowserSettings();
    bool& setting = command == ID_TOOLS_COOKIES ? settings.cookies : settings.javaScript;
    setting = !setting;
    if (!SaveBrowserSettings()) {
        setting = !setting;
        MessageBoxW(window, T(TXT_PREFERENCES_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    preferencesForm.RefreshBrowserOptions();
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
    HMENU bookmarkMenu = GetSubMenu(menu, 4);
    if (!ConfigureMenuNotifications(menu)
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
    networkLog.RefreshLanguage();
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
    if (item.dwItemData) {
        const Bookmark* bookmark = bookmarks.Find(static_cast<unsigned int>(item.dwItemData));
        if (bookmark && !bookmark->url.empty()) {
            bool activate = GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_SHIFT) < 0;
            AddTab(bookmark->url, nullptr, nullptr, activate);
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
        std::wstring caption = BookmarkMenuTitle(item.title);
        MENUITEMINFOW entry = {};
        entry.cbSize = sizeof(entry);
        entry.fMask = MIIM_STRING | MIIM_ID | MIIM_DATA | MIIM_BITMAP;
        entry.wID = ID_BOOKMARK_MANAGE;
        entry.dwTypeData = caption.data();
        entry.dwItemData = item.id;
        if (item.url.empty()) {
            bool hasChildren = bookmarkMenuChildren.contains(item.id);
            bool hasBookmarks = populatedFolders.contains(item.id);
            entry.hbmpItem = bookmarkImages[GetBookmarkIcon(item.url, hasBookmarks)];
            if (!InsertBookmarkPopup(menu, position, entry, hasChildren)) {
                return false;
            }
        } else {
            entry.hbmpItem = bookmarkImages[GetBookmarkIcon(item.url, false)];
            if (!InsertMenuItemW(menu, position, TRUE, &entry)) {
                return false;
            }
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

/// Invalidates bookmark menus and refreshes bookmark indicators across browser windows.
void BrowserFrame::BookmarksChanged() {
    for (BrowserFrame* frame : Frames) {
        frame->bookmarkMenuReady = false;
        if (frame != this && !frame->bookmarks.Load()) {
            frame->pageBookmarked = false;
            SetStatusBookmark(frame->status, false);
        } else {
            frame->UpdateBookmarkStatus();
        }
    }
}

/// Updates the bookmark menu after the bookmark collection changes.
void BrowserFrame::UpdateBookmarks() {
    if (!bookmarks.Load()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    std::wstring address = selected >= 0 ? pages[selected]->GetAddress() : L"";
    UpdateBookmarkStatus();
    bool canAdd = !address.empty() && address != InitialPage && bookmarks.HasRoom(0);
    EnableMenuItem(favorites, ID_BOOKMARK_ADD, MF_BYCOMMAND | (canAdd ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(favorites, ID_BOOKMARK_REMOVE, MF_BYCOMMAND | (pageBookmarked ? MF_ENABLED : MF_GRAYED));
    UINT dpi = GetSystemDialogDpi(window);
    if (bookmarkMenuReady && bookmarkMenuRevision == bookmarks.Revision() && bookmarkDpi == dpi) {
        return;
    }
    bookmarkMenuReady = false;
    pendingBookmarkPopups.clear();
    bookmarkMenuChildren = bookmarks.IndexChildren(&populatedFolders);
    for (int count = GetMenuItemCount(favorites); count > 3; --count) {
        if (!DeleteMenu(favorites, count - 1, MF_BYPOSITION)) {
            MessageBoxW(window, T(TXT_THE_BOOKMARKS_MENU_COULD_NOT_BE_CREATED), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            return;
        }
    }
    if (bookmarkDpi != dpi) {
        int width = GetUiSystemMetric(SM_CXSMICON, dpi);
        int height = GetUiSystemMetric(SM_CYSMICON, dpi);
        HBITMAP replacements[BookmarkMenuIconIndices.size()] = {};
        for (size_t index = 0; index < BookmarkMenuIconIndices.size(); ++index) {
            HICON icon = LoadApplicationIcon(instance, BookmarkMenuIconIndices[index], width, height);
            replacements[index] = LoadMenuImage(icon, width, height);
            if (!replacements[index]) {
                for (HBITMAP image : replacements) {
                    DeleteObject(image);
                }
                MessageBoxW(window, T(TXT_BOOKMARK_ICONS_COULD_NOT_BE_LOADED), PRODUCT_NAME,
                    MB_OK | MB_ICONERROR);
                return;
            }
        }
        for (size_t index = 0; index < ARRAYSIZE(bookmarkImages); ++index) {
            DeleteObject(bookmarkImages[index]);
            bookmarkImages[index] = replacements[index];
        }
        bookmarkDpi = dpi;
    }
    BookmarkChildren::const_iterator root = bookmarkMenuChildren.find(0);
    if (root != bookmarkMenuChildren.end()
            && (!AppendMenuW(favorites, MF_SEPARATOR, 0, nullptr) || !AppendBookmarkItems(favorites, 0))) {
        EndMenu();
        MessageBoxW(window, T(TXT_THE_BOOKMARKS_MENU_COULD_NOT_BE_CREATED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    bookmarkMenuRevision = bookmarks.Revision();
    bookmarkMenuReady = true;
}

/// Opens the bookmarks manager from the browser frame.
void BrowserFrame::ManageBookmarks() {
    if (!bookmarks.Load()) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    bookmarksForm.Show(window, instance, bookmarks);
}

/// Adds a bookmark for the current page.
void BrowserFrame::AddBookmark() {
    if (selected < 0) {
        return;
    }
    std::wstring address = pages[selected]->GetAddress();
    if (address.empty() || address == InitialPage) {
        return;
    }
    if (!bookmarks.Load()) {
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
    if (!bookmarks.Add(address, pages[selected]->GetTitle())) {
        MessageBoxW(window, T(TXT_THE_BOOKMARK_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    } else {
        BookmarksChanged();
        SendMessageW(status, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(T(TXT_PAGE_BOOKMARKED)));
    }
}

/// Removes the bookmark for the current page, if present.
void BrowserFrame::RemoveBookmark() {
    if (selected < 0) {
        return;
    }
    if (!bookmarks.Load()) {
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
static void AppendFindHistory(HWND combo) {
    LRESULT count = SendMessageW(combo, CB_GETCOUNT, 0, 0);
    const std::vector<std::wstring>& history = GetBrowserProfile().findHistory;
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
    UINT_PTR subclass, DWORD_PTR) {
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(combo, FindHistoryComboProc, subclass);
    }
    LRESULT result = DefSubclassProc(combo, message, wParam, lParam);
    if (message == CB_ADDSTRING && result == 0) {
        const wchar_t* text = reinterpret_cast<const wchar_t*>(lParam);
        if (text && *text) {
            RememberBrowserHistory(GetBrowserProfile().findHistory, text);
        }
    } else if (message == WM_SETTEXT) {
        AppendFindHistory(combo);
    }
    return result;
}

/// Connects browser placement and search history to the shared Find form.
bool AttachFindForm(HWND dialog) {
    if (!ManageFindPlacement(dialog)) {
        return false;
    }
    HWND combo = GetDlgItem(dialog, IDC_FIND_TEXT);
    if (SetWindowSubclass(combo, FindHistoryComboProc, 0, 0)) {
        AppendFindHistory(combo);
    } else {
        OutputDebugStringW(PRODUCT_NAME L": attaching Find history failed.\n");
    }
    return true;
}

/// Creates or activates the independent Help or About form using the application's current preferences.
void BrowserFrame::ShowInformationWindow(bool showHelp) {
    AppLanguage language = static_cast<AppLanguage>(GetApplicationLanguage());
    if (showHelp) {
        help.Show(window);
    } else {
        about.Show(window, instance, informationSettings, aboutPlacement, language, false);
    }
    HWND dialog = showHelp ? help.GetWindow() : about.GetWindow();
    if (!dialog) {
        MessageBoxW(window, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    ConnectInformationForm(dialog);
    UpdateFindTarget(dialog);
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
    HWND dialog = about.GetWindow();
    if (dialog && !SetWindowSubclass(GetDlgItem(dialog, ID_INFO_PRODUCT), AboutProductProc, 0, 0)) {
        OutputDebugStringW(PRODUCT_NAME L": updating the About platform information failed.\n");
    }
    about.Refresh(language);
    find.SetTarget(InformationTextTarget());
    find.RefreshLanguage();
}

/// Uses the active information form for Find and Print.
void BrowserFrame::UpdateFindTarget(HWND dialog) {
    informationSearchWindow = dialog;
    find.SetTarget(InformationTextTarget());
}

/// Uses the last selected information form while Find has focus.
HWND BrowserFrame::InformationTextTarget() {
    if (informationSearchWindow != nullptr
        && (informationSearchWindow == about.GetWindow()
            || informationSearchWindow == help.GetWindow())) {
        return GetDlgItem(informationSearchWindow, ID_INFO_TEXT);
    }
    informationSearchWindow = nullptr;
    return nullptr;
}

/// Routes keyboard input through Find or the active information dialog.
bool BrowserFrame::TranslateInformationMessage(MSG& message) {
    HWND root = GetAncestor(message.hwnd, GA_ROOT);
    if (root != nullptr
            && root == find.GetWindow()
            && message.message == WM_KEYDOWN
            && message.wParam == VK_F1) {
        ShowInformationWindow(true);
        return true;
    }
    if (root != nullptr && (root == about.GetWindow() || root == help.GetWindow())) {
        UpdateFindTarget(root);
        if (message.message == WM_KEYDOWN && GetKeyState(VK_MENU) >= 0) {
            bool control = GetKeyState(VK_CONTROL) < 0;
            UINT command = 0;
            if (control && message.wParam == L'F') {
                command = ID_EDIT_FIND;
            } else if (message.wParam == VK_F3) {
                command = GetKeyState(VK_SHIFT) < 0 ? ID_EDIT_FIND_PREVIOUS : ID_EDIT_FIND_NEXT;
            } else if (control && message.wParam == L'P') {
                command = ID_FILE_PRINT;
            }
            if (command) {
                HandleInformationCommand(command);
                return true;
            }
        }
    }
    if (find.Translate(&message)) {
        return true;
    }
    return root != nullptr
        && (root == about.GetWindow() || root == help.GetWindow())
        && IsDialogMessageW(root, &message);
}

/// Handles print completion notifications for the information windows.
bool BrowserFrame::HandleInformationMessage(UINT message, WPARAM, LPARAM lParam) {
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
            ShowInformationFind(find, window);
            break;
        case ID_EDIT_FIND_NEXT:
            find.FindNext(window, false);
            break;
        case ID_EDIT_FIND_PREVIOUS:
            find.FindNext(window, true);
            break;
        case ID_FILE_PAGE_SETUP:
            SetupInformationPage();
            break;
        case ID_FILE_PRINT:
            PrintInformationReport();
            break;
    }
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
    find.Close();
    find.SetTarget(nullptr);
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
        RemoveWindowSubclass(dialog, InformationFormProc, subclass);
        LRESULT result = DefSubclassProc(dialog, message, wParam, lParam);
        if (information->informationSearchWindow == dialog) {
            HWND next = information->help.GetWindow();
            if (!next) {
                next = information->about.GetWindow();
            }
            information->UpdateFindTarget(next);
            if (!next) {
                information->find.Close();
            }
        }
        return result;
    }
    return DefSubclassProc(dialog, message, wParam, lParam);
}

/// Handles display updates for the About form's product text.
LRESULT CALLBACK BrowserFrame::AboutProductProc(HWND control, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR) {
    if (message == WM_SETTEXT && lParam) {
        std::wstring information = FormatApplicationInformation(reinterpret_cast<LPCWSTR>(lParam));
        return DefSubclassProc(control, message, wParam, reinterpret_cast<LPARAM>(information.c_str()));
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(control, AboutProductProc, subclass);
    }
    return DefSubclassProc(control, message, wParam, lParam);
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

/// Synchronizes application commands after Help is shown or closed.
void HelpFormVisibilityChanged(HWND window, HWND owner) {
    if (window != nullptr) {
        UpdateInformationWindowsTopmost(owner);
    }
}

/// Updates the Help captions and text from the owning application's current preferences.
void RefreshHelpForm(HWND window, HWND owner) {
    BrowserFrame* form = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    if (form != nullptr) {
        form->RefreshHelpWindow(window);
    }
}

/// Attaches the application's Help text behavior and persisted placement.
bool InitializeHelpForm(HWND window, HWND owner, PersistWindowState& placement) {
    BrowserFrame* form = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    return form != nullptr && form->InitializeHelpWindow(window, placement);
}

/// Applies current application captions and text to its Help form.
void BrowserFrame::RefreshHelpWindow(HWND dialog) {
    AppLanguage language = static_cast<AppLanguage>(GetApplicationLanguage());
    std::wstring title = std::wstring(PRODUCT_NAME) + L" — " + GetLocalizedText(language, TXT_HELP);
    SetWindowTextW(dialog, title.c_str());
    std::wstring text = InformationHelpText(language, true);
    SetDlgItemTextW(dialog, ID_INFO_TEXT, text.c_str());
    SetDlgItemTextW(dialog, ID_INFO_CLOSE, Mnemonic(language, TXT_CLOSE).c_str());
}

/// Attaches application settings and native text behavior to its Help form.
bool BrowserFrame::InitializeHelpWindow(HWND dialog, PersistWindowState& state) {
    HWND text = GetDlgItem(dialog, ID_INFO_TEXT);
    SendMessageW(text, EM_SETWORDBREAKPROC, 0, reinterpret_cast<LPARAM>(InformationWordBreakProc));
    if (!SetWindowSubclass(text, InformationTextSubclassProc, INFORMATION_TEXT_SUBCLASS_ID, 0)) {
        return false;
    }
    RefreshHelpWindow(dialog);
    SendMessageW(text, EM_SETSEL, 0, 0);
    state.SetSavingOptions(PersistWindowStateSavingOptions::None);
    state.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    state.SetUseWindowsDefaultLocation(false);
    state.SetUseWindowsDefaultSize(false);
    state.Load(informationSettings.helpWindowState);
    state.SetDisableSaveSize(false);
    state.SetDisableSaveWindowState(false);
    state.SetSavedHandler(SaveHelpWindowState, &informationSettings);
    const PersistWindowStateData& saved = state.GetState();
    bool defaultPosition = saved.x == CW_USEDEFAULT || saved.y == CW_USEDEFAULT;
    if (defaultPosition && !PositionInformationWindowByWindowsDefault(dialog)
            || !state.Attach(dialog, "HelpForm")) {
        return false;
    }
    UpdateInformationWindowsTopmost(window);
    return true;
}
