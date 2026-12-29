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

#include "BookmarksForm.h"
#include "BrowserDialogs.h"
#include "Localization.h"
#include "SystemDialogTemplate.h"
#include "WebScape.h"
#include "SettingsStorage.h"
#include "BrowserFrame.h"
#include <algorithm>
#include <exception>
#include <functional>
#include "resource.h"
#include <shellapi.h>
#include <shobjidl.h>
#include <string_view>
#include <windowsx.h>
#include <wrl.h>

using Microsoft::WRL::ComPtr;

static const UINT bookmarkLabelMessage = WM_APP + 79;
static const UINT bookmarksMetricsMessage = WM_APP + 25;
static constexpr UINT_PTR BookmarkEditTimer = 513;
static constexpr UINT_PTR BookmarkRefreshTimer = 514;
static constexpr DWORD TreeUpdateSliceMilliseconds = 8;
static constexpr int BookmarkActions[] = {
    IDC_BOOKMARK_OPEN,
    IDC_BOOKMARK_REFRESH,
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
    icon.cChildren = hasChildren;
    icon.hItem = node;
    icon.iImage = image;
    icon.iSelectedImage = image;
    TreeView_SetItem(tree, &icon);
}

BookmarkIcon BookmarksForm::TreeIcon(const Bookmark& item) const {
    return refreshErrors.contains(item.id) ? BookmarkRefreshError : item.Icon(populatedFolders);
}

void BookmarksForm::UpdateBookmarkIcon(HWND tree, HTREEITEM node, const Bookmark& item) const {
    if (node) {
        SetBookmarkTreeIcon(tree, node, TreeIcon(item));
        node = TreeView_GetParent(tree, node);
    } else {
        const Bookmark* parent = &item;
        while (parent && !node) {
            node = FindTreeItem(tree, parent->parent);
            parent = bookmarks->Find(parent->parent);
        }
    }
    UpdateFolderBranch(tree, node);
}

