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

#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include "Localization.h"
#include APPLICATION_HEADER
#include "HistoryForm.h"
#include "SettingsStorage.h"
#include "ImageTools.h"
#include "NetworkLog.h"
#include "NetworkRules.h"
#include "BrowserDialogs.h"
#include "SystemDialogTemplate.h"
#include "resource.h"
#include <algorithm>
#include <set>
#include <map>
#include <shlobj.h>
#include <shlwapi.h>
#include <winsqlite/winsqlite3.h>
#include <winrt/Windows.Foundation.Collections.h>

using winrt::Windows::Data::Xml::Dom::IXmlNode;
using winrt::Windows::Data::Xml::Dom::XmlDocument;
using winrt::Windows::Data::Xml::Dom::XmlElement;
using winrt::Windows::Data::Xml::Dom::XmlNodeList;

static constexpr DWORD ClosedTabMuted = 0x01;
static constexpr DWORD ClosedTabLoaded = 0x02;
static constexpr DWORD ClosedTabDownload = 0x04;
static constexpr wchar_t HistoryWindowClass[] = PRODUCT_ID L".History";
static constexpr int HistoryLabel = 101;
static constexpr int HistorySearch = 102;
static constexpr int HistoryDates = 103;
static constexpr int HistoryList = 104;
static constexpr TextId HistoryColumns[] = { TXT_PAGE_TITLE, TXT_ADDRESS_ADRESA, TXT_HISTORY_VISITED };

/// Applies the recent tab limit independently to each container in a saved window.
std::vector<ClosedTab> RecentClosedTabs(const std::vector<ClosedTab>& tabs) {
    UINT limit = GetBrowserSettings().historyMenuLimit;
    std::map<std::wstring, UINT> counts;
    std::vector<ClosedTab> recent;
    for (size_t index = tabs.size(); index > 0; --index) {
        const ClosedTab& tab = tabs[index - 1];
        if (++counts[tab.state.containerId] <= limit) {
            recent.push_back(tab);
        }
    }
    std::reverse(recent.begin(), recent.end());
    return recent;
}

/// Reads a nonnegative tab or navigation index without accepting invalid or overflowing values.
static int ReadTabIndex(const XmlElement& element, const wchar_t* name) {
    std::wstring value(element.GetAttribute(name));
    if (value.empty() || value.find_first_not_of(L"0123456789") != std::wstring::npos) {
        return -1;
    }
    unsigned long index = wcstoul(value.c_str(), nullptr, 10);
    if (index > INT_MAX) {
        return -1;
    }
    return static_cast<int>(index);
}

/// Restores a closed tab's navigation entries and the scroll positions used by Back and Forward.
static bool ReadClosedTab(const XmlElement& element, ClosedTab& tab) {
    tab.index = ReadTabIndex(element, L"index");
    int selected = ReadTabIndex(element, L"selected");
    if (tab.index < 0 || selected < 0) {
        return false;
    }
    BrowserTabState& state = tab.state;
    int position = 0;
    for (const IXmlNode& node : element.SelectNodes(L"./Entry")) {
        std::wstring address(node.InnerText());
        if (!address.empty() && !IsInternalBrowserPage(address)) {
            int index = static_cast<int>(state.history.size());
            if (position == selected) {
                state.historyIndex = index;
                state.address = address;
            }
            XmlElement entry = node.as<XmlElement>();
            if (entry.GetAttributeNode(L"x") && entry.GetAttributeNode(L"y")) {
                LONG x = wcstol(entry.GetAttribute(L"x").c_str(), nullptr, 10);
                LONG y = wcstol(entry.GetAttribute(L"y").c_str(), nullptr, 10);
                tab.positions.emplace(index, POINT{ x, y });
            }
            state.history.push_back(std::move(address));
        }
        ++position;
    }
    if (state.address.empty() || IsBlankPage(state.address)) {
        return false;
    }
    state.containerId = element.GetAttribute(L"container");
    state.title = element.GetAttribute(L"title");
    state.favicon = element.GetAttribute(L"favicon");
    tab.search = element.GetAttribute(L"search");
    DWORD options = wcstoul(element.GetAttribute(L"options").c_str(), nullptr, 10);
    state.muted = (options & ClosedTabMuted) != 0;
    tab.pageLoaded = (options & ClosedTabLoaded) != 0;
    state.download = (options & ClosedTabDownload) != 0;
    return true;
}

/// Reads the most recent closures in their original order, skipping unusable records.
std::vector<ClosedTab> ReadClosedTabs(const XmlElement& parent) {
    std::vector<ClosedTab> tabs;
    XmlNodeList nodes = parent.SelectNodes(L"./ClosedTab");
    UINT count = nodes.Length();
    for (UINT index = 0; index < count; ++index) {
        XmlElement element = nodes.Item(index).as<XmlElement>();
        ClosedTab tab;
        if (ReadClosedTab(element, tab)) {
            tabs.push_back(std::move(tab));
        }
    }
    return RecentClosedTabs(tabs);
}

/// Stores the committed navigation history with optional offsets for individual visits.
static void WriteClosedHistory(const XmlDocument& document, const XmlElement& element, const ClosedTab& tab) {
    const BrowserTabState& state = tab.state;
    int selected;
    if (state.history.empty()) {
        selected = 0;
    } else {
        selected = state.historyIndex;
    }
    element.SetAttribute(L"selected", std::to_wstring(selected));
    size_t count;
    if (state.history.empty()) {
        count = 1;
    } else {
        count = state.history.size();
    }
    for (size_t index = 0; index < count; ++index) {
        XmlElement entry = document.CreateElement(L"Entry");
        ScrollPositions::const_iterator position = tab.positions.find(static_cast<int>(index));
        if (position != tab.positions.end()) {
            entry.SetAttribute(L"x", std::to_wstring(position->second.x));
            entry.SetAttribute(L"y", std::to_wstring(position->second.y));
        }
        if (state.history.empty()) {
            entry.InnerText(state.address);
        } else {
            entry.InnerText(state.history[index]);
        }
        element.AppendChild(document.CreateTextNode(L"\r\n                "));
        element.AppendChild(entry);
    }
    element.AppendChild(document.CreateTextNode(L"\r\n            "));
}

