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

#include "BookmarksForm.h"
#include "BrowserDialogs.h"
#include "BookmarkFiles.h"
#include "Localization.h"
#include "NetworkRules.h"
#include "SystemDialogTemplate.h"
#include "WebScape.h"
#include "SettingsStorage.h"
#include "StatusIndicators.h"
#include "BrowserFrame.h"
#include <algorithm>
#include <exception>
#include <functional>
#include <numeric>
#include "resource.h"
#include <roapi.h>
#include <shellapi.h>
#include <string_view>
#include <windowsx.h>
#include <wrl.h>

using BookmarkOrder = std::unordered_map<unsigned int, size_t>;

static const UINT bookmarkLabelMessage = WM_APP + 79;
static const UINT bookmarksMetricsMessage = WM_APP + 25;
static constexpr UINT BookmarkPreparedMessage = WM_APP + 118;
static constexpr UINT_PTR BookmarkEditTimer = 513;
static constexpr UINT_PTR BookmarkRefreshTimer = 514;
static constexpr UINT_PTR BookmarkNoticeTimer = 515;
static constexpr DWORD TreeUpdateSliceMilliseconds = 8;

static constexpr int BookmarkActions[] = {
    IDC_BOOKMARK_OPEN,
    IDC_BOOKMARK_REFRESH,
    IDC_BOOKMARK_STOP,
    IDC_BOOKMARK_NEW,
    IDC_BOOKMARK_NEWFOLDER,
    IDC_BOOKMARK_RENAME,
    IDC_BOOKMARK_MOVE,
    IDC_BOOKMARK_DELETE,
    IDC_BOOKMARK_IMPORT,
    IDC_BOOKMARK_DEDUPLICATE
};

static constexpr int BookmarkFields[] = { IDC_BOOKMARK_NAME, IDC_BOOKMARK_URL };
static constexpr int BookmarkLabels[] = { IDC_BOOKMARK_NAME_LABEL, IDC_BOOKMARK_URL_LABEL };
static constexpr int BookmarkCommands[] = { IDC_BOOKMARK_SAVE, IDCANCEL };

/// Checks whether a proposed name contains any visible characters.
static bool HasBookmarkName(std::wstring_view name) {
    return name.find_first_not_of(L" \t\r\n") != std::wstring_view::npos;
}

/// Inserts a bookmark into the native tree and assigns its display icon.
static HTREEITEM InsertBookmarkItem(HWND tree, HTREEITEM parent, HTREEITEM after, const Bookmark& item,
        BookmarkIcon image) {
    TVINSERTSTRUCTW entry = {};
    entry.hParent = parent;
    entry.hInsertAfter = after;
    entry.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    entry.item.pszText = const_cast<PWSTR>(item.Label());
    entry.item.lParam = item.id;
    entry.item.iImage = image;
    entry.item.iSelectedImage = entry.item.iImage;
    return TreeView_InsertItem(tree, &entry);
}

/// Updates the normal and selected images of a tree item.
static void SetBookmarkTreeIcon(HWND tree, HTREEITEM node, BookmarkIcon image, bool hasChildren = false) {
    TVITEMW icon = {};
    icon.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_CHILDREN;
    icon.hItem = node;
    if (TreeView_GetItem(tree, &icon)
            && icon.iImage == image
            && icon.iSelectedImage == image
            && icon.cChildren == static_cast<int>(hasChildren)) {
        return;
    }
    icon.cChildren = hasChildren;
    icon.iImage = image;
    icon.iSelectedImage = image;
    TreeView_SetItem(tree, &icon);
}

/// Shows refresh failures on the current tree without carrying them over to a replacement tree.
BookmarkIcon BookmarksForm::TreeIcon(const Bookmark& item) const {
    if (!reloadTree && refreshErrors.contains(item.id)) {
        return BookmarkRefreshError;
    }
    return item.Icon(populatedFolders);
}

/// Redraws the timestamps of the edited entry and its containing folder.
static void InvalidateBookmarkRows(HWND tree, HTREEITEM node) {
    for (HTREEITEM item : { node, TreeView_GetParent(tree, node) }) {
        RECT row = {};
        if (item && TreeView_GetItemRect(tree, item, &row, FALSE)) {
            InvalidateRect(tree, &row, FALSE);
        }
    }
}

/// Updates the bookmark icon and the visible ancestors of a loaded or collapsed entry.
void BookmarksForm::UpdateBookmarkIcon(HWND tree, HTREEITEM node, const Bookmark& item) const {
    if (node) {
        SetBookmarkTreeIcon(tree, node, TreeIcon(item));
        InvalidateBookmarkRows(tree, node);
        node = TreeView_GetParent(tree, node);
    } else {
        node = FindTreeItem(tree, item.parent, TreeLookup::Nearest);
        if (node) {
            InvalidateBookmarkRows(tree, node);
        }
    }
    UpdateFolderBranch(tree, node);
}

/// Chooses the appropriate icon for the folder's contents and expansion state.
void BookmarksForm::UpdateFolderIcon(HWND tree, HTREEITEM folder) const {
    unsigned int id = ItemId(folder, tree);
    bool loaded = TreeView_GetChild(tree, folder) != nullptr;
    bool expanded = loaded && TreeView_GetItemState(tree, folder, TVIS_EXPANDED) & TVIS_EXPANDED;
    BookmarkIcon image = BookmarkFolderIcon(populatedFolders, id, expanded);
    SetBookmarkTreeIcon(tree, folder, image, loaded || !destination && treeChildren.contains(id));
}

/// A move or deletion may also change the color of every ancestor.
void BookmarksForm::UpdateFolderBranch(HWND tree, HTREEITEM folder) const {
    while (folder) {
        UpdateFolderIcon(tree, folder);
        folder = TreeView_GetParent(tree, folder);
    }
}

/// Finds an item that can be used to retain the visible position in the tree.
static HTREEITEM VisibleTreeItem(HWND tree, HTREEITEM node) {
    HTREEITEM visible = node;
    for (HTREEITEM parent = TreeView_GetParent(tree, node);
            parent;
            parent = TreeView_GetParent(tree, parent)) {
        if (!(TreeView_GetItemState(tree, parent, TVIS_EXPANDED) & TVIS_EXPANDED)) {
            visible = parent;
        }
    }
    return visible;
}

/// Releases the bookmarks window and its resources.
BookmarksForm::~BookmarksForm() {
    Close(false);
}

/// Opens the bookmarks manager with the supplied bookmark collection.
void BookmarksForm::Show(HWND owner, HINSTANCE module, BookmarkManager& manager) {
    if (window) {
        placement.BringToFront();
        if (!IsWindowEnabled(window)) {
            SetForegroundWindow(GetLastActivePopup(window));
        }
        return;
    }
    instance = module;
    browserWindow = owner;
    savedBookmarks = &manager;
    BeginEdit();
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_BOOKMARKS, owner);
    if (!definition) {
        Failure();
        return;
    }
    HWND created = CreateDialogIndirectParamW(instance, definition, nullptr, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (!created || !window) {
        Failure();
        return;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!AttachWindowPlacement(placement, window, "BookmarksForm")) {
        Failure();
        Close(false);
        return;
    }
    placement.Show();
}

/// Closes the manager after resolving any pending bookmark edits.
bool BookmarksForm::Close(bool confirm) {
    if (!window) {
        return true;
    }
    if (confirm && editJob) {
        return false;
    }
    if (confirm && !IsWindowEnabled(window)) {
        SetForegroundWindow(GetLastActivePopup(window));
        return false;
    }
    if (dragging) {
        EndDrag(false);
    }
    if (confirm && !destination && !ConfirmChanges()) {
        return false;
    }
    if (confirm && expansionChanged && !original->SaveExpansion(edited)) {
        Failure();
        return false;
    }
    if (destination) {
        EndDialog(window, IDCANCEL);
    } else {
        DestroyWindow(window);
    }
    return true;
}

/// Changes only the affected tree icons, leaving the current selection and unsaved edits intact.
void BookmarksForm::UpdateContent(const std::wstring& address, PageContent content) {
    if (!window || destination) {
        return;
    }
    if (editJob) {
        pendingContent[address] = content;
        return;
    }
    if (!edited.UpdateContent(address, content)) {
        return;
    }
    treeChildren = edited.IndexChildren(&populatedFolders);
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    for (const Bookmark& item : edited.Items()) {
        if (item.url == address) {
            UpdateBookmarkIcon(tree, FindTreeItem(tree, item.id), item);
        }
    }
}