/// Chooses the appropriate icon for the folder's contents and expansion state.
void BookmarksForm::UpdateFolderIcon(HWND tree, HTREEITEM folder) const {
    unsigned int id = ItemId(folder);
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

/// Returns the handle of the bookmarks manager window.
HWND BookmarksForm::GetWindow() const {
    return window;
}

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

void BookmarksForm::SelectFindItem(DWORD position) {
    if (editJob || populating) {
        return;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM node = nullptr;
    for (const FindItem& item : findIndex.items) {
        if (position <= item.end) {
            node = FindTreeItem(tree, item.id, true);
            break;
        }
    }
    if (node && StageEdits()) {
        TreeView_EnsureVisible(tree, node);
        selection.SelectNode(node, false, false);
        SelectionChanged();
    }
}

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
                Reload();
            }
        }
        return true;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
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
                case VK_ESCAPE:
                    TreeView_EndEditLabelNow(tree, TRUE);
                    return true;
                case VK_TAB:
                    return IsDialogMessageW(window, &message) != FALSE;
            }
        }
        return false;
    }
    if (message.message == WM_KEYDOWN) {
        if (dragging && message.wParam == VK_ESCAPE) {
            EndDrag(false);
            return true;
        }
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
    if (!ConfirmChanges()) {
        return;
    }
    BookmarkManager loaded;
    if (!loaded.Load(false)) {
        MessageBoxW(window, T(TXT_BOOKMARKS_COULD_NOT_BE_LOADED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    unsigned int selected = SelectedId();
    const Bookmark* previous = original->Find(selected);
    const Bookmark* current = loaded.Find(selected);
    if (!previous || !current || current->title != previous->title || current->url != previous->url) {
        selected = 0;
    }
    StopRefresh();
    *savedBookmarks = std::move(loaded);
    BeginEdit();
    Populate(selected);
    PostMessageW(browserWindow, BOOKMARKS_CHANGED, 0, 0);
}

static bool BookmarkFieldInUse(HWND field) {
    if (GetFocus() == field || GetCapture() == field) {
        return true;
    }
    POINT point = {};
    return GetCursorPos(&point) && WindowFromPoint(point) == field;
}

void BookmarksForm::RefreshSelected() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (!ConfirmLabelEdit(tree) || !StageEdits()) {
        return;
    }
    size_t queued = refreshQueue.size();
    for (HTREEITEM node : selection.SelectedNodes()) {
        unsigned int id = ItemId(node);
        if (refreshIds.contains(id)) {
            continue;
        }
        const Bookmark* item = bookmarks->Find(id);
        if (item && !item->url.empty()) {
            refreshIds.insert(id);
            refreshQueue.push_back(*item);
        }
    }
    if (refreshQueue.size() == queued) {
        return;
    }
    if (!queued) {
        if (!SetTimer(window, BookmarkRefreshTimer, 100, nullptr)) {
            StopRefresh();
            Failure();
            return;
        }
        refreshCount = 0;
        failedRefreshes = 0;
    }
    refreshCount += refreshQueue.size() - queued;
    if (request) {
        UpdateActions();
    } else {
        AdvanceRefresh();
    }
}

void BookmarksForm::StopRefresh() {
    KillTimer(window, BookmarkRefreshTimer);
    CloseRequest();
    refreshQueue.clear();
    refreshIds.clear();
    refreshErrors.clear();
    refreshCount = 0;
    pendingFields = false;
}

void BookmarksForm::CloseRequest() {
    if (request) {
        request->Close();
        request.Reset();
    }
}

void BookmarksForm::DiscardRefreshes() {
    if (refreshQueue.empty() && refreshErrors.empty()) {
        return;
    }
    std::unordered_set<unsigned int> remaining;
    std::unordered_set<unsigned int> errors;
    for (const Bookmark& item : bookmarks->Items()) {
        if (refreshIds.contains(item.id)) {
            remaining.insert(item.id);
        }
        if (refreshErrors.contains(item.id)) {
            errors.insert(item.id);
        }
    }
    refreshErrors.swap(errors);
    for (std::deque<Bookmark>::iterator item = refreshQueue.begin(); item != refreshQueue.end();) {
        if (!remaining.contains(item->id)) {
            if (item == refreshQueue.begin()) {
                CloseRequest();
            }
            item = refreshQueue.erase(item);
            --refreshCount;
        } else {
            ++item;
        }
    }
    if (refreshQueue.empty()) {
        refreshIds.clear();
    } else {
        refreshIds.swap(remaining);
    }
}

void BookmarksForm::AdvanceRefresh() {
    if (editJob || dragging || populating || !IsWindowEnabled(window)) {
        return;
    }
    if (pendingFields) {
        UpdateRefreshFields();
        if (refreshQueue.empty() && pendingFields && !refreshCount) {
            return;
        }
    }
    if (request) {
        if (!request->Ready()) {
            return;
        }
        Bookmark result;
        FinishRefresh(request->Read(result) ? &result : nullptr);
    }
    if (!refreshQueue.empty()) {
        request = Microsoft::WRL::Make<BookmarkRequest>();
        ICoreWebView2Environment* environment = BrowserFrame::SharedEnvironment(browserWindow);
        if (!request || !request->Start(window, environment, refreshQueue.front().url)) {
            FinishRefresh(nullptr);
        }
    }
    if (refreshQueue.empty() && !pendingFields) {
        KillTimer(window, BookmarkRefreshTimer);
    }
    UpdateActions();
    if (refreshQueue.empty() && refreshCount) {
        refreshIds.clear();
        refreshCount = 0;
    }
}

void BookmarksForm::FinishRefresh(const Bookmark* result) {
    const Bookmark& previous = refreshQueue.front();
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
    CloseRequest();
    refreshQueue.pop_front();
}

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
            && bookmarks->SetAddress(item->id, result.url, result.content)
            && (item->url != previous.url || item->content != content)) {
        treeChildren = bookmarks->IndexChildren(&populatedFolders);
        UpdateBookmarkIcon(tree, node, *item);
    } else if (cleared && node) {
        SetBookmarkTreeIcon(tree, node, item->Icon(populatedFolders));
    }
    if (current) {
        UpdateRefreshFields();
    }
}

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
    if (refreshQueue.empty()) {
        SetStatusLink(status, T(TXT_BOOKMARKS_SAVED));
    }
    return true;
}