/// Writes the closed tabs of one window or task in the order in which they were closed.
void WriteClosedTabs(const XmlDocument& document, const XmlElement& parent,
        const std::vector<ClosedTab>& tabs) {
    for (const ClosedTab& tab : tabs) {
        const BrowserTabState& state = tab.state;
        XmlElement element = document.CreateElement(L"ClosedTab");
        element.SetAttribute(L"index", std::to_wstring(tab.index));
        if (!state.containerId.empty()) {
            element.SetAttribute(L"container", state.containerId);
        }
        element.SetAttribute(L"title", state.title);
        element.SetAttribute(L"favicon", state.favicon);
        if (!tab.search.empty()) {
            element.SetAttribute(L"search", tab.search);
        }
        DWORD options;
        if (state.muted) {
            options = ClosedTabMuted;
        } else {
            options = 0;
        }
        if (tab.pageLoaded) {
            options |= ClosedTabLoaded;
        }
        if (state.download) {
            options |= ClosedTabDownload;
        }
        if (options) {
            element.SetAttribute(L"options", std::to_wstring(options));
        }
        WriteClosedHistory(document, element, tab);
        parent.AppendChild(document.CreateTextNode(L"\r\n            "));
        parent.AppendChild(element);
    }
}

/// Loads saved tab navigation addresses into the local history.
void PageHistory::Restore(const std::vector<std::wstring>& entries, int index,
        const std::wstring& address, const ScrollPositions& saved) {
    addresses = entries;
    current = index;
    if (index < 0 || index >= static_cast<int>(addresses.size())) {
        addresses.clear();
        addresses.push_back(address.empty() ? L"about:blank" : address);
        current = 0;
    }
    runtime.clear();
    positions = saved;
    returningTo.clear();
    requested = -1;
    requestedAddress.clear();
    initialReplaced = false;
}

/// Updates tracking at the start of a new navigation.
void PageHistory::NewNavigation() {
    requested = -1;
    requestedAddress.clear();
    initialReplaced = runtime.empty();
    returningTo.clear();
}

/// Updates the tracked navigation entry when the address redirects.
void PageHistory::Redirect(const std::wstring& address) {
    if (requested >= 0) {
        requestedAddress = address;
    }
}

/// Ignores discarded forward entries until WebView drops their identifiers.
void PageHistory::Truncate(int count) {
    addresses.resize(static_cast<size_t>(count));
    positions.erase(positions.lower_bound(count), positions.end());
    for (std::pair<const int, int>& item : runtime) {
        if (item.second >= count) {
            item.second = -1;
        }
    }
}

/// Adds an address to the local page history.
void PageHistory::Append(const PageHistoryEntry& entry, int after) {
    Truncate(after + 1);
    runtime[entry.identifier] = static_cast<int>(addresses.size());
    addresses.push_back(entry.address);
}

/// Reconciles the displayed address with the WebView navigation history.
void PageHistory::Update(const std::vector<PageHistoryEntry>& entries, int selected) {
    if (selected < 0 || selected >= static_cast<int>(entries.size())) {
        return;
    }
    std::set<int> identifiers;
    for (const PageHistoryEntry& entry : entries) {
        identifiers.insert(entry.identifier);
    }
    std::map<int, int>::iterator item = runtime.begin();
    while (item != runtime.end()) {
        if (!identifiers.contains(item->first)) {
            item = runtime.erase(item);
        } else {
            ++item;
        }
    }
    const PageHistoryEntry& active = entries[static_cast<size_t>(selected)];
    if (requested >= 0) {
        std::map<int, int>::const_iterator found = runtime.find(active.identifier);
        if (found != runtime.end() && found->second != requested) {
            return;
        }
        if (found == runtime.end() && active.address != requestedAddress) {
            return;
        }
        current = requested;
        requested = -1;
        addresses[static_cast<size_t>(current)] = active.address;
        runtime[active.identifier] = current;
        requestedAddress.clear();
        return;
    }
    if (addresses.empty()) {
        for (const PageHistoryEntry& entry : entries) {
            runtime[entry.identifier] = static_cast<int>(addresses.size());
            addresses.push_back(entry.address);
        }
        current = selected;
        initialReplaced = false;
        return;
    }
    if (runtime.empty()) {
        int anchor = selected;
        for (int index = 0; index <= selected; ++index) {
            if (entries[static_cast<size_t>(index)].address == addresses[static_cast<size_t>(current)]) {
                anchor = index;
                break;
            }
        }
        const PageHistoryEntry& first = entries[static_cast<size_t>(anchor)];
        if (initialReplaced && first.address != addresses[static_cast<size_t>(current)]) {
            Append(first, current);
            current = static_cast<int>(addresses.size()) - 1;
        } else {
            addresses[static_cast<size_t>(current)] = first.address;
            runtime[first.identifier] = current;
        }
        initialReplaced = false;
    }
    int previous = -1;
    for (const PageHistoryEntry& entry : entries) {
        std::map<int, int>::const_iterator found = runtime.find(entry.identifier);
        if (found != runtime.end()) {
            if (found->second < 0) {
                continue;
            }
            previous = found->second;
            addresses[static_cast<size_t>(previous)] = entry.address;
        } else if (previous >= 0) {
            Append(entry, previous);
            previous = static_cast<int>(addresses.size()) - 1;
        }
    }
    std::map<int, int>::const_iterator found = runtime.find(active.identifier);
    if (found != runtime.end() && found->second >= 0) {
        current = found->second;
    } else {
        current = std::min(current, static_cast<int>(addresses.size()) - 1);
        Append(active, current);
        current = static_cast<int>(addresses.size()) - 1;
    }
}

