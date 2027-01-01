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

#include "PersistWindowState.h"
#include "WebScape.h"
#include "BrowserProfile.h"
#include <windows.h>
#include <commctrl.h>
#include <memory>
#include <string>
#include <vector>
#include <wrl.h>
#include <WebView2.h>

class GopherClient;

inline constexpr wchar_t DOWNLOADS_WINDOW_CLASS[] = PRODUCT_ID L".Downloads";
inline constexpr int DOWNLOADS_LIST = 100;
inline constexpr UINT DOWNLOAD_SAMPLE_INTERVAL = 500;
inline constexpr wchar_t DOWNLOAD_PART_SUFFIX[] = L".part";
inline constexpr UINT DOWNLOAD_OPEN_FILE = 45001;
inline constexpr UINT DOWNLOAD_OPEN_FOLDER = 45002;
inline constexpr UINT DOWNLOAD_PAUSE = 45003;
inline constexpr UINT DOWNLOAD_RESUME = 45004;
inline constexpr UINT DOWNLOAD_CANCEL = 45005;
inline constexpr UINT DOWNLOAD_REMOVE = 45006;
inline constexpr UINT DOWNLOAD_CLEAR = 45007;
inline constexpr UINT DOWNLOAD_CLOSE = 45008;

class ConnectionStatus;
class DownloadManager;
struct DownloadRequest;

struct DownloadRecord {
    std::wstring profile;
    std::wstring address;
    std::wstring path;
    std::wstring etag;
    std::wstring page;
    std::wstring site;
    bool fromAddress = false;
    INT64 received = 0;
    INT64 total = -1;
    COREWEBVIEW2_DOWNLOAD_STATE state = COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE;
};

class DownloadsForm {

public:
    ~DownloadsForm();
    HRESULT Add(const DownloadRequest& request, const std::wstring& path, DownloadManager* popup,
        ConnectionStatus* connection);
    HRESULT AddCompleted(const DownloadRecord& record);
    void RecordDirectoryDownload(const DownloadRecord& record);
    HRESULT AddGopher(const DownloadRecord& record, const std::shared_ptr<GopherClient>& client,
        ConnectionStatus* connection);
    HRESULT AddResumable(const DownloadRecord& record, ConnectionStatus* connection);
    bool AllowsTransfer(const std::wstring& containerId, const std::wstring& ticket,
        const std::wstring& address) const;
    void ReceiveTransfer(const std::wstring& containerId, const wchar_t* message);
    void InterruptTransfers(const std::wstring& containerId);
    void Show(HWND browser, HINSTANCE instance);
    void Close() const;
    void RefreshLanguage();
    void UpdateStatus() const;
    static std::wstring InterruptText(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason);
    bool HasActiveDownloads();
    bool HasActivePath(const std::wstring& path) const;
    bool HasHistory(const std::wstring& containerId);
    bool HasCompleted(const std::wstring& address, const std::wstring& containerId);
    bool ClearHistory(const std::wstring& containerId);
    void Shutdown();
    bool Translate(MSG& message);
    HWND GetWindow() const;

private:
    class DownloadItem;
    void Changed(DownloadItem* item, bool save);
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    bool CreateControls();
    HMENU CreateCommands(bool context);
    void UpdateFont();
    void Layout() const;
    void UpdateMenu(HMENU menu);
    void InsertRow(int index);
    void UpdateRow(int index);
    static void CALLBACK TransferTimerProc(HWND window, UINT message, UINT_PTR id, DWORD time);
    void UpdateTransferTimer();
    void StopTransferTimer();
    void RefreshTransfers();
    void SetCell(int row, int column, const std::wstring& text);
    void Execute(UINT command);
    bool RemoveRecords(bool all, const std::wstring& containerId = {});
    void ShowContextMenu(LPARAM position);
    void DragDownloadedFile(int index);
    HRESULT OpenFile(const DownloadRecord& record) const;
    HRESULT OpenFolder(const DownloadRecord& record);
    bool Load();
    bool Save(bool clearHistory = false, const std::wstring& containerId = {});
    void Report(const wchar_t* operation, HRESULT result) const;
    static void Diagnose(const wchar_t* operation, HRESULT result);
    static std::wstring FormatBytes(INT64 value);
    static std::wstring FormatState(const DownloadItem& item);
    static INT64 ReadNumber(const winrt::Windows::Data::Xml::Dom::XmlElement& element,
        const wchar_t* attribute, INT64 minimum, INT64 maximum);
    static void AppendText(const winrt::Windows::Data::Xml::Dom::XmlDocument& document,
        const winrt::Windows::Data::Xml::Dom::XmlElement& parent, const wchar_t* name,
        const std::wstring& text);

    HWND window = nullptr;
    HWND list = nullptr;
    HWND status = nullptr;
    HWND helpTarget = nullptr;
    HFONT font = nullptr;
    HFONT statusFont = nullptr;
    UINT dpi = USER_DEFAULT_SCREEN_DPI;
    bool loaded = false;
    bool valid = true;
    bool shuttingDown = false;
    UINT_PTR transferTimer = 0;
    std::wstring historyPath;
    PersistWindowState placement;
    std::vector<Microsoft::WRL::ComPtr<DownloadItem>> items;
};

DownloadsForm& GetDownloadsForm();
HRESULT RecordImageDownload(ICoreWebView2* browser, const std::wstring& address, const std::wstring& path,
    INT64 size);