/// Updates both visit columns without changing the selection or marking the tree as edited.
void BookmarksForm::UpdateVisits() {
    if (!window || destination || !edited.UpdateVisits()) {
        return;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    RECT column = {};
    GetClientRect(tree, &column);
    column.left = columnWidths[0];
    column.right = column.left + columnWidths[1] + columnWidths[2];
    InvalidateRect(tree, &column, FALSE);
}

/// Returns the handle of the bookmarks manager window.
HWND BookmarksForm::GetWindow() const {
    return window;
}

/// Returns the control that exposes the bookmark tree to the Find dialog.
HWND BookmarksForm::GetFindTarget() const {
    return findTarget;
}

/// Discards results from the previous saved tree without waiting for its worker.
void BookmarksForm::ResetFindIndex() {
    pendingFind = std::future<FindIndex>();
    findIndex = FindIndex{};
}

/// Prepares the saved tree independently of the visible Find window and its current target.
void BookmarksForm::PrepareFind() {
    if (pendingFind.valid() || !findIndex.text.empty()) {
        return;
    }
    std::unique_ptr<FindTask> task = std::make_unique<FindTask>(std::bind_front(BuildFindIndex, original));
    pendingFind = task->get_future();
    FindTask* context = task.release();
    if (!QueueUserWorkItem(RunFindTask, context, WT_EXECUTEDEFAULT)) {
        delete context;
        ResetFindIndex();
        OutputDebugStringW(PRODUCT_NAME L": could not queue bookmark search preparation.\n");
    }
}

/// Completes the task without accessing any window or mutable bookmark data.
DWORD WINAPI BookmarksForm::RunFindTask(void* context) {
    std::unique_ptr<FindTask> task(static_cast<FindTask*>(context));
    (*task)();
    return 0;
}

/// Builds a searchable representation of all saved folders and pages, including collapsed branches.
BookmarksForm::FindIndex BookmarksForm::BuildFindIndex(const std::shared_ptr<const BookmarkManager>& saved) {
    FindIndex index;
    index.text = L"\r\n";
    index.items.reserve(saved->Items().size());
    index.Append(saved->IndexChildren(), 0);
    return index;
}

/// Reads the prepared text only for an explicit search, including F3 without an open dialog.
const std::wstring* BookmarksForm::GetFindText(HWND target) {
    DWORD_PTR reference = 0;
    if (!GetWindowSubclass(target, FindTargetProc, 0, &reference)) {
        return nullptr;
    }
    BookmarksForm* form = reinterpret_cast<BookmarksForm*>(reference);
    if (form->pendingFind.valid()) {
        try {
            form->findIndex = form->pendingFind.get();
        } catch (const std::exception& failure) {
            OutputDebugStringW(PRODUCT_NAME L": preparing bookmark search failed. ");
            OutputDebugStringA(failure.what());
        }
    }
    if (form->findIndex.text.empty()) {
        form->findIndex = BuildFindIndex(form->original);
    }
    return &form->findIndex.text;
}

/// Indexes titles and addresses in tree order and records the text range belonging to each item.
void BookmarksForm::FindIndex::Append(const BookmarkChildren& children, unsigned int parent) {
    BookmarkChildren::const_iterator found = children.find(parent);
    if (found == children.end()) {
        return;
    }
    for (const Bookmark* item : found->second) {
        DWORD start = static_cast<DWORD>(text.size()) - 1;
        text += item->title;
        if (!item->url.empty()) {
            text += L"\r\n";
            text += item->url;
        }
        text += L"\r\n";
        DWORD end = static_cast<DWORD>(text.size()) - 1;
        items.push_back(FindItem{ item->id, start, end });
        if (item->folder) {
            Append(children, item->id);
        }
    }
}

/// Maps a search position to a tree item and reveals it after staging pending edits.
void BookmarksForm::SelectFindItem(DWORD position) {
    if (editJob || populating) {
        return;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM node = nullptr;
    for (const FindItem& item : findIndex.items) {
        if (position <= item.end) {
            node = FindTreeItem(tree, item.id, TreeLookup::Reveal);
            break;
        }
    }
    if (node && StageEdits()) {
        TreeView_EnsureVisible(tree, node);
        selection->SelectNode(node, false, false);
        SelectionChanged();
    }
}

/// Translates text selection requests from the Find dialog into bookmark tree selections.
LRESULT CALLBACK BookmarksForm::FindTargetProc(HWND target, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    BookmarksForm* form = reinterpret_cast<BookmarksForm*>(reference);
    if (message == WM_GETTEXTLENGTH) {
        return 1;
    } else if (message == EM_GETSEL) {
        unsigned int selected = form->SelectedId();
        for (const FindItem& item : form->findIndex.items) {
            if (item.id == selected) {
                if (wParam) {
                    *reinterpret_cast<DWORD*>(wParam) = item.start;
                }
                if (lParam) {
                    *reinterpret_cast<DWORD*>(lParam) = item.end;
                }
                return item.end > MAXWORD ? -1 : MAKELONG(item.start, item.end);
            }
        }
    } else if (message == EM_SETSEL) {
        form->SelectFindItem(static_cast<DWORD>(wParam));
        return 0;
    } else if (message == WM_SETFOCUS) {
        SetFocus(GetDlgItem(form->window, IDC_BOOKMARK_TREE));
        return 0;
    } else if (message == WM_NCDESTROY) {
        form->findTarget = nullptr;
        form->ResetFindIndex();
        RemoveWindowSubclass(target, FindTargetProc, subclass);
    }
    return DefSubclassProc(target, message, wParam, lParam);
}

/// Routes keyboard input through the modeless bookmarks dialog.
bool BookmarksForm::Translate(MSG& message) {
    if (!window || GetAncestor(message.hwnd, GA_ROOT) != window) {
        return false;
    }
    if (message.message == WM_KEYDOWN && message.wParam == VK_F5 && !destination) {
        if (GetKeyState(VK_SHIFT) >= 0
                && !(HIWORD(message.lParam) & KF_REPEAT)
                && !editJob
                && !dragging) {
            if (GetKeyState(VK_CONTROL) < 0) {
                RefreshSelected();
            } else {
                SendMessageW(window, WM_COMMAND, ID_NAV_RELOAD, 0);
            }
        }
        return true;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (message.message == WM_KEYDOWN && !destination) {
        if (message.wParam == VK_ESCAPE) {
            if (!(HIWORD(message.lParam) & KF_REPEAT)) {
                CancelAction();
            }
            return true;
        }
        if ((message.wParam == 'N' || message.wParam == 'I' || message.wParam == 'E')
                && GetKeyState(VK_CONTROL) < 0
                && GetKeyState(VK_MENU) >= 0) {
            if (!(HIWORD(message.lParam) & KF_REPEAT) && !editJob && !dragging) {
                bool folder = GetKeyState(VK_SHIFT) < 0;
                if (message.wParam == 'N') {
                    CreateItem(folder);
                } else if (message.wParam == 'I') {
                    BookmarkFileCommand(folder ? ID_BOOKMARK_IMPORT_FOLDER : IDC_BOOKMARK_IMPORT);
                } else {
                    BookmarkFileCommand(folder ? ID_BOOKMARK_EXPORT_FOLDER : ID_BOOKMARK_EXPORT);
                }
            }
            return true;
        }
        if (message.wParam == VK_F1) {
            SendMessageW(browserWindow, WM_COMMAND, ID_HELP_CONTENTS, 0);
            return true;
        }
    }
    if (editJob && message.hwnd == tree && message.message == WM_KEYDOWN) {
        return true;
    }
    HWND labelEdit = TreeView_GetEditControl(tree);
    if (labelEdit
            && message.message >= WM_KEYFIRST
            && message.message <= WM_KEYLAST
            && (message.hwnd == labelEdit || message.hwnd == tree)) {
        message.hwnd = labelEdit;
        if (message.message == WM_KEYDOWN) {
            switch (message.wParam) {
                case VK_RETURN:
                    ConfirmLabelEdit(tree);
                    return true;
                case VK_TAB:
                    return IsDialogMessageW(window, &message) != FALSE;
            }
        }
        return false;
    }
    if (message.message == WM_KEYDOWN) {
        if (!destination
                && message.wParam == VK_RETURN
                && (message.hwnd == tree || message.hwnd == GetDlgItem(window, IDC_BOOKMARK_URL))) {
            Open();
            return true;
        }
        if (message.hwnd == GetDlgItem(window, IDC_BOOKMARK_NAME) && message.wParam == VK_RETURN) {
            StageEdits();
            return true;
        }
        if (message.hwnd == tree && message.wParam == VK_F2) {
            Rename();
            return true;
        }
        if (message.hwnd == tree && message.wParam == VK_DELETE) {
            Remove();
            return true;
        }
    }
    return IsDialogMessageW(window, &message) != FALSE;
}

/// Starts editing a copy of the saved bookmarks and resets the search index.
void BookmarksForm::BeginEdit() {
    editedItem = 0;
    savePending = false;
    expansionChanged = false;
    original = std::make_shared<BookmarkManager>(*savedBookmarks);
    edited = *original;
    edited.BeginEdit();
    bookmarks = &edited;
    ResetFindIndex();
}

/// Resolves pending edits before closing the window or reloading the tree.
bool BookmarksForm::ConfirmChanges() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (TreeView_GetEditControl(tree)) {
        TreeView_EndEditLabelNow(tree, FALSE);
    }
    if (!savePending) {
        return true;
    }
    const wchar_t* prompt = T(TXT_DO_YOU_WANT_TO_SAVE_CHANGES_TO_BOOKMARKS);
    int result = MessageBoxW(window, prompt, T(TXT_MANAGE_BOOKMARKS), MB_YESNOCANCEL | MB_ICONWARNING);
    return result == IDNO || result == IDYES && Save();
}

/// Reads the file before replacing the current tree so a failed refresh preserves edits.
void BookmarksForm::Reload() {
    if (!editJob && !dragging && !destination && ConfirmChanges()) {
        StartEdit({}, 0, SelectedId(), true);
    }
}

/// Starts populating a hidden tree while the current tree remains visible.
/// Retains the selection only if the saved ID still refers to the same title and address.
bool BookmarksForm::PrepareReload() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    DWORD style = static_cast<DWORD>(GetWindowLongPtrW(tree, GWL_STYLE)) & ~WS_VISIBLE;
    DWORD extended = static_cast<DWORD>(GetWindowLongPtrW(tree, GWL_EXSTYLE));
    reloadTree = CreateWindowExW(extended, WC_TREEVIEWW, L"", style, 0, 0, 0, 0, window, nullptr, instance,
        nullptr);
    if (!reloadTree) {
        return false;
    }
    LRESULT currentFont = SendMessageW(tree, WM_GETFONT, 0, 0);
    SendMessageW(reloadTree, WM_SETFONT, currentFont, FALSE);
    TreeView_SetImageList(reloadTree, images, TVSIL_NORMAL);
    const Bookmark* previous = original->Find(editJob->selected);
    const Bookmark* current = editJob->edited.Find(editJob->selected);
    if (!previous || !current || current->title != previous->title || current->url != previous->url) {
        editJob->selected = 0;
    }
    BeginPopulation(editJob->selected);
    return TreeView_GetRoot(reloadTree) != nullptr;
}

/// Installs the populated tree and its selection handler before destroying the previous control.
bool BookmarksForm::ApplyReload() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    RECT bounds = {};
    GetWindowRect(tree, &bounds);
    MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&bounds), 2);
    std::unique_ptr<SiblingTreeView> replacement = std::make_unique<SiblingTreeView>();
    if (!replacement->Attach(reloadTree)
            || !SetWindowSubclass(reloadTree, TreeProc, 1, reinterpret_cast<DWORD_PTR>(this))
            || !SetWindowPos(reloadTree, tree, bounds.left, bounds.top, bounds.right - bounds.left,
                bounds.bottom - bounds.top, SWP_NOACTIVATE)) {
        return false;
    }
    StopRefresh();
    *savedBookmarks = std::move(editJob->edited);
    BeginEdit();
    treeChildren = edited.IndexChildren(&populatedFolders);
    SetWindowLongPtrW(tree, GWLP_ID, 0);
    SetWindowLongPtrW(reloadTree, GWLP_ID, IDC_BOOKMARK_TREE);
    selection = std::move(replacement);
    if (reloadFocus == tree) {
        reloadFocus = reloadTree;
    }
    reloadTree = nullptr;
    FitColumns(GetDlgItem(window, IDC_BOOKMARK_TREE));
    CompletePopulation();
    DestroyWindow(tree);
    PostMessageW(browserWindow, BOOKMARKS_CHANGED, 0, 0);
    return true;
}

/// Detects focus, mouse capture or a pointer over a field that a refresh would otherwise replace.
static bool BookmarkFieldInUse(HWND field) {
    if (GetFocus() == field || GetCapture() == field) {
        return true;
    }
    POINT point = {};
    return GetCursorPos(&point) && WindowFromPoint(point) == field;
}

/// Starts a separate worker for this snapshot of the selection.
BookmarksForm::RefreshJob::RefreshJob(HWND window, std::vector<Bookmark> selection)
        : items(std::move(selection)),
        worker(&RefreshJob::Run, this, window) {}

/// Stops the worker and closes its WebView before releasing the selection.
BookmarksForm::RefreshJob::~RefreshJob() {
    Advance(items.size());
    worker.join();
}

/// Prepares each address off the UI thread, then waits for the browser to finish or skip that item.
void BookmarksForm::RefreshJob::Run(HWND window) {
    HRESULT initialized = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(initialized)) {
        OutputDebugStringW(PRODUCT_NAME L": could not initialize WinRT for bookmark refresh.\n");
    }
    size_t index = position.load();
    while (index < items.size()) {
        target.clear();
        if (SUCCEEDED(initialized)) {
            try {
                target = BuildNavigationTarget(items[index].url);
            } catch (const std::exception& failure) {
                OutputDebugStringW(PRODUCT_NAME L": preparing bookmark address failed. ");
                OutputDebugStringA(failure.what());
            }
        }
        prepared.store(index);
        PostMessageW(window, BookmarkPreparedMessage, 0, 0);
        position.wait(index);
        index = position.load();
    }
    if (SUCCEEDED(initialized)) {
        RoUninitialize();
    }
}

/// Returns the original bookmark for the current browser request.
const Bookmark& BookmarksForm::RefreshJob::Current() const {
    return items[position.load()];
}

/// Releases the current browser on its owning thread before waking the worker.
void BookmarksForm::RefreshJob::Advance(size_t next) {
    if (request) {
        request->Close();
        request.Reset();
    }
    position.store(next);
    position.notify_one();
}

/// Starts the new selection immediately and transfers overlapping bookmarks to the latest job.
void BookmarksForm::RefreshSelected() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (!ConfirmLabelEdit(tree) || !StageEdits()) {
        return;
    }
    std::vector<Bookmark> items;
    for (HTREEITEM node : selection->SelectedNodes()) {
        const Bookmark* item = bookmarks->Find(ItemId(node));
        if (item && !item->url.empty()) {
            items.push_back(*item);
        }
    }
    if (items.empty()) {
        return;
    }
    bool first = refreshJobs.empty();
    if (first && !SetTimer(window, BookmarkRefreshTimer, 100, nullptr)) {
        Failure();
        return;
    }
    try {
        refreshJobs.emplace_front(window, std::move(items));
    } catch (const std::system_error& failure) {
        OutputDebugStringW(PRODUCT_NAME L": starting bookmark refresh failed. ");
        OutputDebugStringA(failure.what());
        if (first && !pendingFields) {
            KillTimer(window, BookmarkRefreshTimer);
        }
        Failure();
        return;
    }
    if (first) {
        refreshCount = 0;
        failedRefreshes = 0;
    }
    RefreshJob& job = refreshJobs.front();
    bool reassigned = false;
    for (const Bookmark& item : job.items) {
        if (refreshOwners.insert_or_assign(item.id, &job).second) {
            ++refreshCount;
        } else {
            reassigned = true;
        }
    }
    if (reassigned) {
        std::list<RefreshJob>::iterator selected = refreshJobs.begin();
        AdvanceJobs();
        refreshJobs.splice(refreshJobs.begin(), refreshJobs, selected);
    }
    ClearNotice();
    UpdateActions();
}

/// Stops all jobs, preserving error icons and deferred field updates when the user cancels.
void BookmarksForm::StopRefresh(bool reset) {
    refreshOwners.clear();
    refreshJobs.clear();
    refreshCount = 0;
    if (reset) {
        refreshErrors.clear();
        pendingFields = false;
    }
    if (!pendingFields) {
        KillTimer(window, BookmarkRefreshTimer);
    }
    if (!reset) {
        UpdateActions();
        ShowNotice(T(TXT_CANCELED));
    }
}

/// Cancels an inline edit, drag or field change before allowing Escape to stop a background refresh.
void BookmarksForm::CancelAction() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (TreeView_GetEditControl(tree)) {
        TreeView_EndEditLabelNow(tree, TRUE);
    } else if (dragging) {
        EndDrag(false);
    } else if (!editJob
        && editedItem
        && (GetControlText(GetDlgItem(window, IDC_BOOKMARK_NAME)) != displayedName
            || GetControlText(GetDlgItem(window, IDC_BOOKMARK_URL)) != displayedAddress)) {
        savePending = false;
        SelectionChanged();
    } else if (!refreshJobs.empty()) {
        StopRefresh(false);
    }
}

/// Expands the path to the bookmark identified by the status message and selects it in the tree.
void BookmarksForm::RevealBookmark(unsigned int id) {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (editJob || populating || !ConfirmLabelEdit(tree) || !StageEdits()) {
        return;
    }
    HTREEITEM node = FindTreeItem(tree, id, TreeLookup::Reveal);
    if (node) {
        selection->SelectNode(node, false, false);
        TreeView_EnsureVisible(tree, node);
        SelectionChanged();
        SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(tree), TRUE);
    }
}

/// Removes deleted bookmarks from all active selections and from the set of error markers.
void BookmarksForm::DiscardRefreshes() {
    if (refreshJobs.empty() && refreshErrors.empty()) {
        return;
    }
    std::unordered_map<unsigned int, RefreshJob*> remaining;
    std::unordered_set<unsigned int> errors;
    for (const Bookmark& item : bookmarks->Items()) {
        std::unordered_map<unsigned int, RefreshJob*>::iterator owner = refreshOwners.find(item.id);
        if (owner != refreshOwners.end()) {
            remaining.insert(*owner);
        }
        if (refreshErrors.contains(item.id)) {
            errors.insert(item.id);
        }
    }
    refreshErrors.swap(errors);
    refreshCount -= refreshOwners.size() - remaining.size();
    refreshOwners.swap(remaining);
    AdvanceJobs();
}

/// Skips completed, deleted and reassigned bookmarks without disturbing other active browsers.
void BookmarksForm::AdvanceJobs() {
    for (std::list<RefreshJob>::iterator job = refreshJobs.begin(); job != refreshJobs.end();) {
        size_t next = job->position.load();
        while (next < job->items.size()) {
            unsigned int id = job->items[next].id;
            std::unordered_map<unsigned int, RefreshJob*>::iterator owner = refreshOwners.find(id);
            if (owner != refreshOwners.end() && owner->second == &*job) {
                break;
            }
            ++next;
        }
        if (next == job->items.size()) {
            job = refreshJobs.erase(job);
        } else if (next != job->position.load()) {
            job->Advance(next);
            refreshJobs.splice(refreshJobs.begin(), refreshJobs, job++);
        } else {
            ++job;
        }
    }
}