/// Finds the first real page after the empty document of a new tab.
int PageHistory::FirstPage() const {
    int index = 0;
    for (const std::wstring& address : addresses) {
        if (!address.empty() && !IsBlankPage(address)) {
            break;
        }
        ++index;
    }
    return index;
}

/// Checks whether the history has an entry in the requested direction.
bool PageHistory::CanGo(int direction) const {
    int index;
    if (requested >= 0) {
        index = requested;
    } else {
        index = current;
    }
    index += direction;
    return index >= FirstPage() && index < static_cast<int>(addresses.size());
}

/// Selects the local history entry and locates its WebView counterpart when available.
bool PageHistory::Select(int direction, std::wstring& address, int& identifier) {
    if (!CanGo(direction)) {
        return false;
    }
    int index;
    if (requested >= 0) {
        index = requested + direction;
    } else {
        index = current + direction;
    }
    address = addresses[static_cast<size_t>(index)];
    identifier = -1;
    for (const std::pair<const int, int>& entry : runtime) {
        if (entry.second == index) {
            identifier = entry.first;
            break;
        }
    }
    returningTo.clear();
    ScrollPositions::const_iterator position = positions.find(index);
    if (position != positions.end()) {
        returningTo = address;
        offset = position->second;
    }
    requested = index;
    requestedAddress = address;
    return true;
}

/// Copies the current addresses and index into the saved tab state.
void PageHistory::Snapshot(const std::wstring& address, std::vector<std::wstring>& entries,
        int& index) const {
    if (requested >= 0) {
        index = requested;
    } else {
        index = current;
    }
    int first = FirstPage();
    if (index < first && IsBlankPage(address)) {
        first = 0;
    }
    entries.assign(addresses.begin() + first, addresses.end());
    index -= first;
    if (index >= 0 && index < static_cast<int>(entries.size())) {
        if (entries[static_cast<size_t>(index)] == address) {
            return;
        }
        if (requested >= 0) {
            entries[static_cast<size_t>(index)] = address;
            return;
        }
        entries.resize(static_cast<size_t>(index) + 1);
    }
    entries.push_back(address);
    index = static_cast<int>(entries.size()) - 1;
}

/// Records the viewport of the committed document, keeping repeated visits separate.
void PageHistory::RecordScroll(const std::wstring& address, const wchar_t* message) {
    if (current < 0 || requested >= 0 || addresses[static_cast<size_t>(current)] != address) {
        return;
    }
    POINT point = {};
    if (swscanf_s(message, L"scroll:%ld,%ld", &point.x, &point.y) == 2) {
        positions[current] = point;
    }
}

/// Restores the viewport only after a Back or Forward command reaches the selected document.
void PageHistory::RestoreScroll(ICoreWebView2* view, const std::wstring& address) {
    if (returningTo.empty()) {
        return;
    }
    bool matches = returningTo == address;
    returningTo.clear();
    if (matches) {
        std::wstring script = L"window.scrollTo({left:" + std::to_wstring(offset.x) + L",top:"
            + std::to_wstring(offset.y) + L",behavior:'instant'})";
        HRESULT result = view->ExecuteScript(script.c_str(), nullptr);
        if (FAILED(result)) {
            LogNetworkDiagnostic(L"Restoring the scroll position failed. HRESULT " + std::to_wstring(result));
        }
    }
}

/// Keeps the offsets of other history entries when the current tab is closed.
ScrollPositions PageHistory::SavedPositions() const {
    ScrollPositions saved;
    int first = FirstPage();
    for (const ScrollPositions::value_type& position : positions) {
        if (position.first >= first && position.first != current) {
            saved.emplace(position.first - first, position.second);
        }
    }
    return saved;
}

/// Reports a history storage failure without logging the address or title.
static bool HistoryError(const wchar_t* operation, int result) {
    std::wstring message = std::wstring(operation) + L" (SQLite " + std::to_wstring(result) + L")";
    LogNetworkDiagnostic(message);
    return false;
}

/// Releases the connection owned by this profile.
BrowsingHistory::~BrowsingHistory() {
    if (database) {
        sqlite3_close(database);
    }
}

/// Keeps visits in the same directory as the corresponding browser profile.
void BrowsingHistory::SetDirectory(const std::wstring& path) {
    directory = path;
}

/// Opens the local history only when the profile first needs it.
bool BrowsingHistory::Open() {
    if (database) {
        return true;
    }
    if (directory.empty()) {
        return false;
    }
    int created = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS && created != ERROR_FILE_EXISTS) {
        LogNetworkDiagnostic(L"Could not create the browsing history directory.");
        return false;
    }
    std::wstring file = directory + L"\\History.sqlite";
    int result = sqlite3_open16(file.c_str(), &database);
    if (result == SQLITE_OK) {
        result = sqlite3_exec(database, "PRAGMA secure_delete=ON; CREATE TABLE IF NOT EXISTS visits("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, address TEXT NOT NULL, title TEXT NOT NULL,"
            "visited INTEGER NOT NULL); CREATE TABLE IF NOT EXISTS favicons(site TEXT PRIMARY KEY,"
            "image TEXT NOT NULL)", nullptr, nullptr, nullptr);
    }
    if (result == SQLITE_OK) {
        return true;
    }
    if (database) {
        sqlite3_close(database);
        database = nullptr;
    }
    return HistoryError(L"Open browsing history", result);
}

/// Stores only pages that can be reopened, excluding addresses containing passwords.
static bool StoreVisit(const std::wstring& address) {
    if (!CanViewSource(address)
        && (!address.starts_with(ViewSourcePrefix)
            || !CanViewSource(address.substr(wcslen(ViewSourcePrefix))))) {
        return false;
    }
    size_t scheme = address.find(L"://");
    if (scheme == std::wstring::npos) {
        return false;
    }
    size_t first = scheme + 3;
    size_t end = address.find_first_of(L"/?#", first);
    size_t user = address.rfind(L'@', end);
    return user == std::wstring::npos || user < first || address.find(L':', first) > user;
}

