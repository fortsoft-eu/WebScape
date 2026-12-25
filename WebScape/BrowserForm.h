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

#include "BrowserProfile.h"
#include "InputHistory.h"
#include "ConnectionStatus.h"
#include "RequestPolicy.h"
#include "DownloadManager.h"
#include "ContextMenu.h"
#include "ImageTools.h"
#include "BrowserDialogs.h"
#include "AutoComplete.h"
#include <windows.h>
#include <commctrl.h>
#include <wrl.h>
#include <WebView2.h>
#include <deque>
#include <map>
#include <string>
#include <vector>

class BrowserForm final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
        ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
        ICoreWebView2NavigationStartingEventHandler,
        ICoreWebView2ContentLoadingEventHandler,
        ICoreWebView2DOMContentLoadedEventHandler,
        ICoreWebView2NavigationCompletedEventHandler,
        ICoreWebView2SourceChangedEventHandler,
        ICoreWebView2HistoryChangedEventHandler,
        ICoreWebView2DocumentTitleChangedEventHandler,
        ICoreWebView2WebMessageReceivedEventHandler,
        ICoreWebView2ContainsFullScreenElementChangedEventHandler,
        ICoreWebView2NewWindowRequestedEventHandler,
        ICoreWebView2LaunchingExternalUriSchemeEventHandler,
        ICoreWebView2AcceleratorKeyPressedEventHandler,
        ICoreWebView2ZoomFactorChangedEventHandler,
        ICoreWebView2ProcessFailedEventHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
        ICoreWebView2ShowSaveAsUICompletedHandler,
        ICoreWebView2ScriptDialogOpeningEventHandler,
        ICoreWebView2PermissionRequestedEventHandler> {

public:
    BrowserForm();
    ~BrowserForm();
    bool Create(HINSTANCE instance, const std::wstring& target, int showCommand,
        ICoreWebView2Environment* sharedEnvironment = nullptr, HWND parent = nullptr,
        HWND sharedStatus = nullptr, bool deferInitialization = false);
    bool Start(ICoreWebView2Environment* sharedEnvironment = nullptr);
    bool HasFinishedNavigation() const;
    bool HasLoadedPage() const;
    static bool Register(HINSTANCE instance);
    HWND GetWindow() const;
    std::wstring GetTitle() const;
    void RefreshLanguage();
    BrowserTabState GetSessionState() const;
    void RestoreSessionState(const BrowserTabState& state);
    void ClearHistory(UINT control);
    ICoreWebView2Environment* GetEnvironment() const;
    ICoreWebView2* GetWebView() const;
    bool HasPageIcon() const;
    bool CanUseDefaultPageIcon() const;
    HBITMAP GetFaviconBitmap(int size) const;
    void SetVisible(bool visible);
    void ResumeWebDialogs();
    void RefreshPageStatus() const;
    double ZoomFactor() const;
    void SetZoomFactor(double factor);
    void RestoreInputCaret() const;
    void SetFullScreen(bool enabled);
    bool HasFullScreenElement() const;
    void ExitFullScreenElement();
    void ApplySettings();
    void UpdateEditMenu(HMENU menu);
    void UpdateAudioMenu(HMENU menu) const;
    bool TranslateFind(MSG& message);
    void UpdateScreenshotMenu(HMENU menu) const;
    std::wstring GetAddress() const;
    std::wstring GetNetworkPageHost() const;
    void Navigate(const std::wstring& input);

    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, COREWEBVIEW2_SAVE_AS_UI_RESULT saved) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Environment* environment) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller* controller) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NavigationStartingEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2ContentLoadingEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2DOMContentLoadedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NavigationCompletedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2SourceChangedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2WebMessageReceivedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender, IUnknown* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2NewWindowRequestedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2LaunchingExternalUriSchemeEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2Controller* sender,
        ICoreWebView2AcceleratorKeyPressedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2Controller* sender, IUnknown* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2ProcessFailedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2ScriptDialogOpeningEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2PermissionRequestedEventArgs* arguments) override;

