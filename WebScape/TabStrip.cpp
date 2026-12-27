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

#include APPLICATION_HEADER
#include "TabStrip.h"
#include "Localization.h"
#include "TabControl.h"
#include "SystemDialogTemplate.h"
#include "resource.h"
#include <algorithm>
#include <cstdlib>
#include <uxtheme.h>
#include <windowsx.h>

static constexpr UINT TabCopyTitle = 1;
static constexpr UINT TabCopyAddress = 2;
static constexpr UINT_PTR TAB_DRAG_SCROLL_TIMER = 521;
static constexpr UINT TAB_DRAG_SCROLL_INTERVAL = 150;
static constexpr int TAB_DRAG_SCROLLBAR_HEIGHTS = 8;
static constexpr int MIN_TAB_WIDTH = 150;
static constexpr int MAX_TAB_WIDTH = 225;

/// Returns the index of the first visible tab header.
static int FirstTabHeader(HWND tabs) {
    int count = TabCtrl_GetItemCount(tabs);
    for (int index = 0; index < count; ++index) {
        RECT header = {};
        if (TabCtrl_GetItemRect(tabs, index, &header) && header.left >= 0) {
            return index;
        }
    }
    return 0;
}

/// Calculates the visible tab header area, excluding the scroll controls.
static RECT TabHeaderViewport(HWND tabs) {
    RECT viewport = {};
    RECT item = {};
    GetClientRect(tabs, &viewport);
    if (TabCtrl_GetItemRect(tabs, 0, &item)) {
        viewport.top = item.top;
        viewport.bottom = item.bottom;
    }
    HWND buttons = FindWindowExW(tabs, nullptr, UPDOWN_CLASSW, nullptr);
    RECT bounds = {};
    if (buttons
            && GetWindowLongPtrW(buttons, GWL_STYLE) & WS_VISIBLE
            && GetWindowRect(buttons, &bounds)) {
        MapWindowPoints(HWND_DESKTOP, tabs, reinterpret_cast<POINT*>(&bounds), 2);
        viewport.right = bounds.left;
    }
    return viewport;
}

/// Calculates the last useful scroll position for the tab strip.
static int LastTabScrollPosition(HWND tabs, const RECT& viewport, int first) {
    RECT header = {};
    if (!TabCtrl_GetItemRect(tabs, first, &header) || header.right <= header.left) {
        return 0;
    }
    int visible = std::max(1L, (viewport.right - header.left) / (header.right - header.left));
    return std::max(0, TabCtrl_GetItemCount(tabs) - visible);
}

/// Moves the native tab strip to the requested scroll position.
static void SetTabHeaderScroll(HWND tabs, int first) {
    SendMessageW(tabs, WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, first), 0);
    SendMessageW(tabs, WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, first), 0);
}

/// Installs the browser tab header behavior on the native tab control.
bool TabStrip::Install(HWND control, SUBCLASSPROC procedure, void* owner) {
    tabs = control;
    if (!tabs
            || !InstallBorderlessTabHandler(tabs)
            || !SetWindowSubclass(tabs, procedure, 1, reinterpret_cast<DWORD_PTR>(owner))) {
        return false;
    }
    BufferedPaintInit();
    return true;
}

/// Builds and tracks the context menu for a tab header.
UINT TabStrip::ShowContextMenu(POINT point, const std::wstring& title, const std::wstring& address) const {
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        OutputDebugStringW(PRODUCT_NAME L": creating the tab context menu failed.\n");
        return 0;
    }
    HWND window = GetParent(tabs);
    AppendMenuW(menu, MF_STRING, TabCopyTitle, T(TXT_TAB_COPY_TITLE));
    AppendMenuW(menu, MF_STRING | (address.empty() ? MF_GRAYED : MF_ENABLED), TabCopyAddress,
        T(TXT_TAB_COPY_ADDRESS));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TAB_CLOSE, T(TXT_TAB_CLOSE));
    ClientToScreen(tabs, &point);
    UINT flags = TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON;
    UINT command = static_cast<UINT>(TrackPopupMenuEx(menu, flags, point.x, point.y, window, nullptr));
    DestroyMenu(menu);
    if (!IsWindow(window)) {
        return 0;
    }
    if (command == TabCopyTitle || command == TabCopyAddress) {
        bool copyTitle = command == TabCopyTitle;
        const std::wstring& text = copyTitle ? title : address;
        if (!CopyTextToClipboard(window, text.c_str())) {
            TextId error = copyTitle ? TXT_ABOUT_COPY_INFORMATION_FAILED : TXT_ABOUT_COPY_URL_FAILED;
            MessageBoxW(window, T(error), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        }
    }
    return command;
}

