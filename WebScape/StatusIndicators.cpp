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

#include <iomanip>
#include <locale>
#include <sstream>
#include "Localization.h"
#include "StatusIndicators.h"
#include "WebScape.h"
#include "resource.h"
#include <commctrl.h>
#include <windowsx.h>
#include <uxtheme.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include "SystemDialogTemplate.h"
#include <shlobj.h>
#include <exception>

static constexpr UINT ShowInTreeCommand = 1;
static constexpr const wchar_t* PageFeatureLabels[] = { L"\tCSS", L"\tRSS" };
static constexpr PageFeature PageFeatureFlags[] = { AlternateStyles, SyndicationFeed };
static constexpr const wchar_t* IndicatorLabels[] = { L"\tCAPS", L"\tNUM", L"\tSCRL" };
static constexpr int IndicatorKeys[] = { VK_CAPITAL, VK_NUMLOCK, VK_SCROLL };
static constexpr int KeyboardIndicatorCount = ARRAYSIZE(IndicatorKeys);
static constexpr int STATUS_SIZE_GRIP = 901;
static constexpr UINT StatusMessageStyle = SBT_NOBORDERS | SBT_NOTABPARSING;

static constexpr int CacheStartupDelay = 8000;
static constexpr DWORD CacheRefreshInterval = 15 * 60 * 1000;

/// Combines the two Win32 file size fields into a byte count.
static INT64 FileLength(DWORD high, DWORD low) {
    ULARGE_INTEGER length = {};
    length.HighPart = high;
    length.LowPart = low;
    return static_cast<INT64>(length.QuadPart);
}

/// Totals the sizes of the files in the browser cache directory.
static INT64 DirectorySize(const std::wstring& path) {
    WIN32_FIND_DATAW entry = {};
    HANDLE search = FindFirstFileW((path + L"\\*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    INT64 size = 0;
    do {
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
            continue;
        }
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (wcscmp(entry.cFileName, L".") != 0 && wcscmp(entry.cFileName, L"..") != 0) {
                size += DirectorySize(path + L"\\" + entry.cFileName);
            }
        } else {
            size += FileLength(entry.nFileSizeHigh, entry.nFileSizeLow);
        }
    } while (FindNextFileW(search, &entry));
    FindClose(search);
    return size;
}

/// Releases the cache monitor's background timer.
BrowserCacheMonitor::~BrowserCacheMonitor() {
    if (timer) {
        SetThreadpoolTimer(timer, nullptr, 0, 0);
        WaitForThreadpoolTimerCallbacks(timer, TRUE);
        CloseThreadpoolTimer(timer);
    }
}

/// Registers a window to receive cache size updates.
void BrowserCacheMonitor::Watch(HWND window) {
    std::scoped_lock<std::mutex> lock(mutex);
    observers.push_back(window);
    if (!timer) {
        timer = CreateThreadpoolTimer(Update, this, nullptr);
        if (!timer) {
            OutputDebugStringW(PRODUCT_NAME L": creating the browser cache monitor failed.\n");
            return;
        }
        LARGE_INTEGER delay = {};
        delay.QuadPart = -10000LL * CacheStartupDelay;
        FILETIME when = { delay.LowPart, static_cast<DWORD>(delay.HighPart) };
        SetThreadpoolTimer(timer, &when, CacheRefreshInterval, 0);
    }
}

/// Removes a window from the cache update notifications.
void BrowserCacheMonitor::Unwatch(HWND window) {
    std::scoped_lock<std::mutex> lock(mutex);
    std::erase(observers, window);
}

/// Discards measurements started before clearing and restarts the period with an immediate update.
void BrowserCacheMonitor::Refresh() {
    std::scoped_lock<std::mutex> lock(mutex);
    if (timer) {
        ++revision;
        FILETIME now = {};
        SetThreadpoolTimer(timer, &now, CacheRefreshInterval, 0);
    }
}

