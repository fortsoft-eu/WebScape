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

#pragma once

#include "WebScape.h"
#include <cstdint>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>
#include <windows.h>
#include <string_view>

enum BookmarkIcon {
    BookmarkEmptyFolder,
    BookmarkFullFolder,
    BookmarkHttps,
    BookmarkHttp,
    BookmarkGopher,
    BookmarkFeed,
    BookmarkImage,
    BookmarkDocument,
    BookmarkTextDocument,
    BookmarkPdf,
    BookmarkPodcastFolder,
    BookmarkFeedFolder,
    BookmarkGopherFolder,
    BookmarkNntpFolder,
    BookmarkOpenFolder,
    BookmarkOpenEmptyFolder,
    BookmarkOpenPodcastFolder,
    BookmarkOpenFeedFolder,
    BookmarkOpenGopherFolder,
    BookmarkOpenNntpFolder,
    BookmarkRefreshError
};

inline constexpr int BookmarkIconIndices[] = {
    EmptyFolderIconIndex,
    FullFolderIconIndex,
    HttpsBookmarkIconIndex,
    HttpBookmarkIconIndex,
    GopherBookmarkIconIndex,
    FeedBookmarkIconIndex,
    ImageBookmarkIconIndex,
    DocumentIconIndex,
    TextDocumentIconIndex,
    PdfIconIndex,
    PodcastFolderIconIndex,
    FeedFolderIconIndex,
    GopherFolderIconIndex,
    BlueFolderIconIndex,
    OpenFolderIconIndex,
    OpenEmptyFolderIconIndex,
    OpenPodcastFolderIconIndex,
    OpenFeedFolderIconIndex,
    OpenGopherFolderIconIndex,
    OpenBlueFolderIconIndex,
    BookmarkRefreshErrorIconIndex
};

inline constexpr std::span<const int> BookmarkMenuIconIndices{ BookmarkIconIndices, BookmarkOpenFolder };

using BookmarkFolders = std::unordered_map<unsigned int, BookmarkIcon>;

BookmarkIcon BookmarkFolderIcon(const BookmarkFolders& populated, unsigned int id, bool expanded = false);

inline constexpr size_t NativeBookmarkMenuCapacity = 1000;
inline constexpr size_t BookmarkRootReservedItems = 5;

/// Returns the item capacity of a folder, allowing for commands in the root menu.
size_t BookmarkFolderCapacity(unsigned int folder);

struct VisitCounts;

struct Bookmark {
    std::wstring url;
    std::wstring title;
    unsigned int id = 0;
    unsigned int parent = 0;
    bool folder = false;
    PageContent content = PageContent::Unknown;
    bool expanded = true;
    INT64 added = 0;
    INT64 updated = added;
    INT64 visits = 0;
    INT64 lastVisit = 0;
    INT64 lastVisitTime = 0;
    bool CountVisits(const VisitCounts& counts);
    const wchar_t* Label() const;
    BookmarkIcon Icon(const BookmarkFolders& populated) const;
};

using BookmarkChildren = std::unordered_map<unsigned int, std::vector<const Bookmark*>>;
using BookmarkExpansion = std::unordered_map<unsigned int, bool>;

class BrowsingHistory;

/// Maintains the bookmark tree, its saved revision and the edits made before the next save.
class BookmarkManager {

public:
    bool Load(bool loadLegacy = true);
    BrowsingHistory* history = nullptr;
    bool UpdateVisits();
    bool RetainVisits(BrowsingHistory& scope) const;

    /// Exports the whole tree when the selection is empty. The optional count excludes folders.
    HRESULT ExportXml(const std::wstring& path, std::span<const unsigned int> selection = {},
        size_t* exported = nullptr, bool shared = false) const;

    /// Returns a view of the selected branches whose pointers refer to this manager's bookmarks.
    BookmarkChildren ExportChildren(std::span<const unsigned int> selection) const;

    /// Consumes entries in parent-first order. Parent zero selects the root of the destination tree.
    bool ImportTree(std::vector<Bookmark>& incoming, unsigned int parent, size_t& added, bool* folderFull,
        bool expanded = true);

    /// Merges a WebScape XML file under parent and reports the number of new bookmarks.
    bool ImportXml(const std::wstring& path, size_t& added, bool* folderFull = nullptr,
        unsigned int parent = 0);

    /// Imports a Firefox JSON backup under parent and reports whether a folder reached its limit.
    bool ImportFirefox(const std::wstring& path, size_t& added, bool* folderFull = nullptr,
        unsigned int parent = 0);
    bool Add(const std::wstring& url, const std::wstring& title, PageContent content);
    bool UpdateContent(const std::wstring& address, PageContent content);
    bool AddTabs(std::span<const Bookmark> tabs, bool& folderFull);
    bool Remove(const std::wstring& url);
    bool Contains(const std::wstring& url) const;
    bool HasRoom(unsigned int parent) const;
    bool CreateItem(bool folder, const std::wstring& title, unsigned int parent, unsigned int& created);
    bool Rename(unsigned int id, const std::wstring& title);
    bool SetAddress(unsigned int id, const std::wstring& address, PageContent content = PageContent::Unknown,
        bool refreshed = false);
    void BeginEdit();
    bool Apply(const BookmarkManager& original, BookmarkManager edited);
    void UpdateExpansion(const BookmarkExpansion& expansion);
    bool SaveExpansion(const BookmarkManager& edited) const;
    bool RootExpanded() const;
    bool SetExpanded(unsigned int id, bool expanded);
    bool Move(unsigned int id, unsigned int parent);
    bool Move(std::span<const unsigned int> ids, unsigned int parent, bool* folderFull = nullptr);
    bool RemoveItems(std::span<const unsigned int> ids);
    bool Deduplicate(size_t& removed, size_t& moved);
    const Bookmark* Find(unsigned int id) const;
    const Bookmark* FindDuplicate(unsigned int id, const std::wstring& url) const;
    std::wstring HighlightedAddress(HMENU menu) const;
    const std::vector<Bookmark>& Items() const;
    BookmarkChildren IndexChildren(BookmarkFolders* populated = nullptr) const;
    std::uint64_t Revision() const;
    std::wstring Path() const;

private:
    bool LoadLegacy();
    bool Save();
    bool CommitImport(std::vector<Bookmark>& merged, bool* folderFull);
    bool Commit(const std::vector<Bookmark>& previous, bool sortItems = true);
    bool ValidParent(unsigned int parent) const;
    bool NameAvailable(const std::wstring& title, unsigned int parent, unsigned int except = 0) const;
    unsigned int NextId() const;

    std::vector<Bookmark> items;
    std::wstring loadedFile;
    BY_HANDLE_FILE_INFORMATION loadedInformation = {};
    std::uint64_t revision = 0;
    bool metadataPending = false;
    bool deferredSave = false;
    bool rootExpanded = true;
};
