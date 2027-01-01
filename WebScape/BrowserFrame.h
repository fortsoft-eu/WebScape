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

#include "AboutForm.h"
#include "FindForm.h"
#include "HelpForm.h"
#include "PrintSettings.h"
#include "BookmarkManager.h"
#include "BookmarksForm.h"
#include "BrowserProfile.h"
#include "BrowserForm.h"
#include "TabStrip.h"
#include "WebScape.h"
#include "NetworkLogForm.h"
#include "HistoryForm.h"
#include "ExceptionsForm.h"
#include <commctrl.h>
#include <shellapi.h>
#include <wrl.h>
#include <string>
#include <vector>

class ModernPrintDialog;
struct ICoreWebView2Environment;

struct PendingBrowserPopup {
    Microsoft::WRL::ComPtr<BrowserForm> page;
    bool activate;
};

inline constexpr wchar_t BrowserFrameClassName[] = PRODUCT_ID L".BrowserFrame";
inline constexpr ULONG_PTR BrowserOpenRequestIdentifier = 0x57534350;
inline constexpr UINT BrowserOpenRequestsMessage = WM_APP + 44;
inline constexpr UINT BrowserTitleChangedMessage = WM_APP + 30;
inline constexpr UINT BrowserFullScreenChangedMessage = WM_APP + 43;
inline constexpr UINT BrowserInitializationMessage = WM_APP + 48;
inline constexpr UINT BROWSER_NAVIGATION_FINISHED = WM_APP + 50;
inline constexpr UINT BrowserPopupResolvedMessage = WM_APP + 51;
inline constexpr UINT BookmarkMenuWheelMessage = WM_APP + 86;
inline constexpr UINT BrowserAddressChangedMessage = WM_APP + 87;
inline constexpr UINT PageFindChangedMessage = WM_APP + 115;
inline constexpr UINT BookmarksReadyMessage = WM_APP + 116;

class BrowserFrame final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        IUnknown> {

public:
    BrowserFrame();
    ~BrowserFrame();
    static bool Register(HINSTANCE instance);
    static bool CreateNew(HINSTANCE instance, const std::wstring& target, int showCommand,
        BrowserContainer* scope = nullptr);
    static bool CreateInitial(HINSTANCE instance, const std::wstring& target, int showCommand);
    static bool Translate(MSG& message);
    static bool ClosingTabs(HWND owner);
    static ICoreWebView2Environment* SharedEnvironment(HWND owner, BrowserContainer* scope = nullptr);
    BrowserContainer& ActiveContainer() const;
    static constexpr UINT ContainerFirst = 30000;
    static constexpr UINT ContainerLimit = 40000;
    static bool IsContainerCommand(UINT command);
    static void FillContainerMenu(HMENU popup);
    static void OpenContainer(HWND root, UINT command, const std::wstring& target);
    static void UpdateIdleStatus();
    static void BrowsingDataChanged();
    static void UpdateBookmarkContent(HWND owner, const std::wstring& address, PageContent content);
    static HRESULT ClearProfileData(const std::vector<UINT>& controls, BrowserForm& page,
        bool temporary = false);
    static bool AddPopup(HWND root, BrowserForm* browser, ICoreWebView2Environment* environment,
        bool activate, bool waitForContent);
    static void OpenContextTarget(HWND root, ContextAction action, const std::wstring& address,
        const std::wstring& title);
    static bool OpenTab(HWND root, const std::wstring& target, bool activate,
        BrowserContainer* scope = nullptr, const std::wstring& searchText = L"",
        BrowserForm* supplied = nullptr);
    bool Create(HINSTANCE instance, const std::wstring& target, int showCommand,
        const BrowserSession* session = nullptr);
    HWND GetWindow() const;

private:
    struct FindSession {
        FindForm find;
        PageFind pageFind{ find };
    };

    struct ClearDataCallback {
        UINT control;
        bool cache;
        Microsoft::WRL::ComPtr<BrowserForm> temporary;
        HRESULT operator()(HRESULT result) const;
    };

    enum class TabCloseReason {
        Command,
        HeaderClick,
        StartupFailure
    };