/// Releases any held tab width and ends an active header drag.
void TabStrip::Reset() {
    heldTabSpan = 0;
    releaseWidthAfterDrag = false;
    EndTabDrag();
}

/// Checks whether both keys of the tab close shortcut are still held.
static bool IsTabCloseShortcutDown() {
    return GetAsyncKeyState(VK_CONTROL) < 0 && GetAsyncKeyState('W') < 0;
}

/// Keeps tab dialogs pending while Ctrl+W is held in this frame.
bool TabStrip::ClosingTabs(HWND owner) {
    if (!IsTabCloseShortcutDown()) {
        return false;
    }
    if (GetAncestor(GetFocus(), GA_ROOT) == owner) {
        closingTabs = true;
    }
    return closingTabs;
}

/// Resumes the selected tab once either key of the shortcut is released.
bool TabStrip::CloseShortcutReleased() {
    if (!closingTabs || IsTabCloseShortcutDown()) {
        return false;
    }
    closingTabs = false;
    return true;
}

/// Captures the scroll position and reserves the header span for repeated mouse closures.
int TabStrip::BeginClose(int index, bool headerClick) {
    closingTabs = !headerClick && IsTabCloseShortcutDown();
    EndTabDrag();
    int first = FirstTabHeader(tabs);
    int count = TabCtrl_GetItemCount(tabs);
    if (headerClick && count > 1) {
        HoldTabWidth(index, first);
    } else {
        heldTabSpan = 0;
    }
    if (index < first || heldTabSpan && first > 0 && index == count - 1) {
        --first;
    }
    return first;
}

/// Restores the appropriate scroll position and header layout after a tab closes.
void TabStrip::FinishClose(int first, bool closingSelected) const {
    if (heldTabSpan) {
        SetTabHeaderScroll(tabs, first);
    } else {
        int current = FirstTabHeader(tabs);
        int anchor = closingSelected ? current : first;
        int maximum = LastTabScrollPosition(tabs, TabHeaderViewport(tabs), current);
        SetTabHeaderScroll(tabs, std::min(anchor, maximum));
    }
}

/// Fits the tab title to the available header width.
std::wstring TabStrip::Caption(const std::wstring& text, int iconSize, bool active) const {
    std::wstring caption = text;
    std::replace(caption.begin(), caption.end(), L'&', L'\uFF06');
    HDC dc = GetDC(tabs);
    if (!dc) {
        return caption;
    }
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(tabs, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, active && boldFont ? boldFont : font);
    UINT dpi = GetSystemDialogDpi(tabs);
    int padding = 3 * GetUiSystemMetric(SM_CXEDGE, dpi);
    int available = tabWidth - MulDiv(iconSize, dpi, USER_DEFAULT_SCREEN_DPI) - 3 * padding;
    SIZE size = {};
    GetTextExtentPoint32W(dc, caption.c_str(), static_cast<int>(caption.size()), &size);
    if (size.cx > available) {
        SIZE ellipsis = {};
        GetTextExtentPoint32W(dc, L"…", 1, &ellipsis);
        int characters = 0;
        GetTextExtentExPointW(dc, caption.c_str(), static_cast<int>(caption.size()),
            std::max(0L, available - ellipsis.cx), &characters, nullptr, &size);
        if (characters > 0 && IS_HIGH_SURROGATE(caption[characters - 1])) {
            --characters;
        }
        caption.resize(characters);
        caption += L'…';
    }
    SelectObject(dc, previous);
    ReleaseDC(tabs, dc);
    return caption;
}

/// Resets the current header layout and records the new tab height.
void TabStrip::SetHeight(int height) {
    Reset();
    tabHeight = height;
    tabWidth = 0;
}