private:
    struct NativePaintCallback {
        Microsoft::WRL::ComPtr<BrowserForm> page;
        UINT64 navigation = 0;
        HRESULT operator()(HRESULT result, LPCWSTR response) const;
    };

    struct GopherSourceCallback {
        Microsoft::WRL::ComPtr<BrowserForm> page;
        UINT64 navigation = 0;
        HRESULT operator()(HRESULT result, LPCWSTR response) const;
    };

    struct HistoryResetCallback {
        Microsoft::WRL::ComPtr<BrowserForm> page;
        HRESULT operator()(HRESULT result, LPCWSTR response) const;
    };

    struct WebDialogRequest {
        Microsoft::WRL::ComPtr<ICoreWebView2ScriptDialogOpeningEventArgs> script;
        Microsoft::WRL::ComPtr<ICoreWebView2PermissionRequestedEventArgs> permission;
        Microsoft::WRL::ComPtr<ICoreWebView2Deferral> deferral;
        std::wstring error;
        std::wstring navigationStatus;
    };

    struct PageHistoryEntry {
        int identifier = -1;
        std::wstring address;
    };

    struct CachedTextPage {
        int identifier;
        ULONGLONG created;
        TextPageResponse response;
    };

    class PageHistory {

    public:
        void Restore(const std::vector<std::wstring>& addresses, int index, const std::wstring& address);
        void NewNavigation();
        void Redirect(const std::wstring& address);
        void Update(const std::vector<PageHistoryEntry>& entries, int current);
        void ClearTextPages();
        void RememberTextPage(const PageHistoryEntry& entry, TextPageResponse& response);
        bool GetTextPage(int identifier, const std::wstring& address, TextPageResponse& response) const;
        bool CanGo(int direction) const;
        bool Select(int direction, std::wstring& address, int& identifier);
        void Snapshot(const std::wstring& address, std::vector<std::wstring>& entries, int& current) const;

    private:
        void Truncate(int count);
        void Append(const PageHistoryEntry& entry, int after);

        int current = -1;
        int requested = -1;
        bool initialReplaced = false;
        std::wstring requestedAddress;
        std::vector<std::wstring> addresses;
        std::map<int, int> runtime;
        std::deque<CachedTextPage> textPages;
    };

    class PageFeaturesProbe;
    class TextPage;

    enum class TextPhase {
        None,
        Loading,
        Capturing,
        Replacing,
        Rendering,
        Restoring
    };

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK InputProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void StartImageDrag();
    bool CreateControls();
    void UpdateMetrics();
    void Layout();
    void RedrawNavigation() const;
    void Execute(UINT command);
    void ViewSource();
    void SavePage();
    void OpenSource(std::shared_ptr<const std::string> snapshot);
    void NavigateAddress();
    void QueueHistorySelection(HWND combo);
    void CommitHistorySelection(HWND combo, bool forceNavigation);
    void RememberLoadedTab();
    void RestorePreviousPage();
    void NavigateHistory(int direction);
    void QueueNavigation(const std::wstring& target, int entry);
    void Search();
    void FocusInput(HWND input);
    void AddPageCommands(HMENU menu) const;
    static void AddContextCommands(HWND owner, HMENU menu);
    static bool AddSaveTarget(HWND owner, HMENU menu, const wchar_t* address);
    void UpdateNavigation();
    void SetContentReady(bool ready);
    void UpdateContentVisibility();
    COLORREF PageBackground() const;
    void PaintBackground() const;
    bool DrawNativeCover(const DRAWITEMSTRUCT* item) const;
    void UpdatePageBackground();
    void CoverNativeDocument();
    void WaitForNativePaint();
    void FinishNativePaint(bool painted);
    void RevealNativeDocument();
    void InvalidateViewport() const;
    void ApplyPageStyle();
    bool IsWebAddress() const;
    bool CanToggleAudio() const;
    void SetMuted(bool value);
    void ApplyTextMode();
    void BeginTextPage();
    void RestoreTextPage(ICoreWebView2NavigationStartingEventArgs* arguments, int identifier);
    void ClearTextPages();
    void CaptureTextPage();
    bool ResetTextPage();
    void CompleteTextPage(HRESULT result);
    void UpdateSource(bool readSource = true, bool forceAddress = false);
    void UpdateTitle();
    void UpdateFullScreenElement();
    void SetStatus(const wchar_t* text, bool persistent = false);
    void ReadPageFeatures(UINT64 navigation);
    void SetPageFeatures(unsigned int features);
    void FailNavigation(bool report = true, const wchar_t* detail = nullptr);
    void ReportError(const wchar_t* operation, HRESULT result);
    void FinishInitialization(HRESULT result);
    void NotifyNavigationFinished();
    void FinishNavigation(HRESULT gopherResult, bool pageLoaded, COREWEBVIEW2_WEB_ERROR_STATUS error);
    void UpdateNavigationStatus();
    void UpdateGopherProgress() const;
    void RestoreNativeNavigation();
    void QueueGopherDownload(const std::wstring& target);
    void FailInitialization(const wchar_t* operation, HRESULT result);
    void Check(HRESULT result, const wchar_t* operation);
    void CloseBrowser();
    HRESULT InitializeWebDialogs();
    HRESULT QueueWebDialog(const WebDialogRequest& request);
    HRESULT ShowScriptDialog(ICoreWebView2ScriptDialogOpeningEventArgs* arguments) const;
    HRESULT ShowPermissionDialog(ICoreWebView2PermissionRequestedEventArgs* arguments) const;
    static bool IsNavigationError(const WebDialogRequest& request);
    void ShowTabError(const WebDialogRequest& request);
    void ShowNextWebDialog();
    void CloseWebDialogs();
    static const wchar_t* PermissionName(COREWEBVIEW2_PERMISSION_KIND kind);
    static void DiagnoseWebDialog(const wchar_t* operation, HRESULT result);
    void CompletePopup();
    void ResolvePopup(bool show);
    void OpenFile();
    void Print();
    void CaptureScreenshot(bool fullPage);
    void SaveScreenshot();
    HWND GetFocusedInput() const;
    void UndoInput(HWND input, bool redo);
    void ExecuteEdit(UINT command);
    void FindPage(UINT command);
    void ShowInputMenu(HWND input, LPARAM position);
    void RequestHistory(int direction);
    void OpenWindow(const std::wstring& target);
    UINT GetKeyCommand(UINT key, bool menuKeyDown = false) const;

    HWND window;
    HWND toolbar;
    HWND addressCombo;
    HWND searchCombo;
    HWND address;
    HWND search;
    HWND status;
    HWND nativeCover = nullptr;
    HINSTANCE instance;
    HFONT font;
    HFONT statusFont;
    HIMAGELIST images;
    HRESULT initializationResult = E_PENDING;
    UINT dpi;
    int navigationHeight;
    int historyDropHeight = 0;
    int initialShowCommand = SW_HIDE;
    UINT64 activeNavigation;
    UINT64 zoomNavigation = 0;
    UINT64 coveredNavigation = 0;
    unsigned int pageFeatures = 0;
    COLORREF webViewBackground = RGB(255, 255, 255);
    double zoomFactor = 1.0;
    UINT_PTR handledPolicyRevision = 0;
    bool closing;
    bool loading;
    bool addressFocused = false;
    bool addressCanRedo = false;
    bool searchCanRedo = false;
    bool fullScreen = false;
    bool fullScreenElement = false;
    bool restoringTab = false;
    bool restorePrevious = false;
    bool restoredTitle = false;
    bool navigationQueued = false;
    bool navigationFailed = false;
    bool contentReady = false;
    bool nativeBlankBackground = false;
    bool nativePaintPending = false;
    TextPhase textPhase = TextPhase::None;
    bool textMode = false;
    bool textDisplayed = false;
    bool muted = false;
    bool pageIconAvailable = false;
    bool showingWebDialog = false;

    bool contentErrorPage = false;
    bool policyInitialized = false;
    bool initializationStarted = false;
    bool firstNavigationFinished = false;
    bool pendingPopup = false;
    bool historyPending = false;
    bool historyDirty = false;
    bool discardHistory = false;
    PageHistory pageHistory;
    TextPageResponse pendingTextPage;
    BrowserTabState lastLoadedTab;
    HistoryAutoComplete addressSuggestions;
    HistoryAutoComplete searchSuggestions;
    int historyDirection = 0;
    int historyEntry = -1;
    std::wstring initialTarget;
    std::shared_ptr<const std::string> pendingGopherSource;
    std::wstring typedAddress;
    std::wstring selectedAddressHistory;
    std::wstring selectedSearchHistory;
    std::wstring navigationTarget;
    std::wstring pageTitle;
    std::wstring profilePath;
    std::wstring parentTarget;
    std::wstring ftpSaveTarget;
    std::wstring inheritedSite;
    std::wstring previousNavigationSite;
    ImageDrag imageDrag;
    AutoComplete formSuggestions;
    Microsoft::WRL::ComPtr<Favicon> favicon;
    Microsoft::WRL::ComPtr<PageScreenshot> screenshot;
    Microsoft::WRL::ComPtr<PageFind> pageFind;
    Microsoft::WRL::ComPtr<ConnectionStatus> connectionStatus;
    Microsoft::WRL::ComPtr<RequestPolicy> policy;
    Microsoft::WRL::ComPtr<DownloadManager> downloads;
    Microsoft::WRL::ComPtr<ContextMenu> contextMenu;
    std::vector<WebDialogRequest> webDialogs;
    EventRegistrationToken scriptDialogToken = {};
    EventRegistrationToken permissionDialogToken = {};
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> webView;
    Microsoft::WRL::ComPtr<ICoreWebView2NewWindowRequestedEventArgs> popupRequest;
    Microsoft::WRL::ComPtr<ICoreWebView2Deferral> popupDeferral;
};
