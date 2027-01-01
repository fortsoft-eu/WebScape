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

#include "NetworkRules.h"
#include "NativeAddress.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <winrt/Windows.Foundation.h>
#include "Localization.h"
#include APPLICATION_HEADER
#include "FeedPreview.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string_view>
#include <vector>

inline constexpr UINT GopherProgressMessage = WM_APP + 101;
inline constexpr UINT GopherContentMessage = WM_APP + 102;
inline constexpr UINT NativeDocumentMessage = WM_APP + 103;

namespace NativeSocket {

    int Resolve(const std::wstring& host, unsigned short port, int type, ADDRINFOEXW** addresses);
    HRESULT WaitSocket(SOCKET connection, bool write, const std::atomic_bool& canceled);
    HRESULT SendAll(SOCKET connection, std::string_view bytes, const std::atomic_bool& canceled);
}

struct GopherProgress {
    TextId text;
    std::wstring detail;
};

enum class NewsStatus {
    ReportedEmpty,
    Unchecked,
    NoArticles,
    Full
};

struct NewsGroup;

struct NativePageResponse {
    Microsoft::WRL::ComPtr<IStorage> storage;
    Microsoft::WRL::ComPtr<IStream> stream;
    std::shared_ptr<const std::string> document;
    std::shared_ptr<const std::string> source;
    std::shared_ptr<const std::vector<NewsGroup>> newsGroups;
    NewsStatus newsStatus = NewsStatus::Unchecked;
    std::wstring mime;
    bool ftpFile = false;
    bool mailTls = false;
    std::wstring endpoint;
    PageContent content = PageContent::Unknown;
};

struct FtpSession;
struct FtpCredentials;

class GopherClient {

public:
    static constexpr wchar_t TextStyle[] = L"body{font:10pt/105% monospace}pre{font:inherit}";

    GopherClient(const std::wstring& address, HWND owner, const std::wstring& profile,
        const ProxySettings& connection);
    static void CloseFtpSessions();
    static HRESULT Register(ICoreWebView2EnvironmentOptions* options);
    static int MenuIcon(char type, std::string_view selector);
    static std::wstring PageStyle();
    static std::wstring RequestAddress(std::wstring address);
    static std::wstring DisplayAddress(std::wstring address);
    static std::wstring Normalize(const std::wstring& address);
    static std::wstring Host(const std::wstring& address);
    static bool IsScpDirectory(std::wstring_view address);
    static std::wstring FileName(const std::wstring& address, std::wstring& extension);
    bool IsFtpFile() const;
    static void BeginDownload(const std::shared_ptr<GopherClient>& client, HWND owner);
    HRESULT DownloadStatus(std::wstring& extension) const;
    winrt::Windows::Foundation::IAsyncOperation<int32_t> ContinueDownload(HANDLE file,
        const std::wstring& path);
    NativePageResponse PageSource() const;
    std::shared_ptr<const std::vector<NewsGroup>> NewsGroups() const;
    PageContent GetPageContent() const;
    const wchar_t* Transport() const;
    std::wstring_view Endpoint() const;
    static NativePageResponse CachedPage(const std::wstring& url, const std::wstring& id);
    static void ClearPageCache(const std::wstring& id);
    void CachePage(const std::wstring& url) const;
    static HRESULT Show(const std::shared_ptr<GopherClient>& client, ICoreWebView2Environment* environment,
        ICoreWebView2WebResourceRequestedEventArgs* arguments, HWND owner, bool source,
        NativePageResponse snapshot);
    bool NextProgress(GopherProgress& update);
    void Deliver(ICoreWebView2* browser, bool ready);
    bool HasDocument() const;
    winrt::Windows::Foundation::IAsyncOperation<int32_t> FetchAsync(HANDLE file = nullptr);
    void ResumeLogin() const;
    void Cancel();
    INT64 Received() const;
    HRESULT PageResult() const;
    int HttpStatus() const;
    const std::wstring& ServerStatus() const;
    bool AllowsFormTarget(std::wstring_view target) const;

private:
    friend class FtpChannel;
    friend class WebDavStream;
    friend class FtpClient;
    friend class TftpClient;
    friend class SshClient;
    friend class CapsuleClient;
    friend class FspClient;
    friend class WebDavClient;
    friend class MailClient;