/// Creates or releases the font used to emphasize the active tab.
void TabStrip::SetBoldActiveTab(bool enabled) {
    if (!enabled && !boldFont) {
        return;
    }
    HFONT replacement = nullptr;
    if (enabled) {
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(tabs, WM_GETFONT, 0, 0));
        LOGFONTW description = {};
        if (GetObjectW(font, sizeof(description), &description)) {
            description.lfWeight = FW_BOLD;
            replacement = CreateFontIndirectW(&description);
        }
        if (!replacement) {
            OutputDebugStringW(PRODUCT_NAME L": creating the active tab font failed.\n");
            return;
        }
    }
    EndTabDrag();
    if (boldFont) {
        DeleteObject(boldFont);
    }
    boldFont = replacement;
    SendMessageW(GetParent(tabs), TabWidthChangedMessage, 0, 0);
    InvalidateRect(tabs, nullptr, FALSE);
}

/// Paints the selected caption in bold without scheduling another paint for the temporary font change.
void TabStrip::PaintHeaders(HDC dc) const {
    WPARAM target = reinterpret_cast<WPARAM>(dc);
    LPARAM flags = PRF_CLIENT | PRF_ERASEBKGND;
    RECT header = {};
    int index = TabCtrl_GetCurSel(tabs);
    if (!boldFont
            || index < 0
            || !TabCtrl_GetItemRect(tabs, index, &header)
            || !RectVisible(dc, &header)) {
        DefSubclassProc(tabs, WM_PRINTCLIENT, target, flags);
        return;
    }
    int saved = SaveDC(dc);
    if (!saved) {
        DefSubclassProc(tabs, WM_PRINTCLIENT, target, flags);
        return;
    }
    ExcludeClipRect(dc, header.left, header.top, header.right, header.bottom);
    DefSubclassProc(tabs, WM_PRINTCLIENT, target, flags);
    RestoreDC(dc, saved);
    saved = SaveDC(dc);
    if (!saved) {
        DefSubclassProc(tabs, WM_PRINTCLIENT, target, flags);
        return;
    }
    int clip = IntersectClipRect(dc, header.left, header.top, header.right, header.bottom);
    if (clip > NULLREGION) {
        bool pending = GetUpdateRect(tabs, nullptr, FALSE) != FALSE;
        LRESULT normal = DefSubclassProc(tabs, WM_GETFONT, 0, 0);
        DefSubclassProc(tabs, WM_SETFONT, reinterpret_cast<WPARAM>(boldFont), FALSE);
        DefSubclassProc(tabs, WM_PRINTCLIENT, target, flags);
        DefSubclassProc(tabs, WM_SETFONT, static_cast<WPARAM>(normal), FALSE);
        if (!pending) {
            ValidateRect(tabs, nullptr);
        }
    } else if (clip == ERROR) {
        DefSubclassProc(tabs, WM_PRINTCLIENT, target, flags);
    }
    RestoreDC(dc, saved);
}

/// Keeps the next header under the pointer, sharing the vacated space only at the right end.
void TabStrip::HoldTabWidth(int index, int first) {
    TRACKMOUSEEVENT tracking = { sizeof(tracking), TME_LEAVE, tabs, 0 };
    if (!TrackMouseEvent(&tracking)) {
        heldTabSpan = 0;
        return;
    }
    int count = TabCtrl_GetItemCount(tabs);
    if (index < count - 1 || first > 0) {
        heldTabSpan = tabWidth * (count - 1);
    } else if (!heldTabSpan) {
        heldTabSpan = tabWidth * count;
    }
}

/// Sizes the native headers within the part of the strip available to them.
void TabStrip::UpdateWidth() {
    RECT client = {};
    if (!tabHeight || !GetClientRect(tabs, &client) || client.right <= 0) {
        return;
    }
    UINT dpi = GetSystemDialogDpi(tabs);
    int edge = GetUiSystemMetric(SM_CXEDGE, dpi);
    int available = client.right - 2 * edge;
    int count = std::max(1, TabCtrl_GetItemCount(tabs));
    int minimum = MulDiv(MIN_TAB_WIDTH, dpi, USER_DEFAULT_SCREEN_DPI);
    int maximum = MulDiv(MAX_TAB_WIDTH, dpi, USER_DEFAULT_SCREEN_DPI);
    int width = available / count;
    if (width < minimum) {
        RECT viewport = TabHeaderViewport(tabs);
        int space = viewport.right - 2 * edge;
        int visible = space / minimum;
        if (viewport.right < client.right && visible > 1) {
            width = space / visible;
        }
    }
    if (heldTabSpan) {
        width = std::min(width, (heldTabSpan + count - 1) / count);
    }
    width = std::clamp(width, minimum, maximum);
    RECT header = {};
    if (width != tabWidth
            || TabCtrl_GetItemRect(tabs, 0, &header) && header.right - header.left != width) {
        EndTabDrag();
        tabWidth = width;
        TabCtrl_SetItemSize(tabs, tabWidth, tabHeight);
        SendMessageW(GetParent(tabs), TabWidthChangedMessage, 0, 0);
    }
    if (!heldTabSpan) {
        int first = FirstTabHeader(tabs);
        if (first > 0) {
            int maximumScroll = LastTabScrollPosition(tabs, TabHeaderViewport(tabs), first);
            if (first > maximumScroll) {
                SetTabHeaderScroll(tabs, maximumScroll);
            }
        }
    }
}