/// Returns the most recently measured cache size.
INT64 BrowserCacheMonitor::Size() const {
    return size.load();
}

/// Includes every configured profile, even when it has no open tabs.
void BrowserCacheMonitor::SetProfiles(std::vector<std::wstring> directories) {
    std::unique_lock<std::mutex> lock(mutex);
    if (profiles == directories) {
        return;
    }
    profiles = std::move(directories);
    lock.unlock();
    Refresh();
}

/// Measures only the files in the default WebView profile's disk cache.
INT64 BrowserCacheMonitor::Measure(const std::wstring& webViewData) {
    return DirectorySize(webViewData + L"\\Default\\Cache");
}

/// Updates the cached measurement and notifies the registered windows.
void CALLBACK BrowserCacheMonitor::Update(PTP_CALLBACK_INSTANCE, void* context, PTP_TIMER) {
    BrowserCacheMonitor& monitor = *static_cast<BrowserCacheMonitor*>(context);
    try {
        std::unique_lock<std::mutex> access(monitor.mutex);
        UINT64 measuredRevision = monitor.revision;
        std::vector<std::wstring> directories = monitor.profiles;
        access.unlock();
        INT64 total = 0;
        for (const std::wstring& directory : directories) {
            total += Measure(directory + L"\\EBWebView");
        }
        std::scoped_lock<std::mutex> lock(monitor.mutex);
        if (measuredRevision != monitor.revision || monitor.size.exchange(total) == total) {
            return;
        }
        for (HWND window : monitor.observers) {
            PostMessageW(window, BrowserCacheSizeChangedMessage, 0, 0);
        }
    } catch (const std::exception& failure) {
        OutputDebugStringW(PRODUCT_NAME L": measuring the browser cache failed. ");
        OutputDebugStringA(failure.what());
    }
}

/// Returns the process-wide browser cache monitor.
BrowserCacheMonitor& GetBrowserCacheMonitor() {
    static BrowserCacheMonitor monitor;
    return monitor;
}

/// Returns the locale used to format browser status text.
static const wchar_t* StatusLocale() {
    return LanguageLocale(static_cast<AppLanguage>(GetApplicationLanguage()));
}

/// Formats the zoom percentage using the active locale.
static std::wstring FormatStatusZoom(double factor) {
    long tenths = std::lround(factor * 1000.0);
    std::wstring number = std::to_wstring(tenths / 10);
    const wchar_t* locale = StatusLocale();
    if (tenths % 10) {
        wchar_t separator[8] = L".";
        GetLocaleInfoEx(locale, LOCALE_SDECIMAL, separator, ARRAYSIZE(separator));
        number += separator + std::to_wstring(tenths % 10);
    }
    DWORD pattern = 1;
    GetLocaleInfoEx(locale, LOCALE_IPOSITIVEPERCENT | LOCALE_RETURN_NUMBER,
        reinterpret_cast<PWSTR>(&pattern), sizeof(pattern) / sizeof(wchar_t));
    wchar_t sign[8] = L"%";
    GetLocaleInfoEx(locale, LOCALE_SPERCENT, sign, ARRAYSIZE(sign));
    switch (pattern) {
        case 0:
            return number + L" " + sign;
        case 2:
            return sign + number;
        case 3:
            return std::wstring(sign) + L" " + number;
        default:
            return number + sign;
    }
}

/// Formats the cache size using the appropriate IEC unit.
static std::wstring FormatStatusCache(INT64 size) {
    return ShowSize(size, LocaleNameToLCID(StatusLocale(), 0));
}

/// Calculates the textual padding needed to center native status captions.
static std::wstring IndicatorCenterPadding(HWND status) {
    int borders[3] = {};
    SendMessageW(status, SB_GETBORDERS, 0, reinterpret_cast<LPARAM>(borders));
    HDC dc = GetDC(status);
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(status, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, font);
    SIZE space = {};
    GetTextExtentPoint32W(dc, L"\u200A", 1, &space);
    SelectObject(dc, previous);
    ReleaseDC(status, dc);
    int count = space.cx > 0 ? MulDiv(2 * borders[2], 1, space.cx) : 0;
    return std::wstring(count, L'\u200A');
}

