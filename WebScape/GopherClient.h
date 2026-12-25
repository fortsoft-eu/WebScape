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

#include "NetworkRules.h"
#include "NativeAddress.h"
#include <winsock2.h>
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <winrt/Windows.Foundation.h>
#include "Localization.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string_view>

inline constexpr UINT GopherProgressMessage = WM_APP + 101;
inline constexpr UINT GopherContentMessage = WM_APP + 102;
inline constexpr UINT NativeDocumentMessage = WM_APP + 103;

namespace NativeSocket {

    inline constexpr DWORD TransferTimeout = 30000;

    HRESULT WaitSocket(SOCKET connection, bool write, const std::atomic_bool& canceled, bool pending = false);
    HRESULT SendAll(SOCKET connection, std::string_view bytes, const std::atomic_bool& canceled);
}

struct GopherProgress {
    TextId text;
    std::wstring detail;
};

struct FtpSession;
struct FtpCredentials;

class GopherClient {

public:
    static constexpr wchar_t TextStyle[] = L"body{font:10pt/105% monospace}pre{font:inherit}";

    GopherClient(const std::wstring& address, HWND owner);
    static void CloseFtpSessions();
    static HRESULT Register(ICoreWebView2EnvironmentOptions* options);
    static int MenuIcon(char type, std::string_view selector);
    static std::wstring PageStyle();
    static std::wstring RequestAddress(std::wstring address);
    static std::wstring DisplayAddress(std::wstring address);
    static std::wstring Normalize(const std::wstring& address);
    static std::wstring Host(const std::wstring& address);
    static bool IsDownload(const std::wstring& address);
    static bool IsScpDirectory(std::wstring_view address);
    static std::wstring FileName(const std::wstring& address, std::wstring& extension);
    bool IsFtpFile() const;
    std::wstring ImageSuffix() const;
    std::shared_ptr<const std::string> PageSource() const;
    static HRESULT Show(const std::shared_ptr<GopherClient>& client, ICoreWebView2Environment* environment,
        ICoreWebView2WebResourceRequestedEventArgs* arguments, HWND owner, bool source,
        std::shared_ptr<const std::string> snapshot);
    bool NextProgress(GopherProgress& update);
    void Deliver(ICoreWebView2* browser, bool ready);
    bool HasDocument() const;
    winrt::Windows::Foundation::IAsyncOperation<int32_t> FetchAsync(HANDLE file = nullptr,
        std::wstring directory = {});
    void ResumeLogin() const;
    void Cancel();
    INT64 Received() const;
    HRESULT PageResult() const;

private:
    friend class FtpClient;
    friend class TftpClient;
    friend class SshClient;
    friend class CapsuleClient;
    friend class FspClient;
    friend class WebDavClient;
    friend class MailClient;

    HRESULT Fetch(HANDLE file);
    void RememberFtpLogin();
    HRESULT OpenConnection(const NativeAddress& target, SOCKET& connection);
    HRESULT WriteData(HANDLE file, const char* data, DWORD size);
    HRESULT DescribeFtpFile(const std::string& name);
    HRESULT OpenFtpStream(const std::string& name);
    HRESULT WriteFtpData(const std::string& name, const char* data, DWORD size);
    HRESULT AddDirectoryEntry(std::string_view name, bool directory);
    HRESULT FormatDirectory(const NativeAddress& target, bool machine);
    static winrt::fire_and_forget LoadPage(std::shared_ptr<GopherClient> client, bool source);
    static HRESULT ScriptCompleted(const std::weak_ptr<GopherClient>& client, HRESULT result, LPCWSTR value);
    std::string PageHeader(const NativeAddress& target) const;
    HRESULT FormatPage(const NativeAddress& target);
    HRESULT Publish(const NativeAddress& target, bool final);
    HRESULT QueuePart(std::string opening, std::wstring script);
    std::wstring NextPart();
    std::string TakeHeader();
    void StartDocument();
    HRESULT PrepareTextPage(const std::shared_ptr<GopherClient>& client);
    void CompleteResponse(HRESULT result, const std::string& content, const std::wstring& contentType);
    void ReportProgress(TextId text, const std::wstring& detail = L"");
    HRESULT ConnectServer(const std::wstring& host, unsigned short port, SOCKET& connection);
    HRESULT Receive(SOCKET connection, HANDLE file, const NativeAddress& target);
    HRESULT Respond(HRESULT result, const std::string& content, const std::wstring& contentType);

    HWND progressWindow = nullptr;
    HWND loginOwner = nullptr;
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
    std::wstring serverAddress;
    std::wstring serverKey;
    std::wstring downloadDirectory;
    ProxySettings proxy;
    std::mutex progressLock;
    std::condition_variable partConsumed;
    std::deque<GopherProgress> progress;
    std::atomic_bool canceled = false;
    std::atomic<INT64> received = 0;
    std::string body;
    std::shared_ptr<const std::string> pageSource;
    std::wstring mime;
    std::string readerType;
    std::string header;
    std::deque<std::wstring> parts;
    std::string menuStyle;
    std::string pageStyle;
    size_t formattedSize = 0;
    std::wstring documentKey;
    bool ftpAuthenticated = false;
    bool ftpFile = false;
    bool convertHtml = false;
    bool decodeText = false;
    bool streaming = false;
    bool sending = false;
    bool hasDocument = false;
    HRESULT transferResult = E_PENDING;
    HRESULT pageResult = S_OK;
};