/// Requests a tab reorder and updates the index of the header being dragged.
void TabStrip::MoveDraggedTab(int index, int first) {
    if (index != draggedTab && SendMessageW(GetParent(tabs), TabMoveMessage, draggedTab, index)) {
        draggedTab = index;
    }
    if (FirstTabHeader(tabs) != first) {
        SetTabHeaderScroll(tabs, first);
    }
}

/// Includes the raised edges of the selected native tab.
RECT TabStrip::DraggedTabRect() const {
    RECT header = {};
    if (TabCtrl_GetItemRect(tabs, draggedTab, &header)) {
        int edge = GetUiSystemMetric(SM_CXEDGE, GetSystemDialogDpi(tabs));
        InflateRect(&header, edge, 0);
        header.top = 0;
    }
    return header;
}

/// Preserves the selected header, including its native caption and favicon, for the horizontal drag.
bool TabStrip::CaptureTabHeader() {
    RECT header = DraggedTabRect();
    if (IsRectEmpty(&header)) {
        return false;
    }
    HDC target = GetDC(tabs);
    if (!target) {
        return false;
    }
    HDC image = CreateCompatibleDC(target);
    if (image) {
        HBITMAP bitmap = CreateCompatibleBitmap(target, header.right - header.left, header.bottom);
        if (bitmap) {
            HGDIOBJ previous = SelectObject(image, bitmap);
            SetViewportOrgEx(image, -header.left, 0, nullptr);
            FillRect(image, &header, GetSysColorBrush(COLOR_BTNFACE));
            PaintHeaders(image);
            SelectObject(image, previous);
            tabDragImage = bitmap;
            tabDragLeft = header.left;
        }
        DeleteDC(image);
    }
    ReleaseDC(tabs, target);
    return tabDragImage != nullptr;
}

/// Paints native headers and the exposed background in one pass, excluding child windows.
void TabStrip::PaintTabs(HDC target, const RECT& strip) const {
    HDC buffer = nullptr;
    HPAINTBUFFER paint = BeginBufferedPaint(target, &strip, BPBF_COMPATIBLEBITMAP, nullptr, &buffer);
    if (!paint) {
        PaintHeaders(target);
        return;
    }
    FillRect(buffer, &strip, GetSysColorBrush(COLOR_BTNFACE));
    PaintHeaders(buffer);
    if (tabDragImage && !tabDragOutside) {
        PaintTabDrag(buffer);
    }
    EndBufferedPaint(paint, TRUE);
}

/// Paints the dragged header at its current position in the tab strip.
void TabStrip::PaintTabDrag(HDC buffer) const {
    RECT header = DraggedTabRect();
    HDC image = CreateCompatibleDC(buffer);
    if (image) {
        HGDIOBJ previous = SelectObject(image, tabDragImage);
        FillRect(buffer, &header, GetSysColorBrush(COLOR_BTNFACE));
        BitBlt(buffer, tabDragLeft, 0, header.right - header.left, header.bottom, image, 0, 0, SRCCOPY);
        SelectObject(image, previous);
        DeleteDC(image);
    }
}