    static constexpr size_t FeedItemImage = BookmarkMenuIconIndices.size();

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK TabsProc(HWND tabs, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR subclass,
        DWORD_PTR reference);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void RefreshMenuPopup(HMENU popup);
    void UpdateMenuLink(HMENU menu, WPARAM selection);
    bool AddTab(const std::wstring& target, BrowserForm* supplied = nullptr,
        ICoreWebView2Environment* sharedEnvironment = nullptr, bool activate = true,
        bool deferInitialization = false, int restoreIndex = -1, BrowserContainer* scope = nullptr);
    bool InsertTab(BrowserForm* page, bool activate, int restoreIndex = -1);
    bool ResolvePendingPopup(HWND page, bool show);
    bool StartTab(int index);
    void StartRestoredTabs();
    void RememberClosedTab(const BrowserForm& page, int index);
    void CloseTab(int index, TabCloseReason reason = TabCloseReason::Command);
    bool ShowTabContextMenu(POINT point);
    bool ConfirmDownloadClose(HWND closing) const;
    void MoveTab(int from, int index);
    size_t ClosedTabIndex(size_t offset) const;
    bool ReopenTab(size_t offset = 0);
    std::vector<HistoryEntry> ClosedTabEntries() const;
    void HandleStartupFailure(HWND page);
    bool SaveOpenTabs(bool closing);
    void ShowClearData();
    bool ClearStoredData(UINT control, BrowserContainer& scope);
    void ClearData(const std::vector<int>& controls, BrowserContainer& scope);
    LRESULT QueueOpenRequests(const COPYDATASTRUCT* request);
    void OpenPendingRequests();
    void OpenDroppedFiles(HDROP drop);
    void SelectTab(int index, bool layout = false);
    void UpdateMetrics();
    void UpdatePageTitle(HWND page);
    void UpdateTabCaptions(HWND page = nullptr);
    void UpdateWindowTitle();
    void UpdateIcons();
    void UpdateIcon(int index);
    int TabImage(const BrowserForm& page, int slot) const;
    void Layout();
    bool ResizeFullScreen() const;
    void SetFullScreen(bool enabled);
    void UpdateFullScreen();
    void ExitFullScreen();
    void ToggleFullScreen();
    void Execute(UINT command);
    std::wstring CurrentWebHost() const;
    void ToggleProtection(UINT command) const;
    static void SettingsChanged();
    void UpdateMenu();
    bool InitializeMenu();
    void UpdateCommandIcons();
    bool UpdateCommandIcon(UINT command, int iconIndex, HBITMAP& image, UINT dpi) const;
    void RefreshLanguage();
    void UpdateBookmarkStatus();
    void BookmarksChanged();
    static DWORD WINAPI ReadBookmarks(void* context);
    void FinishBookmarkLoad();
    bool LoadBookmarks();
    bool PrepareBookmarkImages(UINT dpi);
    const wchar_t* PrepareBookmarkMenu();
    void UpdateBookmarks();
    void UpdateFeedMenu(HMENU parent, UINT slot);
    void UpdateBookmarkPopup(HMENU menu);
    bool AppendBookmarkItems(HMENU menu, unsigned int folder);
    bool InsertBookmarkPopup(HMENU menu, UINT position, MENUITEMINFOW& entry, bool hasChildren);
    void SelectMenuItem(HMENU menu, UINT position);
    void ManageBookmarks();
    void AddBookmark();
    void AddBookmark(const std::wstring& address, const std::wstring& title, PageContent content);
    void AddAllBookmarks();
    void RemoveBookmark();
    void OpenPreferences(bool proxyPage = false) const;

    friend void HelpFormVisibilityChanged(HWND window, HWND owner);
    friend bool InitializeHelpForm(HWND window, HWND owner, PersistWindowState& state);

    friend void RefreshInformationWindows(HWND owner);
    friend void UpdateInformationWindowsTopmost(HWND owner);

    static LRESULT CALLBACK InformationFormProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    static DWORD WINAPI PrintInformationDocument(void* parameter);
    void ShowInformationWindow(bool showHelp);
    void ConnectInformationForm(HWND dialog);
    void RefreshInformation();
    void UpdateFindTarget(HWND dialog, UINT command = 0);
    void PrepareBookmarkFind();
    HWND InformationTextTarget();
    bool TranslateInformationMessage(MSG& message);
    bool HandleInformationMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void HandleInformationCommand(UINT command);
    void SetupInformationPage();
    void PrintInformationReport();
    void CompletePrint(PrintJob* job);
    void CompleteModernPrint(ModernPrintDialog* completed);
    void CloseInformationPrinting();
    void CloseInformationForms();

    HWND window;
    HWND tabs;
    HWND status;
    HWND informationSearchWindow = nullptr;
    HBITMAP bookmarkImages[FeedItemImage + 1] = {};
    HBITMAP preferencesImage = nullptr;
    HBITMAP addImage = nullptr;
    HBITMAP manageImage = nullptr;
    HMENU favorites;
    HMENU viewFeedMenu = nullptr;
    HMENU mainMenu;
    HINSTANCE instance;
    HACCEL accelerators = nullptr;
    HANDLE printThread = nullptr;
    HANDLE bookmarkThread = nullptr;
    HFONT font;
    HFONT statusFont;
    HIMAGELIST images;
    LONG_PTR savedStyle = 0;
    LONG_PTR savedExtendedStyle = 0;
    WINDOWPLACEMENT savedPlacement = {};
    bool fullScreen = false;
    bool manualFullScreen = false;
    bool startupComplete = false;
    bool closePending = false;
    bool inactiveStatusTimer = false;
    bool menuLinkVisible = false;
    bool restorePending = false;
    UINT commandMenuDpi = 0;
    UINT bookmarkDpi = 0;
    bool pageBookmarked = false;
    bool bookmarkMenuReady = false;
    std::uint64_t bookmarkMenuRevision = 0;
    int selected;
    TabStrip tabStrip;
    const BrowserSession* initialSession = nullptr;
    BrowserContainer* initialContainer = nullptr;
    std::wstring initialTarget;
    std::vector<std::wstring> pendingTargets;
    std::vector<ClosedTab> closedTabs;
    std::vector<Microsoft::WRL::ComPtr<BrowserForm>> pages;
    std::vector<PendingBrowserPopup> pendingPopups;
    PrintJob* activePrintJob = nullptr;
    ModernPrintDialog* modernPrint = nullptr;
    bool printDialogOpen = false;
    bool informationClosing = false;
    AppSettings informationSettings;
    PrintSettings printSettings;
    PersistWindowState aboutPlacement;
    AboutForm about;
    HelpForm help;
    BrowserContainer* displayedContainer = nullptr;
    std::optional<FindSession> findSession{ std::in_place };
    BookmarkManager bookmarks;
    BookmarkManager preparedBookmarks;
    std::vector<PageFeed> menuFeeds;
    BookmarkChildren bookmarkMenuChildren;
    BookmarkFolders populatedFolders;
    std::unordered_map<HMENU, unsigned int> pendingBookmarkPopups;
    BookmarksForm bookmarksForm;
    NetworkLogForm networkLog;
    HistoryForm historyForm;
    ExceptionsForm exceptions;
    PersistWindowState placement;
};