/// Stores a completed navigation or updates the title of that particular visit.
static bool WriteVisit(sqlite3* database, const std::wstring& address, const std::wstring& title,
        INT64 visit) {
    const char* sql;
    if (visit) {
        sql = "UPDATE visits SET title=?2 WHERE id=?3 AND address=?1";
    } else {
        sql = "INSERT INTO visits(address,title,visited) VALUES(?1,?2,?3)";
    }
    sqlite3_stmt* statement = nullptr;
    int result = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text16(statement, 1, address.c_str(), -1, SQLITE_STATIC);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text16(statement, 2, title.c_str(), -1, SQLITE_STATIC);
    }
    if (result == SQLITE_OK) {
        if (!visit) {
            FILETIME time = {};
            GetSystemTimeAsFileTime(&time);
            memcpy(&visit, &time, sizeof(time));
        }
        result = sqlite3_bind_int64(statement, 3, visit);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(statement);
    }
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) {
        return HistoryError(L"Save browsing history", result);
    }
    return true;
}

/// Records a visit independently of the address combo and the tab navigation stack.
INT64 BrowsingHistory::Record(const std::wstring& address, const std::wstring& title,
        const Favicon* favicon) {
    if (!StoreVisit(address) || !Open() || !WriteVisit(database, address, title, 0)) {
        return 0;
    }
    INT64 visit = sqlite3_last_insert_rowid(database);
    UpdateIcon(visit, address, favicon);
    Notify(false, true);
    return visit;
}

/// Keeps web icons separate by scheme, host and port, and groups other pages by protocol.
static std::wstring HistorySite(const std::wstring& address) {
    if (address.starts_with(L"https://") || address.starts_with(L"http://")) {
        size_t first = address.find(L':') + 3;
        return address.substr(0, address.find_first_of(L"/?#", first));
    }
    return address.substr(0, address.find(L':'));
}

/// Saves a delayed favicon only while its original visit still exists.
void BrowsingHistory::UpdateIcon(INT64 visit, const std::wstring& address, const Favicon* favicon) {
    if (!visit
            || !database
            || !favicon
            || !address.starts_with(L"https://") && !address.starts_with(L"http://")) {
        return;
    }
    std::wstring image = favicon->SaveImage(address);
    if (image.empty()) {
        return;
    }
    std::wstring site = HistorySite(address);
    const char* sql = "INSERT OR REPLACE INTO favicons(site,image) SELECT ?1,?2 FROM visits WHERE id=?3 AND "
        "address=?4 AND NOT EXISTS(SELECT 1 FROM favicons WHERE site=?1 AND image=?2)";
    sqlite3_stmt* statement = nullptr;
    int result = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text16(statement, 1, site.c_str(), -1, SQLITE_STATIC);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text16(statement, 2, image.c_str(), -1, SQLITE_STATIC);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(statement, 3, visit);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text16(statement, 4, address.c_str(), -1, SQLITE_STATIC);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(statement);
    }
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) {
        HistoryError(L"Save browsing history icon", result);
    } else if (sqlite3_changes(database)) {
        Notify(false);
    }
}

/// Reads a single favicon for a visible history row or menu item.
std::wstring BrowsingHistory::ReadIcon(const std::wstring& site) const {
    if (!database || !site.starts_with(L"https://") && !site.starts_with(L"http://")) {
        return {};
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT image FROM favicons WHERE site=?1";
    int result = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_text16(statement, 1, site.c_str(), -1, SQLITE_STATIC);
    }
    std::wstring image;
    if (result == SQLITE_OK) {
        result = sqlite3_step(statement);
    }
    if (result == SQLITE_ROW) {
        const wchar_t* value = static_cast<const wchar_t*>(sqlite3_column_text16(statement, 0));
        if (value) {
            image = value;
        }
    } else if (result != SQLITE_DONE) {
        HistoryError(L"Read browsing history icon", result);
    }
    sqlite3_finalize(statement);
    return image;
}

/// Applies a delayed title change without recreating a cleared visit.
void BrowsingHistory::UpdateTitle(INT64 visit, const std::wstring& address, const std::wstring& title) {
    if (visit && database && WriteVisit(database, address, title, visit) && sqlite3_changes(database)) {
        Notify(false);
    }
}

/// Converts a timestamp to local time and supplies a sortable day for the date tree.
static void ReadVisitTime(INT64 stamp, HistoryEntry& entry) {
    FILETIME time = {};
    memcpy(&time, &stamp, sizeof(time));
    SYSTEMTIME utc = {};
    SYSTEMTIME& local = entry.time;
    if (FileTimeToSystemTime(&time, &utc) && SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
        entry.day = local.wYear * 10000 + local.wMonth * 100 + local.wDay;
    }
}

/// Reads every visit for the viewer or the most recent distinct addresses for the menu.
bool BrowsingHistory::Read(std::vector<HistoryEntry>& entries, bool recent) {
    entries.clear();
    if (!Open()) {
        return false;
    }
    const char* sql = "SELECT address,title,visited,id FROM visits ORDER BY id DESC";
    sqlite3_stmt* statement = nullptr;
    int result = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
    if (result != SQLITE_OK) {
        return HistoryError(L"Prepare browsing history", result);
    }
    UINT limit = recent ? GetBrowserSettings().historyMenuLimit : 0;
    std::set<std::wstring> addresses;
    while ((result = sqlite3_step(statement)) == SQLITE_ROW) {
        const wchar_t* address = static_cast<const wchar_t*>(sqlite3_column_text16(statement, 0));
        const wchar_t* title = static_cast<const wchar_t*>(sqlite3_column_text16(statement, 1));
        if (!address || !title) {
            result = SQLITE_NOMEM;
            break;
        }
        if (recent && !addresses.emplace(address).second) {
            continue;
        }
        HistoryEntry entry;
        entry.address = address;
        entry.title = *title ? title : address;
        if (!recent) {
            entry.id = sqlite3_column_int64(statement, 3);
            ReadVisitTime(sqlite3_column_int64(statement, 2), entry);
        }
        entries.push_back(std::move(entry));
        if (recent && entries.size() == limit) {
            break;
        }
    }
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE && result != SQLITE_ROW) {
        entries.clear();
        return HistoryError(L"Read browsing history", result);
    }
    return true;
}