/// Enables commands according to the current selection and edit state.
void BookmarksForm::UpdateActions(HWND changed) {
    if (window && !destination && !editJob) {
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
        if (!refreshQueue.empty()) {
            const std::wstring& address = request ? request->Address() : refreshQueue.front().url;
            size_t current = refreshCount - refreshQueue.size() + 1;
            wchar_t progress[80] = {};
            swprintf_s(progress, T(TXT_BOOKMARK_REFRESH_PROGRESS), current, refreshCount);
            message = std::wstring(progress) + L"   " + address;
            tip = address.c_str();
        } else if (refreshCount) {
            wchar_t result[128] = {};
            swprintf_s(result, T(TXT_BOOKMARK_REFRESH_RESULT), refreshCount, refreshCount - failedRefreshes,
                failedRefreshes);
            message = std::wstring(T(TXT_NAVIGATION_COMPLETE)) + L"   " + result;
            tip = message.c_str();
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
                SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), FALSE);
            }
        }
        if (font) {
            DeleteObject(font);
        }
        font = replacement;
    }
    UpdateImages();
    if (!destination) {
        Layout();
    }
}

/// Updates the status bar of the bookmarks manager.
void BookmarksForm::UpdateStatus() const {
    if (status && !IsIconic(window)) {
        UpdateStatusIndicators(status);
    }
}