/// Drives each independent WebView on the owning UI thread and retries deferred field updates.
void BookmarksForm::AdvanceRefresh() {
    if (editJob || dragging || populating || !IsWindowEnabled(window)) {
        return;
    }
    if (pendingFields) {
        UpdateRefreshFields();
        if (refreshJobs.empty() && pendingFields && !refreshCount) {
            return;
        }
    }
    size_t pending = refreshOwners.size();
    bool started = false;
    for (RefreshJob& job : refreshJobs) {
        if (job.request) {
            if (job.request->Ready()) {
                Bookmark result;
                FinishRefresh(job.Current(), job.request->Read(result) ? &result : nullptr);
            }
        } else if (job.prepared.load() == job.position.load()) {
            started = true;
            job.request = Microsoft::WRL::Make<BookmarkRequest>();
            ICoreWebView2Environment* environment = BrowserFrame::SharedEnvironment(browserWindow);
            if (!job.request || !job.request->Start(window, environment, job.target)) {
                FinishRefresh(job.Current(), nullptr);
            }
        }
    }
    if (refreshOwners.size() != pending) {
        AdvanceJobs();
    } else if (!started && !refreshJobs.empty()) {
        return;
    }
    if (refreshJobs.empty() && !pendingFields) {
        KillTimer(window, BookmarkRefreshTimer);
    }
    UpdateActions();
    if (refreshJobs.empty()) {
        refreshCount = 0;
    }
}

/// Applies a result or marks the unchanged address as failed before releasing its job's claim.
void BookmarksForm::FinishRefresh(const Bookmark& previous, const Bookmark* result) {
    if (result) {
        ApplyRefresh(previous, *result);
    } else {
        ++failedRefreshes;
        const Bookmark* item = bookmarks->Find(previous.id);
        HWND field = GetDlgItem(window, IDC_BOOKMARK_URL);
        if (item
                && item->url == previous.url
                && (editedItem != item->id || GetControlText(field) == displayedAddress)) {
            refreshErrors.insert(item->id);
            HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
            HTREEITEM node = FindTreeItem(tree, item->id);
            if (node) {
                SetBookmarkTreeIcon(tree, node, BookmarkRefreshError);
            }
        }
    }
    refreshOwners.erase(previous.id);
}