/// Indexes navigation IDs in order so each bookmark can resume at its own saved position.
const VisitCounts* BrowsingHistory::ReadVisitCounts() {
    if (!Open()) {
        return nullptr;
    }
    const char* sql = "SELECT address,id,visited FROM visits WHERE id>?1 ORDER BY id";
    sqlite3_stmt* statement = nullptr;
    int result = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(statement, 1, counts.lastVisit);
    }
    if (result == SQLITE_OK) {
        while ((result = sqlite3_step(statement)) == SQLITE_ROW) {
            const wchar_t* address = static_cast<const wchar_t*>(sqlite3_column_text16(statement, 0));
            if (!address) {
                result = SQLITE_NOMEM;
                break;
            }
            counts.lastVisit = sqlite3_column_int64(statement, 1);
            VisitCounts::AddressVisits& visits = counts.byAddress[address];
            visits.ids.push_back(counts.lastVisit);
            visits.lastVisitTime = sqlite3_column_int64(statement, 2);
        }
    }
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) {
        counts = VisitCounts{};
        HistoryError(L"Read bookmark visit counts", result);
        return nullptr;
    }
    return &counts;
}

/// Removes visits for this profile from storage and all its open viewers.
bool BrowsingHistory::Clear() {
    if (!Open()) {
        return false;
    }
    const char* sql = "BEGIN; DELETE FROM visits; DELETE FROM favicons; COMMIT";
    int result = sqlite3_exec(database, sql, nullptr, nullptr, nullptr);
    if (result != SQLITE_OK) {
        sqlite3_exec(database, "ROLLBACK", nullptr, nullptr, nullptr);
        return HistoryError(L"Clear browsing history", result);
    }
    counts = VisitCounts{};
    Notify(true);
    return true;
}

/// Registers an open history window for this profile.
void BrowsingHistory::Attach(HWND viewer) {
    viewers.push_back(viewer);
}

/// Removes a closing history window from the notification list.
void BrowsingHistory::Detach(HWND viewer) {
    std::erase(viewers, viewer);
}

/// Invalidates the views belonging to this profile.
void BrowsingHistory::Notify(bool cleared, bool newVisit) const {
    for (HWND viewer : viewers) {
        PostMessageW(viewer, HistoryChanged, cleared, newVisit);
    }
}

/// Keeps menu text on one line and displays literal ampersands without assigning shortcuts.
static std::wstring HistoryCaption(const std::wstring& text) {
    std::wstring caption;
    for (wchar_t character : text) {
        if (caption.size() >= 100 && !IS_LOW_SURROGATE(character)) {
            caption += L"…";
            break;
        }
        if (character == L'&') {
            caption += L"&&";
        } else if (character < L' ') {
            caption += L' ';
        } else {
            caption += character;
        }
    }
    return caption;
}

/// Removes the dynamic tail without destroying any permanent commands or submenus.
static void ClearHistoryItems(HMENU menu, int first) {
    for (int index = GetMenuItemCount(menu) - 1; index >= first; --index) {
        DeleteMenu(menu, index, MF_BYPOSITION);
    }
}

/// Uses the tab's own image when available, otherwise the profile's icon or the protocol icon.
static HBITMAP HistoryBitmap(const HistoryEntry& entry, const std::wstring& site, BrowsingHistory* source,
        int size, bool menu) {
    std::wstring image = entry.icon;
    if (image.empty() && source) {
        image = source->ReadIcon(site);
    }
    if (!image.empty()) {
        Microsoft::WRL::ComPtr<Favicon> favicon = Microsoft::WRL::Make<Favicon>();
        if (favicon) {
            favicon->RestoreImage(image);
            HBITMAP bitmap = favicon->GetBitmap(size, menu);
            if (bitmap) {
                return bitmap;
            }
        }
    }
    return LoadHistoryImage(entry.address, size);
}

/// Releases bitmaps after removing the menu items that refer to them.
void HistoryForm::ClearMenuImages() {
    for (HBITMAP image : menuImages) {
        DeleteObject(image);
    }
    menuImages.clear();
}

/// Adds a page with the same icon as its tab to either history menu.
void HistoryForm::AppendPage(HMENU menu, UINT command, const HistoryEntry& entry, BrowsingHistory* source,
        int size) {
    std::wstring caption = HistoryCaption(entry.title);
    MENUITEMINFOW item = {};
    item.cbSize = sizeof(item);
    item.fMask = MIIM_STRING | MIIM_ID;
    item.wID = command;
    item.dwTypeData = caption.data();
    item.hbmpItem = HistoryBitmap(entry, HistorySite(entry.address), source, size, true);
    if (item.hbmpItem) {
        item.fMask |= MIIM_BITMAP;
        menuImages.push_back(item.hbmpItem);
    }
    if (InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &item)) {
        menuAddresses.emplace(command, entry.address);
    }
}