/// Sizes the bookmark tree, editing fields and action buttons.
void BookmarksForm::Layout() {
    if (!window || destination || !status || IsIconic(window)) {
        return;
    }
    RECT client = {};
    GetClientRect(window, &client);
    RECT units = { 8, 6, 80, 12 };
    MapDialogRect(window, &units);
    SIZE actionSize = { units.right, units.bottom };
    for (int id : BookmarkActions) {
        SIZE size = PreferredButtonSize(GetDlgItem(window, id), actionSize);
        actionSize.cx = std::max(actionSize.cx, size.cx);
        actionSize.cy = std::max(actionSize.cy, size.cy);
    }
    RECT commandUnits = { 0, 8, 43, 12 };
    MapDialogRect(window, &commandUnits);
    SIZE commandSize = { commandUnits.right, commandUnits.bottom };
    for (int id : BookmarkCommands) {
        SIZE size = PreferredButtonSize(GetDlgItem(window, id), commandSize);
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
        commandLeft -= units.top;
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
    PlaceControl(GetDlgItem(window, IDC_BOOKMARK_TREE), units.left, commandUnits.top,
        actionLeft - 2 * units.left, fieldTop - units.top - commandUnits.top);
    RECT minimum = { 0, 0, 380, 258 };
    MapDialogRect(window, &minimum);
    minimum.right += actionSize.cx - units.right;
    int commandsWidth = commandCount * commandSize.cx + (commandCount - 1) * units.top;
    minimum.right = std::max(minimum.right, commandsWidth + 2 * units.left);
    RECT outer = {};
    GetWindowRect(window, &outer);
    minimumWidth = minimum.right + outer.right - outer.left - client.right;
    int contentHeight = std::max(minimum.bottom + statusHeight, actionTop + client.bottom - fieldTop);
    minimumHeight = contentHeight + outer.bottom - outer.top - client.bottom;
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

/// Refreshes the bookmarks controls for the selected interface language.
void BookmarksForm::RefreshLanguage() {
    if (!window || destination) {
        return;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    TVITEMW root = {};
    root.mask = TVIF_TEXT;
    root.hItem = TreeView_GetRoot(tree);
    root.pszText = const_cast<PWSTR>(T(TXT_BOOKMARKS));
    TreeView_SetItem(tree, &root);
    std::wstring title = FormatWindowTitle(TXT_MANAGE_BOOKMARKS);
    SetWindowTextW(window, title.c_str());
    SetDlgItemTextW(window, IDC_BOOKMARK_OPEN, T(TXT_OPEN));
    SetDlgItemTextW(window, IDC_BOOKMARK_REFRESH, T(TXT_BOOKMARK_REFRESH));
    SetDlgItemTextW(window, IDC_BOOKMARK_NEW, T(TXT_NEW_BOOKMARK));
    SetDlgItemTextW(window, IDC_BOOKMARK_NEWFOLDER, T(TXT_NEW_FOLDER));
    SetDlgItemTextW(window, IDC_BOOKMARK_RENAME, T(TXT_RENAME));
    SetDlgItemTextW(window, IDC_BOOKMARK_MOVE, T(TXT_MOVE));
    SetDlgItemTextW(window, IDC_BOOKMARK_DELETE, T(TXT_DELETE));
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
        && (!selection.Attach(tree)
            || !SetWindowSubclass(tree, TreeProc, 1, reinterpret_cast<DWORD_PTR>(this)))) {
        Failure();
        Close(false);
        return;
    }
    UpdateImages();
    if (!destination) {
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
void BookmarksForm::QueueChildren(HTREEITEM parent, unsigned int id, bool expanded) {
    BookmarkChildren::const_iterator found = treeChildren.find(id);
    if (found == treeChildren.end()) {
        return;
    }
    if (expanded) {
        treeLevels.push_back(TreeLevel{ &found->second, parent, found->second.size() });
    } else {
        UpdateFolderIcon(GetDlgItem(window, IDC_BOOKMARK_TREE), parent);
    }
}

void BookmarksForm::LoadChildren(HWND tree, HTREEITEM parent) {
    if (destination || populating || editJob || TreeView_GetChild(tree, parent)) {
        return;
    }
    populating = true;
    QueueChildren(parent, ItemId(parent), true);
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
    selection.ResetSelection();
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    if (editJob && editJob->items.empty()) {
        editJob->firstVisible = ItemId(TreeView_GetFirstVisible(tree));
    }
    SendMessageW(tree, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(tree);
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    TVINSERTSTRUCTW root = {};
    root.hParent = TVI_ROOT;
    root.hInsertAfter = TVI_LAST;
    root.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    root.item.pszText = const_cast<PWSTR>(T(TXT_BOOKMARKS));
    root.item.iImage = BookmarkFolderIcon(populatedFolders, 0);
    root.item.iSelectedImage = root.item.iImage;
    HTREEITEM rootItem = TreeView_InsertItem(tree, &root);
    if (rootItem) {
        QueueChildren(rootItem, 0, destination || bookmarks->RootExpanded());
    }
}

/// Finds an existing native tree item by bookmark identifier.
HTREEITEM BookmarksForm::FindTreeItem(HWND tree, unsigned int id, bool reveal) const {
    if (!id) {
        return TreeView_GetRoot(tree);
    }
    const Bookmark* item = bookmarks->Find(id);
    if (!item) {
        return nullptr;
    }
    HTREEITEM parent = FindTreeItem(tree, item->parent, reveal);
    if (!parent) {
        return nullptr;
    }
    if (reveal && !(TreeView_GetItemState(tree, parent, TVIS_EXPANDED) & TVIS_EXPANDED)) {
        TreeView_Expand(tree, parent, TVE_EXPAND);
    }
    for (HTREEITEM child = TreeView_GetChild(tree, parent);
            child;
            child = TreeView_GetNextSibling(tree, child)) {
        if (ItemId(child) == id) {
            return child;
        }
    }
    return nullptr;
}

/// Adds children that are missing from the current folder view.
bool BookmarksForm::InsertMissingChildren(HWND tree, HTREEITEM parent, unsigned int id) {
    BookmarkChildren::const_iterator children = treeChildren.find(id);
    if (!parent || children == treeChildren.end()) {
        return false;
    }
    HTREEITEM sibling = TreeView_GetChild(tree, parent);
    const Bookmark* folder = id ? bookmarks->Find(id) : nullptr;
    bool openEmpty = !sibling && (folder ? folder->expanded : bookmarks->RootExpanded());
    if (!sibling && !openEmpty) {
        UpdateFolderBranch(tree, parent);
        populatedSelection = parent;
        return true;
    }
    HTREEITEM after = TVI_FIRST;
    for (const Bookmark* item : children->second) {
        bool moved = editJob && editJob->restoring.contains(item->id);
        if (sibling && ItemId(sibling) == item->id) {
            after = sibling;
            sibling = TreeView_GetNextSibling(tree, sibling);
        } else {
            if (!moved && item->id != populationSelection) {
                return false;
            }
            after = InsertBookmarkItem(tree, parent, after, *item, TreeIcon(*item));
            if (!after) {
                return false;
            }
            QueueChildren(after, item->id, item->expanded);
        }
        if (item->id == populationSelection) {
            populatedSelection = after;
        }
    }
    if (openEmpty) {
        TreeView_Expand(tree, parent, TVE_EXPAND);
    }
    UpdateFolderBranch(tree, parent);
    return sibling == nullptr;
}

/// Prepares the tree to display folders affected by a move.
void BookmarksForm::BeginMovePopulation() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM target = FindTreeItem(tree, editJob->parent);
    if (!target) {
        BeginPopulation(editJob->selected);
        return;
    }
    std::unordered_set<HTREEITEM> removed;
    std::unordered_set<HTREEITEM> sources;
    for (HTREEITEM node : selection.SelectedNodes()) {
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
    populatedSelection = nullptr;
    populationViewport = TreeView_GetFirstVisible(tree);
    for (HTREEITEM node = populationViewport; node; node = TreeView_GetParent(tree, node)) {
        if (removed.contains(node)) {
            populationViewport = nullptr;
            break;
        }
    }
    selection.ClearSelection();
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
    if (!InsertMissingChildren(tree, target, editJob->parent)) {
        BeginPopulation(editJob->selected);
    }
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
            QueueChildren(inserted, item.id, destination || item.expanded);
        }
    }
    return true;
}

/// Restores selection and finishes the pending tree update.
void BookmarksForm::CompletePopulation() {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    HTREEITEM caret = populatedSelection ? populatedSelection : TreeView_GetRoot(tree);
    if (destination) {
        TreeView_SelectItem(tree, caret);
    } else {
        caret = VisibleTreeItem(tree, caret);
        bool restoreGroup = editJob && editJob->restoring.contains(ItemId(caret));
        if (restoreGroup) {
            selection.RestoreSelectionCaret(caret);
        } else {
            selection.SelectNode(caret, false, false);
        }
        if (editJob && editJob->items.empty()) {
            populationViewport = FindTreeItem(tree, editJob->firstVisible);
        }
        if (populationViewport) {
            TreeView_SelectSetFirstVisible(tree, populationViewport);
        }
        if (restoreGroup) {
            HTREEITEM parent = TreeView_GetParent(tree, caret);
            for (HTREEITEM node = TreeView_GetChild(tree, parent);
                    node;
                    node = TreeView_GetNextSibling(tree, node)) {
                if (editJob->restoring.contains(ItemId(node))) {
                    selection.AddSelectedNode(node);
                }
            }
        }
    }
    SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(tree, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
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
    if (!destination && selection.SelectedNodes().size() == 1) {
        return selection.SelectedNodes().front();
    }
    return TreeView_GetSelection(GetDlgItem(window, IDC_BOOKMARK_TREE));
}

/// Returns the identifier of the currently selected bookmark entry.
unsigned int BookmarksForm::SelectedId() const {
    return ItemId(SelectedItem());
}

/// Reads the bookmark identifier stored in the tree item.
unsigned int BookmarksForm::ItemId(HTREEITEM selected) const {
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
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
    for (HTREEITEM node : selection.SelectedNodes()) {
        unsigned int id = ItemId(node);
        if (!id) {
            continue;
        }
        HTREEITEM parent = TreeView_GetParent(tree, node);
        while (parent && parent != root && !selection.IsSelected(parent)) {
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
void BookmarksForm::StartEdit(std::vector<unsigned int> items, unsigned int parent, unsigned int selected) {
    std::shared_ptr<EditJob> job = std::make_shared<EditJob>();
    job->edited = edited;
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
    SetEditBusy(true);
}

/// Performs the requested bookmark edit on the worker thread.
DWORD WINAPI BookmarksForm::EditBookmarks(void* context) {
    std::unique_ptr<std::shared_ptr<EditJob>> argument(static_cast<std::shared_ptr<EditJob>*>(context));
    EditJob& job = **argument;
    try {
        if (job.items.empty()) {
            job.succeeded = job.edited.Deduplicate(job.removed, job.moved);
        } else {
            job.restoring.insert(job.items.begin(), job.items.end());
            job.succeeded = job.edited.Move(job.items, job.parent, &job.folderFull);
        }
    } catch (const std::exception& failure) {
        OutputDebugStringW(PRODUCT_NAME L": editing bookmarks failed. ");
        OutputDebugStringA(failure.what());
    }
    job.finished.store(true, std::memory_order_release);
    return 0;
}

/// Updates the window while a background edit is in progress.
void BookmarksForm::SetEditBusy(bool busy) const {
    for (int id : BookmarkActions) {
        EnableWindow(GetDlgItem(window, id), !busy);
    }
    EnableWindow(GetDlgItem(window, IDCANCEL), !busy);
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_TREE), !busy);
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
        if (!editJob->succeeded || editJob->items.empty() && !editJob->removed && !editJob->moved) {
            FinishEdit();
            return;
        }
        edited = std::move(editJob->edited);
        if (editJob->items.empty()) {
            BeginPopulation(editJob->selected);
        } else {
            BeginMovePopulation();
        }
        return;
    }
    HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
    ULONGLONG deadline = GetTickCount64() + TreeUpdateSliceMilliseconds;
    while (InsertNextItem(tree)) {
        if (GetTickCount64() >= deadline) {
            return;
        }
    }
    CompletePopulation();
    FinishEdit();
}

/// Applies the completed edit and refreshes the affected tree items.
void BookmarksForm::FinishEdit() {
    KillTimer(window, BookmarkEditTimer);
    std::shared_ptr<EditJob> job = std::move(editJob);
    if (job->removed) {
        DiscardRefreshes();
    }
    for (const std::pair<const std::wstring, PageContent>& update : pendingContent) {
        UpdateContent(update.first, update.second);
    }
    pendingContent.clear();
    SetEditBusy(false);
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
    selection.FinishClick(true);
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
    if (mouse) {
        TVHITTESTINFO hit = {};
        hit.pt = POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        TreeView_HitTest(tree, &hit);
        form->labelEditTarget = nullptr;
        if (!(hit.flags & TVHT_ONITEMBUTTON) && !form->StageEdits()) {
            return 0;
        }
        HTREEITEM clicked = nullptr;
        if (message == WM_LBUTTONDOWN && hit.flags & TVHT_ONITEM && !(wParam & (MK_CONTROL | MK_SHIFT))) {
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
    if (message == TVM_EXPAND && result) {
        HTREEITEM folder = reinterpret_cast<HTREEITEM>(lParam);
        form->UpdateFolderIcon(tree, folder);
        form->RecordExpansion(tree, folder);
    }
    if (mouse || message == WM_LBUTTONUP || message == WM_KEYDOWN) {
        if (!form->editedItem
                || form->selection.SelectedNodes().size() != 1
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
void BookmarksForm::SelectionChanged() {
    if (destination || populating || editJob) {
        return;
    }
    const std::vector<HTREEITEM>& nodes = selection.SelectedNodes();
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
    pendingFields = false;
    displayedName = single ? item->title : L"";
    displayedAddress = single ? item->url : L"";
    SetDlgItemTextW(window, IDC_BOOKMARK_NAME, displayedName.c_str());
    EnableWindow(GetDlgItem(window, IDC_BOOKMARK_URL), single && !item->folder);
    SetDlgItemTextW(window, IDC_BOOKMARK_URL, displayedAddress.c_str());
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
    std::wstring name;
    if (folder) {
        BookmarkNameForm form;
        if (!form.Show(window, instance, T(TXT_NEW_FOLDER_NOVA_SLOZKA), name)) {
            return;
        }
    }
    unsigned int created = 0;
    if (!bookmarks->CreateItem(folder, name, parent, created)) {
        Failure();
        return;
    }
    if (!node) {
        node = TreeView_GetRoot(tree);
    }
    bookmarks->SetExpanded(parent, true);
    populating = true;
    populatedSelection = nullptr;
    populationSelection = created;
    populationViewport = nullptr;
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    if (InsertMissingChildren(tree, node, parent)) {
        TreeView_Expand(tree, node, TVE_EXPAND);
        CompletePopulation();
    } else {
        Populate(created);
    }
    if (!folder) {
        SetFocus(GetDlgItem(window, IDC_BOOKMARK_NAME));
    }
}

/// Prompts for and applies a replacement name for the selected entry.
void BookmarksForm::Rename() {
    if (selection.SelectedNodes().size() != 1) {
        return;
    }
    if (!StageEdits()) {
        return;
    }
    if (bookmarks->Find(SelectedId())) {
        HWND tree = GetDlgItem(window, IDC_BOOKMARK_TREE);
        lastClickedItem = nullptr;
        SetFocus(tree);
        labelEditTarget = selection.SelectedNodes().front();
        TreeView_EditLabel(tree, labelEditTarget);
        labelEditTarget = nullptr;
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
    while (next && selection.IsSelected(next)) {
        next = TreeView_GetNextSibling(tree, next);
    }
    if (!next) {
        next = TreeView_GetPrevSibling(tree, first);
        while (next && selection.IsSelected(next)) {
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
    selection.SelectNode(next, false, false);
    std::unordered_set<HTREEITEM> parents;
    for (HTREEITEM node : nodes) {
        parents.insert(TreeView_GetParent(tree, node));
        if (!TreeView_DeleteItem(tree, node)) {
            Populate(ItemId(next));
            return;
        }
    }
    treeChildren = bookmarks->IndexChildren(&populatedFolders);
    for (HTREEITEM parent : parents) {
        UpdateFolderBranch(tree, parent);
    }
    populating = false;
    SelectionChanged();
}

/// Prompts for a Firefox backup and imports it into the bookmark tree.
void BookmarksForm::Import() {
    if (!StageEdits()) {
        return;
    }
    ComPtr<IFileOpenDialog> dialog;
    HRESULT result = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (SUCCEEDED(result)) {
        const COMDLG_FILTERSPEC types[] = {
            COMDLG_FILTERSPEC{ T(TXT_FIREFOX_BOOKMARK_BACKUP_JSON), L"*.json" }
        };
        result = dialog->SetFileTypes(ARRAYSIZE(types), types);
    }
    if (SUCCEEDED(result)) {
        result = dialog->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
    }
    if (SUCCEEDED(result)) {
        result = dialog->Show(window);
    }
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return;
    }
    ComPtr<IShellItem> item;
    if (SUCCEEDED(result)) {
        result = dialog->GetResult(&item);
    }
    PWSTR path = nullptr;
    if (SUCCEEDED(result)) {
        result = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
    }
    size_t added = 0;
    std::uint64_t revision = bookmarks->Revision();
    bool folderFull = false;
    bool imported = SUCCEEDED(result) && bookmarks->ImportFirefox(path, added, &folderFull);
    CoTaskMemFree(path);
    if (folderFull) {
        MessageBoxW(window, T(TXT_BOOKMARK_FOLDER_LIMIT), T(TXT_MANAGE_BOOKMARKS),
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!imported) {
        MessageBoxW(window, T(TXT_THE_FIREFOX_BOOKMARK_BACKUP_COULD_NOT_BE_IMPORTED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
        return;
    }
    if (bookmarks->Revision() != revision) {
        Populate(SelectedId());
    }
    std::wstring message = T(TXT_LINKS_ADDED) + std::to_wstring(added);
    MessageBoxW(window, message.c_str(), T(TXT_IMPORT_BOOKMARKS), MB_OK | MB_ICONINFORMATION);
}

/// Opens the bookmark selected in the manager.
void BookmarksForm::Open() {
    if (selection.SelectedNodes().size() != 1) {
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
            CenterBrowserDialog(handle);
        }
        return TRUE;
    }
    if (!form) {
        return FALSE;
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
    if (message == WM_TIMER && wParam == BookmarkRefreshTimer) {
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
        form->StopRefresh();
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(handle, DWLP_USER, 0);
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
        form->status = nullptr;
        form->window = nullptr;
        form->browserWindow = nullptr;
    }
    if (message == WM_NOTIFY) {
        NMHDR* header = reinterpret_cast<NMHDR*>(lParam);
        if (header->idFrom == IDC_BOOKMARK_TREE) {
            if (header->code == NM_CUSTOMDRAW && !form->destination) {
                NMTVCUSTOMDRAW* draw = reinterpret_cast<NMTVCUSTOMDRAW*>(lParam);
                SetWindowLongPtrW(handle, DWLP_MSGRESULT, form->selection.CustomDraw(*draw));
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
                form->selection.FinishClick(false);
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
                    && form->selection.SelectedNodes().size() == 1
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
                    if (form->selection.SelectionChanged(*notification)) {
                        form->SelectionChanged();
                    }
                }
            } else if (header->code == NM_DBLCLK && !form->destination) {
                DWORD position = GetMessagePos();
                TVHITTESTINFO hit = {};
                hit.pt.x = GET_X_LPARAM(position);
                hit.pt.y = GET_Y_LPARAM(position);
                ScreenToClient(header->hwndFrom, &hit.pt);
                if (TreeView_HitTest(header->hwndFrom, &hit) && hit.flags & TVHT_ONITEM) {
                    form->Open();
                }
            }
        }
    }
    if (message == WM_COMMAND) {
        HWND source = reinterpret_cast<HWND>(lParam);
        if (source && source != GetDlgItem(handle, LOWORD(wParam))) {
            return FALSE;
        }
        if (form->editJob) {
            if (LOWORD(wParam) == IDC_BOOKMARK_SAVE && HIWORD(wParam) == BN_CLICKED) {
                form->editJob->saveRequested = true;
            }
            return TRUE;
        }
        if (HIWORD(wParam) == EN_CHANGE
                && (LOWORD(wParam) == IDC_BOOKMARK_NAME || LOWORD(wParam) == IDC_BOOKMARK_URL)) {
            form->UpdateActions(source);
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
                if (!form->destination) {
                    form->Import();
                }
                return TRUE;
            case IDC_BOOKMARK_DEDUPLICATE:
                form->Deduplicate();
                return TRUE;
            case IDC_BOOKMARK_REFRESH:
                form->RefreshSelected();
                return TRUE;
            case IDC_BOOKMARK_OPEN:
                form->Open();
                return TRUE;
        }
    }
    return FALSE;
}