/// Updates a named status bar field with the supplied text.
static void SetStatusIndicator(HWND status, int part, const std::wstring& caption) {
    DWORD details = static_cast<DWORD>(SendMessageW(status, SB_GETTEXTLENGTHW, part, 0));
    DWORD length = LOWORD(details);
    std::wstring current(length + 1, L'\0');
    SendMessageW(status, SB_GETTEXTW, part, reinterpret_cast<LPARAM>(current.data()));
    current.resize(length);
    if (current != caption || !(HIWORD(details) & SBT_NOBORDERS)) {
        SendMessageW(status, SB_SETTEXTW, part, reinterpret_cast<LPARAM>(caption.c_str()));
    }
}

/// Updates the cache-size field with the latest measured value.
static void UpdateStatusCache(HWND status) {
    INT64 size = GetBrowserCacheMonitor().Size();
    std::wstring caption;
    if (size >= 0) {
        caption = L"\t" + FormatStatusCache(size) + IndicatorCenterPadding(status);
    }
    SetStatusIndicator(status, StatusCachePart, caption);
}

/// Fits the status text to its field with an ellipsis.
static std::wstring FitStatusText(HWND status, const std::wstring& text, int part = StatusMessagePart) {
    RECT bounds = {};
    if (!SendMessageW(status, SB_GETRECT, part, reinterpret_cast<LPARAM>(&bounds))) {
        return text;
    }
    int borders[3] = {};
    SendMessageW(status, SB_GETBORDERS, 0, reinterpret_cast<LPARAM>(borders));
    int available = bounds.right - bounds.left - 2 * borders[2];
    HDC dc = GetDC(status);
    if (!dc) {
        return text;
    }
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(status, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, font);
    int length = static_cast<int>(text.size());
    SIZE size = {};
    std::wstring caption = text;
    if (GetTextExtentPoint32W(dc, text.c_str(), length, &size) && size.cx > available) {
        SIZE ellipsis = {};
        GetTextExtentPoint32W(dc, L"\u2026", 1, &ellipsis);
        caption.clear();
        if (available >= ellipsis.cx) {
            int fit = 0;
            GetTextExtentExPointW(dc, text.c_str(), length, available - ellipsis.cx, &fit, nullptr, &size);
            if (fit > 0 && IS_HIGH_SURROGATE(text[fit - 1])) {
                --fit;
            }
            caption = text.substr(0, fit) + L'\u2026';
        }
    }
    SelectObject(dc, previous);
    ReleaseDC(status, dc);
    return caption;
}

/// Aligns the current container at the trailing edge of the field and retains its full tooltip.
static void SetStatusContainer(HWND status, const std::wstring& name) {
    std::wstring caption;
    if (!name.empty()) {
        caption = L"\t\t" + FitStatusText(status, name, StatusContainerPart);
    }
    SetStatusIndicator(status, StatusContainerPart, caption);
    SendMessageW(status, SB_SETTIPTEXTW, StatusContainerPart, reinterpret_cast<LPARAM>(name.c_str()));
}

/// Updates the native status bar with the visible portion of the message.
static LRESULT SetNativeStatusText(HWND status, const std::wstring& text) {
    std::wstring caption = FitStatusText(status, text);
    return DefSubclassProc(status, SB_SETTEXTW, StatusMessageStyle,
        reinterpret_cast<LPARAM>(caption.c_str()));
}