/// Tracks the pointer across the tab strip during a drag.
bool TabStrip::TrackTabDrag(POINT point) {
    if (!tabDragImage) {
        int threshold = GetUiSystemMetric(SM_CXDRAG, GetSystemDialogDpi(tabs));
        if (std::abs(point.x - tabDragOrigin.x) < threshold || !CaptureTabHeader()) {
            return false;
        }
        if (!SetTimer(tabs, TAB_DRAG_SCROLL_TIMER, TAB_DRAG_SCROLL_INTERVAL, nullptr)) {
            OutputDebugStringW(PRODUCT_NAME L": scheduling tab drag scrolling failed.\n");
        }
    }
    tabDragPoint = point;
    UpdateTabDrag(false);
    return true;
}

/// Updates the drop position and scrolling for the current tab drag.
void TabStrip::UpdateTabDrag(bool scroll) {
    RECT viewport = TabHeaderViewport(tabs);
    if (IsRectEmpty(&viewport)) {
        return;
    }
    UINT dpi = GetSystemDialogDpi(tabs);
    int tolerance = TAB_DRAG_SCROLLBAR_HEIGHTS * GetUiSystemMetric(SM_CYHSCROLL, dpi);
    if (tabDragPoint.y < viewport.top - tolerance || tabDragPoint.y >= viewport.bottom + tolerance) {
        if (tabDragOutside) {
            return;
        }
        tabDragOutside = true;
        MoveDraggedTab(originalTabIndex, originalFirstTab);
    } else {
        tabDragOutside = false;
        PositionDraggedTab(viewport, dpi, scroll);
    }
    viewport.top = 0;
    RedrawWindow(tabs, &viewport, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_NOCHILDREN);
}

/// Keeps the dragged header inside the viewport and handles scrolling at its edges.
void TabStrip::PositionDraggedTab(const RECT& viewport, UINT dpi, bool scroll) {
    POINT point = tabDragPoint;
    RECT header = DraggedTabRect();
    LONG limit = std::max(viewport.left, viewport.right - (header.right - header.left));
    tabDragLeft = std::clamp(point.x - tabDragOffset, viewport.left, limit);
    if (scroll) {
        int first = FirstTabHeader(tabs);
        int maximum = LastTabScrollPosition(tabs, viewport, first);
        int inset = GetUiSystemMetric(SM_CXDRAG, dpi);
        if (point.x < viewport.left + inset && first > 0) {
            SetTabHeaderScroll(tabs, first - 1);
        } else if (point.x >= viewport.right - inset && first < maximum) {
            SetTabHeaderScroll(tabs, first + 1);
        }
    }
    LONG center = tabDragLeft + (header.right - header.left) / 2;
    TCHITTESTINFO hit = {};
    hit.pt.x = std::min(center, viewport.right - 1);
    hit.pt.y = viewport.top + (viewport.bottom - viewport.top) / 2;
    int index = TabCtrl_HitTest(tabs, &hit);
    if (index < 0) {
        int last = TabCtrl_GetItemCount(tabs) - 1;
        if (last != draggedTab
                && TabCtrl_GetItemRect(tabs, last, &header)
                && hit.pt.x >= header.right
                && header.left >= 0) {
            MoveDraggedTab(last, FirstTabHeader(tabs));
        }
    } else if (index != draggedTab) {
        MoveDraggedTab(index, FirstTabHeader(tabs));
    }
}

/// Completes or cancels the tab drag and clears its state.
void TabStrip::EndTabDrag() {
    if (draggedTab < 0) {
        return;
    }
    draggedTab = -1;
    tabDragOutside = false;
    if (tabDragImage) {
        KillTimer(tabs, TAB_DRAG_SCROLL_TIMER);
        DeleteObject(tabDragImage);
        tabDragImage = nullptr;
        RECT strip = TabHeaderViewport(tabs);
        strip.top = 0;
        InvalidateRect(tabs, &strip, TRUE);
    }
    if (GetCapture() == tabs) {
        ReleaseCapture();
    }
    if (releaseWidthAfterDrag) {
        releaseWidthAfterDrag = false;
        heldTabSpan = 0;
        UpdateWidth();
    }
}