/// Populates the two independent lists at the moment the History menu opens.
void HistoryForm::UpdateMenu(HWND owner, HMENU popup, BrowsingHistory* source,
        const std::vector<HistoryEntry>& closed) {
    ClearHistoryItems(popup, 5);
    HMENU submenu = GetSubMenu(popup, 4);
    ClearHistoryItems(submenu, 0);
    ClearMenuImages();
    menuAddresses.clear();
    int size = MulDiv(16, GetSystemDialogDpi(owner), USER_DEFAULT_SCREEN_DPI);
    EnableMenuItem(popup, 4, MF_BYPOSITION | (closed.empty() ? MF_GRAYED : MF_ENABLED));
    for (UINT index = 0; index < closed.size(); ++index) {
        AppendPage(submenu, FirstClosed + index, closed[index], source, size);
    }
    if (!closed.empty()) {
        AppendMenuW(submenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(submenu, MF_STRING, RestoreAll, T(TXT_MENU_HISTORY_RESTORE_ALL));
    }
    std::vector<HistoryEntry> recent;
    if (source && source->Read(recent, true) && !recent.empty()) {
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        for (UINT index = 0; index < recent.size(); ++index) {
            AppendPage(popup, FirstRecent + index, recent[index], source, size);
        }
    }
}

/// Resolves the selected row or the snapshot taken when the menu opened.
std::wstring HistoryForm::Address(UINT command) const {
    if (command == ID_HISTORY_OPEN && list) {
        int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
        if (row >= 0 && static_cast<size_t>(row) < visible.size()) {
            return entries[visible[row]].address;
        }
        return {};
    }
    if (command == ID_TAB_REOPEN) {
        command = FirstClosed;
    }
    std::map<UINT, std::wstring>::const_iterator item = menuAddresses.find(command);
    if (item != menuAddresses.end()) {
        return item->second;
    }
    return {};
}

/// Releases the modeless history window.
HistoryForm::~HistoryForm() {
    Close();
    ClearMenuImages();
}

/// Opens the history viewer independently of the bookmarks manager.
void HistoryForm::Show(HWND owner, HINSTANCE instance, BrowsingHistory& source) {
    if (window) {
        placement.BringToFront();
        return;
    }
    browser = owner;
    history = &source;
    WNDCLASSEXW definition = {};
    definition.cbSize = sizeof(definition);
    if (!GetClassInfoExW(instance, HistoryWindowClass, &definition)) {
        definition.lpfnWndProc = WindowProc;
        definition.hInstance = instance;
        definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        definition.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        definition.lpszClassName = HistoryWindowClass;
        if (!RegisterClassExW(&definition)) {
            MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
            return;
        }
    }
    std::wstring title = FormatWindowTitle(TXT_HISTORY_TAB);
    HWND created = CreateWindowExW(WS_EX_APPWINDOW, HistoryWindowClass, title.c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        nullptr, nullptr, instance, this);
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!created || !AttachWindowPlacement(placement, created, "HistoryForm")) {
        Close();
        MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    history->Attach(window);
    dirty = false;
    placement.Show();
    UpdateWindow(created);
    Refresh();
}

/// Closes this viewer without affecting the browser window.
void HistoryForm::Close() const {
    if (window) {
        DestroyWindow(window);
    }
}

/// Connects native messages to the associated history form.
LRESULT CALLBACK HistoryForm::WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    HistoryForm* viewer = reinterpret_cast<HistoryForm*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* creation = reinterpret_cast<CREATESTRUCTW*>(lParam);
        viewer = static_cast<HistoryForm*>(creation->lpCreateParams);
        viewer->window = handle;
        SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(viewer));
    }
    if (!viewer) {
        return DefWindowProcW(handle, message, wParam, lParam);
    }
    LRESULT result = viewer->HandleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        viewer->window = nullptr;
        SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
    }
    return result;
}

/// Creates a search field, a date tree and a virtual report of matching visits.
bool HistoryForm::CreateControls() {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE));
    DWORD style = WS_CHILD | WS_VISIBLE;
    label = CreateWindowExW(0, WC_STATICW, T(TXT_FIND_WHAT), style, 0, 0, 0, 0, window,
        reinterpret_cast<HMENU>(HistoryLabel), instance, nullptr);
    style |= WS_TABSTOP;
    search = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"", style | ES_AUTOHSCROLL, 0, 0, 0, 0, window,
        reinterpret_cast<HMENU>(HistorySearch), instance, nullptr);
    dates = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
        style | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS, 0, 0, 0, 0, window,
        reinterpret_cast<HMENU>(HistoryDates), instance, nullptr);
    list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        style | LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
        0, 0, 0, 0, window, reinterpret_cast<HMENU>(HistoryList), instance, nullptr);
    status = CreateListStatusBar(window);
    if (!label || !search || !dates || !list || !status || !InstallBrowserEditHandler(search)) {
        return false;
    }
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    TreeView_SetExtendedStyle(dates, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
    for (int index = 0; index < ARRAYSIZE(HistoryColumns); ++index) {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT;
        column.pszText = const_cast<LPWSTR>(T(HistoryColumns[index]));
        if (ListView_InsertColumn(list, index, &column) < 0) {
            return false;
        }
    }
    UpdateFont();
    return true;
}

/// Applies the current system dialog font and browser icons.
void HistoryForm::UpdateFont() {
    ApplyBrowserWindowIcons(window);
    ResetImages();
    NONCLIENTMETRICSW metrics = {};
    metrics.cbSize = sizeof(metrics);
    if (!GetUiNonClientMetrics(GetSystemDialogDpi(window), metrics)) {
        OutputDebugStringW(PRODUCT_NAME L": reading the history window system font failed.\n");
        return;
    }
    HFONT replacement = CreateFontIndirectW(&metrics.lfMessageFont);
    if (replacement) {
        for (HWND control : { label, search, dates, list }) {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
        }
        if (font) {
            DeleteObject(font);
        }
        font = replacement;
        Layout();
    }
}

