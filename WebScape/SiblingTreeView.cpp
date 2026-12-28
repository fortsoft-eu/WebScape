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

#include "SiblingTreeView.h"
#include <windowsx.h>
#include <algorithm>

/// Removes the subclass from its bound native tree view.
SiblingTreeView::~SiblingTreeView() {
    if (window) {
        RemoveWindowSubclass(window, WindowProc, 0);
    }
}

/// Attaches keyboard and selection handling to a native tree view.
bool SiblingTreeView::Attach(HWND tree) {
    if (!SetWindowSubclass(tree, WindowProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
        return false;
    }
    window = tree;
    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    SetWindowLongPtrW(window, GWL_STYLE, style | TVS_FULLROWSELECT | TVS_SHOWSELALWAYS);
    TreeView_SetExtendedStyle(window, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
    return true;
}

/// Returns the tree items included in the current selection.
const std::vector<HTREEITEM>& SiblingTreeView::SelectedNodes() const {
    return selectedNodes;
}

/// Checks whether the specified item is part of the current selection.
bool SiblingTreeView::IsSelected(HTREEITEM node) const {
    return selectedItems.contains(node);
}

/// Collects the tree items currently visible in the control.
std::vector<HTREEITEM> SiblingTreeView::VisibleNodes() const {
    std::vector<HTREEITEM> nodes;
    for (HTREEITEM item = TreeView_GetRoot(window); item; item = TreeView_GetNextVisible(window, item)) {
        nodes.push_back(item);
    }
    return nodes;
}

/// Moves the native selection caret to the requested tree item.
bool SiblingTreeView::MoveCaret(HTREEITEM node) {
    HTREEITEM caret = TreeView_GetSelection(window);
    if (caret == node) {
        return true;
    }
    bool changing = changingSelection;
    changingSelection = true;
    BOOL moved = TreeView_SelectItem(window, node);
    changingSelection = changing;
    RestoreNativeCaret(caret);
    return moved != FALSE;
}

/// Updates the selected state stored by the native tree control.
void SiblingTreeView::SetNativeSelection(HTREEITEM node, bool selected) const {
    if (!node) {
        return;
    }
    TVITEMW item = {};
    item.mask = TVIF_STATE;
    item.hItem = node;
    item.stateMask = TVIS_SELECTED;
    item.state = selected ? TVIS_SELECTED : 0;
    TreeView_SetItem(window, &item);
}

/// Restores the native caret after reconciling the selected items.
void SiblingTreeView::RestoreNativeCaret(HTREEITEM previous) {
    bool changing = changingSelection;
    changingSelection = true;
    HTREEITEM caret = TreeView_GetSelection(window);
    if (previous != caret) {
        SetNativeSelection(previous, IsSelected(previous));
    }
    SetNativeSelection(caret, IsSelected(caret));
    changingSelection = changing;
}

/// Synchronizes the native selected states with the selection model.
void SiblingTreeView::UpdateNativeSelection() {
    std::unordered_set<HTREEITEM> next(selectedNodes.begin(), selectedNodes.end());
    bool changing = changingSelection;
    changingSelection = true;
    for (HTREEITEM node : selectedItems) {
        if (!next.contains(node)) {
            SetNativeSelection(node, false);
        }
    }
    for (HTREEITEM node : next) {
        if (!IsSelected(node)) {
            SetNativeSelection(node, true);
        }
    }
    selectedItems.swap(next);
    changingSelection = changing;
    InvalidateRect(window, nullptr, FALSE);
}

/// Clears the selected states from the tree.
void SiblingTreeView::ClearSelection() {
    pendingClick = nullptr;
    if (MoveCaret(nullptr)) {
        selectedNodes.clear();
        anchor = nullptr;
        UpdateNativeSelection();
    }
}

/// Resets the selection to the requested tree item.
void SiblingTreeView::ResetSelection() {
    anchor = nullptr;
    pendingClick = nullptr;
    selectedNodes.clear();
    selectedItems.clear();
}

/// Adds a valid item to the sibling selection.
void SiblingTreeView::AddSelectedNode(HTREEITEM node) {
    if (selectedItems.insert(node).second) {
        selectedNodes.push_back(node);
        SetNativeSelection(node, true);
    }
}

/// Restores the caret and selection anchor after a tree update.
void SiblingTreeView::RestoreSelectionCaret(HTREEITEM node) {
    if (MoveCaret(node)) {
        anchor = node;
    }
}

/// Applies the selection action and its keyboard modifier state.
void SiblingTreeView::SelectNode(HTREEITEM node, bool control, bool shift) {
    pendingClick = nullptr;
    if (!node || !MoveCaret(node)) {
        return;
    }
    if (!control) {
        selectedNodes.clear();
    }
    if (shift) {
        std::vector<HTREEITEM> visible = VisibleNodes();
        std::vector<HTREEITEM>::const_iterator first = std::find(visible.cbegin(), visible.cend(), anchor);
        std::vector<HTREEITEM>::const_iterator last = std::find(visible.cbegin(), visible.cend(), node);
        if (first == visible.cend()) {
            first = last;
            anchor = node;
        }
        if (last != visible.cend()) {
            size_t begin = static_cast<size_t>(std::min(first, last) - visible.cbegin());
            size_t end = static_cast<size_t>(std::max(first, last) - visible.cbegin());
            for (size_t index = begin; index <= end; ++index) {
                HTREEITEM item = visible[index];
                if (!control || !IsSelected(item)) {
                    selectedNodes.push_back(item);
                }
            }
        }
    } else {
        std::vector<HTREEITEM>::iterator found = std::find(selectedNodes.begin(), selectedNodes.end(), node);
        if (control && found != selectedNodes.end()) {
            selectedNodes.erase(found);
        } else {
            selectedNodes.push_back(node);
        }
        anchor = node;
    }
    UpdateNativeSelection();
}

/// Synchronizes the selection after a native tree notification.
bool SiblingTreeView::SelectionChanged(const NMTREEVIEWW& notification) {
    if (changingSelection || !notification.itemNew.hItem) {
        return false;
    }
    bool keyboard = notification.action == TVC_BYKEYBOARD;
    bool control = keyboard && GetKeyState(VK_CONTROL) < 0;
    bool shift = keyboard && GetKeyState(VK_SHIFT) < 0;
    if (!control || shift) {
        SelectNode(notification.itemNew.hItem, control, shift);
    }
    RestoreNativeCaret(notification.itemOld.hItem);
    return true;
}

/// Selects only the clicked row, preserving a selected group when a drag starts.
void SiblingTreeView::FinishClick(bool dragging) {
    HTREEITEM node = pendingClick;
    pendingClick = nullptr;
    if (node && !dragging) {
        SelectNode(node, false, false);
    }
}

/// Extends selected-item drawing through the rest of the tree row.
void SiblingTreeView::DrawSelectionContinuation(HDC dc, HTREEITEM node, int background) const {
    RECT bounds = {};
    RECT client = {};
    if (!TreeView_GetItemRect(window, node, &bounds, TRUE) || !GetClientRect(window, &client)) {
        return;
    }
    bounds.left = std::max(0L, bounds.right);
    bounds.right = client.right;
    if (bounds.left < bounds.right) {
        FillRect(dc, &bounds, GetSysColorBrush(background));
    }
}

/// Handles the native drawing stages used to paint selected rows.
LRESULT SiblingTreeView::CustomDraw(NMTVCUSTOMDRAW& draw) const {
    if (draw.nmcd.dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;
    }
    HTREEITEM node = reinterpret_cast<HTREEITEM>(draw.nmcd.dwItemSpec);
    if (!IsSelected(node)) {
        return CDRF_DODEFAULT;
    }
    HWND focus = GetFocus();
    bool active = focus == window || IsChild(window, focus);
    int background = active ? COLOR_HIGHLIGHT : COLOR_BTNFACE;
    if (draw.nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        draw.nmcd.uItemState &= ~CDIS_SELECTED;
        draw.clrText = GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
        draw.clrTextBk = GetSysColor(background);
        return CDRF_NOTIFYPOSTPAINT;
    }
    if (draw.nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT) {
        DrawSelectionContinuation(draw.nmcd.hdc, node, background);
    }
    return CDRF_DODEFAULT;
}

/// Applies selection behavior when a mouse button is pressed in the tree.
void SiblingTreeView::MouseDown(UINT message, WPARAM flags, LPARAM position) {
    TVHITTESTINFO hit = {};
    hit.pt = POINT{ GET_X_LPARAM(position), GET_Y_LPARAM(position) };
    HTREEITEM node = TreeView_HitTest(window, &hit);
    pendingClick = nullptr;
    bool left = message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK;
    if (left) {
        if (!node) {
            ClearSelection();
        } else if (!(hit.flags & TVHT_ONITEMBUTTON)) {
            if (message == WM_LBUTTONDBLCLK) {
                MoveCaret(node);
            } else if (!(flags & (MK_CONTROL | MK_SHIFT)) && selectedNodes.size() > 1 && IsSelected(node)) {
                pendingClick = node;
                MoveCaret(node);
            } else {
                SelectNode(node, flags & MK_CONTROL, flags & MK_SHIFT);
            }
        }
    } else if (node) {
        if (IsSelected(node)) {
            MoveCaret(node);
        } else {
            SelectNode(node, false, false);
        }
    }
}

/// Routes native tree input and cleans up the subclass on destruction.
LRESULT CALLBACK SiblingTreeView::WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR reference) {
    SiblingTreeView* tree = reinterpret_cast<SiblingTreeView*>(reference);
    if (message == WM_CONTEXTMENU && lParam != -1) {
        TVHITTESTINFO hit = {};
        hit.pt = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(handle, &hit.pt);
        if (!TreeView_HitTest(handle, &hit)) {
            return 0;
        }
    }
    if (message == WM_LBUTTONDOWN
            || message == WM_LBUTTONDBLCLK
            || message == WM_RBUTTONDOWN
            || message == WM_RBUTTONDBLCLK) {
        tree->MouseDown(message, wParam, lParam);
        UpdateWindow(handle);
        HTREEITEM caret = TreeView_GetSelection(handle);
        bool changing = tree->changingSelection;
        tree->changingSelection = true;
        LRESULT result = DefSubclassProc(handle, message, wParam, lParam);
        tree->changingSelection = changing;
        tree->RestoreNativeCaret(caret);
        return result;
    }
    if (message == WM_LBUTTONUP) {
        tree->FinishClick(false);
    }
    if (message == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0) {
        if (wParam == 'A' && TreeView_GetSelection(handle)) {
            tree->selectedNodes = tree->VisibleNodes();
            tree->anchor = TreeView_GetSelection(handle);
            tree->UpdateNativeSelection();
            return 0;
        }
        if (wParam == VK_SPACE && TreeView_GetSelection(handle)) {
            tree->SelectNode(TreeView_GetSelection(handle), true, false);
            return 0;
        }
    }
    if (message == WM_CHAR && GetKeyState(VK_CONTROL) < 0 && (wParam == 1 || wParam == VK_SPACE)) {
        return 0;
    }
    if (message == WM_SETFOCUS || message == WM_KILLFOCUS) {
        InvalidateRect(handle, nullptr, FALSE);
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(handle, WindowProc, subclass);
        tree->window = nullptr;
        tree->ResetSelection();
    }
    return DefSubclassProc(handle, message, wParam, lParam);
}