/// Applies the fetched title and address only where the corresponding values have not been edited.
void BookmarksForm::ApplyRefresh(const Bookmark& previous, const Bookmark& result) {
    const Bookmark* item = bookmarks->Find(previous.id);
    if (!item || item->folder) {
        return;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM node = FindTreeItem(tree, item->id);
    bool current = editedItem == item->id;
    HWND nameField = GetDlgItem(window, IDC_BOOKMARK_NAME);
    HWND addressField = GetDlgItem(window, IDC_BOOKMARK_URL);
    if (item->title == previous.title
            && result.title != item->title
            && HasBookmarkName(result.title)
            && (!current || GetControlText(nameField) == displayedName)
            && (!TreeView_GetEditControl(tree) || TreeView_GetSelection(tree) != node)
            && bookmarks->Rename(item->id, result.title)) {
        SendMessageW(window, bookmarkLabelMessage, item->id, 0);
    }
    bool cleared = refreshErrors.erase(item->id) != 0;
    PageContent content = item->content;
    if (item->url == previous.url
            && (!current || GetControlText(addressField) == displayedAddress)
            && bookmarks->SetAddress(item->id, result.url, result.content, true)) {
        if (item->url != previous.url || item->content != content) {
            treeChildren = bookmarks->IndexChildren(&populatedFolders);
        }
        UpdateBookmarkIcon(tree, node, *item);
    } else if (cleared && node) {
        SetBookmarkTreeIcon(tree, node, item->Icon(populatedFolders));
    }
    if (current) {
        UpdateRefreshFields();
    }
}

/// Updates an untouched field and returns true only when the update should be retried later.
static bool RefreshBookmarkField(HWND field, std::wstring& displayed, const std::wstring& value) {
    if (displayed == value || GetControlText(field) != displayed) {
        return false;
    }
    if (BookmarkFieldInUse(field)) {
        return true;
    }
    displayed = value;
    SetWindowTextW(field, displayed.c_str());
    return false;
}

/// Refreshes the selected bookmark's fields and remembers whether either update must wait.
void BookmarksForm::UpdateRefreshFields() {
    pendingFields = false;
    const Bookmark* item = editedItem ? bookmarks->Find(editedItem) : nullptr;
    if (item) {
        HWND name = GetDlgItem(window, IDC_BOOKMARK_NAME);
        HWND address = GetDlgItem(window, IDC_BOOKMARK_URL);
        pendingFields = RefreshBookmarkField(name, displayedName, item->title);
        pendingFields |= RefreshBookmarkField(address, displayedAddress, item->url);
    }
}

/// Validates and stages the selected bookmark's name and URL.
bool BookmarksForm::StageEdits() {
    if (destination || populating || editJob || !editedItem) {
        return true;
    }
    const Bookmark* item = bookmarks->Find(editedItem);
    if (!item) {
        return true;
    }
    HWND nameField = GetDlgItem(window, IDC_BOOKMARK_NAME);
    HWND addressField = GetDlgItem(window, IDC_BOOKMARK_URL);
    std::wstring name = GetControlText(nameField);
    bool rename = name != displayedName;
    if (rename && item->folder && !HasBookmarkName(name)) {
        MessageBoxW(window, T(TXT_ENTER_A_NAME_FOR_THE_ITEM), PRODUCT_NAME, MB_OK | MB_ICONWARNING);
        SetFocus(nameField);
        SendMessageW(nameField, EM_SETSEL, 0, -1);
        return false;
    }
    std::wstring address = GetControlText(addressField);
    bool changeAddress = !item->folder && address != displayedAddress;
    if (changeAddress) {
        if (!bookmarks->SetAddress(editedItem, address)) {
            Failure();
            return false;
        }
        displayedAddress = address;
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        treeChildren = bookmarks->IndexChildren(&populatedFolders);
        UpdateBookmarkIcon(tree, FindTreeItem(tree, editedItem), *item);
    }
    if (rename) {
        if (!bookmarks->Rename(editedItem, name)) {
            Failure();
            SetFocus(nameField);
            SendMessageW(nameField, EM_SETSEL, 0, -1);
            return false;
        }
        displayedName = name;
        SendMessageW(window, bookmarkLabelMessage, editedItem, 0);
    }
    if (rename || changeAddress) {
        UpdateActions();
    }
    return true;
}

/// Commits an active tree label edit before the next operation.
bool BookmarksForm::ConfirmLabelEdit(HWND tree) {
    HWND edit = TreeView_GetEditControl(tree);
    if (!edit) {
        return true;
    }
    if (!HasBookmarkName(GetControlText(edit))) {
        return false;
    }
    labelEditRejected = false;
    return TreeView_EndEditLabelNow(tree, FALSE) && !labelEditRejected;
}

/// Saves the staged bookmark changes and updates the saved snapshot.
bool BookmarksForm::Save() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (!ConfirmLabelEdit(tree) || !StageEdits()) {
        return false;
    }
    if (!savedBookmarks->Apply(*original, edited)) {
        MessageBoxW(window, T(TXT_THE_BOOKMARK_COULD_NOT_BE_SAVED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    PostMessageW(browserWindow, BOOKMARKS_CHANGED, 0, 0);
    original = std::make_shared<BookmarkManager>(edited);
    ResetFindIndex();
    savePending = false;
    expansionChanged = false;
    SelectionChanged();
    if (refreshJobs.empty()) {
        ShowNotice(T(TXT_BOOKMARKS_SAVED));
    }
    return true;
}

/// Displays a timed notice until it expires or the next bookmark starts refreshing.
void BookmarksForm::ShowNotice(const std::wstring& message) {
    noticeExpires = GetTickCount64() + StatusNoticeDuration;
    if (!SetTimer(window, BookmarkNoticeTimer, StatusNoticeDuration, nullptr)) {
        OutputDebugStringW(PRODUCT_NAME L": could not schedule bookmark status expiry.\n");
    }
    if (refreshJobs.empty()) {
        noticeItem = 0;
    } else {
        noticeItem = refreshJobs.front().Current().id;
    }
    SetStatusLink(status, message);
    SendMessageW(status, SB_SETTIPTEXTW, StatusMessagePart, reinterpret_cast<LPARAM>(message.c_str()));
}

/// Cancels the expiry timer and releases the status field for subsequent progress messages.
void BookmarksForm::ClearNotice() {
    if (noticeExpires) {
        KillTimer(window, BookmarkNoticeTimer);
        noticeExpires = 0;
        noticeItem = 0;
    }
}

/// Enables commands according to the current selection and edit state.
void BookmarksForm::UpdateActions(HWND changed) {
    if (window && !destination && !editJob) {
        EnableWindow(GetDlgItem(window, IDC_BOOKMARK_STOP), !refreshJobs.empty());
        HWND field = GetDlgItem(window, IDC_BOOKMARK_URL);
        if (changed == field && editedItem) {
            bool address = GetWindowTextLengthW(field) != 0;
            EnableWindow(GetDlgItem(window, IDC_BOOKMARK_OPEN), address);
            EnableWindow(GetDlgItem(window, IDC_BOOKMARK_REFRESH), address);
            if (refreshErrors.contains(editedItem) && GetControlText(field) != displayedAddress) {
                refreshErrors.erase(editedItem);
                HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
                const Bookmark* item = bookmarks->Find(editedItem);
                if (item) {
                    SetBookmarkTreeIcon(tree, SelectedItem(), item->Icon(populatedFolders));
                }
            }
        }
        if (!savePending) {
            const std::wstring& displayed = changed == field ? displayedAddress : displayedName;
            savePending = edited.Revision() != original->Revision()
                || changed && GetControlText(changed) != displayed;
            EnableWindow(GetDlgItem(window, IDC_BOOKMARK_SAVE), savePending);
        }
        std::wstring message;
        const wchar_t* tip = L"";
        if (!refreshJobs.empty()) {
            if (noticeItem == refreshJobs.front().Current().id && noticeExpires > GetTickCount64()) {
                return;
            }
            const RefreshJob& job = refreshJobs.front();
            const std::wstring& address = job.request ? job.request->Address() : job.Current().url;
            size_t current = refreshCount - refreshOwners.size() + refreshJobs.size();
            wchar_t progress[80] = {};
            swprintf_s(progress, T(TXT_BOOKMARK_REFRESH_PROGRESS), current, refreshCount);
            message = std::wstring(progress) + L"   " + address;
            tip = address.c_str();
        } else if (refreshCount) {
            wchar_t result[128] = {};
            swprintf_s(result, T(TXT_BOOKMARK_REFRESH_RESULT), refreshCount, refreshCount - failedRefreshes,
                failedRefreshes);
            message = std::wstring(T(TXT_NAVIGATION_COMPLETE)) + L"   " + result;
            ShowNotice(message);
            return;
        } else if (editedItem && IsWindowEnabled(field)) {
            std::wstring address = GetControlText(field);
            const Bookmark* duplicate = bookmarks->FindDuplicate(editedItem, address);
            if (duplicate) {
                const Bookmark* folder = bookmarks->Find(duplicate->parent);
                message = T(TXT_THIS_ADDRESS_IS_ALREADY_BOOKMARKED);
                message += L"  ";
                message += folder ? folder->title : T(TXT_BOOKMARKS);
                message += L" › " + duplicate->title;
            }
        }
        if (message.empty() && noticeExpires > GetTickCount64()) {
            return;
        }
        ClearNotice();
        SetStatusLink(status, message);
        SendMessageW(status, SB_SETTIPTEXTW, StatusMessagePart, reinterpret_cast<LPARAM>(tip));
    }
}

/// Applies the current system fonts to the bookmarks manager.
void BookmarksForm::SetFonts() {
    HFONT replacement = CreateSystemDialogFont(window);
    if (replacement) {
        SendMessageW(window, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), FALSE);
        for (HWND control = ::GetWindow(window, GW_CHILD);
                control;
                control = ::GetWindow(control, GW_HWNDNEXT)) {
            if (control != status) {
                SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
            }
        }
        if (font) {
            DeleteObject(font);
        }
        font = replacement;
    }
    UpdateImages();
    if (destination) {
        LayoutDialogButtons(window, IDD_BOOKMARK_DESTINATION, IDC_BOOKMARK_TREE);
    } else if (columnHeader) {
        MeasureColumns();
        Layout();
    }
}

/// Updates the status bar of the bookmarks manager.
void BookmarksForm::UpdateStatus() const {
    if (status && !IsIconic(window)) {
        UpdateStatusIndicators(status);
    }
}

/// Displays local time using the date and time formats of the selected interface language.
static std::wstring BookmarkDateTime(INT64 stamp) {
    FILETIME time = {};
    memcpy(&time, &stamp, sizeof(time));
    SYSTEMTIME utc = {};
    SYSTEMTIME local = {};
    if (!stamp
            || !FileTimeToSystemTime(&time, &utc)
            || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
        return {};
    }
    return FormatLocalDateTime(local);
}

/// Creates a native header for the manager without changing the destination picker.
bool BookmarksForm::CreateColumns(HWND tree) {
    columnHeader = CreateWindowExW(0, WC_HEADERW, L"", WS_CHILD | WS_VISIBLE | HDS_FULLDRAG,
        0, 0, 0, 0, window, nullptr, instance, nullptr);
    if (!columnHeader) {
        return false;
    }
    WPARAM treeFont = SendMessageW(tree, WM_GETFONT, 0, 0);
    SendMessageW(columnHeader, WM_SETFONT, treeFont, FALSE);
    for (int index = 0; index < ARRAYSIZE(BookmarkColumns); ++index) {
        HDITEMW column = {};
        column.mask = HDI_FORMAT | HDI_TEXT;
        column.fmt = index == 1 ? HDF_STRING | HDF_RIGHT : HDF_STRING | HDF_LEFT;
        if (index == ARRAYSIZE(BookmarkColumns) - 1) {
            column.fmt |= HDF_FIXEDWIDTH;
        }
        column.pszText = const_cast<PWSTR>(T(BookmarkColumns[index]));
        if (Header_InsertItem(columnHeader, index, &column) < 0) {
            return false;
        }
    }
    return true;
}

/// Measures the header labels and a full local timestamp in the current dialog font.
void BookmarksForm::MeasureColumns() {
    HDC dc = GetDC(columnHeader);
    if (!dc) {
        return;
    }
    HFONT current = reinterpret_cast<HFONT>(SendMessageW(columnHeader, WM_GETFONT, 0, 0));
    HGDIOBJ previous = SelectObject(dc, current);
    TEXTMETRICW metrics = {};
    GetTextMetricsW(dc, &metrics);
    columnInset = Header_GetBitmapMargin(columnHeader);
    SYSTEMTIME example = { 2000, 12, 0, 31, 22, 59, 59 };
    std::wstring sample = FormatLocalDateTime(example);
    SIZE date = {};
    GetTextExtentPoint32W(dc, sample.c_str(), static_cast<int>(sample.size()), &date);
    for (int index = 0; index < ARRAYSIZE(BookmarkColumns); ++index) {
        const wchar_t* caption = T(BookmarkColumns[index]);
        SIZE size = {};
        GetTextExtentPoint32W(dc, caption, lstrlenW(caption), &size);
        if (index >= 2) {
            size.cx = std::max(size.cx, date.cx + 2 * metrics.tmAveCharWidth);
        }
        preferredWidths[index] = size.cx + 2 * columnInset + metrics.tmAveCharWidth;
    }
    minimumColumnsWidth = std::accumulate(std::begin(preferredWidths), std::end(preferredWidths), 0);
    SelectObject(dc, previous);
    ReleaseDC(columnHeader, dc);
}

/// Keeps the header aligned with the tree client area when a vertical scrollbar appears.
void BookmarksForm::FitColumns(HWND tree) {
    RECT client = {};
    GetClientRect(tree, &client);
    int details = std::accumulate(preferredWidths + 1, std::end(preferredWidths), 0);
    if (client.right <= 0 || !details) {
        return;
    }
    int nameWidth = preferredWidths[0] + 2 * TreeView_GetIndent(tree);
    int available = client.right - std::min<int>(client.right / 3, nameWidth);
    columnWidths[0] = client.right;
    for (int index = 1; index < ARRAYSIZE(BookmarkColumns); ++index) {
        columnWidths[index] = MulDiv(preferredWidths[index], std::min(details, available), details);
        columnWidths[0] -= columnWidths[index];
    }
    sizingColumns = true;
    for (int index = 0; index < ARRAYSIZE(BookmarkColumns); ++index) {
        HDITEMW column = {};
        column.mask = HDI_WIDTH;
        column.cxy = columnWidths[index];
        Header_SetItem(columnHeader, index, &column);
    }
    sizingColumns = false;
    InvalidateRect(tree, nullptr, FALSE);
}

/// Resizes the column on the other side of a dragged divider to keep the row width constant.
bool BookmarksForm::ResizeColumn(const NMHEADERW& change) {
    int index = change.iItem;
    if (sizingColumns
            || index < 0
            || index >= ARRAYSIZE(BookmarkColumns) - 1
            || !change.pitem
            || !(change.pitem->mask & HDI_WIDTH)) {
        return false;
    }
    int width = change.pitem->cxy;
    int next = columnWidths[index] + columnWidths[index + 1] - width;
    if (change.hdr.code == HDN_ITEMCHANGINGW) {
        int minimum = index == 0 ? preferredWidths[0] : 4 * columnInset;
        return width < minimum || next < 4 * columnInset;
    }
    columnWidths[index] = width;
    columnWidths[index + 1] = next;
    for (int detail = 1; detail < ARRAYSIZE(BookmarkColumns); ++detail) {
        preferredWidths[detail] = columnWidths[detail];
    }
    HDITEMW column = {};
    column.mask = HDI_WIDTH;
    column.cxy = next;
    sizingColumns = true;
    Header_SetItem(columnHeader, index + 1, &column);
    sizingColumns = false;
    InvalidateRect(GetDlgItem(window, IDC_BOOKMARK_TREE), nullptr, FALSE);
    return false;
}

/// Uses the loaded sibling index for painting, except while a replacement tree is being populated.
const Bookmark* BookmarksForm::RowBookmark(HWND tree, HTREEITEM node, unsigned int id) const {
    if (!id) {
        return nullptr;
    }
    if (populating) {
        return bookmarks->Find(id);
    }
    unsigned int parent = ItemId(TreeView_GetParent(tree, node));
    BookmarkChildren::const_iterator children = treeChildren.find(parent);
    if (children != treeChildren.end()) {
        for (const Bookmark* item : children->second) {
            if (item->id == id) {
                return item;
            }
        }
    }
    return nullptr;
}

/// Paints bookmark details on the same baseline as the native tree label and selection.
LRESULT BookmarksForm::DrawTreeRow(NMTVCUSTOMDRAW& draw) const {
    LRESULT result = selection->CustomDraw(draw);
    if (draw.nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        return result | CDRF_NOTIFYPOSTPAINT;
    }
    if (draw.nmcd.dwDrawStage != CDDS_ITEMPOSTPAINT || !columnWidths[0]) {
        return result;
    }
    HWND tree = draw.nmcd.hdr.hwndFrom;
    HTREEITEM node = reinterpret_cast<HTREEITEM>(draw.nmcd.dwItemSpec);
    RECT label = {};
    if (!TreeView_GetItemRect(tree, node, &label, TRUE)) {
        return result;
    }
    const Bookmark* item = RowBookmark(tree, node, static_cast<unsigned int>(draw.nmcd.lItemlParam));
    if (!item && (label.right <= columnWidths[0] || label.left + 2 * columnInset >= columnWidths[0])) {
        return result;
    }
    if (item && label.left + 2 * columnInset >= columnWidths[0]) {
        label.left = columnWidths[0] - preferredWidths[0];
    }
    bool selected = selection->IsSelected(node);
    HWND focus = GetFocus();
    bool active = node == dropTarget || selected && (focus == tree || IsChild(tree, focus));
    int background = COLOR_WINDOW;
    if (active) {
        background = COLOR_HIGHLIGHT;
    } else if (selected) {
        background = COLOR_BTNFACE;
    }
    HDC dc = draw.nmcd.hdc;
    int saved = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    RECT row = label;
    row.left = columnWidths[0];
    row.right = std::accumulate(std::begin(columnWidths), std::end(columnWidths), 0);
    if (label.right > columnWidths[0]) {
        row.left = label.left;
    }
    FillRect(dc, &row, GetSysColorBrush(background));
    constexpr UINT format = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    if (label.right > columnWidths[0]) {
        label.left += GetUiSystemMetric(SM_CXEDGE, GetSystemDialogDpi(tree));
        label.right = columnWidths[0] - columnInset;
        const wchar_t* title = item ? item->Label() : T(TXT_BOOKMARKS);
        DrawTextW(dc, title, -1, &label, format);
    }
    if (item) {
        std::wstring values[ARRAYSIZE(BookmarkColumns) - 1];
        if (!item->folder && !item->url.empty()) {
            values[0] = std::to_wstring(item->visits);
            values[1] = BookmarkDateTime(item->lastVisitTime);
        }
        values[2] = BookmarkDateTime(item->added);
        values[3] = BookmarkDateTime(item->updated);
        int left = columnWidths[0];
        for (int index = 1; index < ARRAYSIZE(BookmarkColumns); ++index) {
            int right = left + columnWidths[index];
            RECT field = { left + columnInset, row.top, right - columnInset, row.bottom };
            UINT alignment = index == 1 ? DT_RIGHT : DT_LEFT;
            DrawTextW(dc, values[index - 1].c_str(), -1, &field, format | alignment);
            left += columnWidths[index];
        }
    }
    RestoreDC(dc, saved);
    return result;
}

/// Sizes the bookmark tree, editing fields and action buttons.
void BookmarksForm::Layout() {
    if (!window || destination || !status || !columnHeader || IsIconic(window)) {
        return;
    }
    RECT client = {};
    GetClientRect(window, &client);
    RECT units = { 8, 4, 80, 13 };
    MapDialogRect(window, &units);
    SIZE actionSize = { units.right, units.bottom };
    for (int id : BookmarkActions) {
        SIZE size = DialogButtonSize(GetDlgItem(window, id), IDD_BOOKMARKS);
        actionSize.cx = std::max(actionSize.cx, size.cx);
        actionSize.cy = std::max(actionSize.cy, size.cy);
    }
    RECT commandUnits = { 4, 8, 43, 13 };
    MapDialogRect(window, &commandUnits);
    SIZE commandSize = { commandUnits.right, commandUnits.bottom };
    for (int id : BookmarkCommands) {
        SIZE size = DialogButtonSize(GetDlgItem(window, id), IDD_BOOKMARKS);
        commandSize.cx = std::max(commandSize.cx, size.cx);
        commandSize.cy = std::max(commandSize.cy, size.cy);
    }
    RECT statusBounds = {};
    SendMessageW(status, WM_SIZE, 0, 0);
    LayoutStatusIndicators(status, false);
    GetWindowRect(status, &statusBounds);
    int statusHeight = statusBounds.bottom - statusBounds.top;
    int footerBottom = client.bottom - statusHeight - commandUnits.top;
    int commandTop = footerBottom - commandSize.cy;
    int commandLeft = client.right - units.left;
    constexpr int commandCount = ARRAYSIZE(BookmarkCommands);
    for (int index = commandCount - 1; index >= 0; --index) {
        commandLeft -= commandSize.cx;
        HWND button = GetDlgItem(window, BookmarkCommands[index]);
        SetWindowPos(button, nullptr, commandLeft, commandTop, commandSize.cx, commandSize.cy,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        commandLeft -= commandUnits.left;
    }
    AlignControlBaseline(GetDlgItem(window, IDCANCEL), GetDlgItem(window, IDC_BOOKMARK_SAVE));
    RECT labelUnits = { 0, 0, 44, 10 };
    MapDialogRect(window, &labelUnits);
    for (int id : BookmarkLabels) {
        HWND label = GetDlgItem(window, id);
        HDC dc = GetDC(label);
        if (dc) {
            HFONT labelFont = reinterpret_cast<HFONT>(SendMessageW(label, WM_GETFONT, 0, 0));
            HGDIOBJ previous = SelectObject(dc, labelFont);
            std::wstring caption = GetControlText(label);
            RECT extent = {};
            DrawTextW(dc, caption.c_str(), -1, &extent, DT_CALCRECT | DT_SINGLELINE);
            labelUnits.right = std::max(labelUnits.right, extent.right);
            labelUnits.bottom = std::max(labelUnits.bottom, extent.bottom);
            SelectObject(dc, previous);
            ReleaseDC(label, dc);
        }
    }
    int fieldLeft = units.left + labelUnits.right + units.left;
    int fieldTop = commandTop;
    for (int index = ARRAYSIZE(BookmarkFields) - 1; index >= 0; --index) {
        HWND field = GetDlgItem(window, BookmarkFields[index]);
        HWND label = GetDlgItem(window, BookmarkLabels[index]);
        UpdateEditMetrics(field);
        RECT bounds = ControlRect(field, window);
        int height = bounds.bottom - bounds.top;
        fieldTop -= units.top + height;
        PlaceControl(label, units.left, fieldTop, labelUnits.right, labelUnits.bottom);
        PlaceControl(field, fieldLeft, fieldTop, client.right - units.left - fieldLeft, height);
        AlignControlBaseline(label, field);
    }
    int actionLeft = client.right - units.left - actionSize.cx;
    int actionTop = commandUnits.top;
    for (int id : BookmarkActions) {
        PlaceControl(GetDlgItem(window, id), actionLeft, actionTop, actionSize.cx, actionSize.cy);
        actionTop += actionSize.cy + units.top;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    int width = actionLeft - 2 * units.left;
    RECT bounds = { units.left, commandUnits.top, units.left + width, fieldTop - units.top };
    WINDOWPOS position = {};
    HDLAYOUT layout = { &bounds, &position };
    Header_Layout(columnHeader, &layout);
    PlaceControl(tree, bounds.left, bounds.top, width, bounds.bottom - bounds.top);
    POINT origin = {};
    MapWindowPoints(tree, window, &origin, 1);
    int border = origin.x - bounds.left;
    PlaceControl(columnHeader, origin.x, position.y, width - 2 * border, position.cy);
    FitColumns(tree);
    RECT minimum = { 0, 0, 380, 258 };
    MapDialogRect(window, &minimum);
    minimum.right += actionSize.cx - units.right;
    int scrollbar = GetUiSystemMetric(SM_CXVSCROLL, GetSystemDialogDpi(tree));
    int treeWidth = minimumColumnsWidth + 2 * TreeView_GetIndent(tree) + 2 * border + scrollbar;
    minimum.right = std::max(minimum.right, client.right - width + treeWidth);
    int commandsWidth = commandCount * commandSize.cx + (commandCount - 1) * commandUnits.left;
    minimum.right = std::max(minimum.right, commandsWidth + 2 * units.left);
    RECT outer = {};
    GetWindowRect(window, &outer);
    minimumWidth = minimum.right + outer.right - outer.left - client.right;
    int contentHeight = std::max(minimum.bottom + statusHeight, actionTop + client.bottom - fieldTop);
    minimumHeight = contentHeight + position.cy + outer.bottom - outer.top - client.bottom;
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_NOCHILDREN);
}

/// Refreshes the bookmarks controls for the selected interface language.
void BookmarksForm::RefreshLanguage() {
    if (!window || destination) {
        return;
    }
    if (!ReplaceWindowMenu(window, CreateBookmarksMenu())) {
        Failure();
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    TVITEMW root = {};
    root.mask = TVIF_TEXT;
    root.hItem = TreeView_GetRoot(tree);
    root.pszText = const_cast<PWSTR>(T(TXT_BOOKMARKS));
    TreeView_SetItem(tree, &root);
    if (reloadTree) {
        root.hItem = TreeView_GetRoot(reloadTree);
        TreeView_SetItem(reloadTree, &root);
    }
    for (int index = 0; index < ARRAYSIZE(BookmarkColumns); ++index) {
        HDITEMW column = {};
        column.mask = HDI_TEXT;
        column.pszText = const_cast<PWSTR>(T(BookmarkColumns[index]));
        Header_SetItem(columnHeader, index, &column);
    }
    MeasureColumns();
    std::wstring title = FormatWindowTitle(TXT_MANAGE_BOOKMARKS);
    SetWindowTextW(window, title.c_str());
    SetDlgItemTextW(window, IDC_BOOKMARK_OPEN, T(TXT_OPEN));
    SetDlgItemTextW(window, IDC_BOOKMARK_REFRESH, T(TXT_BOOKMARK_REFRESH));
    SetDlgItemTextW(window, IDC_BOOKMARK_STOP, T(TXT_BOOKMARK_STOP));
    SetDlgItemTextW(window, IDC_BOOKMARK_NEW, T(TXT_NEW_BOOKMARK));
    SetDlgItemTextW(window, IDC_BOOKMARK_NEWFOLDER, T(TXT_NEW_FOLDER));
    SetDlgItemTextW(window, IDC_BOOKMARK_RENAME, T(TXT_RENAME));
    SetDlgItemTextW(window, IDC_BOOKMARK_MOVE, T(TXT_MOVE));
    SetDlgItemTextW(window, IDC_BOOKMARK_DELETE, T(TXT_BOOKMARK_DELETE));
    SetDlgItemTextW(window, IDC_BOOKMARK_IMPORT, T(TXT_IMPORT));
    SetDlgItemTextW(window, IDC_BOOKMARK_DEDUPLICATE, T(TXT_BOOKMARK_DEDUPLICATE));
    std::wstring name = T(TXT_NAME);
    std::erase(name, L'&');
    SetDlgItemTextW(window, IDC_BOOKMARK_NAME_LABEL, name.c_str());
    SetDlgItemTextW(window, IDC_BOOKMARK_URL_LABEL, L"URL:");
    SetDlgItemTextW(window, IDC_BOOKMARK_SAVE, T(TXT_SAVE));
    SetDlgItemTextW(window, IDCANCEL, T(TXT_CLOSE));
    UpdateActions();
    Layout();
}

/// Opens the requested native dialog for a bookmark operation.
INT_PTR BookmarksForm::ShowDialog(HWND owner, UINT resource) {
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, resource, owner);
    if (!definition) {
        Failure();
        return IDCANCEL;
    }
    INT_PTR result = DialogBoxIndirectParamW(instance, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (result == -1) {
        Failure();
    }
    return result;
}

/// Explains that the bookmark operation could not be completed.
void BookmarksForm::Failure() const {
    MessageBoxW(window, T(TXT_THE_BOOKMARK_OPERATION_COULD_NOT_BE_COMPLETED_CHECK), PRODUCT_NAME,
        MB_OK | MB_ICONERROR);
}

/// Rebuilds the image list used for bookmark and folder icons.
void BookmarksForm::UpdateImages() {
    int windowIcon;
    if (destination) {
        windowIcon = APPLICATION_ICON_INDEX;
    } else {
        windowIcon = ManageBookmarksIconIndex;
    }
    ApplyInformationFormIcons(window, instance, windowIcon);
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    UINT dpi = GetSystemDialogDpi(window);
    int size = MulDiv(16, dpi, 96);
    HIMAGELIST replacement = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK,
        ARRAYSIZE(BookmarkIconIndices), 0);
    bool loaded = replacement != nullptr;
    for (int iconIndex : BookmarkIconIndices) {
        if (!loaded) {
            break;
        }
        HICON icon = LoadApplicationIcon(instance, iconIndex, size, size);
        loaded = icon && ImageList_AddIcon(replacement, icon) != -1;
    }
    if (loaded) {
        TreeView_SetImageList(tree, replacement, TVSIL_NORMAL);
        if (reloadTree) {
            TreeView_SetImageList(reloadTree, replacement, TVSIL_NORMAL);
        }
        if (images) {
            ImageList_Destroy(images);
        }
        images = replacement;
    } else {
        if (replacement) {
            ImageList_Destroy(replacement);
        }
        OutputDebugStringW(PRODUCT_NAME L": Cannot create favorites tree icons.\n");
    }
}

/// Initializes the bookmark tree, controls and saved state.
void BookmarksForm::Initialize() {
    if (!destination) {
        status = CreateListStatusBar(window, true);
        findTarget = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_READONLY,
            0, 0, 0, 0, window, nullptr, instance, nullptr);
        if (!status
                || !findTarget
                || !SetWindowSubclass(findTarget, FindTargetProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
            Failure();
            Close(false);
            return;
        }
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    SendMessageW(tree, TVM_SETEXTENDEDSTYLE, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
    if (!destination
        && (!CreateColumns(tree)
            || !selection->Attach(tree)
            || !SetWindowSubclass(tree, TreeProc, 1, reinterpret_cast<DWORD_PTR>(this)))) {
        Failure();
        Close(false);
        return;
    }
    UpdateImages();
    if (!destination) {
        LONG_PTR style = GetWindowLongPtrW(tree, GWL_STYLE);
        SetWindowLongPtrW(tree, GWL_STYLE, style | TVS_INFOTIP);
        if (edited.history) {
            edited.history->Attach(window);
        }
        edited.UpdateVisits();
        for (int id : BookmarkFields) {
            HWND field = GetDlgItem(window, id);
            UpdateEditMetrics(field);
            if (!InstallBrowserEditHandler(field)) {
                Failure();
                Close(false);
                return;
            }
        }
    }
    Populate(chosen);
    RefreshLanguage();
}

/// Records the folder's current expansion state.
void BookmarksForm::RecordExpansion(HWND tree, HTREEITEM node) {
    if (!destination && !populating && !editJob) {
        bool expanded = (TreeView_GetItemState(tree, node, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
        expansionChanged |= edited.SetExpanded(ItemId(node), expanded);
    }
}

/// Queues a folder's children for incremental tree insertion.
void BookmarksForm::QueueChildren(HWND tree, HTREEITEM parent, unsigned int id, bool expanded) {
    BookmarkChildren::const_iterator found = treeChildren.find(id);
    if (found == treeChildren.end()) {
        return;
    }
    if (expanded) {
        treeLevels.push_back(TreeLevel{ &found->second, parent, found->second.size() });
    } else {
        UpdateFolderIcon(tree, parent);
    }
}

/// Populates a folder on first expansion without inserting its children twice.
void BookmarksForm::LoadChildren(HWND tree, HTREEITEM parent) {
    if (destination || populating || editJob || TreeView_GetChild(tree, parent)) {
        return;
    }
    populating = true;
    QueueChildren(tree, parent, ItemId(parent), true);
    while (InsertNextItem(tree, parent)) {
    }
    populating = false;
}

/// Starts rebuilding the bookmark view and records the item to select afterward.
void BookmarksForm::BeginPopulation(unsigned int selected) {
    populating = true;
    populationSelection = selected;
    populatedSelection = nullptr;
    populationViewport = nullptr;
    lastClickedItem = nullptr;
    labelEditTarget = nullptr;
    treeLevels.clear();
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (reloadTree) {
        editJob->firstVisible = ItemId(TreeView_GetFirstVisible(tree));
        tree = reloadTree;
    } else if (TreeView_GetRoot(tree)) {
        selection->ResetSelection();
        TreeView_DeleteAllItems(tree);
    }
    const BookmarkManager& source = reloadTree ? editJob->edited : *bookmarks;
    treeChildren = source.IndexChildren(&populatedFolders);
    TVINSERTSTRUCTW root = {};
    root.hParent = TVI_ROOT;
    root.hInsertAfter = TVI_LAST;
    root.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    root.item.pszText = const_cast<PWSTR>(T(TXT_BOOKMARKS));
    root.item.iImage = BookmarkFolderIcon(populatedFolders, 0);
    root.item.iSelectedImage = root.item.iImage;
    HTREEITEM rootItem = TreeView_InsertItem(tree, &root);
    if (rootItem) {
        QueueChildren(tree, rootItem, 0, destination || source.RootExpanded());
    }
}

/// Finds a bookmark, optionally revealing its path or stopping at the nearest loaded ancestor.
HTREEITEM BookmarksForm::FindTreeItem(HWND tree, unsigned int id, TreeLookup lookup) const {
    if (!id) {
        return TreeView_GetRoot(tree);
    }
    const Bookmark* item = bookmarks->Find(id);
    if (!item) {
        return nullptr;
    }
    HTREEITEM parent = FindTreeItem(tree, item->parent, lookup);
    if (!parent || lookup == TreeLookup::Nearest && ItemId(parent) != item->parent) {
        return parent;
    }
    if (lookup == TreeLookup::Reveal
            && !(TreeView_GetItemState(tree, parent, TVIS_EXPANDED) & TVIS_EXPANDED)) {
        TreeView_Expand(tree, parent, TVE_EXPAND);
    }
    for (HTREEITEM child = TreeView_GetChild(tree, parent);
            child;
            child = TreeView_GetNextSibling(tree, child)) {
        if (ItemId(child) == id) {
            return child;
        }
    }
    if (lookup == TreeLookup::Nearest) {
        return parent;
    }
    return nullptr;
}

/// Orders existing siblings by their positions in the merged bookmark collection.
static int CALLBACK CompareBookmarkPositions(LPARAM left, LPARAM right, LPARAM context) {
    const BookmarkOrder& order = *reinterpret_cast<const BookmarkOrder*>(context);
    size_t first = order.at(static_cast<unsigned int>(left));
    size_t second = order.at(static_cast<unsigned int>(right));
    if (first < second) {
        return -1;
    }
    return first > second;
}

/// Removes obsolete rows and reorders surviving siblings only when their relative order changed.
bool BookmarksForm::ReconcileSiblings(HWND tree, HTREEITEM parent,
        BookmarkChildren::const_iterator children) {
    BookmarkOrder order;
    if (children != treeChildren.end()) {
        for (const Bookmark* item : children->second) {
            order.emplace(item->id, order.size());
        }
    }
    bool sort = false;
    size_t previous = 0;
    HTREEITEM sibling = TreeView_GetChild(tree, parent);
    while (sibling) {
        HTREEITEM next = TreeView_GetNextSibling(tree, sibling);
        BookmarkOrder::const_iterator position = order.find(ItemId(sibling));
        if (position == order.end()) {
            if (!TreeView_DeleteItem(tree, sibling)) {
                return false;
            }
        } else {
            sort |= position->second < previous;
            previous = position->second;
        }
        sibling = next;
    }
    if (sort) {
        TVSORTCB compare = { parent, CompareBookmarkPositions, reinterpret_cast<LPARAM>(&order) };
        return TreeView_SortChildrenCB(tree, &compare, FALSE) != FALSE;
    }
    return true;
}

/// Reconciles loaded children in place and leaves unopened branches to the first expansion.
bool BookmarksForm::SyncChildren(HWND tree, HTREEITEM parent, unsigned int id, bool expanded,
        bool recursive) {
    BookmarkChildren::const_iterator children = treeChildren.find(id);
    if (recursive && TreeView_GetChild(tree, parent) && !ReconcileSiblings(tree, parent, children)) {
        return false;
    }
    HTREEITEM sibling = TreeView_GetChild(tree, parent);
    if (children == treeChildren.end() || !sibling && !expanded) {
        UpdateFolderIcon(tree, parent);
        return true;
    }
    bool openEmpty = !sibling && expanded;
    HTREEITEM after = TVI_FIRST;
    for (const Bookmark* item : children->second) {
        if (sibling && ItemId(sibling) == item->id) {
            after = sibling;
            sibling = TreeView_GetNextSibling(tree, sibling);
            if (recursive && item->folder) {
                if (!SyncChildren(tree, after, item->id, item->expanded, true)) {
                    return false;
                }
            } else if (recursive) {
                SetBookmarkTreeIcon(tree, after, TreeIcon(*item));
            }
        } else {
            after = InsertBookmarkItem(tree, parent, after, *item, TreeIcon(*item));
            if (!after) {
                return false;
            }
            QueueChildren(tree, after, item->id, item->expanded);
        }
        if (item->id == populationSelection) {
            populatedSelection = after;
        }
    }
    if (openEmpty) {
        TreeView_Expand(tree, parent, TVE_EXPAND);
    }
    UpdateFolderIcon(tree, parent);
    return sibling == nullptr;
}

/// Merges imports and duplicate removal without replacing surviving tree items.
void BookmarksForm::BeginMergePopulation(unsigned int selected) {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    populating = true;
    populationSelection = selected;
    populatedSelection = nullptr;
    populationViewport = TreeView_GetFirstVisible(tree);
    lastClickedItem = nullptr;
    labelEditTarget = nullptr;
    if (editJob) {
        editJob->firstVisible = ItemId(populationViewport);
        selection->ClearSelection();
    }
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    if (!SyncChildren(tree, TreeView_GetRoot(tree), 0, bookmarks->RootExpanded(), true)) {
        BeginPopulation(selected);
    }
}

/// Removes moved branches at their old locations and inserts them only in a loaded destination.
void BookmarksForm::BeginMovePopulation() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM target = FindTreeItem(tree, editJob->parent, TreeLookup::Nearest);
    std::unordered_set<HTREEITEM> removed;
    std::unordered_set<HTREEITEM> sources;
    for (HTREEITEM node : selection->SelectedNodes()) {
        if (editJob->restoring.contains(ItemId(node))) {
            HTREEITEM parent = TreeView_GetParent(tree, node);
            if (parent != target) {
                removed.insert(node);
                sources.insert(parent);
            }
        }
    }
    populating = true;
    populationSelection = editJob->selected;
    populatedSelection = target;
    populationViewport = TreeView_GetFirstVisible(tree);
    lastClickedItem = nullptr;
    labelEditTarget = nullptr;
    for (HTREEITEM node = populationViewport; node; node = TreeView_GetParent(tree, node)) {
        if (removed.contains(node)) {
            populationViewport = nullptr;
            break;
        }
    }
    selection->ClearSelection();
    for (HTREEITEM node : removed) {
        if (!TreeView_DeleteItem(tree, node)) {
            BeginPopulation(editJob->selected);
            return;
        }
    }
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    for (HTREEITEM source : sources) {
        UpdateFolderBranch(tree, source);
    }
    if (ItemId(target) == editJob->parent) {
        const Bookmark* folder = bookmarks->Find(editJob->parent);
        bool expanded = folder ? folder->expanded : bookmarks->RootExpanded();
        if (!SyncChildren(tree, target, editJob->parent, expanded, false)) {
            BeginPopulation(editJob->selected);
            return;
        }
    }
    UpdateFolderBranch(tree, target);
}

/// Inserts the next queued bookmark and schedules its children as needed.
bool BookmarksForm::InsertNextItem(HWND tree, HTREEITEM expanding) {
    if (treeLevels.empty()) {
        return false;
    }
    TreeLevel& level = treeLevels.back();
    if (level.remaining == 0) {
        if (level.parent != expanding) {
            TreeView_Expand(tree, level.parent, TVE_EXPAND);
            if (reloadTree) {
                UpdateFolderIcon(tree, level.parent);
            }
        }
        treeLevels.pop_back();
        return true;
    }
    const Bookmark& item = *(*level.children)[--level.remaining];
    if (destination) {
        if (!item.folder || std::find(excluded.begin(), excluded.end(), item.id) != excluded.end()) {
            return true;
        }
    }
    HTREEITEM inserted = InsertBookmarkItem(tree, level.parent, TVI_FIRST, item, TreeIcon(item));
    if (inserted) {
        if (!expanding && item.id == populationSelection) {
            populatedSelection = inserted;
        }
        if (item.folder) {
            QueueChildren(tree, inserted, item.id, destination || item.expanded);
        }
    } else if (reloadTree) {
        editJob->succeeded = false;
        return false;
    }
    return true;
}

/// Limits each batch of expanded descendants to one UI time slice.
bool BookmarksForm::InsertPendingItems(HWND tree) {
    ULONGLONG deadline = GetTickCount64() + TreeUpdateSliceMilliseconds;
    while (InsertNextItem(tree)) {
        if (GetTickCount64() >= deadline && !treeLevels.empty()) {
            return false;
        }
    }
    return true;
}

/// Restores the selection and scroll position as soon as the moved rows are available.
void BookmarksForm::RestoreTreeSelection(HWND tree) {
    HTREEITEM caret = populatedSelection ? populatedSelection : TreeView_GetRoot(tree);
    caret = VisibleTreeItem(tree, caret);
    if (selection->SelectedNodes().empty() || caret != SelectedItem()) {
        if (editJob && editJob->restoring.contains(ItemId(caret))) {
            selection->RestoreSelectionCaret(caret);
            HTREEITEM parent = TreeView_GetParent(tree, caret);
            for (HTREEITEM node = TreeView_GetChild(tree, parent);
                    node;
                    node = TreeView_GetNextSibling(tree, node)) {
                if (editJob->restoring.contains(ItemId(node))) {
                    selection->AddSelectedNode(node);
                }
            }
        } else {
            selection->SelectNode(caret, false, false);
        }
    }
    if (editJob && editJob->items.empty()) {
        populationViewport = FindTreeItem(tree, editJob->firstVisible);
    }
    if (populationViewport && populationViewport != TreeView_GetFirstVisible(tree)) {
        TreeView_SelectSetFirstVisible(tree, populationViewport);
    }
}

/// Restores selection and finishes the pending tree update.
void BookmarksForm::CompletePopulation() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (destination) {
        HTREEITEM caret = populatedSelection ? populatedSelection : TreeView_GetRoot(tree);
        TreeView_SelectItem(tree, caret);
    } else {
        RestoreTreeSelection(tree);
    }
    if (editJob && editJob->reload) {
        UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW;
        SetWindowPos(tree, nullptr, 0, 0, 0, 0, flags);
    }
    populating = false;
    SelectionChanged();
}

/// Displays the current bookmark tree and restores the requested selection.
void BookmarksForm::Populate(unsigned int selected) {
    BeginPopulation(selected);
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    while (InsertNextItem(tree)) {
    }
    CompletePopulation();
}

/// Returns the native tree item currently selected.
HTREEITEM BookmarksForm::SelectedItem() const {
    if (!destination && selection->SelectedNodes().size() == 1) {
        return selection->SelectedNodes().front();
    }
    return TreeView_GetSelection(GetDlgItem(window, IDC_BOOKMARK_TREE));
}

/// Returns the identifier of the currently selected bookmark entry.
unsigned int BookmarksForm::SelectedId() const {
    return ItemId(SelectedItem());
}

/// Reads the bookmark identifier stored in the tree item.
unsigned int BookmarksForm::ItemId(HTREEITEM selected, HWND tree) const {
    if (!tree) {
        tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    }
    TVITEMW item = {};
    item.mask = TVIF_PARAM;
    item.hItem = selected;
    if (!item.hItem || !TreeView_GetItem(tree, &item)) {
        return 0;
    }
    return static_cast<unsigned int>(item.lParam);
}

/// Collects selected entries once, excluding the root and descendants of selected folders.
std::vector<unsigned int> BookmarksForm::SelectedIds(std::vector<HTREEITEM>* nodes) const {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM root = TreeView_GetRoot(tree);
    std::vector<unsigned int> items;
    for (HTREEITEM node : selection->SelectedNodes()) {
        unsigned int id = ItemId(node);
        if (!id) {
            continue;
        }
        HTREEITEM parent = TreeView_GetParent(tree, node);
        while (parent && parent != root && !selection->IsSelected(parent)) {
            parent = TreeView_GetParent(tree, parent);
        }
        if (!parent || parent == root) {
            items.push_back(id);
            if (nodes) {
                nodes->push_back(node);
            }
        }
    }
    return items;
}

/// Starts moving the chosen items to the destination folder.
void BookmarksForm::MoveItems(std::vector<unsigned int> items, unsigned int parent) {
    if (!items.empty()) {
        unsigned int selected = items.front();
        StartEdit(std::move(items), parent, selected);
    }
}

/// Starts removing duplicate bookmark entries.
void BookmarksForm::Deduplicate() {
    if (StageEdits()) {
        StartEdit({}, 0, SelectedId());
    }
}

/// Starts an asynchronous edit of the staged bookmark collection.
void BookmarksForm::StartEdit(std::vector<unsigned int> items, unsigned int parent, unsigned int selected,
        bool reload) {
    std::shared_ptr<EditJob> job = std::make_shared<EditJob>();
    job->reload = reload;
    if (!reload) {
        job->edited = edited;
    }
    job->items = std::move(items);
    job->parent = parent;
    job->selected = selected;
    std::unique_ptr<std::shared_ptr<EditJob>> argument = std::make_unique<std::shared_ptr<EditJob>>(job);
    if (!SetTimer(window, BookmarkEditTimer, USER_TIMER_MINIMUM, nullptr)) {
        Failure();
        return;
    }
    std::shared_ptr<EditJob>* context = argument.release();
    if (!QueueUserWorkItem(EditBookmarks, context, WT_EXECUTEDEFAULT)) {
        delete context;
        KillTimer(window, BookmarkEditTimer);
        Failure();
        return;
    }
    editJob = std::move(job);
    if (reload) {
        reloadFocus = GetFocus();
        ClearNotice();
        SetStatusLink(status, T(TXT_NAVIGATION_LOADING));
        SendMessageW(status, SB_SETTIPTEXTW, StatusMessagePart, reinterpret_cast<LPARAM>(L""));
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        editJob->treeColor = TreeView_SetTextColor(tree, GetSysColor(COLOR_GRAYTEXT));
        EnableWindow(tree, FALSE);
        EnableWindow(GetDlgItem(window, IDC_BOOKMARK_SAVE), FALSE);
    }
    SetEditBusy(true);
}

/// Performs the requested bookmark edit on the worker thread.
DWORD WINAPI BookmarksForm::EditBookmarks(void* context) {
    std::unique_ptr<std::shared_ptr<EditJob>> argument(static_cast<std::shared_ptr<EditJob>*>(context));
    EditJob& job = **argument;
    HRESULT initialized = E_FAIL;
    try {
        if (job.reload) {
            initialized = RoInitialize(RO_INIT_MULTITHREADED);
            if (SUCCEEDED(initialized)) {
                job.succeeded = job.edited.Load(false);
            } else {
                OutputDebugStringW(PRODUCT_NAME L": could not initialize WinRT to read bookmarks.\n");
            }
        } else if (job.items.empty()) {
            job.succeeded = job.edited.Deduplicate(job.removed, job.moved);
        } else {
            job.restoring.insert(job.items.begin(), job.items.end());
            job.succeeded = job.edited.Move(job.items, job.parent, &job.folderFull);
        }
    } catch (const std::exception& failure) {
        OutputDebugStringW(PRODUCT_NAME L": editing bookmarks failed. ");
        OutputDebugStringA(failure.what());
    }
    if (SUCCEEDED(initialized)) {
        RoUninitialize();
    }
    job.finished.store(true, std::memory_order_release);
    return 0;
}

/// Updates the window while a background edit is in progress.
void BookmarksForm::SetEditBusy(bool busy) const {
    EnableMenuItem(GetMenu(window), ID_NAV_RELOAD, busy ? MF_GRAYED : MF_ENABLED);
    for (int id : BookmarkActions) {
        EnableWindow(GetDlgItem(window, id), !busy);
    }
    EnableWindow(GetDlgItem(window, IDCANCEL), !busy);
    for (int id : BookmarkFields) {
        EnableWindow(GetDlgItem(window, id), !busy);
    }
    POINT pointer = {};
    if (GetCursorPos(&pointer)) {
        HWND hovered = WindowFromPoint(pointer);
        if (hovered == window || IsChild(window, hovered)) {
            SendMessageW(hovered, WM_SETCURSOR, reinterpret_cast<WPARAM>(hovered),
                MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
        }
    }
}

/// Advances the pending edit to its next UI update.
void BookmarksForm::AdvanceEdit() {
    if (!populating) {
        if (!editJob->finished.load(std::memory_order_acquire)) {
            return;
        }
        if (editJob->reload) {
            if (editJob->reloadApplied) {
                FinishEdit();
            } else if (!editJob->succeeded || !PrepareReload()) {
                editJob->succeeded = false;
                FinishEdit();
            }
            return;
        }
        if (!editJob->succeeded || editJob->edited.Revision() == edited.Revision()) {
            FinishEdit();
            return;
        }
        edited = std::move(editJob->edited);
        edited.history = savedBookmarks->history;
    }
    if (reloadTree) {
        if (!InsertPendingItems(reloadTree)) {
            return;
        }
        if (editJob->succeeded && ApplyReload()) {
            editJob->reloadApplied = true;
            return;
        }
        editJob->succeeded = false;
    } else {
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        SendMessageW(tree, WM_SETREDRAW, FALSE, 0);
        if (!populating) {
            if (editJob->items.empty()) {
                BeginMergePopulation(editJob->selected);
            } else {
                BeginMovePopulation();
            }
        }
        bool complete = InsertPendingItems(tree);
        RestoreTreeSelection(tree);
        populating = !complete;
        SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
        if (!complete) {
            return;
        }
    }
    FinishEdit();
}

/// Applies the completed edit and refreshes the affected tree items.
void BookmarksForm::FinishEdit() {
    KillTimer(window, BookmarkEditTimer);
    std::shared_ptr<EditJob> job = std::move(editJob);
    if (reloadTree) {
        DestroyWindow(reloadTree);
        reloadTree = nullptr;
        treeLevels.clear();
        populating = false;
        treeChildren = edited.IndexChildren(&populatedFolders);
    }
    if (job->removed) {
        DiscardRefreshes();
    }
    for (const std::pair<const std::wstring, PageContent>& update : pendingContent) {
        UpdateContent(update.first, update.second);
    }
    pendingContent.clear();
    edited.UpdateVisits();
    SetEditBusy(false);
    if (job->reload) {
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        EnableWindow(tree, TRUE);
        if (!job->succeeded) {
            TreeView_SetTextColor(tree, job->treeColor);
        }
        EnableWindow(GetDlgItem(window, IDC_BOOKMARK_SAVE), savePending);
        SelectionChanged(job->succeeded);
        if (GetActiveWindow() == window && IsChild(window, reloadFocus)) {
            HWND focus = IsWindowEnabled(reloadFocus) ? reloadFocus : tree;
            SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(focus), TRUE);
        }
        reloadFocus = nullptr;
        if (job->succeeded) {
            ShowNotice(T(TXT_NAVIGATION_COMPLETE));
        } else {
            MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        }
        return;
    }
    SelectionChanged();
    if (job->saveRequested) {
        Save();
    }
    if (job->folderFull) {
        MessageBoxW(window, T(TXT_BOOKMARK_FOLDER_LIMIT), T(TXT_MANAGE_BOOKMARKS),
            MB_OK | MB_ICONINFORMATION);
    } else if (!job->succeeded) {
        Failure();
    } else if (job->items.empty()) {
        std::wstring message = T(TXT_BOOKMARK_DUPLICATES_REMOVED) + std::to_wstring(job->removed);
        if (job->moved) {
            message += L"\r\n" + std::wstring(T(TXT_BOOKMARK_ITEMS_MOVED)) + std::to_wstring(job->moved);
        }
        MessageBoxW(window, message.c_str(), T(TXT_MANAGE_BOOKMARKS), MB_OK | MB_ICONINFORMATION);
    }
}

/// Begins dragging the selected tree items.
void BookmarksForm::BeginDrag() {
    if (!StageEdits()) {
        return;
    }
    selection->FinishClick(true);
    dragged = SelectedIds();
    if (dragged.empty()) {
        return;
    }
    lastClickedItem = nullptr;
    labelEditTarget = nullptr;
    dragging = true;
    dropTarget = nullptr;
    SetCapture(window);
}

/// Updates the highlighted destination for the dragged bookmarks.
void BookmarksForm::UpdateDropTarget(POINT point) {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    TVHITTESTINFO hit = {};
    hit.pt = point;
    HTREEITEM node = TreeView_HitTest(tree, &hit);
    HTREEITEM root = TreeView_GetRoot(tree);
    unsigned int parent = ItemId(node);
    const Bookmark* item = parent ? bookmarks->Find(parent) : nullptr;
    if (node != root && (!item || !item->folder)) {
        node = nullptr;
    }
    for (HTREEITEM ancestor = node;
            ancestor && ancestor != root;
            ancestor = TreeView_GetParent(tree, ancestor)) {
        unsigned int id = ItemId(ancestor);
        if (std::find(dragged.begin(), dragged.end(), id) != dragged.end()) {
            node = nullptr;
            break;
        }
    }
    dropTarget = node;
    TreeView_SelectDropTarget(tree, node);
    SetCursor(LoadCursorW(nullptr, node ? IDC_ARROW : IDC_NO));
}

/// Ends the drag and optionally moves the selected items.
void BookmarksForm::EndDrag(bool move) {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM target = dropTarget;
    unsigned int parent = ItemId(target);
    dragging = false;
    dropTarget = nullptr;
    TreeView_SelectDropTarget(tree, nullptr);
    if (GetCapture() == window) {
        ReleaseCapture();
    }
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    if (move && target) {
        MoveItems(std::move(dragged), parent);
    }
    dragged.clear();
}

/// Handles tree keyboard and mouse input for bookmark selection and editing.
LRESULT CALLBACK BookmarksForm::TreeProc(HWND tree, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR reference) {
    BookmarksForm* form = reinterpret_cast<BookmarksForm*>(reference);
    bool mouse = message == WM_LBUTTONDOWN
        || message == WM_LBUTTONDBLCLK
        || message == WM_RBUTTONDOWN
        || message == WM_RBUTTONDBLCLK;
    if (form->editJob && (mouse || message == WM_LBUTTONUP || message == WM_KEYDOWN || message == WM_CHAR)) {
        return 0;
    }
    if (mouse) {
        TVHITTESTINFO hit = {};
        hit.pt = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        TreeView_HitTest(tree, &hit);
        form->labelEditTarget = nullptr;
        if (!(hit.flags & TVHT_ONITEMBUTTON) && !form->StageEdits()) {
            return 0;
        }
        if (message == WM_LBUTTONDBLCLK
                && hit.hItem
                && hit.flags & (TVHT_ONITEM | TVHT_ONITEMRIGHT | TVHT_ONITEMINDENT)) {
            form->lastClickedItem = nullptr;
            form->selection->SelectNode(hit.hItem, false, false);
            form->SelectionChanged();
            const Bookmark* item = form->bookmarks->Find(form->ItemId(hit.hItem));
            if (item && !item->folder) {
                form->Open();
            } else {
                TreeView_Expand(tree, hit.hItem, TVE_TOGGLE);
            }
            return 0;
        }
        HTREEITEM clicked = nullptr;
        if (message == WM_LBUTTONDOWN
                && hit.pt.x < form->columnWidths[0]
                && hit.flags & TVHT_ONITEM
                && !(wParam & (MK_CONTROL | MK_SHIFT))) {
            clicked = hit.hItem;
        }
        if (clicked == form->lastClickedItem
                && clicked == TreeView_GetSelection(tree)
                && hit.flags & TVHT_ONITEMLABEL) {
            form->labelEditTarget = clicked;
        }
        form->lastClickedItem = clicked;
    } else if (message == WM_KEYDOWN) {
        form->lastClickedItem = nullptr;
        form->labelEditTarget = nullptr;
        if (GetKeyState(VK_CONTROL) < 0 && (wParam == 'A' || wParam == VK_SPACE) && !form->StageEdits()) {
            return 0;
        }
    } else if (message == WM_KILLFOCUS) {
        form->lastClickedItem = nullptr;
    }
    LRESULT result = DefSubclassProc(tree, message, wParam, lParam);
    if (message == WM_SIZE && tree != form->reloadTree) {
        form->FitColumns(tree);
    } else if (message == WM_HSCROLL) {
        InvalidateRect(tree, nullptr, FALSE);
    }
    if (message == TVM_EXPAND && result) {
        HTREEITEM folder = reinterpret_cast<HTREEITEM>(lParam);
        form->UpdateFolderIcon(tree, folder);
        form->RecordExpansion(tree, folder);
    }
    if (mouse || message == WM_LBUTTONUP || message == WM_KEYDOWN) {
        if (!form->editedItem
                || form->selection->SelectedNodes().size() != 1
                || form->SelectedId() != form->editedItem) {
            form->SelectionChanged();
        }
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(tree, TreeProc, subclass);
    }
    return result;
}

/// Updates the editing fields and commands for the selected tree item.
void BookmarksForm::SelectionChanged(bool updateFields) {
    if (destination || populating || editJob) {
        return;
    }
    const std::vector<HTREEITEM>& nodes = selection->SelectedNodes();
    editedItem = nodes.size() == 1 ? ItemId(nodes.front()) : 0;
    const Bookmark* item = editedItem ? bookmarks->Find(editedItem) : nullptr;
    bool single = item != nullptr;
    bool selected = single || nodes.size() > 1;
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_RENAME), single);
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_MOVE), selected);
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_DELETE), selected);
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_OPEN), single && !item->url.empty());
    bool refresh = false;
    for (HTREEITEM node : nodes) {
        const Bookmark* entry = bookmarks->Find(ItemId(node));
        if (entry && !entry->url.empty()) {
            refresh = true;
            break;
        }
    }
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_REFRESH), refresh);
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_NAME), single);
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_URL), single && !item->folder);
    if (!updateFields) {
        UpdateActions(GetDlgItem(window, IDC_BOOKMARK_URL));
        return;
    }
    pendingFields = false;
    displayedName = single ? item->title : L"";
    displayedAddress = single ? item->url : L"";
    updatingFields = true;
    SetDlgItemTextW(window, IDC_BOOKMARK_NAME, displayedName.c_str());
    SetDlgItemTextW(window, IDC_BOOKMARK_URL, displayedAddress.c_str());
    updatingFields = false;
    UpdateActions();
}