/// Handles native status bar drawing and application status updates.
static LRESULT CALLBACK FlatStatusBarProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR reference) {
    std::wstring* text = reinterpret_cast<std::wstring*>(reference);
    if (message == BrowserCacheSizeChangedMessage) {
        UpdateStatusCache(window);
        return 0;
    }
    if (message == WM_WINDOWPOSCHANGING) {
        WINDOWPOS* position = reinterpret_cast<WINDOWPOS*>(lParam);
        if (!(position->flags & SWP_NOSIZE)) {
            int reduction = MulDiv(2, GetSystemDialogDpi(window), USER_DEFAULT_SCREEN_DPI);
            position->cy = std::max(0, position->cy - reduction);
            if (!(position->flags & SWP_NOMOVE)) {
                position->y += reduction;
            }
        }
    } else if (message == WM_SHOWWINDOW && !wParam) {
        ShowWindow(GetDlgItem(GetParent(window), STATUS_SIZE_GRIP), SW_HIDE);
    } else if (message == SB_SETTEXTW) {
        if (LOBYTE(wParam) == StatusMessagePart) {
            const wchar_t* caption = lParam ? reinterpret_cast<const wchar_t*>(lParam) : L"";
            if (*text == caption) {
                return TRUE;
            }
            *text = caption;
            return SetNativeStatusText(window, *text);
        }
        wParam |= SBT_NOBORDERS;
    } else if (message == WM_NCDESTROY) {
        GetBrowserCacheMonitor().Unwatch(window);
        RemoveWindowSubclass(window, FlatStatusBarProc, subclass);
        delete text;
        return DefSubclassProc(window, message, wParam, lParam);
    }
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if ((message == SB_SETPARTS || message == WM_SETFONT) && !text->empty()) {
        SetNativeStatusText(window, *text);
    }
    return result;
}

/// Creates the status bar and size grip for windows that display lists.
HWND CreateListStatusBar(HWND window, bool tooltips) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | CCS_NODIVIDER;
    if (tooltips) {
        style |= SBARS_TOOLTIPS;
    }
    HWND status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", style,
        0, 0, 0, 0, window, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!status || !InstallFlatStatusBarHandler(status)) {
        return nullptr;
    }
    return status;
}

/// Installs the subclass used to draw and update the status indicators.
bool InstallFlatStatusBarHandler(HWND status) {
    if (FAILED(SetWindowTheme(status, L"", L""))) {
        OutputDebugStringW(PRODUCT_NAME L": applying the flat status-bar style failed.\n");
        return false;
    }
    DWORD style = WS_CHILD | WS_CLIPSIBLINGS | SBS_SIZEBOXBOTTOMRIGHTALIGN | SBS_SIZEGRIP;
    HWND grip = CreateWindowExW(0, WC_SCROLLBARW, L"", style, 0, 0, 0, 0, GetParent(status),
        reinterpret_cast<HMENU>(STATUS_SIZE_GRIP), GetModuleHandleW(nullptr), nullptr);
    if (!grip) {
        OutputDebugStringW(PRODUCT_NAME L": creating the status bar size grip failed.\n");
        return false;
    }
    SendMessageW(status, SB_SETTEXTW, StatusMessageStyle, reinterpret_cast<LPARAM>(L""));
    std::unique_ptr<std::wstring> text = std::make_unique<std::wstring>();
    if (!SetWindowSubclass(status, FlatStatusBarProc, 0, reinterpret_cast<DWORD_PTR>(text.get()))) {
        OutputDebugStringW(PRODUCT_NAME L": installing the status-bar handler failed.\n");
        return false;
    }
    text.release();
    RECT bounds = {};
    GetWindowRect(status, &bounds);
    MapWindowPoints(nullptr, GetParent(status), reinterpret_cast<POINT*>(&bounds), 2);
    return SetWindowPos(status, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
        bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE) != FALSE;
}

/// Sets the hovered link displayed in the status bar.
void SetStatusLink(HWND status, const std::wstring& link) {
    SendMessageW(status, SB_SETTEXTW, StatusMessagePart, reinterpret_cast<LPARAM>(link.c_str()));
}