    HRESULT Fetch(HANDLE file);
    void RememberFtpLogin();
    void SetSshConnection(SOCKET connection);
    HRESULT OpenConnection(NativeAddress& target, SOCKET& connection);
    HRESULT FetchFtp(NativeAddress& target, SOCKET& connection, HANDLE file);
    static winrt::Windows::Foundation::IAsyncOperation<int32_t> RunDownload(
        std::shared_ptr<GopherClient> client);
    HRESULT WaitForDownloadTarget();
    HRESULT WriteDownload(const char* data, DWORD size, bool final);
    HRESULT WriteData(HANDLE file, const char* data, DWORD size);
    HRESULT DescribeFtpFile(const std::string& name);
    HRESULT OpenFtpStream(const std::string& name);
    HRESULT PreviewFile(const std::string& name);
    HRESULT WriteFtpData(const std::string& name, const char* data, DWORD size);
    HRESULT AddDirectoryEntry(const NativeAddress& target, std::string_view name, bool directory);
    HRESULT WriteDirectory(const NativeAddress& target, bool machine, const char* data, DWORD size);
    HRESULT FormatDirectory(const NativeAddress& target, bool machine, bool final = true);
    static winrt::fire_and_forget LoadPage(std::shared_ptr<GopherClient> client, bool source);
    static HRESULT ScriptCompleted(const std::weak_ptr<GopherClient>& client, HRESULT result, LPCWSTR value);
    std::string PageHeader(const NativeAddress& target) const;
    HRESULT FormatPage(const NativeAddress& target);
    HRESULT Publish(const NativeAddress& target, bool final);
    std::wstring PagePart(std::string_view input, bool final) const;
    HRESULT PublishRows(const NativeAddress& target, std::string_view rows, bool final = false);
    HRESULT FinishRows(const NativeAddress& target, std::string& page, bool ordered = false);
    HRESULT QueuePart(std::string opening, std::wstring script);
    std::wstring NextPart();
    std::string TakeHeader();
    void StartDocument();
    void AppendSource(std::string_view bytes);
    void FinishSource();
    bool IsBinaryPage() const;
    bool IsMarkdown() const;
    std::string PreviewDocument();
    HRESULT PrepareTextPage(const std::shared_ptr<GopherClient>& client);
    void CompleteResponse(HRESULT result, const std::string& content, const std::wstring& contentType);
    void ReportProgress(TextId text, const std::wstring& detail = L"");
    HRESULT ConnectServer(const std::wstring& host, unsigned short port, SOCKET& connection,
        unsigned short* selectedPort = nullptr);
    HRESULT FetchGopher(SOCKET connection, HANDLE file, const NativeAddress& target);
    HRESULT Respond(HRESULT result, const std::string& content, const std::wstring& contentType);

    HWND progressWindow = nullptr;
    HWND loginOwner = nullptr;
    HWND downloadWindow = nullptr;
    HANDLE downloadFile = nullptr;
    SOCKET sshConnection = INVALID_SOCKET;
    winrt::Windows::Foundation::IAsyncOperation<int32_t> downloadTask{ nullptr };
    winrt::handle loginReady;
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceRequestedEventArgs> arguments;
    Microsoft::WRL::ComPtr<ICoreWebView2Deferral> deferral;
    Microsoft::WRL::ComPtr<ICoreWebView2ExecuteScriptCompletedHandler> callback;
    Microsoft::WRL::ComPtr<IStorage> ftpStorage;
    Microsoft::WRL::ComPtr<IStream> ftpStream;
    std::shared_ptr<FtpSession> ftpSession;
    std::shared_ptr<const FtpCredentials> ftpLogin;
    std::wstring address;
    std::wstring profileId;
    std::wstring serverAddress;
    std::wstring serverKey;
    std::wstring serverStatus;
    std::atomic_bool inputForm = false;
    unsigned short ftpsPort = 0;
    std::wstring downloadDirectory;
    std::wstring downloadExtension;
    std::string downloadHeader;
    std::atomic<HRESULT> downloadStatus = E_PENDING;
    std::atomic<int> httpStatus = 0;
    ProxySettings proxy;
    std::mutex progressLock;
    std::condition_variable partConsumed;
    std::deque<GopherProgress> progress;
    std::atomic_bool canceled = false;
    std::atomic<INT64> received = 0;
    std::string body;
    std::string sourceHeaders;
    std::string sourceBytes;
    bool sourceOverflow = false;
    std::shared_ptr<const std::string> pageSource;
    std::shared_ptr<const std::string> renderedPage;
    std::shared_ptr<const std::vector<NewsGroup>> newsGroups;
    NewsStatus newsStatus = NewsStatus::Unchecked;
    std::wstring mime;
    std::string readerType;
    MarkdownPreview markdown;
    PageContent documentContent = PageContent::Unknown;
    std::string header;
    std::string listingStart;
    std::string pendingRows;
    std::string streamedDocument;
    bool finalRows = false;
    std::deque<std::wstring> parts;
    std::string menuStyle;
    std::string pageStyle;
    size_t formattedSize = 0;
    size_t menuRows = 0;
    size_t publishedSize = 0;
    size_t directoryOffset = 0;
    std::wstring documentKey;
    bool mailTls = false;
    bool ftpAuthenticated = false;
    bool ftpFile = false;
    bool previewChecked = false;
    NativeAddress previewTarget;
    bool convertHtml = false;
    bool decodeText = false;
    bool streaming = false;
    bool sending = false;
    bool hasDocument = false;
    HRESULT transferResult = E_PENDING;
    HRESULT pageResult = S_OK;
};
