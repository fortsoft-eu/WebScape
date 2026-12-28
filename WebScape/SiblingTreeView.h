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
#include <unordered_set>
#include <vector>

class SiblingTreeView {

private:
    HWND window = nullptr;
    HTREEITEM anchor = nullptr;
    HTREEITEM pendingClick = nullptr;
    bool changingSelection = false;
    std::vector<HTREEITEM> selectedNodes;
    std::unordered_set<HTREEITEM> selectedItems;

public:
    ~SiblingTreeView();
    bool Attach(HWND tree);
    void ClearSelection();
    void ResetSelection();
    void AddSelectedNode(HTREEITEM node);
    void RestoreSelectionCaret(HTREEITEM node);
    void SelectNode(HTREEITEM node, bool control, bool shift);
    bool SelectionChanged(const NMTREEVIEWW& notification);
    bool IsSelected(HTREEITEM node) const;
    void FinishClick(bool dragging);
    const std::vector<HTREEITEM>& SelectedNodes() const;
    LRESULT CustomDraw(NMTVCUSTOMDRAW& draw) const;

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    std::vector<HTREEITEM> VisibleNodes() const;
    bool MoveCaret(HTREEITEM node);
    void UpdateNativeSelection();
    void RestoreNativeCaret(HTREEITEM previous);
    void SetNativeSelection(HTREEITEM node, bool selected) const;
    void DrawSelectionContinuation(HDC dc, HTREEITEM node, int background) const;
    void MouseDown(UINT message, WPARAM flags, LPARAM position);
};