/// Measures a status indicator using the status bar's current font.
static int StatusIndicatorWidth(HDC dc, const wchar_t* text, int minimum, int padding) {
    SIZE size = {};
    GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &size);
    return std::max(minimum, static_cast<int>(size.cx) + padding);
}

/// Positions the status bar fields using native font and border metrics.
void LayoutStatusIndicators(HWND status, bool browserParts, const std::wstring& container) {
    RECT client = {};
    GetClientRect(status, &client);
    int borders[3] = {};
    SendMessageW(status, SB_GETBORDERS, 0, reinterpret_cast<LPARAM>(borders));
    HDC dc = GetDC(status);
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(status, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, font);
    int edges[StatusPartCount] = {};
    UINT dpi = GetSystemDialogDpi(status);
    int padding = 3 * GetUiSystemMetric(SM_CXEDGE, dpi);
    int grip = GetUiSystemMetric(SM_CXVSCROLL, dpi);
    int gripHeight = GetUiSystemMetric(SM_CYHSCROLL, dpi);
    HWND owner = GetParent(status);
    RECT bounds = {};
    GetClientRect(owner, &bounds);
    UINT flags = SWP_NOACTIVATE | (IsZoomed(owner) ? SWP_HIDEWINDOW : SWP_SHOWWINDOW);
    SetWindowPos(GetDlgItem(owner, STATUS_SIZE_GRIP), HWND_TOP, bounds.right - grip,
        bounds.bottom - gripHeight, grip, gripHeight, flags);
    int firstKeyPart = browserParts ? StatusCapsPart : 1;
    int partCount = firstKeyPart + KeyboardIndicatorCount;
    edges[partCount - 1] = std::max(0L, client.right - grip - padding);
    int margins = 2 * (padding + borders[0] + borders[2]);
    int width = MulDiv(39, dpi, USER_DEFAULT_SCREEN_DPI);
    for (const wchar_t* label : IndicatorLabels) {
        width = StatusIndicatorWidth(dc, label + 1, width, margins);
    }
    for (int index = partCount - 1; index >= firstKeyPart; --index) {
        edges[index - 1] = std::max(0, edges[index] - width);
    }
    if (browserParts) {
        std::wstring zoomSample = FormatStatusZoom(4.999);
        int zoomWidth = StatusIndicatorWidth(dc, zoomSample.c_str(), MulDiv(48, dpi, USER_DEFAULT_SCREEN_DPI),
            margins);
        std::wstring cacheSample = FormatStatusCache(1000LL * 1024 * 1024 - 1);
        int cacheWidth = StatusIndicatorWidth(dc, cacheSample.c_str(),
            MulDiv(59, dpi, USER_DEFAULT_SCREEN_DPI), margins);
        edges[StatusZoomPart] = std::max(0, edges[StatusCachePart] - cacheWidth);
        edges[StatusBookmarkPart] = std::max(0, edges[StatusZoomPart] - zoomWidth);
        edges[StatusMutedPart] = std::max(0, edges[StatusBookmarkPart] - width);
        edges[StatusRssPart] = std::max(0, edges[StatusMutedPart] - width);
        edges[StatusCssPart] = std::max(0, edges[StatusRssPart] - width);
        edges[StatusContainerPart] = std::max(0, edges[StatusCssPart] - width);
        int containerWidth = container.empty() ? 0 : MulDiv(144, dpi, USER_DEFAULT_SCREEN_DPI);
        int available = edges[StatusContainerPart];
        edges[StatusMessagePart] = available - std::min(containerWidth, available / 2);
    }
    SelectObject(dc, previous);
    ReleaseDC(status, dc);
    SendMessageW(status, SB_SETPARTS, partCount, reinterpret_cast<LPARAM>(edges));
    UpdateStatusIndicators(status);
    if (browserParts) {
        SetStatusContainer(status, container);
        UpdateStatusCache(status);
    }
}

