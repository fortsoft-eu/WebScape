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

#include "BookmarkManager.h"
#include "FeedPreview.h"
#include "Localization.h"
#include "NetworkRules.h"
#include "NativeAddress.h"
#include "SettingsStorage.h"
#include "BrowserProfile.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl.h>
#include <algorithm>
#include <cerrno>
#include <set>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;
using namespace winrt::Windows::Data::Xml::Dom;

struct BookmarkDuplicate {
    size_t kept;
    size_t address;
};

static constexpr unsigned int BookmarkXmlMaximumDepth = 64;

using FirefoxBookmarkAddresses = std::unordered_map<std::wstring, size_t>;
using BookmarkAddressIndex = std::unordered_map<std::wstring_view, BookmarkDuplicate>;
using BookmarkFolderPaths = std::unordered_map<std::wstring, const Bookmark*>;
using BookmarkChildCounts = std::unordered_map<unsigned int, size_t>;
using BookmarkChildIndices = std::unordered_map<unsigned int, std::vector<size_t>>;
using BookmarkFolderDepths = std::unordered_map<unsigned int, unsigned int>;
using ChangedFolders = std::unordered_set<unsigned int>;

static constexpr std::wstring_view ImageExtensions[] = {
    L".apng",
    L".avif",
    L".bmp",
    L".gif",
    L".ico",
    L".jfif",
    L".jpeg",
    L".jpg",
    L".png",
    L".svg",
    L".svgz",
    L".tif",
    L".tiff",
    L".webp"
};

/// Returns the item capacity of a folder, allowing for commands in the root menu.
size_t BookmarkFolderCapacity(unsigned int folder) {
    if (folder == 0) {
        return NativeBookmarkMenuCapacity - BookmarkRootReservedItems;
    }
    return NativeBookmarkMenuCapacity;
}

/// Compares two equally long parts of a bookmark address without regard to case.
static bool SameBookmarkPart(std::wstring_view part, std::wstring_view value) {
    return part.size() == value.size() && _wcsnicmp(part.data(), value.data(), value.size()) == 0;
}

/// Chooses the appropriate folder icon for the tree or menu.
BookmarkIcon BookmarkFolderIcon(const BookmarkFolders& populated, unsigned int id, bool expanded) {
    BookmarkFolders::const_iterator found = populated.find(id);
    if (found == populated.end()) {
        if (expanded) {
            return BookmarkOpenEmptyFolder;
        }
        return BookmarkEmptyFolder;
    }
    if (!expanded) {
        return found->second;
    }
    switch (found->second) {
        case BookmarkPodcastFolder:
            return BookmarkOpenPodcastFolder;
        case BookmarkFeedFolder:
            return BookmarkOpenFeedFolder;
        case BookmarkGopherFolder:
            return BookmarkOpenGopherFolder;
        case BookmarkNntpFolder:
            return BookmarkOpenNntpFolder;
        default:
            return BookmarkOpenFolder;
    }
}

/// Uses the document actually displayed, consulting the filename only for unvisited destinations.
static BookmarkIcon BookmarkPageIcon(std::wstring_view address, PageContent content) {
    const NativeService* service = NativeText::FindService(address);
    if (service && service->protocol == NativeProtocol::Nntp) {
        return BookmarkTextDocument;
    }
    if (IsFeedContent(content)) {
        return BookmarkFeed;
    }
    if (content == PageContent::Image) {
        return BookmarkImage;
    }
    if (content == PageContent::Pdf) {
        return BookmarkPdf;
    }
    address = address.substr(0, address.find(L'#'));
    size_t question = address.find(L'?');
    std::wstring_view path = address.substr(0, question);
    std::wstring_view query;
    if (question != std::wstring_view::npos) {
        query = address.substr(question + 1);
    }
    std::wstring_view scheme;
    size_t colon = path.find(L':');
    if (colon != std::wstring_view::npos) {
        scheme = path.substr(0, colon);
        path.remove_prefix(colon + 1);
    }
    if (path.starts_with(L"//")) {
        size_t slash = path.find(L'/', 2);
        if (slash == std::wstring_view::npos) {
            path = std::wstring_view{};
        } else {
            path = path.substr(slash);
        }
    }
    if (service) {
        NativeProtocol protocol = service->protocol;
        if (NativeText::IsMailbox(protocol) || protocol == NativeProtocol::Finger) {
            return BookmarkGopher;
        }
        if (content == PageContent::Unknown && NativeText::IsGopher(protocol) && path.starts_with(L"/P")) {
            return BookmarkPdf;
        }
    }
    std::wstring_view name = path.substr(path.find_last_of(L"/\\") + 1);
    size_t dot = name.find_last_of(L'.');
    if (content == PageContent::Unknown && dot != std::wstring_view::npos) {
        std::wstring_view suffix = name.substr(dot);
        if (SameBookmarkPart(suffix, L".pdf")) {
            return BookmarkPdf;
        }
        for (std::wstring_view extension : ImageExtensions) {
            if (SameBookmarkPart(suffix, extension)) {
                return BookmarkImage;
            }
        }
    }
    bool directory = service && path.ends_with(L'/');
    if (SameBookmarkPart(scheme, L"feed")
            || content == PageContent::Unknown && !directory && FeedPreview::IsFeedAddress(path, query)) {
        return BookmarkFeed;
    }
    if (SameBookmarkPart(scheme, L"https")) {
        return BookmarkHttps;
    }
    if (SameBookmarkPart(scheme, L"http")) {
        return BookmarkHttp;
    }
    if (service) {
        if (NativeText::IsFileService(service->protocol)) {
            return BookmarkTextDocument;
        }
        return BookmarkGopher;
    }
    return BookmarkDocument;
}

/// Returns the title or the localized placeholder for an untitled bookmark.
const wchar_t* Bookmark::Label() const {
    return title.empty() ? T(TXT_UNTITLED) : title.c_str();
}

/// Supplies the same icon to the bookmarks menu and the manager tree.
BookmarkIcon Bookmark::Icon(const BookmarkFolders& populated) const {
    if (folder) {
        return BookmarkFolderIcon(populated, id);
    }
    return BookmarkPageIcon(url, content);
}

/// Preserves podcast status and content that overrides the icon inferred from the address.
static PageContent BookmarkOverride(const std::wstring& address, PageContent content) {
    if (content == PageContent::Podcast) {
        return content;
    }
    if (content == PageContent::Unknown
            || BookmarkPageIcon(address, content) == BookmarkPageIcon(address, PageContent::Unknown)) {
        return PageContent::Unknown;
    }
    return content;
}

/// Orders folders before other entries and compares their display names naturally.
static bool CompareBookmarks(const Bookmark& first, const Bookmark& second) {
    if (first.folder != second.folder) {
        return first.folder;
    }
    int order = StrCmpLogicalW(first.title.c_str(), second.title.c_str());
    if (order == 0) {
        return first.url < second.url;
    }
    return order < 0;
}

/// Records a bookmark failure and returns an unsuccessful result to the caller.
static bool BookmarkFailure(const wchar_t* operation, HRESULT error) {
    wchar_t message[256] = {};
    swprintf_s(message, PRODUCT_NAME L": %ls: 0x%08X\n", operation, static_cast<unsigned int>(error));
    OutputDebugStringW(message);
    return false;
}

/// Normalizes an address before storing it as a bookmark.
static std::wstring BookmarkAddress(const std::wstring& input) {
    std::wstring address = BuildNavigationTarget(input);
    if (address == InitialPage) {
        return {};
    }
    return address;
}

/// Produces the bookmark comparison key, ignoring a final slash where applicable.
static std::wstring_view BookmarkAddressKey(std::wstring_view address) {
    if (address.size() > 1
            && address.back() == L'/'
            && address[address.size() - 2] != L'/'
            && address.find_first_of(L"?#") == std::wstring_view::npos) {
        address.remove_suffix(1);
    }
    return address;
}

