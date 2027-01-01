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

#include <winrt/Windows.Data.Xml.Dom.h>
#include "PersistWindowState.h"
#include <windows.h>
#include <commctrl.h>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

class Favicon;
struct sqlite3;
struct ICoreWebView2;

using ScrollPositions = std::map<int, POINT>;

struct BrowserTabState {
    std::wstring containerId;
    std::wstring address;
    std::wstring title;
    std::wstring favicon;
    int historyIndex = 0;
    bool muted = false;
    bool download = false;
    std::vector<std::wstring> history;
};

struct ClosedTab {
    BrowserTabState state;
    int index = 0;
    bool pageLoaded = false;
    std::wstring search;
    ScrollPositions positions;
};

std::vector<ClosedTab> RecentClosedTabs(const std::vector<ClosedTab>& tabs);
std::vector<ClosedTab> ReadClosedTabs(const winrt::Windows::Data::Xml::Dom::XmlElement& parent);
void WriteClosedTabs(const winrt::Windows::Data::Xml::Dom::XmlDocument& document,
    const winrt::Windows::Data::Xml::Dom::XmlElement& parent, const std::vector<ClosedTab>& tabs);

struct PageHistoryEntry {
    int identifier = -1;
    std::wstring address;
};

class PageHistory {

public:
    void Restore(const std::vector<std::wstring>& entries, int index, const std::wstring& address,
        const ScrollPositions& saved = {});
    void NewNavigation();
    void Redirect(const std::wstring& address);
    void Update(const std::vector<PageHistoryEntry>& entries, int selected);
    bool CanGo(int direction) const;
    bool Select(int direction, std::wstring& address, int& identifier);
    void Snapshot(const std::wstring& address, std::vector<std::wstring>& entries, int& index) const;
    void RecordScroll(const std::wstring& address, const wchar_t* message);
    void RestoreScroll(ICoreWebView2* view, const std::wstring& address);
    ScrollPositions SavedPositions() const;

private:
    int FirstPage() const;
    void Truncate(int count);
    void Append(const PageHistoryEntry& entry, int after);

    int current = -1;
    int requested = -1;
    std::vector<std::wstring> addresses;

    bool initialReplaced = false;
    std::wstring requestedAddress;
    std::map<int, int> runtime;
    ScrollPositions positions;
    std::wstring returningTo;
    POINT offset = {};
};

HBITMAP LoadHistoryImage(const std::wstring& address, int size);

struct HistoryEntry {
    std::wstring address;
    std::wstring title;
    std::wstring icon;
    SYSTEMTIME time = {};
    INT64 id = 0;
    int day = 0;
};

inline constexpr UINT HistoryChanged = WM_APP + 107;

struct VisitCounts {
    struct AddressVisits {
        std::vector<INT64> ids;
        INT64 lastVisitTime = 0;
    };

    using AddressIndex = std::unordered_map<std::wstring, AddressVisits>;
    INT64 lastVisit = 0;
    AddressIndex byAddress;
};

struct BookmarkVisits {
    INT64 total = 0;
    INT64 last = 0;
    INT64 time = 0;
};

using BookmarkVisitIndex = std::map<std::wstring, BookmarkVisits>;

class BrowsingHistory {

public:
    BrowsingHistory() = default;
    BrowsingHistory(const BrowsingHistory&) = delete;
    BrowsingHistory& operator=(const BrowsingHistory&) = delete;
    ~BrowsingHistory();
    void SetDirectory(const std::wstring& directory);
    INT64 Record(const std::wstring& address, const std::wstring& title, const Favicon* favicon);
    void UpdateIcon(INT64 visit, const std::wstring& address, const Favicon* favicon);
    std::wstring ReadIcon(const std::wstring& site) const;
    void UpdateTitle(INT64 visit, const std::wstring& address, const std::wstring& title);
    bool Read(std::vector<HistoryEntry>& entries, bool recent);
    BookmarkVisitIndex retained;
    const VisitCounts* ReadVisitCounts();
    bool Clear();
    void Attach(HWND viewer);
    void Detach(HWND viewer);

private:
    bool Open();
    void Notify(bool cleared, bool newVisit = false) const;

    sqlite3* database = nullptr;
    std::wstring directory;
    std::vector<HWND> viewers;
    VisitCounts counts;
};

class HistoryForm {

public:
    static constexpr UINT FirstRecent = 41000;
    static constexpr UINT MenuMaximum = 499;
    static constexpr UINT FirstClosed = FirstRecent + MenuMaximum;
    static constexpr UINT RestoreAll = FirstClosed + MenuMaximum;

    ~HistoryForm();
    void Show(HWND owner, HINSTANCE instance, BrowsingHistory& source);
    void Close() const;
    void RefreshLanguage();
    void UpdateStatus() const;
    bool Translate(MSG& message) const;
    void UpdateMenu(HWND owner, HMENU popup, BrowsingHistory* source,
        const std::vector<HistoryEntry>& closed);
    std::wstring Address(UINT command) const;

private:
    static LRESULT CALLBACK WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT Notify(NMHDR* header);
    bool CreateControls();
    void UpdateFont();
    void Layout() const;
    void Refresh();
    void UpdateDates();
    void Filter();
    void OpenSelected() const;
    void DisplayItem(NMLVDISPINFOW& info);
    void ResetImages();
    int ItemImage(const HistoryEntry& entry);
    void ClearMenuImages();
    void AppendPage(HMENU menu, UINT command, const HistoryEntry& entry, BrowsingHistory* source, int size);

    HWND window = nullptr;
    HWND browser = nullptr;
    HWND label = nullptr;
    HWND search = nullptr;
    HWND dates = nullptr;
    HWND list = nullptr;
    HWND status = nullptr;
    HFONT font = nullptr;
    HIMAGELIST images = nullptr;
    int imageSize = 0;
    PersistWindowState placement;
    BrowsingHistory* history = nullptr;
    bool updating = false;
    bool dirty = false;
    int day = 0;
    std::vector<HBITMAP> menuImages;
    std::map<std::wstring, int> imageIndices;
    std::map<UINT, std::wstring> menuAddresses;
    std::vector<HistoryEntry> entries;
    std::vector<size_t> visible;
};