/// Adds an item to the selected folder or alongside the current bookmark.
void BookmarksForm::CreateItem(bool folder) {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (!ConfirmLabelEdit(tree) || !StageEdits()) {
        return;
    }
    HTREEITEM node = TreeView_GetSelection(tree);
    unsigned int parent = ItemId(node);
    const Bookmark* item = bookmarks->Find(parent);
    if (item && !item->folder) {
        node = TreeView_GetParent(tree, node);
        parent = item->parent;
    }
    if (!bookmarks->HasRoom(parent)) {
        MessageBoxW(window, T(TXT_BOOKMARK_FOLDER_LIMIT), T(TXT_MANAGE_BOOKMARKS),
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!node) {
        node = TreeView_GetRoot(tree);
    }
    LoadChildren(tree, node);
    unsigned int created = 0;
    if (!bookmarks->CreateItem(folder, L"", parent, created)) {
        Failure();
        return;
    }
    bookmarks->SetExpanded(parent, true);
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    const Bookmark* entry = bookmarks->Find(created);
    SendMessageW(tree, WM_SETREDRAW, FALSE, 0);
    HTREEITEM inserted = InsertBookmarkItem(tree, node, TVI_LAST, *entry, TreeIcon(*entry));
    if (inserted) {
        populating = true;
        TreeView_Expand(tree, node, TVE_EXPAND);
        UpdateFolderBranch(tree, node);
        selection->SelectNode(inserted, false, false);
        populating = false;
        SelectionChanged();
    } else {
        Populate(created);
    }
    SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
    if (SelectedId() == created) {
        Rename();
    }
}

/// Prompts for and applies a replacement name for the selected entry.
void BookmarksForm::Rename() {
    if (selection->SelectedNodes().size() != 1) {
        return;
    }
    if (!StageEdits()) {
        return;
    }
    if (bookmarks->Find(SelectedId())) {
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        lastClickedItem = nullptr;
        HTREEITEM node = selection->SelectedNodes().front();
        TreeView_EnsureVisible(tree, node);
        SendMessageW(window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(tree), TRUE);
        labelEditTarget = node;
        HWND edit = TreeView_EditLabel(tree, node);
        labelEditTarget = nullptr;
        if (edit) {
            SendMessageW(edit, EM_SETSEL, 0, -1);
        }
    }
}

/// Prompts for the destination and moves the selected bookmark entries.
void BookmarksForm::Move() {
    if (!StageEdits()) {
        return;
    }
    std::vector<unsigned int> items = SelectedIds();
    if (items.empty()) {
        return;
    }
    const Bookmark* item = bookmarks->Find(items.front());
    BookmarksForm form;
    form.instance = instance;
    form.bookmarks = bookmarks;
    form.destination = true;
    form.excluded = items;
    form.chosen = item->parent;
    if (form.ShowDialog(window, IDD_BOOKMARK_DESTINATION) == IDOK) {
        MoveItems(std::move(items), form.chosen);
    }
}

/// Confirms the requested deletion before removing the selected entries.
void BookmarksForm::Remove() {
    std::vector<HTREEITEM> nodes;
    std::vector<unsigned int> ids = SelectedIds(&nodes);
    if (ids.empty() || !StageEdits()) {
        return;
    }
    std::wstring question = T(TXT_DELETE_SELECTED_BOOKMARKS);
    if (ids.size() == 1) {
        const Bookmark* item = bookmarks->Find(ids.front());
        if (!item) {
            return;
        }
        if (item->folder) {
            question = T(TXT_DELETE_THE_FOLDER) + item->title;
            question += T(TXT_AND_EVERYTHING_IN_IT_INCLUDING_SUBFOLDERS);
        } else {
            question = T(TXT_DELETE_ODSTRANIT_POLOZKU) + std::wstring(item->Label()) + L"“?";
        }
    }
    if (MessageBoxW(window, question.c_str(), PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }
    if (!bookmarks->RemoveItems(ids)) {
        Failure();
        return;
    }
    DiscardRefreshes();
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM first = nodes.front();
    HTREEITEM next = TreeView_GetNextSibling(tree, first);
    while (next && selection->IsSelected(next)) {
        next = TreeView_GetNextSibling(tree, next);
    }
    if (!next) {
        next = TreeView_GetPrevSibling(tree, first);
        while (next && selection->IsSelected(next)) {
            next = TreeView_GetPrevSibling(tree, next);
        }
    }
    if (!next) {
        next = TreeView_GetParent(tree, first);
    }
    next = VisibleTreeItem(tree, next);
    populating = true;
    lastClickedItem = nullptr;
    labelEditTarget = nullptr;
    SendMessageW(tree, WM_SETREDRAW, FALSE, 0);
    selection->SelectNode(next, false, false);
    std::unordered_set<HTREEITEM> parents;
    for (HTREEITEM node : nodes) {
        parents.insert(TreeView_GetParent(tree, node));
        if (!TreeView_DeleteItem(tree, node)) {
            Populate(ItemId(next));
            SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
            return;
        }
    }
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    for (HTREEITEM parent : parents) {
        UpdateFolderBranch(tree, parent);
    }
    populating = false;
    SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
    SelectionChanged();
}

/// Shows the transfer error and HRESULT, using the system message when no details were supplied.
static void ReportBookmarkFileError(HWND owner, HRESULT result, std::wstring detail) {
    if (detail.empty()) {
        PWSTR text = nullptr;
        DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
            | FORMAT_MESSAGE_IGNORE_INSERTS;
        DWORD code = HRESULT_FACILITY(result) == FACILITY_WIN32 ? HRESULT_CODE(result) : result;
        DWORD length = FormatMessageW(flags, nullptr, code, 0, reinterpret_cast<PWSTR>(&text), 0, nullptr);
        detail = length && text ? text : T(TXT_AN_UNEXPECTED_ERROR_OCCURRED);
        LocalFree(text);
    }
    detail.erase(detail.find_last_not_of(L"\r\n ") + 1);
    wchar_t code[32] = {};
    swprintf_s(code, L"\n\nHRESULT: 0x%08X", static_cast<unsigned int>(result));
    detail += code;
    MessageBoxW(owner, detail.c_str(), T(TXT_MANAGE_BOOKMARKS), MB_OK | MB_ICONERROR);
}

/// Runs an import or export for the current selection and reports the result in the status bar.
/// Rebuilds the tree only when an import changes the bookmark collection.
void BookmarksForm::BookmarkFileCommand(UINT command) {
    if (!ConfirmLabelEdit(GetDlgItem(window, IDC_BOOKMARK_TREE)) || !StageEdits()) {
        return;
    }
    std::vector<unsigned int> ids = SelectedIds();
    const Bookmark* item = ids.size() == 1 ? bookmarks->Find(ids.front()) : nullptr;
    unsigned int folder = item && item->folder ? item->id : 0;
    bool importing = command == IDC_BOOKMARK_IMPORT || command == ID_BOOKMARK_IMPORT_FOLDER;
    BookmarkFiles files;
    HRESULT result = files.Choose(window, command, importing ? folder != 0 : !ids.empty(), item);
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return;
    }
    std::wstring detail;
    if (SUCCEEDED(result) && !importing) {
        bookmarks->UpdateVisits();
        result = files.Export(*bookmarks, ids, detail);
    }
    if (FAILED(result)) {
        ReportBookmarkFileError(window, result, std::move(detail));
        return;
    }
    if (!importing) {
        ShowNotice(std::wstring(T(TXT_NAVIGATION_COMPLETE)) + L"   " + detail);
        return;
    }
    size_t added = 0;
    std::uint64_t revision = bookmarks->Revision();
    bool folderFull = false;
    bool imported = files.Import(*bookmarks, folder, added, folderFull);
    if (folderFull) {
        MessageBoxW(window, T(TXT_BOOKMARK_FOLDER_LIMIT), T(TXT_MANAGE_BOOKMARKS),
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!imported) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    if (bookmarks->Revision() != revision) {
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        SendMessageW(tree, WM_SETREDRAW, FALSE, 0);
        bookmarks->UpdateVisits();
        BeginMergePopulation(SelectedId());
        while (InsertNextItem(tree)) {
        }
        CompletePopulation();
        SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
    }
    std::wstring message = std::wstring(T(TXT_NAVIGATION_COMPLETE)) + L"   " + T(TXT_IMPORT_BOOKMARKS);
    message += L"   " + std::wstring(T(TXT_LINKS_ADDED)) + std::to_wstring(added);
    message += L"   " + files.Location();
    ShowNotice(message);
}

/// Opens the bookmark selected in the manager.
void BookmarksForm::Open() {
    if (selection->SelectedNodes().size() != 1) {
        return;
    }
    if (!StageEdits()) {
        return;
    }
    const Bookmark* item = bookmarks->Find(SelectedId());
    if (item && !item->url.empty() && !BrowserFrame::OpenTab(browserWindow, item->url, true)) {
        Failure();
    }
}

/// Dispatches native dialog and tree notifications for the bookmarks window.
INT_PTR CALLBACK BookmarksForm::DialogProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    BookmarksForm* form = reinterpret_cast<BookmarksForm*>(GetWindowLongPtrW(handle, DWLP_USER));
    if (message == WM_INITDIALOG) {
        form = reinterpret_cast<BookmarksForm*>(lParam);
        form->window = handle;
        if (form->destination) {
            SetWindowTextW(handle, T(TXT_MOVE_TO_FOLDER));
            SetDlgItemTextW(handle, IDOK, T(TXT_OK));
            SetDlgItemTextW(handle, IDCANCEL, T(TXT_CANCEL));
        }
        SetWindowLongPtrW(handle, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        form->Initialize();
        if (form->destination) {
            LayoutDialogButtons(handle, IDD_BOOKMARK_DESTINATION, IDC_BOOKMARK_TREE);
            CenterBrowserDialog(handle);
        }
        return TRUE;
    }
    if (!form) {
        return FALSE;
    }
    if (!form->destination && message == WM_INITMENU) {
        HMENU menu = reinterpret_cast<HMENU>(wParam);
        for (int id : BookmarkActions) {
            bool enabled = IsWindowEnabled(GetDlgItem(handle, id)) != FALSE;
            EnableMenuItem(menu, id, enabled ? MF_ENABLED : MF_GRAYED);
        }
        for (UINT id = ID_BOOKMARK_EXPORT; id <= ID_BOOKMARK_EXPORT_FOLDER; ++id) {
            EnableMenuItem(menu, id, form->editJob ? MF_GRAYED : MF_ENABLED);
        }
        EnableMenuItem(menu, ID_NAV_RELOAD, form->editJob || form->dragging ? MF_GRAYED : MF_ENABLED);
        EnableMenuItem(menu, ID_FILE_EXIT, form->editJob ? MF_GRAYED : MF_ENABLED);
        return TRUE;
    }
    if (message == WM_CONTEXTMENU || message == WM_NOTIFY) {
        unsigned int id = 0;
        if (!form->refreshJobs.empty() && !form->editJob && !form->noticeExpires) {
            id = form->refreshJobs.front().Current().id;
        }
        bool reveal = false;
        if (HandleStatusContextMenu(form->status, message, wParam, lParam, id ? &reveal : nullptr)) {
            if (reveal && form->window) {
                form->RevealBookmark(id);
            }
            SetWindowLongPtrW(handle, DWLP_MSGRESULT, TRUE);
            return TRUE;
        }
    }
    if (form->dragging && (message == WM_MOUSEMOVE || message == WM_LBUTTONUP)) {
        POINT point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        MapWindowPoints(handle, GetDlgItem(handle, IDC_BOOKMARK_TREE), &point, 1);
        form->UpdateDropTarget(point);
        if (message == WM_LBUTTONUP) {
            form->EndDrag(true);
        }
        return TRUE;
    }
    if (message == WM_CAPTURECHANGED && form->dragging) {
        form->EndDrag(false);
        return TRUE;
    }
    if (message == BookmarkAddressMessage) {
        form->UpdateActions();
        UpdateWindow(form->status);
        return TRUE;
    }
    if (message == WM_TIMER && wParam == BookmarkNoticeTimer) {
        ULONGLONG now = GetTickCount64();
        if (now >= form->noticeExpires) {
            form->ClearNotice();
            form->UpdateActions();
        } else {
            UINT delay = static_cast<UINT>(form->noticeExpires - now);
            if (!SetTimer(handle, BookmarkNoticeTimer, delay, nullptr)) {
                form->ClearNotice();
                form->UpdateActions();
            }
        }
        return TRUE;
    }
    if (message == BookmarkPreparedMessage || message == WM_TIMER && wParam == BookmarkRefreshTimer) {
        form->AdvanceRefresh();
        return TRUE;
    }
    if (message == WM_TIMER && wParam == BookmarkEditTimer && form->editJob) {
        form->AdvanceEdit();
        return TRUE;
    }
    if (message == WM_SETCURSOR && form->editJob) {
        SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        SetWindowLongPtrW(handle, DWLP_MSGRESULT, TRUE);
        return TRUE;
    }
    if (message == bookmarkLabelMessage) {
        HWND tree = GetDlgItem(handle, IDC_BOOKMARK_TREE);
        unsigned int id = static_cast<unsigned int>(wParam);
        const Bookmark* item = form->bookmarks->Find(id);
        if (item) {
            TVITEMW label = {};
            label.mask = TVIF_TEXT;
            label.hItem = form->FindTreeItem(tree, id);
            label.pszText = const_cast<PWSTR>(item->Label());
            if (label.hItem) {
                TreeView_SetItem(tree, &label);
                InvalidateBookmarkRows(tree, label.hItem);
            }
        }
        return TRUE;
    }
    if (message == WM_SIZE) {
        form->Layout();
        return TRUE;
    }
    if (message == WM_GETMINMAXINFO && !form->destination) {
        MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        limits->ptMinTrackSize.x = form->minimumWidth;
        limits->ptMinTrackSize.y = form->minimumHeight;
        return TRUE;
    }
    if (message == WM_SETTINGCHANGE || message == WM_THEMECHANGED || message == bookmarksMetricsMessage) {
        form->SetFonts();
        return TRUE;
    }
    if (message == WM_DPICHANGED) {
        PostMessageW(handle, bookmarksMetricsMessage, 0, 0);
        return FALSE;
    }
    if (message == WM_CLOSE) {
        form->Close();
        return TRUE;
    }
    if (message == WM_DESTROY) {
        form->ClearNotice();
        form->StopRefresh();
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(handle, DWLP_USER, 0);
        form->reloadTree = nullptr;
        form->reloadFocus = nullptr;
        if (form->editJob) {
            KillTimer(handle, BookmarkEditTimer);
            form->editJob.reset();
            form->pendingContent.clear();
        }
        form->treeLevels.clear();
        form->treeChildren.clear();
        form->populating = false;
        if (form->images) {
            ImageList_Destroy(form->images);
            form->images = nullptr;
        }
        if (form->font) {
            DeleteObject(form->font);
            form->font = nullptr;
        }
        if (!form->destination) {
            if (form->edited.history) {
                form->edited.history->Detach(handle);
            }
            form->columnHeader = nullptr;
        }
        form->status = nullptr;
        form->window = nullptr;
        form->browserWindow = nullptr;
    }
    if (message == HistoryChanged && !form->destination && (wParam || lParam)) {
        form->UpdateVisits();
        return TRUE;
    }
    if (message == WM_NOTIFY) {
        NMHDR* header = reinterpret_cast<NMHDR*>(lParam);
        if (header->hwndFrom == form->columnHeader
                && (header->code == HDN_ITEMCHANGINGW || header->code == HDN_ITEMCHANGEDW)) {
            bool reject = form->ResizeColumn(*reinterpret_cast<NMHEADERW*>(lParam));
            SetWindowLongPtrW(handle, DWLP_MSGRESULT, reject);
            return TRUE;
        }
        if (header->idFrom == IDC_BOOKMARK_TREE) {
            if (header->code == TVN_GETINFOTIPW && !form->destination) {
                NMTVGETINFOTIPW& tip = *reinterpret_cast<NMTVGETINFOTIPW*>(lParam);
                RECT label = {};
                if (TreeView_GetItemRect(header->hwndFrom, tip.hItem, &label, TRUE)
                        && label.right > form->columnWidths[0]) {
                    const Bookmark* item = form->bookmarks->Find(form->ItemId(tip.hItem));
                    if (item) {
                        wcsncpy_s(tip.pszText, tip.cchTextMax, item->Label(), _TRUNCATE);
                    }
                }
                return TRUE;
            }
            if (header->code == NM_CUSTOMDRAW && !form->destination) {
                NMTVCUSTOMDRAW* draw = reinterpret_cast<NMTVCUSTOMDRAW*>(lParam);
                SetWindowLongPtrW(handle, DWLP_MSGRESULT, form->DrawTreeRow(*draw));
                return TRUE;
            }
            if (form->editJob
                    && !form->populating
                    && (header->code == TVN_ITEMEXPANDINGW || header->code == TVN_SELCHANGINGW)) {
                SetWindowLongPtrW(handle, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }
            if (header->code == TVN_ITEMEXPANDINGW) {
                const NMTREEVIEWW& notification = *reinterpret_cast<const NMTREEVIEWW*>(lParam);
                if (notification.action == TVE_EXPAND) {
                    form->LoadChildren(header->hwndFrom, notification.itemNew.hItem);
                }
            }
            if (header->code == TVN_ITEMEXPANDEDW) {
                const NMTREEVIEWW& notification = *reinterpret_cast<const NMTREEVIEWW*>(lParam);
                form->UpdateFolderIcon(header->hwndFrom, notification.itemNew.hItem);
                form->RecordExpansion(header->hwndFrom, notification.itemNew.hItem);
            }
            if (header->code == NM_CLICK && !form->destination) {
                form->selection->FinishClick(false);
                return FALSE;
            }
            if (header->code == TVN_BEGINDRAGW && !form->destination) {
                form->BeginDrag();
                return TRUE;
            }
            if (header->code == TVN_SELCHANGINGW && !form->destination && !form->populating) {
                if (form->StageEdits()) {
                    return FALSE;
                }
                SetWindowLongPtrW(handle, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }
            if (header->code == TVN_BEGINLABELEDITW) {
                NMTVDISPINFOW* display = reinterpret_cast<NMTVDISPINFOW*>(lParam);
                bool allowed = form->labelEditTarget == display->item.hItem
                    && !form->destination
                    && form->selection->SelectedNodes().size() == 1
                    && display->item.lParam != 0
                    && form->StageEdits();
                form->labelEditTarget = nullptr;
                HWND edit = TreeView_GetEditControl(header->hwndFrom);
                if (allowed) {
                    form->lastClickedItem = nullptr;
                    UpdateEditLeftMargin(edit);
                    allowed = InstallBrowserEditHandler(edit);
                    if (!allowed) {
                        form->Failure();
                    }
                }
                SetWindowLongPtrW(handle, DWLP_MSGRESULT, !allowed);
                return TRUE;
            }
            if (header->code == TVN_ENDLABELEDITW) {
                const NMTVDISPINFOW& display = *reinterpret_cast<const NMTVDISPINFOW*>(lParam);
                const wchar_t* name = display.item.pszText;
                bool hasName = name && HasBookmarkName(name);
                unsigned int id = static_cast<unsigned int>(display.item.lParam);
                bool accepted = hasName && form->bookmarks->Rename(id, name);
                if (name) {
                    form->labelEditRejected = !accepted;
                }
                if (accepted) {
                    InvalidateBookmarkRows(header->hwndFrom, display.item.hItem);
                    const Bookmark* item = form->bookmarks->Find(id);
                    if (item && id == form->editedItem) {
                        form->displayedName = item->title;
                        SetDlgItemTextW(handle, IDC_BOOKMARK_NAME, item->title.c_str());
                    }
                    if (item && item->title != name) {
                        PostMessageW(handle, bookmarkLabelMessage, id, 0);
                    }
                } else if (hasName) {
                    form->Failure();
                }
                form->UpdateActions();
                SetWindowLongPtrW(handle, DWLP_MSGRESULT, accepted);
                return TRUE;
            }
            if (header->code == TVN_SELCHANGEDW) {
                if (!form->destination && !form->populating) {
                    const NMTREEVIEWW* notification = reinterpret_cast<const NMTREEVIEWW*>(lParam);
                    if (form->lastClickedItem != notification->itemNew.hItem) {
                        form->lastClickedItem = nullptr;
                        form->labelEditTarget = nullptr;
                    }
                    if (form->selection->SelectionChanged(*notification)) {
                        form->SelectionChanged();
                    }
                }
            }
        }
    }
    if (message == WM_COMMAND) {
        HWND source = reinterpret_cast<HWND>(lParam);
        if (source && source != GetDlgItem(handle, LOWORD(wParam))) {
            return FALSE;
        }
        if (LOWORD(wParam) == ID_HELP_CONTENTS || LOWORD(wParam) == ID_HELP_ABOUT) {
            SendMessageW(form->browserWindow, WM_COMMAND, LOWORD(wParam), 0);
            return TRUE;
        }
        if (form->editJob) {
            if (!form->editJob->reload
                    && LOWORD(wParam) == IDC_BOOKMARK_SAVE
                    && HIWORD(wParam) == BN_CLICKED) {
                form->editJob->saveRequested = true;
            }
            return TRUE;
        }
        if (HIWORD(wParam) == EN_CHANGE
                && (LOWORD(wParam) == IDC_BOOKMARK_NAME || LOWORD(wParam) == IDC_BOOKMARK_URL)) {
            if (!form->updatingFields) {
                form->UpdateActions(source);
            }
            return TRUE;
        }
        if (HIWORD(wParam) != BN_CLICKED) {
            return FALSE;
        }
        switch (LOWORD(wParam)) {
            case IDOK:
                if (form->destination) {
                    form->chosen = form->SelectedId();
                    EndDialog(handle, IDOK);
                }
                return TRUE;
            case IDC_BOOKMARK_SAVE:
                form->Save();
                return TRUE;
            case IDCANCEL:
                if (!form->destination && !source) {
                    form->CancelAction();
                    return TRUE;
                }
                form->Close();
                return TRUE;
            case ID_FILE_EXIT:
                form->Close();
                return TRUE;
            case IDC_BOOKMARK_NEW:
            case IDC_BOOKMARK_NEWFOLDER:
                form->CreateItem(LOWORD(wParam) == IDC_BOOKMARK_NEWFOLDER);
                return TRUE;
            case IDC_BOOKMARK_RENAME:
                form->Rename();
                return TRUE;
            case IDC_BOOKMARK_MOVE:
                form->Move();
                return TRUE;
            case IDC_BOOKMARK_DELETE:
                form->Remove();
                return TRUE;
            case IDC_BOOKMARK_IMPORT:
            case ID_BOOKMARK_IMPORT_FOLDER:
            case ID_BOOKMARK_EXPORT:
            case ID_BOOKMARK_EXPORT_FOLDER:
                if (!form->destination) {
                    form->BookmarkFileCommand(LOWORD(wParam));
                }
                return TRUE;
            case IDC_BOOKMARK_DEDUPLICATE:
                form->Deduplicate();
                return TRUE;
            case ID_NAV_RELOAD:
                form->Reload();
                return TRUE;
            case IDC_BOOKMARK_REFRESH:
                form->RefreshSelected();
                return TRUE;
            case IDC_BOOKMARK_STOP:
                if (!form->refreshJobs.empty()) {
                    form->StopRefresh(false);
                }
                return TRUE;
            case IDC_BOOKMARK_OPEN:
                form->Open();
                return TRUE;
        }
    }
    return FALSE;
}

/// Stops requests for the previous profile and displays visits from the selected container.
void BookmarksForm::SelectContainer(BrowsingHistory* history) {
    if (!window || destination || edited.history == history) {
        return;
    }
    StopRefresh();
    if (edited.history) {
        edited.history->Detach(window);
    }
    edited.history = history;
    if (history) {
        history->Attach(window);
    }
    UpdateVisits();
    UpdateActions();
}