/// Trims the title entered for a bookmark or folder.
static std::wstring BookmarkName(const std::wstring& input) {
    size_t first = input.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
        return {};
    }
    size_t last = input.find_last_not_of(L" \t\r\n");
    return input.substr(first, last - first + 1);
}

/// Returns the path of the bookmark XML file.
std::wstring BookmarkManager::Path() const {
    PWSTR roaming = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming);
    if (FAILED(result)) {
        BookmarkFailure(L"Locate bookmarks XML", result);
        return {};
    }
    std::wstring path = std::wstring(roaming) + L"\\" PRODUCT_PATH L"\\bookmarks.xml";
    CoTaskMemFree(roaming);
    return path;
}

/// Compares folder names using the Windows natural sort order.
static bool CompareFolderNames(const std::wstring& first, const std::wstring& second) {
    return CompareStringOrdinal(first.c_str(), -1, second.c_str(), -1, TRUE) == CSTR_LESS_THAN;
}

/// Indicates whether the two handles refer to the same underlying file.
static bool SameBookmarkFile(const BY_HANDLE_FILE_INFORMATION& first,
    const BY_HANDLE_FILE_INFORMATION& second) {
    return first.dwVolumeSerialNumber == second.dwVolumeSerialNumber
        && first.nFileIndexHigh == second.nFileIndexHigh
        && first.nFileIndexLow == second.nFileIndexLow
        && first.nFileSizeHigh == second.nFileSizeHigh
        && first.nFileSizeLow == second.nFileSizeLow
        && CompareFileTime(&first.ftLastWriteTime, &second.ftLastWriteTime) == 0;
}

/// Uses the same UTC file time units as browsing history.
static INT64 BookmarkTime() {
    FILETIME time = {};
    GetSystemTimeAsFileTime(&time);
    INT64 stamp = 0;
    memcpy(&stamp, &time, sizeof(time));
    return stamp;
}

/// Reads a nonnegative XML value, treating absent or invalid metadata as zero.
static INT64 ReadBookmarkNumber(const XmlElement& element, const wchar_t* name) {
    winrt::hstring value = element.GetAttribute(name);
    if (value.empty()) {
        return 0;
    }
    wchar_t* end = nullptr;
    errno = 0;
    INT64 number = wcstoll(value.c_str(), &end, 10);
    if (*end || number < 0 || errno == ERANGE) {
        return 0;
    }
    return number;
}

/// Reads bookmarked links and nested folders from the XML into the item list.
static void ReadBookmarkChildren(const IXmlNode& element, unsigned int parent, std::vector<Bookmark>& items) {
    std::set<std::wstring, decltype(&CompareFolderNames)> folders(CompareFolderNames);
    for (const IXmlNode& child : element.ChildNodes()) {
        if (child.NodeType() != NodeType::ElementNode) {
            continue;
        }
        XmlElement entry = child.as<XmlElement>();
        std::wstring kind(entry.NodeName());
        Bookmark item;
        item.title = entry.GetAttribute(L"title");
        item.id = static_cast<unsigned int>(items.size()) + 1;
        item.parent = parent;
        item.added = ReadBookmarkNumber(entry, L"added");
        item.updated = ReadBookmarkNumber(entry, L"updated");
        if (kind == L"Page") {
            item.url = std::wstring(entry.GetAttribute(L"url"));
            item.visits = ReadBookmarkNumber(entry, L"visits");
            item.lastVisit = ReadBookmarkNumber(entry, L"lastVisit");
            item.lastVisitTime = ReadBookmarkNumber(entry, L"lastVisitTime");
            winrt::hstring type = entry.GetAttribute(L"content");
            if (type == L"feed") {
                item.content = PageContent::Feed;
            } else if (type == L"podcast") {
                item.content = PageContent::Podcast;
            } else if (type == L"image") {
                item.content = PageContent::Image;
            } else if (type == L"pdf") {
                item.content = PageContent::Pdf;
            } else if (type == L"page") {
                item.content = PageContent::Page;
            }
        } else if (kind == L"Folder") {
            item.folder = true;
            item.title = BookmarkName(item.title);
            if (item.title.empty() || !folders.insert(item.title).second) {
                winrt::throw_hresult(E_INVALIDARG);
            }
            item.expanded = entry.GetAttribute(L"expanded") != L"false";
        } else {
            winrt::throw_hresult(E_INVALIDARG);
        }
        items.push_back(item);
        if (item.folder) {
            ReadBookmarkChildren(child, item.id, items);
        }
    }
}

/// Reads a version 1 Favorites document and returns the saved expansion state of its root.
static bool ReadBookmarkFile(const std::wstring& path, std::vector<Bookmark>& items, const FILETIME& modified,
        bool& migrated) {
    XmlDocument document;
    winrt::check_hresult(LoadXmlFile(path, document, BookmarkXmlMaximumDepth));
    XmlElement root = document.DocumentElement();
    if (!root || root.NodeName() != L"Favorites" || root.GetAttribute(L"version") != L"1") {
        winrt::throw_hresult(E_INVALIDARG);
    }
    ReadBookmarkChildren(root, 0, items);
    INT64 fallback = 0;
    memcpy(&fallback, &modified, sizeof(fallback));
    if (fallback <= 0) {
        fallback = BookmarkTime();
    }
    migrated = false;
    for (Bookmark& item : items) {
        if (!item.added) {
            item.added = fallback;
            migrated = true;
        }
        if (!item.updated) {
            item.updated = fallback;
            migrated = true;
        }
    }
    return root.GetAttribute(L"expanded") != L"false";
}

/// Checks the identity of the current file, including replacements made by another window.
static HRESULT ReadBookmarkInformation(const std::wstring& file, BY_HANDLE_FILE_INFORMATION& information) {
    HANDLE handle = CreateFileW(file.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    BOOL inspected = GetFileInformationByHandle(handle, &information);
    CloseHandle(handle);
    if (inspected) {
        return S_OK;
    }
    return S_FALSE;
}

/// Loads the bookmark tree, leaving migration of legacy settings to the UI thread.
bool BookmarkManager::Load(bool loadLegacy) {
    std::wstring file = Path();
    if (file.empty()) {
        return false;
    }
    BY_HANDLE_FILE_INFORMATION information = {};
    HRESULT result = ReadBookmarkInformation(file, information);
    if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)
            || result == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) {
        loadedFile.clear();
        return loadLegacy && LoadLegacy();
    }
    if (FAILED(result)) {
        return BookmarkFailure(L"Read bookmarks XML", result);
    }
    if (result == S_OK && file == loadedFile && SameBookmarkFile(information, loadedInformation)) {
        return true;
    }
    try {
        std::vector<Bookmark> loaded;
        bool expanded = ReadBookmarkFile(file, loaded, information.ftLastWriteTime, metadataPending);
        std::sort(loaded.begin(), loaded.end(), CompareBookmarks);
        items.swap(loaded);
        rootExpanded = expanded;
        loadedFile = result == S_OK ? file : std::wstring();
        loadedInformation = information;
        ++revision;
        return true;
    } catch (const winrt::hresult_error& failure) {
        return BookmarkFailure(L"Parse bookmarks XML", failure.code());
    }
}

/// Records changes to the direct contents of existing folders.
static void UpdateFolderTimes(std::span<Bookmark> items, const ChangedFolders& changed, INT64 updated) {
    for (Bookmark& item : items) {
        if (item.folder && changed.contains(item.id)) {
            item.updated = updated;
        }
    }
}

/// Records a single edit on the item and its containing folder with the same timestamp.
static void UpdateItemTime(std::span<Bookmark> items, Bookmark& item) {
    item.updated = BookmarkTime();
    if (item.parent) {
        UpdateFolderTimes(items, ChangedFolders{ item.parent }, item.updated);
    }
}