/// Opens the context menu only in the message field of the status bar.
bool HandleStatusContextMenu(HWND status, UINT message, WPARAM wParam, LPARAM lParam, bool* showInTree) {
    if (!status) {
        return false;
    }
    POINT point = {};
    bool keyboard = false;
    if (message == WM_CONTEXTMENU && reinterpret_cast<HWND>(wParam) == status) {
        point = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        keyboard = point.x == -1 && point.y == -1;
        if (!keyboard) {
            ScreenToClient(status, &point);
        }
    } else if (message == WM_NOTIFY
            && reinterpret_cast<NMHDR*>(lParam)->hwndFrom == status
            && reinterpret_cast<NMHDR*>(lParam)->code == NM_RCLICK) {
        const NMMOUSE* click = reinterpret_cast<const NMMOUSE*>(lParam);
        if (click->dwItemSpec != StatusMessagePart) {
            return true;
        }
        point = click->pt;
    } else {
        return false;
    }
    RECT bounds = {};
    if (!SendMessageW(status, SB_GETRECT, StatusMessagePart, reinterpret_cast<LPARAM>(&bounds))
            || IsRectEmpty(&bounds)) {
        return true;
    }
    if (keyboard) {
        point = POINT{ bounds.left, (bounds.top + bounds.bottom) / 2 };
    } else if (!PtInRect(&bounds, point)) {
        return true;
    }
    ClientToScreen(status, &point);
    HWND owner = GetParent(status);
    DWORD_PTR reference = 0;
    std::wstring text;
    if (GetWindowSubclass(status, FlatStatusBarProc, 0, &reference)) {
        text = *reinterpret_cast<const std::wstring*>(reference);
    } else {
        DWORD length = LOWORD(SendMessageW(status, SB_GETTEXTLENGTHW, StatusMessagePart, 0));
        text.resize(length + 1);
        SendMessageW(status, SB_GETTEXTW, StatusMessagePart, reinterpret_cast<LPARAM>(text.data()));
        text.resize(length);
    }
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        OutputDebugStringW(PRODUCT_NAME L": creating the status context menu failed.\n");
        return true;
    }
    AppendMenuW(menu, MF_STRING | (text.empty() ? MF_GRAYED : MF_ENABLED), ID_EDIT_COPY,
        T(TXT_COPY_KOPIROVAT));
    if (showInTree) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, ShowInTreeCommand, T(TXT_BOOKMARK_SHOW_IN_TREE));
    }
    UINT flags = TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON;
    UINT command = static_cast<UINT>(TrackPopupMenuEx(menu, flags, point.x, point.y, owner, nullptr));
    DestroyMenu(menu);
    if (command == ID_EDIT_COPY && !CopyTextToClipboard(owner, text.c_str())) {
        MessageBoxW(owner, T(TXT_THE_STATUS_TEXT_COULD_NOT_BE_COPIED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
    if (showInTree) {
        *showInTree = command == ShowInTreeCommand;
    }
    return true;
}

/// Updates the displayed zoom percentage of the current page.
void SetStatusZoom(HWND status, double factor) {
    std::wstring caption = L"\t" + FormatStatusZoom(factor) + IndicatorCenterPadding(status);
    SetStatusIndicator(status, StatusZoomPart, caption);
}

/// Refreshes the keyboard and browser status indicators.
void UpdateStatusIndicators(HWND status) {
    int partCount = static_cast<int>(SendMessageW(status, SB_GETPARTS, 0, 0));
    int firstKeyPart = partCount - KeyboardIndicatorCount;
    if (firstKeyPart <= StatusMessagePart) {
        return;
    }
    std::wstring padding = IndicatorCenterPadding(status);
    for (int index = 0; index < KeyboardIndicatorCount; ++index) {
        std::wstring caption;
        if (GetKeyState(IndicatorKeys[index]) & 1) {
            caption = IndicatorLabels[index] + padding;
        } else {
            caption = L"";
        }
        SetStatusIndicator(status, firstKeyPart + index, caption);
    }
}

/// Shows or clears the muted audio indicator in the status bar.
void SetStatusMuted(HWND status, bool muted) {
    std::wstring caption;
    if (muted) {
        caption = L"\tMUT" + IndicatorCenterPadding(status);
    }
    SetStatusIndicator(status, StatusMutedPart, caption);
}

/// Shows or clears the bookmark indicator for the current address.
void SetStatusBookmark(HWND status, bool saved) {
    std::wstring caption;
    if (saved) {
        caption = L"\tFAV" + IndicatorCenterPadding(status);
    }
    SetStatusIndicator(status, StatusBookmarkPart, caption);
}

/// Updates the indicators for the active page's alternate styles and feeds.
void SetStatusPageFeatures(HWND status, unsigned int features) {
    std::wstring padding = IndicatorCenterPadding(status);
    for (int index = 0; index < ARRAYSIZE(PageFeatureLabels); ++index) {
        std::wstring caption;
        if (features & PageFeatureFlags[index]) {
            caption = PageFeatureLabels[index] + padding;
        } else {
            caption = L"";
        }
        SetStatusIndicator(status, StatusCssPart + index, caption);
    }
}

/// Formats the numeric part of a size using the selected locale.
static std::wstring FormatSizeNumber(double number, int decimals, LCID provider) {
    std::wostringstream input;
    input.imbue(std::locale::classic());
    input << std::fixed << std::setprecision(9) << number;
    std::wstring value = input.str();
    wchar_t decimal[16] = {};
    if (!GetLocaleInfoW(provider, LOCALE_SDECIMAL, decimal, ARRAYSIZE(decimal))) {
        OutputDebugStringW(PRODUCT_NAME L": reading the size-format decimal separator failed.\n");
        return {};
    }
    NUMBERFMTW format = {};
    format.NumDigits = decimals;
    format.LeadingZero = 1;
    format.lpDecimalSep = decimal;
    wchar_t thousands[] = L"";
    format.lpThousandSep = thousands;
    format.NegativeOrder = 1;
    wchar_t text[128] = {};
    if (!GetNumberFormatW(provider, 0, value.c_str(), &format, text, ARRAYSIZE(text))) {
        OutputDebugStringW(PRODUCT_NAME L": formatting the size number failed.\n");
        return {};
    }
    return text;
}

/// Formats a byte count using the application’s existing IEC unit thresholds.
std::wstring ShowSize(INT64 length, LCID provider, bool useDecimalPrefix) {
    double num = static_cast<double>(length);
    if (num < 1000.0) {
        return FormatSizeNumber(num, 0, provider) + L" B";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" kB";
        }
        return FormatSizeNumber(num, 1, provider) + L" KiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" MB";
        }
        return FormatSizeNumber(num, 1, provider) + L" MiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" GB";
        }
        return FormatSizeNumber(num, 1, provider) + L" GiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" TB";
        }
        return FormatSizeNumber(num, 1, provider) + L" TiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" PB";
        }
        return FormatSizeNumber(num, 1, provider) + L" PiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" EB";
        }
        return FormatSizeNumber(num, 1, provider) + L" EiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" ZB";
        }
        return FormatSizeNumber(num, 1, provider) + L" ZiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" YB";
        }
        return FormatSizeNumber(num, 1, provider) + L" YiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (num < 1000.0) {
        if (useDecimalPrefix) {
            return FormatSizeNumber(num, 1, provider) + L" RB";
        }
        return FormatSizeNumber(num, 1, provider) + L" RiB";
    }
    num = num / (useDecimalPrefix ? 1000.0 : 1024.0);
    if (useDecimalPrefix) {
        return FormatSizeNumber(num, 1, provider) + L" QB";
    }
    return FormatSizeNumber(num, 1, provider) + L" QiB";
}