/// Fits the label and search field to the current font and divides the remaining area.
void HistoryForm::Layout() const {
    if (!font || !list || !status) {
        return;
    }
    RECT bounds = {};
    GetClientRect(window, &bounds);
    RECT statusBounds = {};
    SendMessageW(status, WM_SIZE, 0, 0);
    LayoutStatusIndicators(status, false);
    GetWindowRect(status, &statusBounds);
    bounds.bottom -= statusBounds.bottom - statusBounds.top;
    HDC dc = GetDC(window);
    HGDIOBJ previous = SelectObject(dc, font);
    RECT text = {};
    DrawTextW(dc, T(TXT_FIND_WHAT), -1, &text, DT_CALCRECT | DT_SINGLELINE);
    TEXTMETRICW metrics = {};
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, previous);
    ReleaseDC(window, dc);
    int gap = metrics.tmAveCharWidth;
    int height = metrics.tmHeight + 2 * GetUiSystemMetric(SM_CYEDGE, GetSystemDialogDpi(window)) + gap / 2;
    int left = gap * 2 + text.right;
    int top = gap * 2 + height;
    int width = std::max<int>(0, bounds.right - 3 * gap);
    int tree = std::min(width / 3, 25 * gap);
    int body = std::max<int>(0, bounds.bottom - top - gap);
    MoveWindow(label, gap, gap, text.right, metrics.tmHeight, TRUE);
    MoveWindow(search, left, gap, std::max<int>(0, bounds.right - left - gap), height, TRUE);
    UpdateEditLeftMargin(search);
    AlignControlBaseline(label, search);
    MoveWindow(dates, gap, top, tree, body, TRUE);
    MoveWindow(list, tree + gap * 2, top, width - tree, body, TRUE);
    GetClientRect(list, &bounds);
    int date = std::min<int>(bounds.right / 3, 25 * gap);
    int title = (bounds.right - date) / 2;
    ListView_SetColumnWidth(list, 0, title);
    ListView_SetColumnWidth(list, 1, bounds.right - date - title);
    ListView_SetColumnWidth(list, 2, date);
}

/// Updates the History status bar.
void HistoryForm::UpdateStatus() const {
    if (status && !IsIconic(window)) {
        UpdateStatusIndicators(status);
    }
}

/// Refreshes the captions while retaining the current query and date.
void HistoryForm::RefreshLanguage() {
    if (!window) {
        return;
    }
    std::wstring title = FormatWindowTitle(TXT_HISTORY_TAB);
    SetWindowTextW(window, title.c_str());
    SetWindowTextW(label, T(TXT_FIND_WHAT));
    for (int index = 0; index < ARRAYSIZE(HistoryColumns); ++index) {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT;
        column.pszText = const_cast<LPWSTR>(T(HistoryColumns[index]));
        ListView_SetColumn(list, index, &column);
    }
    UpdateDates();
    InvalidateRect(list, nullptr, FALSE);
    Layout();
}

/// Inserts a day below the history root and associates it with its date filter.
static HTREEITEM AddHistoryDay(HWND tree, HTREEITEM parent, const wchar_t* caption, int day) {
    TVINSERTSTRUCTW item = {};
    item.hParent = parent;
    item.hInsertAfter = TVI_FIRST;
    item.item.mask = TVIF_TEXT | TVIF_PARAM;
    item.item.pszText = const_cast<LPWSTR>(caption);
    item.item.lParam = day;
    return TreeView_InsertItem(tree, &item);
}