/// Checks folder capacities before committing the merged tree and reports any capacity violation.
bool BookmarkManager::CommitImport(std::vector<Bookmark>& merged, bool* folderFull) {
    BookmarkChildCounts counts;
    ChangedFolders changed;
    INT64 imported = BookmarkTime();
    for (size_t index = 0; index < merged.size(); ++index) {
        Bookmark& item = merged[index];
        size_t count = ++counts[item.parent];
        if (index < items.size()) {
            if (item.url != items[index].url) {
                item.updated = imported;
                changed.insert(item.parent);
            }
            continue;
        }
        if (!item.added) {
            item.added = imported;
            item.updated = imported;
        }
        changed.insert(item.parent);
        if (count > BookmarkFolderCapacity(item.parent)) {
            if (folderFull) {
                *folderFull = true;
            }
            return false;
        }
    }
    std::span<Bookmark> existing(merged.data(), items.size());
    UpdateFolderTimes(existing, changed, imported);
    items.swap(merged);
    return Commit(merged);
}

/// Matches a folder by name or a bookmark by address within one parent.
/// Removes each match from consideration so it can satisfy only one incoming entry.
static unsigned int MatchImportedBookmark(std::vector<const Bookmark*>& existing, const Bookmark& item) {
    for (std::vector<const Bookmark*>::iterator it = existing.begin(); it != existing.end(); ++it) {
        const Bookmark& candidate = **it;
        if (candidate.folder != item.folder) {
            continue;
        }
        if (item.folder) {
            int order = CompareStringOrdinal(candidate.title.c_str(), -1, item.title.c_str(), -1, TRUE);
            if (order != CSTR_EQUAL) {
                continue;
            }
        } else if (BookmarkAddressKey(item.url) != BookmarkAddressKey(candidate.url)
                || item.url.empty() && item.title != candidate.title) {
            continue;
        }
        existing.erase(it);
        return candidate.id;
    }
    return 0;
}

/// Merges entries in parent-first order, mapping temporary folder IDs to existing or newly assigned IDs.
/// Counts only new links and preserves the original tree if the merge cannot be committed.
bool BookmarkManager::ImportTree(std::vector<Bookmark>& incoming, unsigned int parent, size_t& added,
        bool* folderFull, bool expanded) {
    added = 0;
    if (folderFull) {
        *folderFull = false;
    }
    if (!ValidParent(parent)) {
        return false;
    }
    std::vector<Bookmark> merged = items;
    BookmarkChildren existing = IndexChildren();
    std::vector<unsigned int> folders(incoming.size() + 1);
    folders[0] = parent;
    std::vector<unsigned int> depths(incoming.size() + 1);
    for (const Bookmark* item = Find(parent); item; item = Find(item->parent)) {
        ++depths[0];
    }
    unsigned int nextId = NextId();
    size_t links = 0;
    for (Bookmark& item : incoming) {
        if (item.id >= folders.size() || item.parent >= item.id) {
            return false;
        }
        depths[item.id] = depths[item.parent] + 1;
        if (depths[item.id] >= BookmarkXmlMaximumDepth) {
            return false;
        }
        item.parent = folders[item.parent];
        unsigned int match = MatchImportedBookmark(existing[item.parent], item);
        if (item.folder) {
            folders[item.id] = match ? match : nextId;
        }
        if (match) {
            continue;
        }
        if (!item.folder) {
            ++links;
        }
        item.id = nextId++;
        merged.push_back(std::move(item));
    }
    if (merged.size() == items.size()) {
        return true;
    }
    bool previous = rootExpanded;
    if (items.empty()) {
        rootExpanded = expanded;
    }
    if (!CommitImport(merged, folderFull)) {
        rootExpanded = previous;
        return false;
    }
    added = links;
    return true;
}

/// Loads a WebScape bookmark file and merges its contents under the destination folder.
bool BookmarkManager::ImportXml(const std::wstring& path, size_t& added, bool* folderFull,
        unsigned int parent) {
    added = 0;
    if (folderFull) {
        *folderFull = false;
    }
    try {
        std::vector<Bookmark> incoming;
        BY_HANDLE_FILE_INFORMATION information = {};
        winrt::check_hresult(ReadBookmarkInformation(path, information));
        bool migrated = false;
        bool expanded = ReadBookmarkFile(path, incoming, information.ftLastWriteTime, migrated);
        return ImportTree(incoming, parent, added, folderFull, expanded);
    } catch (const winrt::hresult_error& failure) {
        return BookmarkFailure(L"Import bookmarks XML", failure.code());
    }
}

/// Reads and parses a Firefox bookmarks backup file.
static JsonObject ReadFirefoxFile(const std::wstring& path) {
    ComPtr<IStream> stream;
    winrt::check_hresult(SHCreateStreamOnFileEx(path.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
        FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream));
    STATSTG information = {};
    winrt::check_hresult(stream->Stat(&information, STATFLAG_NONAME));
    if (!information.cbSize.QuadPart || information.cbSize.QuadPart > 32 * 1024 * 1024) {
        winrt::throw_hresult(E_INVALIDARG);
    }
    ULONG size = information.cbSize.LowPart;
    std::vector<char> bytes(size);
    ULONG read = 0;
    winrt::check_hresult(stream->Read(bytes.data(), size, &read));
    if (read != size) {
        winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_READ_FAULT));
    }
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, nullptr, 0);
    if (!length) {
        winrt::throw_last_error();
    }
    std::wstring text(length, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, text.data(), length)) {
        winrt::throw_last_error();
    }
    if (text.front() == 0xFEFF) {
        text.erase(0, 1);
    }
    return JsonObject::Parse(text);
}

/// Extracts the display title of a Firefox bookmark entry.
static std::wstring FirefoxBookmarkTitle(const JsonObject& node) {
    std::wstring title(node.GetNamedString(L"title", L""));
    for (wchar_t& character : title) {
        if (character < L' ' || character == 0xFFFE || character == 0xFFFF) {
            character = L' ';
        }
    }
    return BookmarkName(title);
}

/// Extracts the URL from a Firefox bookmark entry.
static std::wstring FirefoxBookmarkAddress(const JsonObject& node) {
    std::wstring address = BookmarkName(std::wstring(node.GetNamedString(L"uri", L"")));
    size_t colon = address.find(L':');
    if (colon == std::wstring::npos || colon == 0) {
        return {};
    }
    std::wstring scheme = address.substr(0, colon);
    if (_wcsicmp(scheme.c_str(), L"place") == 0
            || _wcsicmp(scheme.c_str(), L"moz-extension") == 0
            || _wcsicmp(scheme.c_str(), L"javascript") == 0
            || _wcsicmp(scheme.c_str(), L"vbscript") == 0
            || _wcsicmp(scheme.c_str(), L"data") == 0) {
        return {};
    }
    std::wstring target = BuildNavigationTarget(address);
    if (target.empty() || target == InitialPage) {
        return {};
    }
    return address;
}

/// Finds or creates the destination folder for an imported Firefox folder.
static unsigned int MergeFirefoxFolder(std::vector<Bookmark>& items, const std::wstring& title,
    unsigned int parent, unsigned int& nextId) {
    for (const Bookmark& item : items) {
        if (item.folder
                && item.parent == parent
                && CompareStringOrdinal(title.c_str(), -1, item.title.c_str(), -1, TRUE) == CSTR_EQUAL) {
            return item.id;
        }
    }
    unsigned int id = nextId++;
    items.push_back(Bookmark{ L"", title, id, parent, true });
    return id;
}

