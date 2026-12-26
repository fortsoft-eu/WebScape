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

#pragma once

#include <windows.h>
#include <commctrl.h>
#include <string>

inline constexpr UINT TabMoveMessage = WM_APP + 97;
inline constexpr UINT TabWidthChangedMessage = WM_APP + 98;

class TabStrip {

public:
    bool Install(HWND control, SUBCLASSPROC procedure, void* owner);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam, bool closeOnDoubleClick);
    UINT ShowContextMenu(POINT point, const std::wstring& title, const std::wstring& address) const;
    void Reset();
    bool ClosingTabs(HWND owner);
    bool CloseShortcutReleased();
    int BeginClose(int index, bool headerClick);
    void FinishClose(int first, bool closingSelected) const;
    std::wstring Caption(const std::wstring& text, int iconSize, bool active) const;
    void SetHeight(int height);
    void SetBoldActiveTab(bool enabled);
    void UpdateWidth();

private:
    void HoldTabWidth(int index, int first);
    void MoveDraggedTab(int index, int first);
    RECT DraggedTabRect() const;
    bool CaptureTabHeader();
    void PaintHeaders(HDC dc) const;
    void PaintTabs(HDC target, const RECT& strip) const;
    void PaintTabDrag(HDC buffer) const;
    bool TrackTabDrag(POINT point);
    void UpdateTabDrag(bool scroll);
    void PositionDraggedTab(const RECT& viewport, UINT dpi, bool scroll);
    void EndTabDrag();

    HWND tabs = nullptr;
    HFONT boldFont = nullptr;
    HBITMAP tabDragImage = nullptr;
    int tabWidth = 0;
    int tabHeight = 0;
    int heldTabSpan = 0;
    bool closingTabs = false;
    bool releaseWidthAfterDrag = false;
    int draggedTab = -1;
    int originalTabIndex = -1;
    int originalFirstTab = 0;
    bool tabDragOutside = false;
    POINT tabDragOrigin = {};
    POINT tabDragPoint = {};
    int tabDragOffset = 0;
    int tabDragLeft = 0;
};