/// Keeps the selected date if it is still present in the profile.
void HistoryForm::UpdateDates() {
    updating = true;
    SendMessageW(dates, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(dates);
    HTREEITEM root = AddHistoryDay(dates, TVI_ROOT, T(TXT_HISTORY_TAB), 0);
    HTREEITEM selected = root;
    std::set<int> days;
    for (const HistoryEntry& entry : entries) {
        days.insert(entry.day);
    }
    for (int value : days) {
        SYSTEMTIME date = {};
        date.wYear = static_cast<WORD>(value / 10000);
        date.wMonth = static_cast<WORD>(value / 100 % 100);
        date.wDay = static_cast<WORD>(value % 100);
        std::wstring caption = FormatLocalDateTime(date, false);
        if (!caption.empty()) {
            HTREEITEM item = AddHistoryDay(dates, root, caption.c_str(), value);
            if (value == day) {
                selected = item;
            }
        }
    }
    if (selected == root) {
        day = 0;
    }
    TreeView_Expand(dates, root, TVE_EXPAND);
    TreeView_SelectItem(dates, selected);
    SendMessageW(dates, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(dates, nullptr, TRUE);
    updating = false;
}

/// Refreshes the open window without losing the selection when a new page finishes loading.
void HistoryForm::Refresh() {
    dirty = false;
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    INT64 selected = 0;
    if (row >= 0 && static_cast<size_t>(row) < visible.size()) {
        selected = entries[visible[row]].id;
    }
    visible.clear();
    bool loaded = history->Read(entries, false);
    ResetImages();
    UpdateDates();
    Filter();
    if (selected) {
        for (size_t index = 0; index < visible.size(); ++index) {
            if (entries[visible[index]].id == selected) {
                ListView_SetItemState(list, static_cast<int>(index), LVIS_SELECTED | LVIS_FOCUSED,
                    LVIS_SELECTED | LVIS_FOCUSED);
                break;
            }
        }
    }
    if (!loaded) {
        MessageBoxW(window, T(TXT_AN_UNEXPECTED_ERROR_OCCURRED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
}

/// Matches the search text against both the title and the complete address.
void HistoryForm::Filter() {
    std::wstring query(GetWindowTextLengthW(search) + 1, L'\0');
    query.resize(GetWindowTextW(search, query.data(), static_cast<int>(query.size())));
    visible.clear();
    for (size_t index = 0; index < entries.size(); ++index) {
        const HistoryEntry& entry = entries[index];
        if (day && entry.day != day) {
            continue;
        }
        if (query.empty()
                || StrStrIW(entry.title.c_str(), query.c_str())
                || StrStrIW(entry.address.c_str(), query.c_str())) {
            visible.push_back(index);
        }
    }
    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemCount(list, static_cast<int>(visible.size()));
    InvalidateRect(list, nullptr, FALSE);
}

/// Recreates the list at the current DPI when the profile or its icons change.
void HistoryForm::ResetImages() {
    imageIndices.clear();
    imageSize = MulDiv(16, GetSystemDialogDpi(list), USER_DEFAULT_SCREEN_DPI);
    images = ImageList_Create(imageSize, imageSize, ILC_COLOR32, 16, 16);
    HIMAGELIST previous = ListView_SetImageList(list, images, LVSIL_SMALL);
    if (previous) {
        ImageList_Destroy(previous);
    }
}

/// Decodes only icons requested by the visible rows and shares them across visits.
int HistoryForm::ItemImage(const HistoryEntry& entry) {
    if (!images) {
        return I_IMAGENONE;
    }
    std::wstring site = HistorySite(entry.address);
    std::map<std::wstring, int>::const_iterator found = imageIndices.find(site);
    if (found != imageIndices.end()) {
        return found->second;
    }
    HBITMAP bitmap = HistoryBitmap(entry, site, history, imageSize, false);
    int index = I_IMAGENONE;
    if (bitmap) {
        index = ImageList_Add(images, bitmap, nullptr);
        DeleteObject(bitmap);
    }
    imageIndices.emplace(site, index);
    return index;
}

/// Supplies only the columns currently requested by the native list view.
void HistoryForm::DisplayItem(NMLVDISPINFOW& info) {
    LVITEMW& item = info.item;
    if (item.iItem < 0 || static_cast<size_t>(item.iItem) >= visible.size()) {
        return;
    }
    const HistoryEntry& entry = entries[visible[item.iItem]];
    if (item.mask & LVIF_IMAGE && !item.iSubItem) {
        item.iImage = ItemImage(entry);
    }
    if (!(item.mask & LVIF_TEXT)) {
        return;
    }
    if (item.iSubItem == 2) {
        if (item.pszText && item.cchTextMax > 0) {
            std::wstring text = FormatLocalDateTime(entry.time);
            wcsncpy_s(item.pszText, item.cchTextMax, text.c_str(), _TRUNCATE);
        }
        return;
    }
    const std::wstring& value = item.iSubItem == 1 ? entry.address : entry.title;
    item.pszText = const_cast<LPWSTR>(value.c_str());
}

/// Opens an entry in the associated browser while leaving the history window available.
void HistoryForm::OpenSelected() const {
    if (ListView_GetNextItem(list, -1, LVNI_SELECTED) >= 0) {
        SendMessageW(browser, WM_COMMAND, ID_HISTORY_OPEN, 0);
        SetForegroundWindow(browser);
    }
}

/// Handles date changes, virtual rows and double-clicks in the visit list.
LRESULT HistoryForm::Notify(NMHDR* header) {
    if (header->hwndFrom == dates && header->code == TVN_SELCHANGEDW && !updating) {
        day = static_cast<int>(reinterpret_cast<NMTREEVIEWW*>(header)->itemNew.lParam);
        Filter();
    } else if (header->hwndFrom == list && header->code == LVN_GETDISPINFOW) {
        DisplayItem(*reinterpret_cast<NMLVDISPINFOW*>(header));
    } else if (header->hwndFrom == list && header->code == NM_DBLCLK) {
        if (reinterpret_cast<NMITEMACTIVATE*>(header)->iItem >= 0) {
            OpenSelected();
        }
    }
    return 0;
}

/// Routes history shortcuts locally and keeps normal keyboard traversal between controls.
bool HistoryForm::Translate(MSG& message) const {
    if (!window || GetAncestor(message.hwnd, GA_ROOT) != window || message.message != WM_KEYDOWN) {
        return false;
    }
    if (message.wParam == VK_ESCAPE) {
        Close();
        return true;
    }
    if (message.wParam == 'F' && GetKeyState(VK_CONTROL) < 0) {
        SetFocus(search);
        SendMessageW(search, EM_SETSEL, 0, -1);
        return true;
    }
    if (message.wParam == VK_RETURN && message.hwnd == list) {
        OpenSelected();
        return true;
    }
    if (message.wParam == VK_RETURN && !visible.empty()) {
        SetFocus(list);
        ListView_SetItemState(list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, 0, FALSE);
        return true;
    }
    if (message.wParam == VK_TAB) {
        SetFocus(GetNextDlgTabItem(window, message.hwnd, GetKeyState(VK_SHIFT) < 0));
        return true;
    }
    return false;
}

/// Processes the native history window's lifecycle and profile notifications.
LRESULT HistoryForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleStatusContextMenu(status, message, wParam, lParam)) {
        return TRUE;
    }
    switch (message) {
        case WM_CREATE:
            if (!CreateControls()) {
                return -1;
            }
            return 0;
        case WM_NOTIFY:
            return Notify(reinterpret_cast<NMHDR*>(lParam));
        case WM_COMMAND:
            if (LOWORD(wParam) == HistorySearch && HIWORD(wParam) == EN_CHANGE && list) {
                Filter();
            }
            return 0;
        case HistoryChanged:
            dirty = true;
            if (wParam || GetActiveWindow() == window) {
                Refresh();
            }
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE && dirty) {
                Refresh();
            }
            break;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                Layout();
            }
            return 0;
        case WM_SETFOCUS:
            SetFocus(search);
            return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            UpdateFont();
            return 0;
        case WM_DPICHANGED:
            SetWindowPos(window, nullptr, reinterpret_cast<RECT*>(lParam)->left,
                reinterpret_cast<RECT*>(lParam)->top,
                reinterpret_cast<RECT*>(lParam)->right - reinterpret_cast<RECT*>(lParam)->left,
                reinterpret_cast<RECT*>(lParam)->bottom - reinterpret_cast<RECT*>(lParam)->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
            UpdateFont();
            return 0;
        case WM_CLOSE:
            Close();
            return 0;
        case WM_DESTROY:
            history->Detach(window);
            if (font) {
                DeleteObject(font);
            }
            font = nullptr;
            search = nullptr;
            dates = nullptr;
            list = nullptr;
            status = nullptr;
            images = nullptr;
            imageIndices.clear();
            day = 0;
            entries.clear();
            visible.clear();
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