/// Merges Firefox entries into their corresponding destination folders.
static void MergeFirefoxChildren(const JsonArray& children, std::vector<Bookmark>& items,
    FirefoxBookmarkAddresses& addresses, unsigned int parent, unsigned int& nextId, unsigned int depth,
    bool& updated) {
    if (depth >= 60 && children.Size() != 0) {
        winrt::throw_hresult(E_INVALIDARG);
    }
    for (const IJsonValue& value : children) {
        JsonObject node = value.GetObject();
        winrt::hstring type = node.GetNamedString(L"type");
        if (type == L"text/x-moz-place-container") {
            std::wstring title = FirefoxBookmarkTitle(node);
            if (title.empty()) {
                title = T(TXT_UNTITLED);
            }
            unsigned int folder = MergeFirefoxFolder(items, title, parent, nextId);
            if (node.HasKey(L"children")) {
                MergeFirefoxChildren(node.GetNamedArray(L"children"), items, addresses, folder, nextId,
                    depth + 1, updated);
            }
        } else if (type == L"text/x-moz-place") {
            std::wstring address = FirefoxBookmarkAddress(node);
            if (address.empty()) {
                continue;
            }
            std::wstring key(BookmarkAddressKey(address));
            std::pair<FirefoxBookmarkAddresses::iterator, bool> found =
                addresses.emplace(std::move(key), items.size());
            if (!found.second) {
                Bookmark& existing = items[found.first->second];
                if (address.size() > existing.url.size()) {
                    existing.url = std::move(address);
                    updated = true;
                }
                continue;
            }
            std::wstring title = FirefoxBookmarkTitle(node);
            if (title.empty()) {
                title = GetNavigationHost(address);
                if (title.empty()) {
                    title = address;
                }
            }
            items.push_back(Bookmark{ address, title, nextId++, parent });
        }
    }
}

/// Imports a Firefox backup and reports which entries were added.
bool BookmarkManager::ImportFirefox(const std::wstring& path, size_t& added, bool* folderFull,
        unsigned int parent) {
    added = 0;
    if (folderFull) {
        *folderFull = false;
    }
    try {
        JsonObject root = ReadFirefoxFile(path);
        if (root.GetNamedString(L"root", L"") != L"placesRoot") {
            winrt::throw_hresult(E_INVALIDARG);
        }
        JsonArray children = root.GetNamedArray(L"children");
        FirefoxBookmarkAddresses addresses;
        for (size_t index = 0; index < items.size(); ++index) {
            const std::wstring& address = items[index].url;
            if (!address.empty()) {
                std::wstring key(BookmarkAddressKey(address));
                std::pair<FirefoxBookmarkAddresses::iterator, bool> found =
                    addresses.emplace(std::move(key), index);
                if (!found.second && address.size() > items[found.first->second].url.size()) {
                    found.first->second = index;
                }
            }
        }
        size_t existing = addresses.size();
        std::vector<Bookmark> merged = items;
        unsigned int nextId = NextId();
        size_t itemCount = merged.size();
        unsigned int depth = 1;
        for (const Bookmark* item = Find(parent); item; item = Find(item->parent)) {
            ++depth;
        }
        unsigned int folder = MergeFirefoxFolder(merged, L"Firefox", parent, nextId);
        bool updated = false;
        MergeFirefoxChildren(children, merged, addresses, folder, nextId, depth, updated);
        if (addresses.size() == existing && !updated) {
            return true;
        }
        if (addresses.size() == existing) {
            merged.resize(itemCount);
        }
        if (!CommitImport(merged, folderFull)) {
            return false;
        }
        added = addresses.size() - existing;
        return true;
    } catch (const winrt::hresult_error& failure) {
        return BookmarkFailure(L"Import Firefox favorites", failure.code());
    }
}