/// Handles tab strip input, painting and the release of deferred width changes.
LRESULT TabStrip::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam, bool closeOnDoubleClick) {
    if (heldTabSpan && (message == WM_MOUSELEAVE || message == WM_MOUSEMOVE)) {
        RECT client = {};
        RECT header = {};
        GetClientRect(tabs, &client);
        TabCtrl_GetItemRect(tabs, 0, &header);
        client.bottom = header.bottom;
        POINT point = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (message == WM_MOUSELEAVE || !PtInRect(&client, point)) {
            if (draggedTab >= 0) {
                releaseWidthAfterDrag = true;
            } else {
                heldTabSpan = 0;
                UpdateWidth();
            }
        }
    }
    if (message == WM_ERASEBKGND) {
        return TRUE;
    }
    if (message == WM_PAINT && !wParam) {
        PAINTSTRUCT paint = {};
        HDC dc = BeginPaint(tabs, &paint);
        RECT bounds = {};
        if (GetClipBox(dc, &bounds) > NULLREGION) {
            PaintTabs(dc, bounds);
        }
        EndPaint(tabs, &paint);
        return 0;
    }
    if (tabDragImage && (message == WM_SIZE || message == WM_SETFONT || message == WM_THEMECHANGED)) {
        EndTabDrag();
    }
    if (message == WM_PRINTCLIENT && wParam && (tabDragImage || boldFont)) {
        RECT strip = TabHeaderViewport(tabs);
        strip.top = 0;
        PaintTabs(reinterpret_cast<HDC>(wParam), strip);
        return 0;
    }
    if (message == WM_HSCROLL && !heldTabSpan && LOWORD(wParam) == SB_THUMBPOSITION) {
        int maximum = LastTabScrollPosition(tabs, TabHeaderViewport(tabs), FirstTabHeader(tabs));
        if (HIWORD(wParam) > maximum) {
            wParam = MAKEWPARAM(SB_THUMBPOSITION, maximum);
        }
    }
    if (message == WM_MOUSEWHEEL && ScrollTabHeaders(GetParent(tabs), tabs, wParam, lParam)) {
        return 0;
    }
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK && !closeOnDoubleClick) {
        EndTabDrag();
        TCHITTESTINFO hit = {};
        hit.pt = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        draggedTab = TabCtrl_HitTest(tabs, &hit);
        tabDragOrigin = hit.pt;
        if (draggedTab >= 0) {
            originalTabIndex = draggedTab;
            originalFirstTab = FirstTabHeader(tabs);
            tabDragOffset = hit.pt.x - DraggedTabRect().left;
            SetCapture(tabs);
            if (message == WM_LBUTTONDBLCLK) {
                return DefSubclassProc(tabs, WM_LBUTTONDOWN, wParam, lParam);
            }
        }
    } else if (message == WM_MOUSEMOVE && draggedTab >= 0) {
        if (wParam & MK_LBUTTON) {
            if (TrackTabDrag(POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) })) {
                return 0;
            }
        } else {
            EndTabDrag();
        }
    } else if (message == WM_LBUTTONUP) {
        if (tabDragImage) {
            tabDragPoint = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            UpdateTabDrag(false);
            EndTabDrag();
            return 0;
        }
        EndTabDrag();
    } else if (message == WM_CANCELMODE || message == WM_CAPTURECHANGED) {
        EndTabDrag();
    } else if (message == WM_TIMER && wParam == TAB_DRAG_SCROLL_TIMER && tabDragImage) {
        UpdateTabDrag(true);
        return 0;
    }
    if (message == WM_LBUTTONDBLCLK || message == WM_MBUTTONUP || message == WM_NCHITTEST) {
        RECT header = {};
        RECT client = {};
        if (TabCtrl_GetItemRect(tabs, 0, &header) && GetClientRect(tabs, &client)) {
            header.left = client.left;
            header.top = client.top;
            header.right = client.right;
            POINT point = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            if (message == WM_NCHITTEST) {
                ScreenToClient(tabs, &point);
            }
            TCHITTESTINFO hit = {};
            hit.pt = point;
            if (PtInRect(&header, point)
                    && TabCtrl_HitTest(tabs, &hit) < 0
                    && ChildWindowFromPointEx(tabs, point, CWP_SKIPINVISIBLE) == tabs) {
                if (message == WM_NCHITTEST) {
                    return HTCLIENT;
                }
                SendMessageW(GetParent(tabs), WM_COMMAND, ID_TAB_NEW, 0);
                return 0;
            }
        }
    }
    if (message == WM_NCDESTROY) {
        Reset();
        if (boldFont) {
            DeleteObject(boldFont);
            boldFont = nullptr;
        }
        BufferedPaintUnInit();
    }
    return DefSubclassProc(tabs, message, wParam, lParam);
}
