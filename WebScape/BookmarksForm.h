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

#include "BookmarkManager.h"
#include "BookmarkRequest.h"
#include "PersistWindowState.h"
#include "SiblingTreeView.h"
#include <windows.h>
#include <commctrl.h>
#include <atomic>
#include <deque>
#include <future>
#include <memory>
#include <unordered_set>

inline constexpr UINT BOOKMARKS_CHANGED = WM_APP + 78;

class BookmarksForm {

private:
    struct TreeLevel {
        const std::vector<const Bookmark*>* children;
        HTREEITEM parent;
        size_t remaining;
    };

    struct FindItem {
        unsigned int id;
        DWORD start;
        DWORD end;
    };

    struct FindIndex {
        std::wstring text;
        std::vector<FindItem> items;
        void Append(const BookmarkChildren& children, unsigned int parent);
    };

    using FindTask = std::packaged_task<FindIndex()>;

    struct EditJob {
        BookmarkManager edited;
        std::vector<unsigned int> items;
        std::unordered_set<unsigned int> restoring;
        unsigned int parent = 0;
        unsigned int selected = 0;
        unsigned int firstVisible = 0;
        size_t removed = 0;
        size_t moved = 0;
        bool folderFull = false;
        bool succeeded = false;
        bool saveRequested = false;
        std::atomic<bool> finished = false;
    };

    HWND window = nullptr;
    HWND browserWindow = nullptr;
    HWND status = nullptr;
    HWND findTarget = nullptr;
    HINSTANCE instance = nullptr;
    HFONT font = nullptr;
    HIMAGELIST images = nullptr;
    HTREEITEM dropTarget = nullptr;
    HTREEITEM lastClickedItem = nullptr;
    HTREEITEM labelEditTarget = nullptr;
    HTREEITEM populatedSelection = nullptr;
    HTREEITEM populationViewport = nullptr;
    PersistWindowState placement;
    LONG minimumWidth = 0;
    LONG minimumHeight = 0;
    std::shared_ptr<const BookmarkManager> original;
    BookmarkManager edited;
    BookmarkManager* savedBookmarks = nullptr;
    BookmarkManager* bookmarks = nullptr;
    bool destination = false;
    bool populating = false;
    bool expansionChanged = false;
    bool savePending = false;
    bool labelEditRejected = false;
    SiblingTreeView selection;
    std::vector<unsigned int> excluded;
    std::vector<unsigned int> dragged;
    bool dragging = false;
    unsigned int chosen = 0;
    unsigned int editedItem = 0;
    unsigned int populationSelection = 0;
    BookmarkChildren treeChildren;
    BookmarkFolders populatedFolders;
    std::vector<TreeLevel> treeLevels;
    FindIndex findIndex;
    std::future<FindIndex> pendingFind;
    std::wstring displayedName;
    std::wstring displayedAddress;
    std::deque<Bookmark> refreshQueue;
    std::unordered_set<unsigned int> refreshIds;
    std::unordered_set<unsigned int> refreshErrors;
    Microsoft::WRL::ComPtr<BookmarkRequest> request;
    size_t refreshCount = 0;
    size_t failedRefreshes = 0;
    bool pendingFields = false;
    std::shared_ptr<EditJob> editJob;
    std::unordered_map<std::wstring, PageContent> pendingContent;

public:
    ~BookmarksForm();
    void Show(HWND owner, HINSTANCE instance, BookmarkManager& bookmarks);
    bool Close(bool confirm = true);
    bool Translate(MSG& message);
    HWND GetWindow() const;
    HWND GetFindTarget() const;
    void PrepareFind();
    static const std::wstring* GetFindText(HWND target);
    void RefreshLanguage();
    void UpdateStatus() const;
    void UpdateContent(const std::wstring& address, PageContent content);

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK TreeProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    static LRESULT CALLBACK FindTargetProc(HWND target, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    static FindIndex BuildFindIndex(const std::shared_ptr<const BookmarkManager>& saved);
    static DWORD WINAPI RunFindTask(void* context);
    void ResetFindIndex();
    void SelectFindItem(DWORD position);
    INT_PTR ShowDialog(HWND owner, UINT resource);
    unsigned int ItemId(HTREEITEM item) const;
    std::vector<unsigned int> SelectedIds(std::vector<HTREEITEM>* nodes = nullptr) const;
    void MoveItems(std::vector<unsigned int> items, unsigned int parent);
    void Deduplicate();
    void StartEdit(std::vector<unsigned int> items, unsigned int parent, unsigned int selected);
    static DWORD WINAPI EditBookmarks(void* context);
    void SetEditBusy(bool busy) const;
    void AdvanceEdit();
    void FinishEdit();
    void BeginDrag();
    void UpdateDropTarget(POINT point);
    void EndDrag(bool move);
    void Initialize();
    void SetFonts();
    void UpdateImages();
    BookmarkIcon TreeIcon(const Bookmark& item) const;
    void UpdateBookmarkIcon(HWND tree, HTREEITEM node, const Bookmark& item) const;
    void UpdateFolderIcon(HWND tree, HTREEITEM folder) const;
    void UpdateFolderBranch(HWND tree, HTREEITEM folder) const;
    void Layout();
    void BeginEdit();
    bool ConfirmChanges();
    void Reload();
    void RefreshSelected();
    void AdvanceRefresh();
    void FinishRefresh(const Bookmark* result);
    void ApplyRefresh(const Bookmark& previous, const Bookmark& result);
    void UpdateRefreshFields();
    void DiscardRefreshes();
    void CloseRequest();
    void StopRefresh();
    bool StageEdits();
    bool ConfirmLabelEdit(HWND tree);
    bool Save();
    void UpdateActions(HWND changed = nullptr);
    void Populate(unsigned int selected);
    void RecordExpansion(HWND tree, HTREEITEM node);
    void BeginPopulation(unsigned int selected);
    void BeginMovePopulation();
    bool InsertMissingChildren(HWND tree, HTREEITEM parent, unsigned int id);
    HTREEITEM FindTreeItem(HWND tree, unsigned int id, bool reveal = false) const;
    void QueueChildren(HTREEITEM parent, unsigned int id, bool expanded);
    void LoadChildren(HWND tree, HTREEITEM parent);
    bool InsertNextItem(HWND tree, HTREEITEM expanding = nullptr);
    void CompletePopulation();
    HTREEITEM SelectedItem() const;
    unsigned int SelectedId() const;
    void SelectionChanged();
    void CreateItem(bool folder);
    void Rename();
    void Move();
    void Remove();
    void Import();
    void Open();
    void Failure() const;
};