/// Loads the bookmark storage format used by earlier versions.
bool BookmarkManager::LoadLegacy() {
    DWORD bytes = 0;
    LONG result = GetSettingsStorage().Read(L"Bookmarks", REG_MULTI_SZ, nullptr, &bytes);
    if (result == ERROR_FILE_NOT_FOUND) {
        rootExpanded = true;
        if (!items.empty()) {
            items.clear();
            ++revision;
        }
        return true;
    }
    if (result != ERROR_SUCCESS || bytes % sizeof(wchar_t) != 0) {
        return BookmarkFailure(L"Read legacy favorites", HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
    }
    std::vector<wchar_t> data(bytes / sizeof(wchar_t) + 2, L'\0');
    result = GetSettingsStorage().Read(L"Bookmarks", REG_MULTI_SZ, data.data(), &bytes);
    if (result != ERROR_SUCCESS) {
        return BookmarkFailure(L"Read legacy favorite entries", HRESULT_FROM_WIN32(result));
    }
    std::vector<Bookmark> loaded;
    size_t position = 0;
    while (position < bytes / sizeof(wchar_t) && data[position]) {
        std::wstring address(data.data() + position);
        position += address.size() + 1;
        if (position >= bytes / sizeof(wchar_t)) {
            return BookmarkFailure(L"Parse legacy favorites", HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
        }
        std::wstring title(data.data() + position);
        position += title.size() + 1;
        address = BookmarkAddress(address);
        if (address.empty() || title.empty()) {
            return BookmarkFailure(L"Parse legacy favorite entry", HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
        }
        Bookmark item = { address, title, static_cast<unsigned int>(loaded.size()) + 1, 0 };
        item.added = BookmarkTime();
        item.updated = item.added;
        loaded.push_back(std::move(item));
    }
    std::sort(loaded.begin(), loaded.end(), CompareBookmarks);
    std::vector<Bookmark> previous = items;
    items.swap(loaded);
    bool previousRootExpanded = rootExpanded;
    rootExpanded = true;
    if (!Commit(previous)) {
        rootExpanded = previousRootExpanded;
        return false;
    }
    result = GetSettingsStorage().Remove(L"Bookmarks");
    if (result != ERROR_SUCCESS || !GetSettingsStorage().Commit()) {
        BookmarkFailure(L"Remove migrated legacy favorites",
            HRESULT_FROM_WIN32(GetSettingsStorage().Error()));
    }
    return true;
}

/// Writes a folder's descendants to XML and returns the number of links written.
static size_t WriteBookmarkChildren(const XmlDocument& document, const IXmlNode& parent,
        const BookmarkChildren& children, unsigned int parentId, unsigned int depth, bool shared) {
    size_t written = 0;
    BookmarkChildren::const_iterator found = children.find(parentId);
    if (found != children.end()) {
        if (depth >= BookmarkXmlMaximumDepth) {
            winrt::throw_hresult(E_INVALIDARG);
        }
        for (const Bookmark* item : found->second) {
            parent.AppendChild(document.CreateTextNode(L"\r\n" + std::wstring(depth * 4, L' ')));
            XmlElement element = document.CreateElement(item->folder ? L"Folder" : L"Page");
            element.SetAttribute(L"title", item->title);
            element.SetAttribute(L"added", std::to_wstring(item->added));
            element.SetAttribute(L"updated", std::to_wstring(item->updated));
            parent.AppendChild(element);
            if (item->folder) {
                element.SetAttribute(L"expanded", item->expanded ? L"true" : L"false");
                written += WriteBookmarkChildren(document, element, children, item->id, depth + 1, shared);
            } else {
                ++written;
                element.SetAttribute(L"url", item->url);
                if (!shared) {
                    element.SetAttribute(L"visits", std::to_wstring(item->visits));
                    if (item->lastVisit) {
                        element.SetAttribute(L"lastVisit", std::to_wstring(item->lastVisit));
                    }
                    if (item->lastVisitTime) {
                        element.SetAttribute(L"lastVisitTime", std::to_wstring(item->lastVisitTime));
                    }
                }
                if (item->content == PageContent::Feed) {
                    element.SetAttribute(L"content", L"feed");
                } else if (item->content == PageContent::Podcast) {
                    element.SetAttribute(L"content", L"podcast");
                } else if (item->content == PageContent::Image) {
                    element.SetAttribute(L"content", L"image");
                } else if (item->content == PageContent::Pdf) {
                    element.SetAttribute(L"content", L"pdf");
                } else if (item->content == PageContent::Page) {
                    element.SetAttribute(L"content", L"page");
                }
            }
        }
    }
    parent.AppendChild(document.CreateTextNode(L"\r\n" + std::wstring((depth - 1) * 4, L' ')));
    return written;
}

/// Credits each stored navigation once, even after the history has been cleared and repopulated.
bool Bookmark::CountVisits(const VisitCounts& counts) {
    if (url.empty() || lastVisit > counts.lastVisit) {
        return false;
    }
    VisitCounts::AddressIndex::const_iterator found = counts.byAddress.find(url);
    if (found == counts.byAddress.end()) {
        return false;
    }
    const std::vector<INT64>& ids = found->second.ids;
    if (ids.back() < lastVisit || ids.back() == lastVisit && lastVisitTime) {
        return false;
    }
    std::vector<INT64>::const_iterator first = std::upper_bound(ids.begin(), ids.end(), lastVisit);
    INT64 additional = ids.end() - first;
    visits += std::min(additional, INT64_MAX - visits);
    lastVisit = ids.back();
    lastVisitTime = found->second.lastVisitTime;
    return true;
}

/// Combines visits from before the last history cleanup with newer visits in the same container.
static void ApplyVisits(Bookmark& item, BrowsingHistory* history, const VisitCounts* counts) {
    BookmarkVisits previous;
    if (history) {
        BookmarkVisitIndex::const_iterator found = history->retained.find(item.url);
        if (found != history->retained.end()) {
            previous = found->second;
        }
    }
    item.visits = previous.total;
    item.lastVisit = previous.last;
    item.lastVisitTime = previous.time;
    if (counts) {
        item.CountVisits(*counts);
    }
}

/// Updates the displayed visit columns without recording a visit in the shared bookmark file.
bool BookmarkManager::UpdateVisits() {
    if (items.empty()) {
        return true;
    }
    const VisitCounts* counts = history ? history->ReadVisitCounts() : nullptr;
    for (Bookmark& item : items) {
        ApplyVisits(item, history, counts);
    }
    return !history || counts;
}

/// Saves only bookmarked totals before deleting the individual visits in the selected container.
bool BookmarkManager::RetainVisits(BrowsingHistory& scope) const {
    const VisitCounts* counts = scope.ReadVisitCounts();
    if (!counts) {
        return false;
    }
    BookmarkVisitIndex retained;
    for (const Bookmark& item : items) {
        if (!item.url.empty()) {
            Bookmark snapshot;
            snapshot.url = item.url;
            ApplyVisits(snapshot, &scope, counts);
            if (snapshot.visits) {
                BookmarkVisits saved{ snapshot.visits, snapshot.lastVisit, snapshot.lastVisitTime };
                retained.emplace(item.url, saved);
            }
        }
    }
    scope.retained.swap(retained);
    if (!GetBrowserProfile().Save()) {
        scope.retained.swap(retained);
        return false;
    }
    return true;
}

/// Saves the current bookmark tree to disk.
bool BookmarkManager::Save() {
    std::wstring path = Path();
    if (path.empty() || FAILED(ExportXml(path, {}, nullptr, true))) {
        return false;
    }
    HRESULT result = ReadBookmarkInformation(path, loadedInformation);
    loadedFile = result == S_OK ? path : std::wstring();
    metadataPending = false;
    return true;
}

/// Builds a child index for the entire tree or the selected branches.
/// Skips common ancestors while the exported root can hold their children.
BookmarkChildren BookmarkManager::ExportChildren(std::span<const unsigned int> selection) const {
    BookmarkChildren children = IndexChildren();
    if (selection.empty()) {
        return children;
    }
    std::unordered_map<unsigned int, const Bookmark*> index;
    for (const Bookmark& item : items) {
        index.emplace(item.id, &item);
    }
    std::unordered_set<unsigned int> included;
    std::unordered_set<unsigned int> parents;
    for (unsigned int id : selection) {
        while (id && included.insert(id).second) {
            id = index.at(id)->parent;
            parents.insert(id);
        }
    }
    for (unsigned int parent : parents) {
        std::vector<const Bookmark*>& entries = children.at(parent);
        size_t count = 0;
        for (const Bookmark* item : entries) {
            if (included.contains(item->id)) {
                entries[count++] = item;
            }
        }
        entries.resize(count);
    }
    std::vector<const Bookmark*>& root = children.at(0);
    while (root.size() == 1 && parents.contains(root.front()->id)) {
        const std::vector<const Bookmark*>& branch = children.at(root.front()->id);
        if (branch.size() > BookmarkFolderCapacity(0)) {
            break;
        }
        root = branch;
    }
    return children;
}

/// Writes the requested branches as a Favorites document and optionally returns the number of links.
HRESULT BookmarkManager::ExportXml(const std::wstring& path, std::span<const unsigned int> selection,
        size_t* exported, bool shared) const {
    try {
        XmlDocument document;
        XmlElement root = document.CreateElement(L"Favorites");
        root.SetAttribute(L"version", L"1");
        root.SetAttribute(L"expanded", rootExpanded || !selection.empty() ? L"true" : L"false");
        document.AppendChild(root);
        size_t written = WriteBookmarkChildren(document, root, ExportChildren(selection), 0, 1, shared);
        winrt::check_hresult(SaveXmlFile(path, document));
        if (exported) {
            *exported = written;
        }
        return S_OK;
    } catch (const winrt::hresult_error& failure) {
        BookmarkFailure(L"Save bookmarks XML", failure.code());
        return failure.code();
    }
}

/// Commits the modified bookmark list and restores the previous list if saving fails.
bool BookmarkManager::Commit(const std::vector<Bookmark>& previous, bool sortItems) {
    if (sortItems) {
        std::sort(items.begin(), items.end(), CompareBookmarks);
    }
    if (deferredSave) {
        loadedFile.clear();
    } else {
        UpdateVisits();
        if (!Save()) {
            items = previous;
            return false;
        }
    }
    ++revision;
    return true;
}

/// Prepares the copied bookmark manager for staged edits.
void BookmarkManager::BeginEdit() {
    deferredSave = true;
}

/// Keeps additions made while the manager was editing its own copy.
bool BookmarkManager::Apply(const BookmarkManager& original, BookmarkManager edited) {
    std::unordered_set<std::wstring_view> previousAddresses;
    for (const Bookmark& item : original.items) {
        if (!item.url.empty()) {
            previousAddresses.insert(item.url);
        }
    }
    std::vector<Bookmark> additions;
    for (const Bookmark& item : items) {
        if (!item.parent && !item.url.empty() && !previousAddresses.contains(item.url)) {
            additions.push_back(item);
        }
    }
    if (!additions.empty()) {
        edited.BeginEdit();
        bool folderFull = false;
        if (!edited.AddTabs(additions, folderFull)) {
            return false;
        }
    }
    std::vector<Bookmark> previous = std::move(items);
    items = std::move(edited.items);
    bool previousRootExpanded = rootExpanded;
    rootExpanded = edited.rootExpanded;
    if (!Commit(previous)) {
        rootExpanded = previousRootExpanded;
        return false;
    }
    return true;
}

/// Returns the saved expansion state of the bookmark root.
bool BookmarkManager::RootExpanded() const {
    return rootExpanded;
}

/// Updates the stored expansion state of a folder.
bool BookmarkManager::SetExpanded(unsigned int id, bool expanded) {
    if (id == 0) {
        bool changed = rootExpanded != expanded;
        rootExpanded = expanded;
        return changed;
    }
    for (Bookmark& item : items) {
        if (item.id == id && item.folder) {
            bool changed = item.expanded != expanded;
            item.expanded = expanded;
            return changed;
        }
    }
    return false;
}

/// Applies the tree view's current folder expansion states to the model.
void BookmarkManager::UpdateExpansion(const BookmarkExpansion& expansion) {
    BookmarkExpansion::const_iterator root = expansion.find(0);
    if (root != expansion.end()) {
        rootExpanded = root->second;
    }
    for (Bookmark& item : items) {
        BookmarkExpansion::const_iterator found = expansion.find(item.id);
        if (item.folder && found != expansion.end()) {
            item.expanded = found->second;
        }
    }
}

/// Indexes folder IDs by their paths for matching folders across copies.
static void IndexFolderPaths(const BookmarkChildren& children, unsigned int id, const std::wstring& prefix,
    BookmarkFolderPaths& paths) {
    BookmarkChildren::const_iterator found = children.find(id);
    if (found == children.end()) {
        return;
    }
    for (const Bookmark* item : found->second) {
        if (item->folder) {
            std::wstring path = prefix + item->title;
            path += L'\0';
            paths.emplace(path, item);
            IndexFolderPaths(children, item->id, path, paths);
        }
    }
}

/// Saves the edited expansion states with the corresponding persisted folders.
bool BookmarkManager::SaveExpansion(const BookmarkManager& edited) const {
    BookmarkExpansion editedFolders;
    for (const Bookmark& item : edited.items) {
        if (item.folder) {
            editedFolders.emplace(item.id, item.expanded);
        }
    }
    BookmarkExpansion changed;
    for (const Bookmark& item : items) {
        BookmarkExpansion::const_iterator found = editedFolders.find(item.id);
        if (item.folder && found != editedFolders.end() && found->second != item.expanded) {
            changed.emplace(item.id, found->second);
        }
    }
    bool rootChanged = rootExpanded != edited.rootExpanded;
    if (!rootChanged && changed.empty()) {
        return true;
    }
    BookmarkManager current;
    if (!current.Load()) {
        return false;
    }
    BookmarkExpansion updates;
    if (rootChanged && current.rootExpanded != edited.rootExpanded) {
        updates.emplace(0, edited.rootExpanded);
    }
    if (!changed.empty()) {
        BookmarkFolderPaths originalPaths;
        BookmarkFolderPaths currentPaths;
        IndexFolderPaths(IndexChildren(), 0, L"", originalPaths);
        IndexFolderPaths(current.IndexChildren(), 0, L"", currentPaths);
        for (const BookmarkFolderPaths::value_type& folder : originalPaths) {
            BookmarkExpansion::const_iterator state = changed.find(folder.second->id);
            if (state == changed.end()) {
                continue;
            }
            BookmarkFolderPaths::const_iterator target = currentPaths.find(folder.first);
            if (target != currentPaths.end() && target->second->expanded != state->second) {
                updates.emplace(target->second->id, state->second);
            }
        }
    }
    if (updates.empty()) {
        return true;
    }
    current.UpdateExpansion(updates);
    return current.Save();
}

/// Finds another bookmark using the same address comparison as duplicate removal.
const Bookmark* BookmarkManager::FindDuplicate(unsigned int id, const std::wstring& url) const {
    if (url.empty()) {
        return nullptr;
    }
    std::wstring_view key = BookmarkAddressKey(url);
    for (const Bookmark& item : items) {
        if (item.id != id && BookmarkAddressKey(item.url) == key) {
            return &item;
        }
    }
    return nullptr;
}

/// Stages the supplied address and any content type detected for that bookmark.
bool BookmarkManager::SetAddress(unsigned int id, const std::wstring& url, PageContent content,
        bool refreshed) {
    const Bookmark* entry = Find(id);
    if (!entry || entry->folder) {
        return false;
    }
    PageContent value = BookmarkOverride(url, content);
    if (!refreshed
            && url == entry->url
            && (content == PageContent::Unknown || entry->content == value)) {
        return true;
    }
    std::vector<Bookmark> previous;
    if (!deferredSave) {
        previous = items;
    }
    Bookmark& item = items[entry - items.data()];
    if (refreshed || item.url != url) {
        UpdateItemTime(items, item);
    }
    if (item.url != url) {
        item.url = url;
        const VisitCounts* counts = history ? history->ReadVisitCounts() : nullptr;
        ApplyVisits(item, history, counts);
    }
    item.content = value;
    return Commit(previous, !deferredSave);
}

/// Resolves the highlighted bookmark by position because all entries share one command.
std::wstring BookmarkManager::HighlightedAddress(HMENU menu) const {
    MENUITEMINFOW item = {};
    item.cbSize = sizeof(item);
    item.fMask = MIIM_STATE | MIIM_DATA;
    int count = GetMenuItemCount(menu);
    for (int position = 0; position < count; ++position) {
        if (GetMenuItemInfoW(menu, position, TRUE, &item) && item.fState & MFS_HILITE) {
            const Bookmark* bookmark = Find(static_cast<unsigned int>(item.dwItemData));
            if (bookmark) {
                return bookmark->url;
            }
            break;
        }
    }
    return {};
}

/// Locates a bookmark or folder by its persistent identifier.
const Bookmark* BookmarkManager::Find(unsigned int id) const {
    for (const Bookmark& item : items) {
        if (item.id == id) {
            return &item;
        }
    }
    return nullptr;
}

/// Checks whether the proposed parent is the root or an existing folder.
bool BookmarkManager::ValidParent(unsigned int parent) const {
    const Bookmark* item = Find(parent);
    return parent == 0 || item && item->folder;
}

/// Checks that the requested name does not conflict with its siblings.
bool BookmarkManager::NameAvailable(const std::wstring& title, unsigned int parent,
    unsigned int except) const {
    for (const Bookmark& item : items) {
        if (item.id != except
                && item.parent == parent
                && item.folder
                && CompareStringOrdinal(title.c_str(), -1, item.title.c_str(), -1, TRUE) == CSTR_EQUAL) {
            return false;
        }
    }
    return true;
}

/// Finds an unused identifier for a new bookmark entry.
unsigned int BookmarkManager::NextId() const {
    unsigned int id = 1;
    for (const Bookmark& item : items) {
        id = std::max(id, item.id + 1);
    }
    return id;
}

/// Checks whether the bookmark tree already contains the address.
bool BookmarkManager::Contains(const std::wstring& url) const {
    std::wstring address = BookmarkAddress(url);
    if (address.empty()) {
        return false;
    }
    for (const Bookmark& item : items) {
        if (item.url == address) {
            return true;
        }
    }
    return false;
}

/// Checks whether the destination folder can accept another item.
bool BookmarkManager::HasRoom(unsigned int parent) const {
    size_t count = 0;
    for (const Bookmark& item : items) {
        if (item.parent == parent && ++count >= BookmarkFolderCapacity(parent)) {
            return false;
        }
    }
    return true;
}

/// Distinguishes Gopher results from the search form when bookmarking one or all tabs.
static std::wstring BookmarkTitle(const std::wstring& title, const std::wstring& address) {
    std::wstring name = BookmarkName(title);
    if (name.empty()) {
        name = GetNavigationHost(address);
        if (name.empty()) {
            name = address;
        }
    }
    NativeAddress target;
    if (IsGopherAddress(address) && NativeText::ParseAddress(address, target) && !target.query.empty()) {
        name = NativeText::DecodeText(target.query) + L" — " + name;
    }
    return name;
}

/// Updates matching pages in place so open menus and deferred tree edits keep their item references.
bool BookmarkManager::UpdateContent(const std::wstring& address, PageContent content) {
    if (address.empty() || content == PageContent::Unknown) {
        return false;
    }
    PageContent value = BookmarkOverride(address, content);
    std::vector<std::pair<Bookmark*, PageContent>> previous;
    for (Bookmark& item : items) {
        if (item.content != value && item.url == address) {
            previous.emplace_back(&item, item.content);
            item.content = value;
        }
    }
    if (previous.empty()) {
        return false;
    }
    if (deferredSave) {
        return true;
    }
    if (!Save()) {
        for (const std::pair<Bookmark*, PageContent>& entry : previous) {
            entry.first->content = entry.second;
        }
        return false;
    }
    ++revision;
    return true;
}

/// Adds a bookmark using the supplied address, title and detected content.
bool BookmarkManager::Add(const std::wstring& url, const std::wstring& title, PageContent content) {
    std::wstring address = BookmarkAddress(url);
    if (address.empty()) {
        return false;
    }
    if (Contains(address)) {
        return true;
    }
    if (!HasRoom(0)) {
        return false;
    }
    std::wstring name = BookmarkTitle(title, address);
    std::vector<Bookmark> previous = items;
    PageContent value = BookmarkOverride(address, content);
    items.push_back(Bookmark{ address, name, NextId(), 0, false, value, true, BookmarkTime() });
    return Commit(previous);
}

/// Commits all distinct page addresses together, leaving the tree unchanged if they do not fit.
bool BookmarkManager::AddTabs(std::span<const Bookmark> tabs, bool& folderFull) {
    folderFull = false;
    size_t count = 0;
    std::unordered_set<std::wstring> known;
    for (const Bookmark& item : items) {
        if (!item.parent) {
            ++count;
        }
        if (!item.url.empty()) {
            known.insert(item.url);
        }
    }
    unsigned int id = NextId();
    std::vector<Bookmark> additions;
    for (const Bookmark& tab : tabs) {
        std::wstring address = BookmarkAddress(tab.url);
        if (address.empty() || !known.insert(address).second) {
            continue;
        }
        if (count + additions.size() >= BookmarkFolderCapacity(0)) {
            folderFull = true;
            return false;
        }
        std::wstring name = BookmarkTitle(tab.title, address);
        PageContent value = BookmarkOverride(address, tab.content);
        INT64 added = tab.added ? tab.added : BookmarkTime();
        Bookmark item = { address, name, id++, 0, false, value, true, added };
        if (tab.updated) {
            item.updated = tab.updated;
        }
        item.visits = tab.visits;
        item.lastVisit = tab.lastVisit;
        item.lastVisitTime = tab.lastVisitTime;
        additions.push_back(std::move(item));
    }
    if (additions.empty()) {
        return true;
    }
    std::vector<Bookmark> previous = items;
    items.insert(items.end(), additions.begin(), additions.end());
    return Commit(previous);
}

/// Creates a child bookmark or folder and returns its identifier.
bool BookmarkManager::CreateItem(bool folder, const std::wstring& title, unsigned int parent,
        unsigned int& created) {
    if (!ValidParent(parent) || !HasRoom(parent)) {
        return false;
    }
    std::wstring name = folder ? BookmarkName(title) : title;
    if (folder) {
        if (name.empty()) {
            std::wstring base = T(TXT_NEW_FOLDER_NOVA_SLOZKA);
            name = base;
            for (unsigned int index = 2; !NameAvailable(name, parent); ++index) {
                name = base + L" [" + std::to_wstring(index) + L"]";
            }
        } else if (!NameAvailable(name, parent)) {
            return false;
        }
        unsigned int depth = 0;
        for (const Bookmark* item = Find(parent); item; item = Find(item->parent)) {
            ++depth;
        }
        if (depth >= 60) {
            return false;
        }
    }
    std::vector<Bookmark> previous;
    if (!deferredSave) {
        previous = items;
    }
    unsigned int id = NextId();
    INT64 added = BookmarkTime();
    items.push_back(Bookmark{ L"", name, id, parent, folder, PageContent::Unknown, true, added });
    if (parent) {
        UpdateFolderTimes(items, ChangedFolders{ parent }, added);
    }
    if (!Commit(previous, !deferredSave)) {
        return false;
    }
    created = id;
    return true;
}

/// Validates and changes the title of a bookmark entry.
bool BookmarkManager::Rename(unsigned int id, const std::wstring& title) {
    const Bookmark* entry = Find(id);
    if (!entry) {
        return false;
    }
    std::wstring name = entry->folder ? BookmarkName(title) : title;
    if (entry->folder && (name.empty() || !NameAvailable(name, entry->parent, id))) {
        return false;
    }
    if (entry->title == name) {
        return true;
    }
    std::vector<Bookmark> previous;
    if (!deferredSave) {
        previous = items;
    }
    Bookmark& item = items[entry - items.data()];
    item.title = std::move(name);
    UpdateItemTime(items, item);
    return Commit(previous, !deferredSave);
}

/// Checks whether a moving subtree fits within the allowed nesting depth.
static bool BookmarkDepthFits(const BookmarkChildren& children,
    const std::unordered_set<unsigned int>& moving, unsigned int id, unsigned int depth) {
    if (depth >= 60) {
        return false;
    }
    BookmarkChildren::const_iterator found = children.find(id);
    if (found != children.end()) {
        for (const Bookmark* item : found->second) {
            if (!moving.contains(item->id) && !BookmarkDepthFits(children, moving, item->id, depth + 1)) {
                return false;
            }
        }
    }
    return true;
}

/// Moves the selected bookmark entries to the destination folder after validation.
bool BookmarkManager::Move(unsigned int id, unsigned int parent) {
    return Move(std::span<const unsigned int>(&id, 1), parent);
}

/// Moves the selected bookmark entries to the destination folder after validation.
bool BookmarkManager::Move(std::span<const unsigned int> ids, unsigned int parent, bool* folderFull) {
    if (folderFull) {
        *folderFull = false;
    }
    const Bookmark* destination = parent ? Find(parent) : nullptr;
    if (ids.empty() || parent && (!destination || !destination->folder)) {
        return false;
    }
    std::unordered_set<unsigned int> moving(ids.begin(), ids.end());
    unsigned int depth = 0;
    for (const Bookmark* item = destination; item; item = item->parent ? Find(item->parent) : nullptr) {
        if (moving.contains(item->id) || ++depth >= 60) {
            return false;
        }
    }
    std::vector<Bookmark*> entries;
    std::vector<const Bookmark*> folders;
    std::set<std::wstring, decltype(&CompareFolderNames)> names(CompareFolderNames);
    entries.reserve(moving.size());
    size_t destinationCount = 0;
    size_t additions = 0;
    for (Bookmark& item : items) {
        if (item.parent == parent) {
            ++destinationCount;
        }
        if (moving.contains(item.id)) {
            entries.push_back(&item);
            if (item.parent != parent) {
                ++additions;
            }
            if (item.folder) {
                folders.push_back(&item);
            }
        } else if (item.parent == parent && item.folder) {
            names.insert(item.title);
        }
    }
    if (entries.size() != moving.size()) {
        return false;
    }
    if (!additions) {
        return true;
    }
    if (destinationCount + additions > BookmarkFolderCapacity(parent)) {
        if (folderFull) {
            *folderFull = true;
        }
        return false;
    }
    if (!folders.empty()) {
        BookmarkChildren children = IndexChildren();
        for (const Bookmark* folder : folders) {
            if (!names.insert(folder->title).second
                    || !BookmarkDepthFits(children, moving, folder->id, depth)) {
                return false;
            }
        }
    }
    std::vector<Bookmark> previous = items;
    ChangedFolders changed = { parent };
    for (Bookmark* item : entries) {
        if (item->parent != parent) {
            changed.insert(item->parent);
            if (item->folder) {
                changed.insert(item->id);
            }
            item->parent = parent;
        }
    }
    UpdateFolderTimes(items, changed, BookmarkTime());
    return Commit(previous, false);
}

/// Records the nesting depths used to select which duplicate bookmarks to keep.
static void IndexBookmarkFolderDepths(const BookmarkChildren& children, unsigned int folder,
    unsigned int depth, BookmarkFolderDepths& depths) {
    depths.emplace(folder, depth);
    BookmarkChildren::const_iterator found = children.find(folder);
    if (found != children.end()) {
        for (const Bookmark* item : found->second) {
            if (item->folder) {
                IndexBookmarkFolderDepths(children, item->id, depth + 1, depths);
            }
        }
    }
}

/// Redistributes excess entries so the folder fits the native menu capacity.
static size_t FitBookmarkFolder(std::vector<Bookmark>& bookmarks, unsigned int parent,
    std::span<const size_t> children, unsigned int& nextId, const std::wstring& folderName) {
    size_t capacity = BookmarkFolderCapacity(parent);
    if (children.size() <= capacity) {
        return 0;
    }
    size_t excess = children.size() - capacity;
    size_t groups = std::min(capacity, 1 + (excess - 1) / (NativeBookmarkMenuCapacity - 1));
    size_t first = capacity - groups;
    size_t moved = children.size() - first;
    size_t groupSize = std::max(NativeBookmarkMenuCapacity, 1 + (moved - 1) / groups);
    std::set<std::wstring, decltype(&CompareFolderNames)> names(CompareFolderNames);
    for (size_t index : children) {
        if (bookmarks[index].folder) {
            names.insert(bookmarks[index].title);
        }
    }
    size_t ordinal = 1;
    while (first < children.size()) {
        std::wstring title;
        do {
            title = folderName + L" " + std::to_wstring(ordinal);
            ++ordinal;
        } while (!names.insert(title).second);
        unsigned int folder = nextId++;
        Bookmark group{ L"", title, folder, parent, true, PageContent::Unknown, false, BookmarkTime() };
        bookmarks.push_back(std::move(group));
        size_t count = std::min(groupSize, children.size() - first);
        std::span<const size_t> members = children.subspan(first, count);
        for (size_t index : members) {
            bookmarks[index].parent = folder;
        }
        FitBookmarkFolder(bookmarks, folder, members, nextId, folderName);
        first += count;
    }
    return moved;
}

/// Removes duplicate bookmarks and moves items that exceed menu capacity.
bool BookmarkManager::Deduplicate(size_t& removed, size_t& moved) {
    BookmarkAddressIndex addresses;
    BookmarkFolderDepths depths;
    IndexBookmarkFolderDepths(IndexChildren(), 0, 0, depths);
    std::vector<bool> duplicates(items.size(), false);
    size_t count = 0;
    for (size_t index = 0; index < items.size(); ++index) {
        const std::wstring& address = items[index].url;
        if (address.empty()) {
            continue;
        }
        std::pair<BookmarkAddressIndex::iterator, bool> found =
            addresses.emplace(BookmarkAddressKey(address), BookmarkDuplicate{ index, index });
        if (!found.second) {
            BookmarkDuplicate& match = found.first->second;
            const Bookmark& kept = items[match.kept];
            unsigned int depth = depths.at(items[index].parent);
            unsigned int keptDepth = depths.at(kept.parent);
            if (depth > keptDepth || depth == keptDepth && address.size() > kept.url.size()) {
                duplicates[match.kept] = true;
                match.kept = index;
            } else {
                duplicates[index] = true;
            }
            if (address.size() > items[match.address].url.size()) {
                match.address = index;
            }
            ++count;
        }
    }
    removed = 0;
    moved = 0;
    std::vector<Bookmark> retained;
    retained.reserve(items.size() - count);
    BookmarkChildIndices children;
    ChangedFolders changed;
    INT64 updated = BookmarkTime();
    for (size_t index = 0; index < items.size(); ++index) {
        if (duplicates[index]) {
            changed.insert(items[index].parent);
        } else {
            Bookmark item = items[index];
            if (!item.url.empty()) {
                size_t address = addresses.at(BookmarkAddressKey(item.url)).address;
                if (item.url != items[address].url) {
                    item.url = items[address].url;
                    item.updated = updated;
                    changed.insert(item.parent);
                }
                item.content = items[address].content;
            }
            children[item.parent].push_back(retained.size());
            retained.push_back(std::move(item));
        }
    }
    unsigned int nextId = NextId();
    size_t movedCount = 0;
    std::wstring folderName = T(TXT_BOOKMARKS);
    for (const BookmarkChildIndices::value_type& folder : children) {
        size_t redistributed = FitBookmarkFolder(retained, folder.first, folder.second, nextId, folderName);
        if (redistributed) {
            changed.insert(folder.first);
            movedCount += redistributed;
        }
    }
    if (!count && !movedCount) {
        return true;
    }
    UpdateFolderTimes(retained, changed, updated);
    items.swap(retained);
    if (!Commit(retained, movedCount != 0)) {
        return false;
    }
    removed = count;
    moved = movedCount;
    return true;
}

/// Collects the selected folder and its descendants for removal.
static void CollectBookmarkIds(const BookmarkChildren& children, unsigned int id,
    std::unordered_set<unsigned int>& removed) {
    if (!removed.insert(id).second) {
        return;
    }
    BookmarkChildren::const_iterator found = children.find(id);
    if (found != children.end()) {
        for (const Bookmark* item : found->second) {
            CollectBookmarkIds(children, item->id, removed);
        }
    }
}

/// Removes the selected entries and their descendants in one change.
bool BookmarkManager::RemoveItems(std::span<const unsigned int> ids) {
    if (ids.empty()) {
        return false;
    }
    const Bookmark* entry;
    if (ids.size() == 1) {
        entry = Find(ids.front());
    } else {
        entry = nullptr;
    }
    std::vector<Bookmark> previous;
    if (!deferredSave) {
        previous = items;
    }
    if (entry && !entry->folder) {
        if (entry->parent) {
            UpdateFolderTimes(items, ChangedFolders{ entry->parent }, BookmarkTime());
        }
        items.erase(items.begin() + (entry - items.data()));
        return Commit(previous, false);
    }
    BookmarkChildren children = IndexChildren();
    std::unordered_set<unsigned int> removed;
    for (unsigned int id : ids) {
        if (!id) {
            return false;
        }
        CollectBookmarkIds(children, id, removed);
    }
    size_t matches = 0;
    ChangedFolders changed;
    for (const Bookmark& item : items) {
        if (removed.contains(item.id)) {
            changed.insert(item.parent);
            ++matches;
        }
    }
    if (matches != removed.size()) {
        return false;
    }
    std::vector<Bookmark> retained;
    retained.reserve(items.size() - removed.size());
    for (Bookmark& item : items) {
        if (!removed.contains(item.id)) {
            retained.push_back(std::move(item));
        }
    }
    UpdateFolderTimes(retained, changed, BookmarkTime());
    items.swap(retained);
    return Commit(previous, false);
}

/// Removes a bookmark matching the supplied address.
bool BookmarkManager::Remove(const std::wstring& url) {
    std::wstring address = BookmarkAddress(url);
    for (const Bookmark& item : items) {
        if (!item.url.empty() && item.url == address) {
            return RemoveItems(std::span<const unsigned int>(&item.id, 1));
        }
    }
    return true;
}

/// Returns the entries in the current bookmark tree.
const std::vector<Bookmark>& BookmarkManager::Items() const {
    return items;
}

/// Selects the folder color associated with a single bookmark.
static BookmarkIcon BookmarkFolderType(const Bookmark& item) {
    const NativeService* service = NativeText::FindService(item.url);
    if (service) {
        if (NativeText::IsGopher(service->protocol)) {
            return BookmarkGopherFolder;
        }
        if (service->protocol == NativeProtocol::Nntp) {
            return BookmarkNntpFolder;
        }
    }
    if (item.content == PageContent::Podcast) {
        return BookmarkPodcastFolder;
    }
    if (BookmarkPageIcon(item.url, item.content) == BookmarkFeed) {
        return BookmarkFeedFolder;
    }
    return BookmarkFullFolder;
}

/// Keeps a specialized color only when every bookmark in the subtree shares that type.
static BookmarkIcon IndexPopulatedFolders(const BookmarkChildren& children, unsigned int id,
        BookmarkFolders& populated) {
    BookmarkChildren::const_iterator found = children.find(id);
    if (found == children.end()) {
        return BookmarkEmptyFolder;
    }
    BookmarkIcon icon = BookmarkEmptyFolder;
    for (const Bookmark* item : found->second) {
        BookmarkIcon child;
        if (item->folder) {
            child = IndexPopulatedFolders(children, item->id, populated);
        } else if (icon == BookmarkFullFolder) {
            continue;
        } else {
            child = BookmarkFolderType(*item);
        }
        if (icon == BookmarkEmptyFolder) {
            icon = child;
        } else if (child != BookmarkEmptyFolder && child != icon) {
            icon = BookmarkFullFolder;
        }
    }
    if (icon != BookmarkEmptyFolder) {
        populated.emplace(id, icon);
    }
    return icon;
}

/// Builds a parent-to-children index of the current bookmark entries.
BookmarkChildren BookmarkManager::IndexChildren(BookmarkFolders* populated) const {
    BookmarkChildren children;
    for (const Bookmark& item : items) {
        children[item.parent].push_back(&item);
    }
    if (populated) {
        populated->clear();
        IndexPopulatedFolders(children, 0, *populated);
    }
    return children;
}

/// Returns the revision used to detect changes to the bookmark menu.
std::uint64_t BookmarkManager::Revision() const {
    return revision;
}
