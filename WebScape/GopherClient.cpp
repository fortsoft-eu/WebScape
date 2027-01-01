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

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include "GopherClient.h"
#include "FtpChannel.h"
#include "FtpClient.h"
#include "CapsuleClient.h"
#include "UdpClients.h"
#include "WebDavClient.h"
#include "MailClient.h"
#include "MimeMessage.h"
#include "RequestPolicy.h"
#include "resource.h"
#include "DownloadFormat.h"
#include "DownloadManager.h"
#include "ImageTools.h"
#include APPLICATION_HEADER
#include "SettingsStorage.h"
#pragma warning(push)
#pragma warning(disable: 6385)
#include <WebView2EnvironmentOptions.h>
#pragma warning(pop)
#include <shlwapi.h>
#include <winhttp.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <winrt/Windows.Data.Json.h>
#include <algorithm>
#include <charconv>
#include <cctype>
#include <chrono>
#include <functional>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Make;

using namespace NativeText;
using NativeSocket::WaitSocket;
using NativeSocket::SendAll;

struct FtpDirectoryEntry {
    std::string_view name;
    std::wstring label;
    FtpEntryType type;
};

static constexpr size_t MaximumPendingParts = 8;
static constexpr UCHAR MaximumSynRetransmissions = 8;

static constexpr wchar_t AppendPagePart[] = LR"JS(
(function appendPart(protocol, key, encoded, last) {
    if (location.protocol !== protocol) {
        return false;
    }
    function displayImage(state, bytes) {
        if (bytes.length) {
            state.parts.push(new Blob([bytes]));
        }
        const parts = state.parts.slice();
        if (!last && state.type === 'image/jpeg') {
            parts.push(new Uint8Array([0xFF, 0xD9]));
        }
        const url = URL.createObjectURL(new Blob(parts, { type: state.type }));
        const previous = state.url;
        state.url = url;
        state.node.src = url;
        if (previous) {
            URL.revokeObjectURL(previous);
        }
    }
    const token = Symbol.for(key);
    let state = document[token];
    if (!state) {
        const marker = document.getElementById(key);
        if (!marker) {
            return false;
        }
        const type = marker.content;
        const node = document.getElementById('gopher-content') || document.getElementById('gopher-menu');
        state = { type, node, parts: [] };
        document[token] = state;
    }
    const raw = atob(encoded);
    const bytes = new Uint8Array(raw.length);
    for (let index = 0; index < raw.length; ++index) {
        bytes[index] = raw.charCodeAt(index);
    }
    if (state.type.startsWith('image/')) {
        displayImage(state, bytes);
    } else {
        const text = new TextDecoder().decode(bytes);
        if (state.type === 'menu' || state.type === 'listing' || state.type === 'markdown') {
            if (last && state.type === 'listing') {
                state.node.replaceChildren();
            }
            state.node.insertAdjacentHTML('beforeend', text);
        } else if (state.type === 'text') {
            state.node.append(text);
        } else {
            return false;
        }
    }
    if (last || state.type === 'listing') {
        delete document[token];
    }
    return true;
})
)JS";

static UINT64 nextDocument = 0;
using NativePages = std::map<std::wstring, NativePageResponse>;
using ServerSessions = std::map<std::wstring, std::shared_ptr<FtpSession>>;
static std::map<std::wstring, NativePages> pageCaches;
static std::map<std::wstring, ServerSessions> ftpSessions;

/// Initializes a native request and associates it with the appropriate server session.
GopherClient::GopherClient(const std::wstring& url, HWND owner, const std::wstring& profile,
        const ProxySettings& connection)
        : address(url),
        profileId(profile),
        proxy(connection) {
    NativeAddress target;
    if (ParseAddress(address, target)
        && (IsFtpAddress(address)
            || target.protocol == NativeProtocol::Scp
            || IsWebDav(target.protocol)
            || IsMailbox(target.protocol)
            || target.protocol == NativeProtocol::Nntp
            || target.protocol == NativeProtocol::Gemini)) {
        std::wstring server = AddressPrefix(target) + Authority(target, !target.automaticFtps);
        std::shared_ptr<FtpSession>& session = ftpSessions[profileId][server];
        if (!session) {
            session = std::make_shared<FtpSession>();
            session->server = server;
        }
        ftpSession = session;
        loginOwner = GetAncestor(owner, GA_ROOT);
    }
}

/// Forgets the retained file transfer sessions when the browser shuts down.
void GopherClient::CloseFtpSessions() {
    pageCaches.clear();
    ftpSessions.clear();
}

/// Registers the native protocol schemes and their source views with WebView.
HRESULT GopherClient::Register(ICoreWebView2EnvironmentOptions* options) {
    ComPtr<ICoreWebView2EnvironmentOptions4> extended;
    HRESULT result = options->QueryInterface(IID_PPV_ARGS(&extended));
    if (FAILED(result)) {
        return result;
    }
    const wchar_t* names[2 * ARRAYSIZE(NativeServices)] = {};
    size_t count = 0;
    for (const NativeService& service : NativeServices) {
        names[count++] = service.scheme;
        names[count++] = service.source;
    }
    ComPtr<CoreWebView2CustomSchemeRegistration> schemes[ARRAYSIZE(names)];
    ICoreWebView2CustomSchemeRegistration* registrations[ARRAYSIZE(names)] = {};
    for (size_t index = 0; index < ARRAYSIZE(names); ++index) {
        schemes[index] = Make<CoreWebView2CustomSchemeRegistration>(names[index]);
        if (!schemes[index]) {
            return E_OUTOFMEMORY;
        }
        registrations[index] = schemes[index].Get();
    }
    return extended->SetCustomSchemeRegistrations(ARRAYSIZE(registrations), registrations);
}

/// Maps a public address to the internal scheme used to intercept FTP and source requests.
std::wstring GopherClient::RequestAddress(std::wstring address) {
    if (IsNativeSource(address)) {
        address.erase(0, wcslen(ViewSourcePrefix));
        address.insert(address.find(L':'), L"-source");
    } else if (address.starts_with(FtpPrefix)) {
        address.replace(0, ARRAYSIZE(FtpPrefix) - 1, FtpScheme);
    }
    return address;
}

/// Converts internal request schemes back to the address shown to the user.
std::wstring GopherClient::DisplayAddress(std::wstring address) {
    if (address.starts_with(FtpScheme)) {
        address.replace(0, ARRAYSIZE(FtpScheme) - 1, FtpPrefix);
    } else {
        size_t end = address.find(L"://");
        if (end != address.npos && std::wstring_view(address).substr(0, end).ends_with(L"-source")) {
            for (const NativeService& service : NativeServices) {
                if (address.compare(0, end, service.source) == 0) {
                    address.erase(end - 7, 7);
                    address.insert(0, ViewSourcePrefix);
                    break;
                }
            }
        }
    }
    return address;
}

/// Rebuilds a parsed native address in its canonical form.
std::wstring GopherClient::Normalize(const std::wstring& address) {
    NativeAddress target;
    if (!ParseAddress(address, target)) {
        return {};
    }
    std::wstring normalized = AddressPrefix(target);
    normalized += Authority(target) + L"/";
    if (target.protocol >= NativeProtocol::Gemini) {
        normalized += DecodeText(target.path);
        if (!target.query.empty()) {
            normalized += L"?" + DecodeText(target.query);
        }
    } else if (!IsGopher(target.protocol)) {
        normalized += DecodeText(EncodeSelector(target.selector));
        if (target.netAscii) {
            normalized += target.protocol == NativeProtocol::Tftp ? L";mode=netascii" : L";type=a";
        } else if (target.type == '9' && IsFtpAddress(normalized)) {
            normalized += L";type=i";
        }
    } else if (target.type != '1' || !target.selector.empty()) {
        normalized += static_cast<wchar_t>(target.type);
        normalized += DecodeText(EncodeSelector(target.selector));
    }
    if (IsGopher(target.protocol) && !target.query.empty()) {
        normalized += L"%09" + DecodeText(EncodeSelector(target.query));
    }
    size_t fragment = address.find(L'#');
    if (fragment != std::wstring::npos) {
        normalized += address.substr(fragment);
    }
    return normalized;
}

/// Extracts the host from a supported native address.
std::wstring GopherClient::Host(const std::wstring& address) {
    NativeAddress target;
    if (!ParseAddress(address, target)) {
        return {};
    }
    return target.host;
}

/// Recognizes directory downloads in normalized SCP addresses, including saved history entries.
bool GopherClient::IsScpDirectory(std::wstring_view address) {
    return address.starts_with(ScpPrefix) && address.substr(0, address.find(L'#')).ends_with('/');
}

/// Reports whether the completed transfer represents a file on a remote server.
bool GopherClient::IsFtpFile() const {
    return transferResult == S_OK && ftpFile;
}

/// Starts the transfer before displaying its destination dialog.
void GopherClient::BeginDownload(const std::shared_ptr<GopherClient>& client, HWND owner) {
    client->downloadWindow = owner;
    client->downloadTask = RunDownload(client);
}

/// Keeps the source alive until the transfer ends, including cancellation before the dialog.
winrt::Windows::Foundation::IAsyncOperation<int32_t> GopherClient::RunDownload(
        std::shared_ptr<GopherClient> client) {
    HRESULT result = E_FAIL;
    try {
        result = co_await client->FetchAsync(INVALID_HANDLE_VALUE);
    } catch (const winrt::hresult_error& error) {
        result = error.code();
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        result = E_OUTOFMEMORY;
    }
    if (client->downloadStatus == E_PENDING) {
        if (FAILED(result)) {
            client->downloadStatus = result;
        } else {
            client->downloadStatus = HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        if (!client->canceled) {
            PostMessageW(client->downloadWindow, DownloadPromptMessage, TRUE, 0);
        }
    }
    client.reset();
    co_return result;
}

/// Publishes the suggested extension only once the worker has finished identifying the content.
HRESULT GopherClient::DownloadStatus(std::wstring& extension) const {
    HRESULT status = downloadStatus.load();
    if (status == S_OK) {
        extension = downloadExtension;
    }
    return status;
}

/// Hands the selected target to the waiting worker without opening a second connection.
winrt::Windows::Foundation::IAsyncOperation<int32_t> GopherClient::ContinueDownload(HANDLE file,
        const std::wstring& path) {
    std::lock_guard<std::mutex> guard(progressLock);
    if (file) {
        downloadFile = file;
    } else {
        downloadDirectory = path;
    }
    partConsumed.notify_one();
    return downloadTask;
}

/// Requests a file or directory destination and waits for the UI to supply it or cancel the transfer.
HRESULT GopherClient::WaitForDownloadTarget() {
    downloadStatus = S_OK;
    if (!PostMessageW(downloadWindow, DownloadPromptMessage, TRUE, 0)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    std::unique_lock<std::mutex> guard(progressLock);
    while (!downloadFile && downloadDirectory.empty() && !canceled) {
        partConsumed.wait(guard);
    }
    if (canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    return S_OK;
}

/// Checks untyped file prefixes for plain text after binary signatures have been ruled out.
static bool PlainTextPrefix(std::string_view bytes) {
    if (HasUtf16Bom(bytes)) {
        return true;
    }
    for (unsigned char ch : bytes) {
        if (ch == 0x7F || ch < ' ' && ch != '\t' && ch != '\r' && ch != '\n' && ch != '\f') {
            return false;
        }
    }
    return !bytes.empty();
}

/// Distinguishes common document headers from plain text when the server omits its media type.
static std::wstring TextExtension(std::string_view bytes) {
    if (!PlainTextPrefix(bytes)) {
        return {};
    }
    if (bytes.starts_with("\xEF\xBB\xBF")) {
        bytes.remove_prefix(3);
    }
    size_t start = bytes.find_first_not_of(" \t\r\n");
    if (start == bytes.npos || bytes[start] != '<') {
        return L".txt";
    }
    bytes.remove_prefix(start);
    if (bytes.starts_with("<?xml")) {
        size_t end = bytes.find("?>");
        if (end != bytes.npos) {
            bytes.remove_prefix(end + 2);
            start = bytes.find_first_not_of(" \t\r\n");
            if (start != bytes.npos && bytes.substr(start).starts_with("<svg")) {
                return L".svg";
            }
        }
        return L".xml";
    }
    if (bytes.starts_with("<svg")) {
        return L".svg";
    }
    if (bytes.size() >= 15 && !_strnicmp(bytes.data(), "<!doctype html>", 15)
            || bytes.size() >= 5 && !_strnicmp(bytes.data(), "<html", 5)) {
        return L".html";
    }
    return L".txt";
}

/// Buffers only the file prefix and writes it exactly once after the user confirms the name.
HRESULT GopherClient::WriteDownload(const char* data, DWORD size, bool final) {
    if (!downloadFile) {
        if (size) {
            size_t count = std::min<size_t>(size, DownloadHeaderSize - downloadHeader.size());
            downloadHeader.append(data, count);
            data += count;
            size -= static_cast<DWORD>(count);
        }
        if (!final && downloadHeader.size() < DownloadHeaderSize) {
            return S_OK;
        }
        const BYTE* bytes = reinterpret_cast<const BYTE*>(downloadHeader.data());
        std::span<const BYTE> prefix(bytes, downloadHeader.size());
        downloadExtension = DownloadExtension(DecodeText(readerType), prefix);
        if (downloadExtension.empty()) {
            downloadExtension = TextExtension(downloadHeader);
        }
        HRESULT result = WaitForDownloadTarget();
        if (FAILED(result)) {
            return result;
        }
        DWORD length = static_cast<DWORD>(downloadHeader.size());
        result = WriteData(downloadFile, downloadHeader.data(), length);
        downloadHeader.clear();
        if (FAILED(result)) {
            return result;
        }
    }
    if (!size) {
        return S_OK;
    }
    return WriteData(downloadFile, data, size);
}

/// Derives a suggested local filename from the remote address.
std::wstring GopherClient::FileName(const std::wstring& address, std::wstring& extension) {
    NativeAddress target;
    ParseAddress(address, target);
    std::wstring name = DecodeText(target.selector);
    if (target.protocol == NativeProtocol::Finger && extension.empty()) {
        extension = L".txt";
    }
    if (target.protocol == NativeProtocol::Scp && name.ends_with(L'/')) {
        name.pop_back();
    }
    if (IsMailbox(target.protocol) || target.protocol == NativeProtocol::Nntp) {
        size_t position = target.query.find("&name=");
        if (position == std::string::npos) {
            extension = L".eml";
        } else {
            std::string fileName;
            std::string_view query(target.query);
            if (DecodeSelector(query.substr(position + 6), fileName)) {
                name = DecodeText(fileName);
            }
        }
    }
    name.erase(0, name.find_last_of(L"/\\") + 1);
    if (name.empty() || name == L"." || name == L"..") {
        name = target.host;
    }
    for (wchar_t& ch : name) {
        if (ch < L' ' || wcschr(L"<>:\"/\\|?*", ch)) {
            ch = L'_';
        }
    }
    if (!IsScpDirectory(address) && IsImageExtension(PathFindExtensionW(name.c_str()))) {
        if (extension.empty()) {
            extension = L".bin";
        }
        if (DownloadName(name, extension) != name) {
            name.resize(PathFindExtensionW(name.c_str()) - name.c_str());
        }
    }
    return name;
}

/// Selects the applicable proxy entry for the requested protocol.
static HRESULT SelectProxy(const std::wstring& list, ProxySettings& proxy, const NativeAddress& target) {
    std::wstring scheme = AddressPrefix(target);
    scheme.replace(scheme.size() - 3, 3, L"=");
    size_t length = scheme.size();
    std::wstring server;
    size_t start = list.find_first_not_of(L"; \t");
    while (start != std::wstring::npos) {
        size_t end = list.find_first_of(L"; \t", start);
        std::wstring entry = list.substr(start, end - start);
        if (_wcsnicmp(entry.c_str(), scheme.c_str(), length) == 0) {
            server = entry.substr(length);
            break;
        }
        if (_wcsnicmp(entry.c_str(), L"socks=", 6) == 0) {
            server = entry.substr(6);
            if (server.find(L"://") == std::wstring::npos) {
                server = L"socks4://" + server;
            }
        } else if (server.empty() && entry.find(L'=') == std::wstring::npos) {
            server = entry;
        } else if (server.empty() && _wcsnicmp(entry.c_str(), L"http=", 5) == 0) {
            server = entry.substr(5);
        }
        start = list.find_first_not_of(L"; \t", end);
    }
    NativeAddress endpoint;
    endpoint.port = 80;
    proxy.proxyProtocol = ProxyProtocol::Http;
    if (server.starts_with(L"http://")) {
        server.erase(0, 7);
    } else if (server.starts_with(L"socks5://") || server.starts_with(L"socks4://")) {
        if (server[5] == L'5') {
            proxy.proxyProtocol = ProxyProtocol::Socks5;
        } else {
            proxy.proxyProtocol = ProxyProtocol::Socks4;
        }
        endpoint.port = 1080;
        server.erase(0, 9);
    }
    if (!ParseServer(server, endpoint)) {
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    proxy.proxyHost = endpoint.host;
    proxy.proxyPort = endpoint.port;
    proxy.proxyMode = ProxyMode::Manual;
    return S_OK;
}

/// Checks the target against the proxy bypass list.
static bool BypassProxy(const NativeAddress& target, const std::wstring& exceptions) {
    std::wstring endpoint = Authority(target, true);
    size_t start = exceptions.find_first_not_of(L";, \t");
    while (start != std::wstring::npos) {
        size_t end = exceptions.find_first_of(L";, \t", start);
        std::wstring rule = exceptions.substr(start, end - start);
        const wchar_t* prefix = AddressPrefix(target);
        if (_wcsnicmp(rule.c_str(), prefix, wcslen(prefix)) == 0) {
            rule.erase(0, wcslen(prefix));
        }
        if (rule.starts_with(L'.')) {
            rule.insert(0, 1, L'*');
        }
        if (_wcsicmp(rule.c_str(), L"<local>") == 0 && target.host.find_first_of(L".:") == std::wstring::npos
                || PathMatchSpecW(target.host.c_str(), rule.c_str())
                || PathMatchSpecW(endpoint.c_str(), rule.c_str())) {
            return true;
        }
        start = exceptions.find_first_not_of(L";, \t", end);
    }
    return false;
}

/// Resolves the proxy route for the current request and browser settings.
static HRESULT ResolveProxy(const NativeAddress& target, ProxySettings& proxy) {
    if (proxy.proxyMode == ProxyMode::Direct) {
        return S_OK;
    }
    if (proxy.proxyMode == ProxyMode::Manual) {
        if (BypassProxy(target, proxy.proxyBypass)) {
            proxy.proxyMode = ProxyMode::Direct;
            return S_OK;
        }
        if (!proxy.proxyRules.empty()) {
            return SelectProxy(proxy.proxyRules, proxy, target);
        }
        if (proxy.proxyProtocol == ProxyProtocol::Https) {
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        }
        return S_OK;
    }
    bool detect = proxy.proxyMode == ProxyMode::AutoDetect;
    std::wstring script = proxy.proxyMode == ProxyMode::Automatic ? proxy.proxyUrl : L"";
    std::wstring list;
    std::wstring exceptions;
    if (proxy.proxyMode == ProxyMode::System) {
        WINHTTP_CURRENT_USER_IE_PROXY_CONFIG settings = {};
        if (!WinHttpGetIEProxyConfigForCurrentUser(&settings)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        detect = settings.fAutoDetect != FALSE;
        script = settings.lpszAutoConfigUrl ? settings.lpszAutoConfigUrl : L"";
        list = settings.lpszProxy ? settings.lpszProxy : L"";
        exceptions = settings.lpszProxyBypass ? settings.lpszProxyBypass : L"";
        GlobalFree(settings.lpszAutoConfigUrl);
        GlobalFree(settings.lpszProxy);
        GlobalFree(settings.lpszProxyBypass);
    }
    if (detect || !script.empty()) {
        HINTERNET session = WinHttpOpen(PRODUCT_NAME, WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
        if (!session) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        WINHTTP_AUTOPROXY_OPTIONS options = {};
        if (!script.empty()) {
            options.dwFlags = WINHTTP_AUTOPROXY_CONFIG_URL;
            options.lpszAutoConfigUrl = script.c_str();
        } else {
            options.dwFlags = WINHTTP_AUTOPROXY_AUTO_DETECT;
            options.dwAutoDetectFlags = WINHTTP_AUTO_DETECT_TYPE_DHCP | WINHTTP_AUTO_DETECT_TYPE_DNS_A;
        }
        WINHTTP_PROXY_INFO info = {};
        std::wstring url = L"http://" + Authority(target, true) + L"/";
        BOOL resolved = WinHttpSetTimeouts(session, NetworkTimeout, NetworkTimeout, NetworkTimeout,
            NetworkTimeout) && WinHttpGetProxyForUrl(session, url.c_str(), &options, &info);
        DWORD error;
        if (resolved) {
            error = ERROR_SUCCESS;
        } else {
            error = GetLastError();
        }
        WinHttpCloseHandle(session);
        if (resolved) {
            if (info.lpszProxy) {
                list = info.lpszProxy;
            } else {
                list = L"";
            }
            if (info.lpszProxyBypass) {
                exceptions = info.lpszProxyBypass;
            } else {
                exceptions = L"";
            }
            GlobalFree(info.lpszProxy);
            GlobalFree(info.lpszProxyBypass);
        } else if (error != ERROR_WINHTTP_AUTODETECTION_FAILED || !script.empty()) {
            return HRESULT_FROM_WIN32(error);
        }
    }
    if (!list.empty() && !BypassProxy(target, exceptions)) {
        return SelectProxy(list, proxy, target);
    }
    proxy.proxyMode = ProxyMode::Direct;
    return S_OK;
}

/// Resolves TCP or UDP endpoints and waits for cancellation to finish before releasing the lookup state.
int NativeSocket::Resolve(const std::wstring& host, unsigned short port, int type, ADDRINFOEXW** addresses) {
    ADDRINFOEXW hints = {};
    hints.ai_socktype = type;
    if (type == SOCK_STREAM) {
        hints.ai_protocol = IPPROTO_TCP;
    } else {
        hints.ai_protocol = IPPROTO_UDP;
    }
    std::wstring service = std::to_wstring(port);
    winrt::handle ready(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!ready) {
        return static_cast<int>(GetLastError());
    }
    OVERLAPPED lookup = {};
    lookup.hEvent = ready.get();
    HANDLE cancellation = nullptr;
    int status = GetAddrInfoExW(host.c_str(), service.c_str(), NS_ALL, nullptr, &hints, addresses, nullptr,
        &lookup, nullptr, &cancellation);
    if (status != WSA_IO_PENDING) {
        return status;
    }
    DWORD wait = WaitForSingleObject(ready.get(), NetworkTimeout);
    if (wait == WAIT_OBJECT_0) {
        return GetAddrInfoExOverlappedResult(&lookup);
    }
    status = wait == WAIT_TIMEOUT ? WSAETIMEDOUT : static_cast<int>(GetLastError());
    GetAddrInfoExCancel(&cancellation);
    WaitForSingleObject(ready.get(), INFINITE);
    if (*addresses) {
        FreeAddrInfoExW(*addresses);
        *addresses = nullptr;
    }
    return status;
}

/// Waits for socket readiness while checking cancellation and the transfer deadline.
HRESULT NativeSocket::WaitSocket(SOCKET connection, bool write, const std::atomic_bool& canceled) {
    ULONGLONG deadline = GetTickCount64() + NetworkTimeout;
    while (!canceled) {
        WSAPOLLFD request = {};
        request.fd = connection;
        if (write) {
            request.events = POLLWRNORM;
        } else {
            request.events = POLLRDNORM;
        }
        ULONGLONG now = GetTickCount64();
        if (now >= deadline) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
        }
        int wait = static_cast<int>(std::min<ULONGLONG>(deadline - now, 200));
        int ready = WSAPoll(&request, 1, wait);
        if (ready == SOCKET_ERROR) {
            return HRESULT_FROM_WIN32(WSAGetLastError());
        }
        if (ready) {
            return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Sends native connection progress to the tab without accessing controls from the socket thread.
void GopherClient::ReportProgress(TextId text, const std::wstring& detail) {
    if (!progressWindow || canceled) {
        return;
    }
    std::lock_guard<std::mutex> guard(progressLock);
    progress.push_back(GopherProgress{ text, detail });
    if (!PostMessageW(progressWindow, GopherProgressMessage, 0, 0)) {
        progress.pop_back();
        OutputDebugStringW(PRODUCT_NAME L": posting native connection progress failed.\n");
    }
}

/// Retrieves a pending update for the current page on the UI thread.
bool GopherClient::NextProgress(GopherProgress& update) {
    std::lock_guard<std::mutex> guard(progressLock);
    if (progress.empty()) {
        return false;
    }
    update = std::move(progress.front());
    progress.pop_front();
    return true;
}

/// Configures TCP retransmissions and starts a nonblocking connection to one resolved address.
static int BeginConnection(const ADDRINFOEXW& entry, SOCKET& candidate) {
    candidate = socket(entry.ai_family, SOCK_STREAM, IPPROTO_TCP);
    if (candidate == INVALID_SOCKET) {
        return WSAGetLastError();
    }
    TCP_INITIAL_RTO_PARAMETERS retry = { TCP_INITIAL_RTO_UNSPECIFIED_RTT, MaximumSynRetransmissions };
    DWORD returned = 0;
    int configured = WSAIoctl(candidate, SIO_TCP_INITIAL_RTO, &retry, sizeof(retry), nullptr, 0,
        &returned, nullptr, nullptr);
    if (configured == SOCKET_ERROR) {
        wchar_t message[96] = {};
        swprintf_s(message, PRODUCT_NAME L": SIO_TCP_INITIAL_RTO failed (%d).\n", WSAGetLastError());
        OutputDebugStringW(message);
    }
    u_long mode = 1;
    int error = 0;
    if (ioctlsocket(candidate, FIONBIO, &mode) == SOCKET_ERROR) {
        error = WSAGetLastError();
    } else if (connect(candidate, entry.ai_addr, static_cast<int>(entry.ai_addrlen)) == SOCKET_ERROR) {
        error = WSAGetLastError();
    }
    return error;
}

/// Reads the pending socket error after a nonblocking connection attempt finishes.
static int ConnectionError(SOCKET connection) {
    int error = 0;
    int length = sizeof(error);
    if (getsockopt(connection, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length)) {
        return WSAGetLastError();
    }
    return error;
}

/// Waits for TCP to connect and optionally tries implicit FTPS if the first attempt stalls or fails.
static HRESULT ConnectAddress(const ADDRINFOEXW& entry, SOCKET& connection, const std::atomic_bool& canceled,
        unsigned short* selectedPort) {
    WSAPOLLFD pending[2] = {};
    ULONG count = 0;
    bool alternate = selectedPort != nullptr;
    SOCKET implicit = INVALID_SOCKET;
    SOCKET candidate = INVALID_SOCKET;
    int error = BeginConnection(entry, candidate);
    if (!error) {
        connection = candidate;
        return S_OK;
    }
    if (error == WSAEWOULDBLOCK) {
        pending[count++] = WSAPOLLFD{ candidate, POLLWRNORM, 0 };
    } else if (candidate != INVALID_SOCKET) {
        closesocket(candidate);
    }
    ULONGLONG deadline = GetTickCount64() + NetworkTimeout;
    while (!canceled && (count || alternate)) {
        ULONGLONG now = GetTickCount64();
        if (now >= deadline) {
            error = WSAETIMEDOUT;
            break;
        }
        int wait = static_cast<int>(std::min<ULONGLONG>(deadline - now, 200));
        int ready;
        if (count) {
            ready = WSAPoll(pending, count, wait);
        } else {
            ready = 0;
        }
        if (ready == SOCKET_ERROR) {
            error = WSAGetLastError();
            break;
        }
        ULONG index = 0;
        while (index < count && ready) {
            if (!pending[index].revents) {
                ++index;
                continue;
            }
            --ready;
            candidate = pending[index].fd;
            error = ConnectionError(candidate);
            if (!error) {
                connection = candidate;
                break;
            }
            closesocket(candidate);
            pending[index] = pending[--count];
        }
        if (connection != INVALID_SOCKET) {
            break;
        }
        if (alternate) {
            alternate = false;
            SOCKADDR_STORAGE address = {};
            memcpy_s(&address, sizeof(address), entry.ai_addr, entry.ai_addrlen);
            INETADDR_SET_PORT(reinterpret_cast<sockaddr*>(&address), htons(ImplicitFtpsPort));
            ADDRINFOEXW endpoint = entry;
            endpoint.ai_addr = reinterpret_cast<sockaddr*>(&address);
            error = BeginConnection(endpoint, implicit);
            if (!error) {
                connection = implicit;
                break;
            }
            if (error == WSAEWOULDBLOCK) {
                pending[count++] = WSAPOLLFD{ implicit, POLLWRNORM, 0 };
            } else if (implicit != INVALID_SOCKET) {
                closesocket(implicit);
                implicit = INVALID_SOCKET;
            }
        }
    }
    for (ULONG index = 0; index < count; ++index) {
        if (pending[index].fd != connection) {
            closesocket(pending[index].fd);
        }
    }
    if (connection != INVALID_SOCKET) {
        if (connection == implicit) {
            *selectedPort = ImplicitFtpsPort;
        }
        return S_OK;
    }
    if (canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    return HRESULT_FROM_WIN32(error);
}

/// Resolves the server address and reports connection progress to the owning tab.
HRESULT GopherClient::ConnectServer(const std::wstring& host, unsigned short port, SOCKET& connection,
        unsigned short* selectedPort) {
    if (progressWindow) {
        ReportProgress(TXT_LOOKING_UP_SERVER, host);
    }
    ADDRINFOEXW* addresses = nullptr;
    int status = NativeSocket::Resolve(host, port, SOCK_STREAM, &addresses);
    if (status) {
        return HRESULT_FROM_WIN32(status);
    }
    std::unique_ptr<ADDRINFOEXW, decltype(&FreeAddrInfoExW)> resolved(addresses, FreeAddrInfoExW);
    HRESULT result = HRESULT_FROM_WIN32(WSAEHOSTUNREACH);
    for (ADDRINFOEXW* entry = resolved.get(); entry && !canceled; entry = entry->ai_next) {
        if (progressWindow) {
            wchar_t numeric[NI_MAXHOST] = {};
            status = GetNameInfoW(entry->ai_addr, static_cast<socklen_t>(entry->ai_addrlen),
                numeric, ARRAYSIZE(numeric), nullptr, 0, NI_NUMERICHOST);
            if (status == 0) {
                serverAddress = numeric;
            } else {
                serverAddress = host;
            }
            ReportProgress(TXT_CONNECTING_TO_SERVER, serverAddress);
        }
        result = ConnectAddress(*entry, connection, canceled, selectedPort);
        if (SUCCEEDED(result)) {
            break;
        }
    }
    return result;
}

/// Sends the entire byte sequence, retrying partial socket writes.
HRESULT NativeSocket::SendAll(SOCKET connection, std::string_view bytes, const std::atomic_bool& canceled) {
    while (!bytes.empty()) {
        HRESULT result = WaitSocket(connection, true, canceled);
        if (FAILED(result)) {
            return result;
        }
        int sent = send(connection, bytes.data(), static_cast<int>(bytes.size()), 0);
        if (sent <= 0) {
            if (sent < 0) {
                return HRESULT_FROM_WIN32(WSAGetLastError());
            }
            return HRESULT_FROM_WIN32(WSAECONNRESET);
        }
        bytes.remove_prefix(sent);
    }
    return S_OK;
}

/// Reads the exact number of bytes required by the proxy reply.
static HRESULT ReadReply(SOCKET connection, char* data, int length, const std::atomic_bool& canceled) {
    while (length > 0) {
        HRESULT result = WaitSocket(connection, false, canceled);
        if (FAILED(result)) {
            return result;
        }
        int count = recv(connection, data, length, 0);
        if (count <= 0) {
            if (count < 0) {
                return HRESULT_FROM_WIN32(WSAGetLastError());
            }
            return HRESULT_FROM_WIN32(WSAECONNRESET);
        }
        data += count;
        length -= count;
    }
    return S_OK;
}

/// Establishes a proxy tunnel to the requested server.
static HRESULT OpenTunnel(SOCKET connection, ProxyProtocol protocol, const NativeAddress& target,
        const std::atomic_bool& canceled) {
    std::string server = Utf8(Authority(target, true));
    if (protocol == ProxyProtocol::Http) {
        std::string request = "CONNECT " + server + " HTTP/1.1\r\nHost: " + server + "\r\n\r\n";
        HRESULT result = SendAll(connection, request, canceled);
        std::string response;
        while (SUCCEEDED(result) && response.size() < 16384) {
            char byte = 0;
            result = ReadReply(connection, &byte, 1, canceled);
            response += byte;
            if (response.ends_with("\r\n\r\n")) {
                if (response.starts_with("HTTP/1.") && response.substr(8, 5) == " 200 ") {
                    return S_OK;
                }
                return E_ACCESSDENIED;
            }
        }
        if (FAILED(result)) {
            return result;
        }
        return E_FAIL;
    }
    std::string host = Utf8(target.host);
    char reply[260] = {};
    std::string port;
    port += static_cast<char>(target.port >> 8);
    port += static_cast<char>(target.port & 255);
    if (protocol == ProxyProtocol::Socks4) {
        std::string request = "\x04\x01" + port;
        request.append("\0\0\0\x01\0", 5);
        request += host;
        request += '\0';
        HRESULT result = SendAll(connection, request, canceled);
        if (SUCCEEDED(result)) {
            result = ReadReply(connection, reply, 8, canceled);
        }
        if (SUCCEEDED(result) && reply[1] != 90) {
            return E_ACCESSDENIED;
        }
        return result;
    }
    std::string greeting("\x05\x01\0", 3);
    HRESULT result = SendAll(connection, greeting, canceled);
    if (SUCCEEDED(result)) {
        result = ReadReply(connection, reply, 2, canceled);
    }
    if (FAILED(result)) {
        return result;
    }
    if (reply[0] != 5 || reply[1] != 0) {
        return E_ACCESSDENIED;
    }
    std::string request("\x05\x01\0\x03", 4);
    request += static_cast<char>(host.size());
    request += host + port;
    result = SendAll(connection, request, canceled);
    if (SUCCEEDED(result)) {
        result = ReadReply(connection, reply, 4, canceled);
    }
    if (FAILED(result)) {
        return result;
    }
    if (reply[0] != 5 || reply[1] != 0) {
        return E_ACCESSDENIED;
    }
    int length = reply[3] == 4 ? 16 : 4;
    if (reply[3] == 3) {
        result = ReadReply(connection, reply, 1, canceled);
        if (FAILED(result)) {
            return result;
        }
        length = static_cast<unsigned char>(reply[0]);
    } else if (reply[3] != 1 && reply[3] != 4) {
        return E_FAIL;
    }
    return ReadReply(connection, reply, length + 2, canceled);
}

/// Converts a Gopher menu selector or an external URL into a navigable link.
static std::string MenuLink(char type, std::string_view selector, std::string_view host,
        std::string_view port, const NativeAddress& current) {
    if (type == 'h' && (selector.starts_with("URL:") || selector.starts_with("/URL:"))) {
        selector.remove_prefix(selector.front() == '/' ? 5 : 4);
        std::wstring address = DecodeText(selector);
        if (IsNativeAddress(address)) {
            return Utf8(GopherClient::Normalize(address));
        }
        return Utf8(address);
    }
    if (std::string_view("01245679+TgIphsd;:<PXM").find(type) == std::string_view::npos) {
        return {};
    }
    NativeAddress target;
    target.protocol = current.protocol;
    if (host.empty() || host == "+") {
        target.host = current.host;
        target.port = current.port;
    } else if (!ParseServer(DecodeText(host), target)) {
        return {};
    }
    if (!port.empty() && port != "+" && !ParsePort(DecodeText(port), target.port)) {
        return {};
    }
    return Utf8(AddressPrefix(target) + Authority(target)) + "/" + type + EncodeSelector(selector);
}

/// Chooses the folder, document or file icon for a directory entry.
int GopherClient::MenuIcon(char type, std::string_view selector) {
    if (type == '1') {
        return FullFolderIconIndex;
    }
    std::string_view path = selector.substr(0, selector.find_first_of("?#"));
    if (type == 'P' || path.size() >= 4 && _strnicmp(path.data() + path.size() - 4, ".pdf", 4) == 0) {
        return PdfIconIndex;
    }
    return DocumentIconIndex;
}

/// Renders a Gopher menu row as text, a link or an input prompt.
static void AppendMenuRow(std::string& page, std::string_view line, const NativeAddress& current) {
    if (line.empty()) {
        page += '\n';
        return;
    }
    char type = line.front();
    size_t tab = line.find('\t');
    if (tab == std::string_view::npos && type != 'i' && type != '3') {
        page += Escape(Utf8(DecodeText(line))) + "\n";
        return;
    }
    std::string label = Escape(Utf8(DecodeText(line.substr(1, tab - 1))));
    std::string link;
    std::string_view selector;
    if (tab != std::string_view::npos && type != 'i' && type != '3') {
        line.remove_prefix(tab + 1);
        std::string_view fields[3] = {};
        for (std::string_view& field : fields) {
            size_t end = line.find('\t');
            field = line.substr(0, end);
            if (end == std::string_view::npos) {
                break;
            }
            line.remove_prefix(end + 1);
        }
        selector = fields[0];
        link = MenuLink(type, selector, fields[1], fields[2], current);
    }
    if (link.empty() || !IsSafeLink(link, false)) {
        page += label;
    } else {
        if (label.empty()) {
            label = Escape(link);
        }
        int index = GopherClient::MenuIcon(type, selector);
        page += "<a class=i" + std::to_string(index) + " href=\"";
        page += Escape(link) + "\">" + label + "</a>";
    }
    page += '\n';
}

/// Encodes a menu icon as PNG for use inside a generated document.
static HRESULT EncodeIcon(HICON icon, IStream* stream) {
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    ComPtr<IWICBitmap> bitmap;
    if (SUCCEEDED(result)) {
        result = factory->CreateBitmapFromHICON(icon, &bitmap);
    }
    ComPtr<IWICBitmapEncoder> encoder;
    if (SUCCEEDED(result)) {
        result = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    }
    if (SUCCEEDED(result)) {
        result = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    }
    ComPtr<IWICBitmapFrameEncode> frame;
    if (SUCCEEDED(result)) {
        result = encoder->CreateNewFrame(&frame, nullptr);
    }
    if (SUCCEEDED(result)) {
        result = frame->Initialize(nullptr);
    }
    if (SUCCEEDED(result)) {
        result = frame->WriteSource(bitmap.Get(), nullptr);
    }
    if (SUCCEEDED(result)) {
        result = frame->Commit();
    }
    if (SUCCEEDED(result)) {
        result = encoder->Commit();
    }
    return result;
}

/// Encodes binary data as a single line of Base64 text.
static std::string Base64(const BYTE* bytes, DWORD length) {
    DWORD size = 0;
    DWORD encoding = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    BOOL converted = CryptBinaryToStringA(bytes, length, encoding, nullptr, &size);
    if (!converted || !size) {
        return {};
    }
    std::string base64(size, '\0');
    converted = CryptBinaryToStringA(bytes, length, encoding, base64.data(), &size);
    if (!converted) {
        return {};
    }
    base64.resize(size);
    return base64;
}

/// Loads a menu icon and prepares its embedded image data.
static std::string MenuImage(int index) {
    HICON icon = LoadApplicationIcon(GetModuleHandleW(nullptr), index, 16, 16);
    if (!icon) {
        return {};
    }
    ComPtr<IStream> stream;
    HRESULT result = CreateStreamOnHGlobal(nullptr, TRUE, &stream);
    if (SUCCEEDED(result)) {
        result = EncodeIcon(icon, stream.Get());
    }
    STATSTG stat = {};
    if (SUCCEEDED(result)) {
        result = stream->Stat(&stat, STATFLAG_NONAME);
    }
    LARGE_INTEGER start = {};
    if (SUCCEEDED(result)) {
        result = stream->Seek(start, STREAM_SEEK_SET, nullptr);
    }
    if (FAILED(result) || !stat.cbSize.QuadPart || stat.cbSize.HighPart) {
        return {};
    }
    std::vector<BYTE> bytes(stat.cbSize.LowPart);
    ULONG read = 0;
    result = stream->Read(bytes.data(), stat.cbSize.LowPart, &read);
    if (FAILED(result) || read != bytes.size()) {
        return {};
    }
    return Base64(bytes.data(), read);
}

/// Builds the directory stylesheet with embedded icons that remain available when printing.
static std::string MenuStyle() {
    std::string style = "<style>body{margin:calc(16px / var(--gopher-scale,1))}#gopher-menu{margin:0;padding-"
        "inline-start:calc(24px / var(--gopher-scale,1))}#gopher-menu [class]::before{content:'';display:"
        "inline-block;zoom:calc(1 / var(--gopher-scale,1));width:16px;height:16px;margin-inline:-24px 8px;"
        "vertical-align:middle;background:var(--gopher-icon) no-repeat}@media print{body{--gopher-scale:1}"
        "#gopher-menu [class]::before{background:none;content:var(--gopher-icon);line-height:0}}";
    constexpr int indices[] = {
        FullFolderIconIndex,
        EmptyFolderIconIndex,
        WhiteFolderIconIndex,
        DocumentIconIndex,
        PdfIconIndex
    };
    for (int index : indices) {
        std::string image = MenuImage(index);
        if (!image.empty()) {
            style += ".i" + std::to_string(index) + "::before{--gopher-icon:url(data:image/png;base64,"
                + image + ")}";
        }
    }
    style += "</style>";
    return style;
}

/// Uses WebView's text and link colors with a system background for each color scheme.
std::wstring GopherClient::PageStyle() {
    return L":root{color-scheme:light dark}body{background-color:light-dark(ButtonFace,Canvas)}";
}

/// Builds the document header with the server title and page styles.
std::string GopherClient::PageHeader(const NativeAddress& target) const {
    std::string title = Utf8(PageTitle(target));
    std::string markup = "<!doctype html><meta charset=utf-8><title>" + Escape(title) + "</title>";
    if (mime.starts_with(L"image/")) {
        return markup + "<style>" + Utf8(ImagePageStyle()) + "</style>";
    }
    return markup + "<style>" + Utf8(TextStyle) + "body{margin:1em}pre{white-space:pre-wrap;overflow-wrap:"
        "anywhere}input,button{font:inherit}</style><style id=page-presentation>" + pageStyle + "</style>";
}

/// Checks for byte patterns that are unlikely to represent plain text.
static bool BinaryContent(std::string_view bytes) {
    return bytes.find('\0') != std::string_view::npos
        || bytes.starts_with("PK\x03\x04")
        || bytes.starts_with("\x1F\x8B")
        || bytes.starts_with("7z\xBC\xAF\x27\x1C")
        || bytes.starts_with("Rar!\x1A")
        || bytes.starts_with("%PDF-")
        || bytes.starts_with("OggS")
        || bytes.starts_with("ID3");
}

/// Chooses a displayable media type from the file contents and remote filename.
static const wchar_t* FtpDocumentType(const std::wstring& name, std::string_view bytes,
        const std::string& mediaType) {
    const wchar_t* image = ImageMime(bytes);
    if (image) {
        return image;
    }
    if (bytes.starts_with("%PDF-")
            || PathMatchSpecW(name.c_str(), L"*.pdf") && bytes.substr(0, 1024).find("%PDF-") != bytes.npos) {
        return L"application/pdf";
    }
    std::span<const BYTE> header(reinterpret_cast<const BYTE*>(bytes.data()), bytes.size());
    std::wstring extension = DownloadExtension(L"", header);
    if (extension == L".mp3"
        || bytes.size() > 3
            && bytes[0] == '\xFF'
            && (bytes[1] & 0xE6) == 0xE2
            && (bytes[2] & 0xF0) != 0xF0
            && (bytes[2] & 0x0C) != 0x0C) {
        return L"audio/mpeg";
    }
    if (extension == L".ogg") {
        if (PathMatchSpecW(name.c_str(), L"*.ogv") || bytes.substr(0, 128).find("theora") != bytes.npos) {
            return L"video/ogg";
        }
        return L"audio/ogg";
    }
    if (extension == L".wav") {
        return L"audio/wav";
    }
    if (extension == L".flac") {
        return L"audio/flac";
    }
    if (extension == L".m4a") {
        return L"audio/mp4";
    }
    if (extension == L".mp4") {
        return L"video/mp4";
    }
    if (extension == L".webm") {
        return L"video/webm";
    }
    bool utf16 = HasUtf16Bom(bytes);
    if (!extension.empty() || !bytes.empty() && !PlainTextPrefix(bytes.substr(0, DownloadHeaderSize))) {
        return nullptr;
    }
    if (PathMatchSpecW(name.c_str(), L"*.xml;*.xsl;*.xslt;*.xsd;*.rss;*.atom;*.rdf")) {
        return L"application/xml";
    }
    if (PathMatchSpecW(name.c_str(), L"*.svg")) {
        return L"image/svg+xml";
    }
    if (PathMatchSpecW(name.c_str(), L"*.xhtml;*.xht")) {
        return L"application/xhtml+xml";
    }
    if (PathMatchSpecW(name.c_str(), L"*.html;*.htm;*.shtml")) {
        return L"text/html";
    }
    if (PathMatchSpecW(name.c_str(), L"*.json;*.geojson;*.map")) {
        return L"application/json";
    }
    if (bytes.empty()) {
        if (_strnicmp(mediaType.c_str(), "text/", 5) == 0
                || PathMatchSpecW(name.c_str(), L"*.txt;*.text;*.log;*.csv;*.tsv;*.css;*.ini;*.gmi;*.gemini")
                || MarkdownPreview::IsFile(name)) {
            return L"text/plain";
        }
        return nullptr;
    }
    if (utf16) {
        return L"text/plain";
    }
    int length = static_cast<int>(bytes.size());
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), length, nullptr, 0)) {
        return L"text/plain; charset=utf-8";
    }
    return L"text/plain";
}

/// Sets up a remote file preview or marks the response for download.
HRESULT GopherClient::DescribeFtpFile(const std::string& name) {
    if (streaming) {
        return Publish(previewTarget, true);
    }
    const wchar_t* type = FtpDocumentType(DecodeText(name), body, readerType);
    if (!type) {
        return S_FALSE;
    }
    mime = type;
    ftpFile = true;
    if (IsBinaryPage()
            || mime != L"text/html" && mime != L"application/xhtml+xml" && readerType.empty()) {
        return S_OK;
    }
    NativeAddress target;
    if (!ParseAddress(address, target)
        || !IsCapsule(target.protocol)
            && !IsWebDav(target.protocol)
            && target.protocol != NativeProtocol::Fsp) {
        return S_OK;
    }
    std::string format = readerType.substr(0, readerType.find_first_of("; \t"));
    for (char& ch : format) {
        ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    }
    bool plain = format.starts_with("text/") && format != "text/html";
    if (plain) {
        decodeText = true;
        mime = L"text/plain; charset=utf-8";
        return S_OK;
    }
    if (format != "text/html"
            && format != "application/xhtml+xml"
            && mime != L"text/html"
            && mime != L"application/xhtml+xml") {
        return S_OK;
    }
    if (!mime.starts_with(L"text/") && mime != L"application/xhtml+xml") {
        return S_OK;
    }
    convertHtml = true;
    decodeText = true;
    mime = L"text/html; charset=utf-8";
    return S_OK;
}

/// Appends a block to the document stream and checks that every byte was written.
static HRESULT WriteStreamData(IStream* stream, const char* data, DWORD size) {
    ULONG written = 0;
    HRESULT result = stream->Write(data, size, &written);
    if (FAILED(result)) {
        return result;
    }
    if (written != size) {
        return STG_E_WRITEFAULT;
    }
    return S_OK;
}

/// Keep large FTP documents in temporary system storage for the lifetime of the response.
HRESULT GopherClient::OpenFtpStream(const std::string& name) {
    HRESULT result = DescribeFtpFile(name);
    if (result != S_OK) {
        return result;
    }
    if (convertHtml) {
        return S_FALSE;
    }
    constexpr DWORD mode = STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE;
    result = StgCreateDocfile(nullptr, mode | STGM_DELETEONRELEASE, 0, &ftpStorage);
    if (SUCCEEDED(result)) {
        result = ftpStorage->CreateStream(L"Content", mode, 0, 0, &ftpStream);
    }
    if (SUCCEEDED(result)) {
        result = WriteStreamData(ftpStream.Get(), body.data(), static_cast<DWORD>(body.size()));
    }
    std::string().swap(body);
    return result;
}

/// Starts incremental display only for recognized images and plain text.
HRESULT GopherClient::PreviewFile(const std::string& name) {
    if (documentKey.empty()
            || previewChecked
            || body.size() < 16 && (body.find('\n') == body.npos || !PlainTextPrefix(body))) {
        return S_OK;
    }
    previewChecked = true;
    const wchar_t* type = FtpDocumentType(DecodeText(name), body, readerType);
    if (!type || HasUtf16Bom(body) || !ParseAddress(address, previewTarget)) {
        return S_OK;
    }
    if (!ImageMime(body)) {
        if (!std::wstring_view(type).starts_with(L"text/plain")
                || FeedPreview::MayBeFeed(body)
                || _strnicmp(readerType.c_str(), "text/html", 9) == 0
                || _strnicmp(readerType.c_str(), "application/xhtml+xml", 21) == 0) {
            return S_OK;
        }
    }
    ftpFile = true;
    HRESULT result = Publish(previewTarget, false);
    previewChecked = streaming;
    return result;
}

/// Buffers a small file in memory and switches to a stream for larger previews.
HRESULT GopherClient::WriteFtpData(const std::string& name, const char* data, DWORD size) {
    if (!IsGopherAddress(address)) {
        AppendSource(std::string_view(data, size));
    }
    if (streaming) {
        HRESULT result = WriteData(nullptr, data, size);
        if (FAILED(result)) {
            return result;
        }
        return Publish(previewTarget, false);
    }
    if (!ftpStream) {
        if (body.size() + size <= MaximumPageSize) {
            bool inspect = body.size() < DownloadHeaderSize && body.size() + size >= DownloadHeaderSize;
            HRESULT result = WriteData(nullptr, data, size);
            if (FAILED(result)) {
                return result;
            }
            if (inspect && !FtpDocumentType(DecodeText(name), body, readerType)) {
                return S_FALSE;
            }
            return PreviewFile(name);
        }
        HRESULT result = OpenFtpStream(name);
        if (result != S_OK) {
            return result;
        }
    }
    if (received.load() > INT64_MAX - size) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    HRESULT result = WriteStreamData(ftpStream.Get(), data, size);
    if (SUCCEEDED(result)) {
        received += size;
    }
    return result;
}

/// Splits the menu into individual rows and appends their HTML representation.
static HRESULT AppendMenu(std::string& page, std::string_view rest, const NativeAddress& target,
        size_t& rows) {
    while (!rest.empty()) {
        size_t end = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        if (line.size() > MaximumLineSize || ++rows > MaximumListingEntries) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        if (line.find('\0') != line.npos || line.find('\r') != line.npos) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        AppendMenuRow(page, line, target);
        if (page.size() > MaximumPageSize) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        if (end == std::string_view::npos) {
            break;
        }
        rest.remove_prefix(end + 1);
    }
    return S_OK;
}

/// Orders directories before files and sorts entries within each group.
static bool CompareFtpEntries(const FtpDirectoryEntry& left, const FtpDirectoryEntry& right) {
    bool folder = left.type == FtpEntryType::Directory;
    if (folder != (right.type == FtpEntryType::Directory)) {
        return folder;
    }
    int order = StrCmpLogicalW(left.label.c_str(), right.label.c_str());
    if (order) {
        return order < 0;
    }
    return left.name < right.name;
}

/// Builds the link and icon for an entry in the remote directory.
static void AppendFtpLink(std::string& page, const std::string& base, const FtpDirectoryEntry& entry,
        bool ftp) {
    int index = GopherClient::MenuIcon(entry.type == FtpEntryType::Directory ? '1' : '9', entry.name);
    std::string link = base + EncodeSelector(entry.name);
    if (entry.type == FtpEntryType::Directory) {
        link += '/';
    } else if (entry.type == FtpEntryType::File && ftp) {
        link += ";type=i";
    }
    if (link.size() > MaximumAddressLength) {
        page += Escape(Utf8(entry.label)) + "\n";
        return;
    }
    page += "<a class=i" + std::to_string(index) + " href=\"" + Escape(link) + "\">";
    page += Escape(Utf8(entry.label)) + "</a>\n";
}

/// Adds a valid child name to the common directory listing format.
HRESULT GopherClient::AddDirectoryEntry(const NativeAddress& target, std::string_view name, bool directory) {
    if (name.empty()
            || name == "."
            || name == ".."
            || name.find_first_of("/\\\r\n") != name.npos
            || name.find('\0') != name.npos) {
        return S_OK;
    }
    std::string line = directory ? "type=dir; " : "type=file; ";
    line += name;
    line += '\n';
    return WriteDirectory(target, true, line.data(), static_cast<DWORD>(line.size()));
}

/// Keeps an incomplete directory line for the next read and publishes all complete entries.
HRESULT GopherClient::WriteDirectory(const NativeAddress& target, bool machine, const char* data,
        DWORD size) {
    HRESULT result = WriteData(nullptr, data, size);
    if (FAILED(result) || documentKey.empty()) {
        return result;
    }
    if (!memchr(data, '\n', size)) {
        if (body.size() - directoryOffset > MaximumLineSize) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        return S_OK;
    }
    return FormatDirectory(target, machine, false);
}

/// Renders new directory entries and applies the full directory ordering at completion.
HRESULT GopherClient::FormatDirectory(const NativeAddress& target, bool machine, bool final) {
    mime = L"text/html; charset=utf-8";
    std::string page;
    if (final) {
        page = PageHeader(target) + menuStyle + "<pre id=gopher-menu>";
    }
    std::string base = Utf8(AddressPrefix(target)) + Utf8(Authority(target)) + "/";
    base += EncodeSelector(target.selector);
    if (!base.ends_with('/')) {
        base += '/';
    }
    if (!target.selector.empty() && (final || !streaming)) {
        size_t parent = base.rfind('/', base.size() - 2);
        page += "<a class=i" + std::to_string(FullFolderIconIndex) + " href=\"";
        page += Escape(base.substr(0, parent + 1)) + "\">..</a>\n";
    }
    std::vector<FtpDirectoryEntry> entries;
    std::string_view remaining(body);
    if (!final) {
        size_t end = body.rfind('\n') + 1;
        remaining = remaining.substr(directoryOffset, end - directoryOffset);
        directoryOffset = end;
    }
    while (!remaining.empty()) {
        if (canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        size_t end = remaining.find('\n');
        std::string_view line = remaining.substr(0, end);
        remaining.remove_prefix(end == std::string_view::npos ? remaining.size() : end + 1);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        if (line.size() > MaximumLineSize || entries.size() >= MaximumListingEntries) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        FtpEntryType type = FtpEntryType::Unknown;
        std::string_view name = FtpClient::EntryName(line, machine, type);
        if (name.empty()
                || name == "."
                || name == ".."
                || name.find_first_of("/\\\r\n") != std::string_view::npos
                || name.find('\0') != std::string_view::npos) {
            continue;
        }
        FtpDirectoryEntry entry{ name, DecodeText(name), type };
        entries.push_back(std::move(entry));
    }
    std::sort(entries.begin(), entries.end(), CompareFtpEntries);
    bool ftp = IsFtpAddress(address);
    for (const FtpDirectoryEntry& entry : entries) {
        if (canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        AppendFtpLink(page, base, entry, ftp);
        if (page.size() > MaximumPageSize) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    if (!final) {
        formattedSize += page.size();
        if (formattedSize > MaximumPageSize) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        return PublishRows(target, page);
    }
    return FinishRows(target, page);
}

/// Builds the response for a Gopher text file or menu.
HRESULT GopherClient::FormatPage(const NativeAddress& target) {
    mime = L"text/html; charset=utf-8";
    if (target.type == 'h') {
        body = Utf8(DecodeText(body));
        return S_OK;
    }
    if (target.type == '0') {
        body = Utf8(DecodeText(body));
        mime = L"text/plain; charset=utf-8";
        return S_OK;
    }
    std::string page = "<pre id=gopher-menu>";
    HRESULT result = AppendMenu(page, body, target, menuRows);
    if (FAILED(result)) {
        return result;
    }
    page += "</pre>";
    page.insert(0, PageHeader(target) + menuStyle);
    body.swap(page);
    return S_OK;
}

/// Writes received bytes to the destination file or the pending page body.
HRESULT GopherClient::WriteData(HANDLE file, const char* data, DWORD size) {
    if (file == INVALID_HANDLE_VALUE) {
        return WriteDownload(data, size, false);
    }
    if (received.load() > INT64_MAX - size) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    if (file) {
        DWORD written = 0;
        if (!WriteFile(file, data, size, &written, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        if (written != size) {
            return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        }
    } else {
        if (received.load() > static_cast<INT64>(MaximumPageSize) - size) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        body.append(data, size);
    }
    received += size;
    return S_OK;
}

/// Removes dot stuffing and the end marker while preserving split lines across socket reads.
static int DecodeLines(char* data, int count, bool& lineStart, int& buffered, bool& finished) {
    int length = 0;
    for (int index = 0; index < count; ++index) {
        if (lineStart && data[index] == '.') {
            int remaining = count - index;
            if (remaining == 1 || remaining == 2 && data[index + 1] == '\r') {
                buffered = remaining;
                break;
            }
            if (data[index + 1] == '\n' || data[index + 1] == '\r' && data[index + 2] == '\n') {
                finished = true;
                break;
            }
            if (data[index + 1] == '.') {
                ++index;
            }
        }
        lineStart = data[index] == '\n';
        data[length++] = data[index];
    }
    return length;
}

/// Keeps the last incomplete UTF-8 character or CRLF pair for the next socket read.
static size_t TextBoundary(std::string_view bytes) {
    size_t end = bytes.size();
    if (!end || bytes.back() == '\n') {
        return end;
    }
    if (bytes.back() == '\r') {
        return end - 1;
    }
    size_t start = end - 1;
    while (start && end - start < 4 && (bytes[start] & 0xC0) == 0x80) {
        --start;
    }
    unsigned char lead = static_cast<unsigned char>(bytes[start]);
    size_t count = end - start;
    if (lead >= 0xF0 && count < 4 || lead >= 0xE0 && count < 3 || lead >= 0xC0 && count < 2) {
        return start;
    }
    return end;
}

/// Encodes one document update for the matching native page.
std::wstring GopherClient::PagePart(std::string_view input, bool final) const {
    const NativeService* service = FindService(address);
    if (!service) {
        return {};
    }
    std::string encoded;
    if (!input.empty()) {
        const BYTE* bytes = reinterpret_cast<const BYTE*>(input.data());
        encoded = Base64(bytes, static_cast<DWORD>(input.size()));
        if (encoded.empty()) {
            return {};
        }
    }
    std::wstring script = AppendPagePart;
    script += L"('";
    script += service->scheme;
    script += L":','" + documentKey + L"','";
    script.append(encoded.begin(), encoded.end());
    script += final ? L"',true)" : L"',false)";
    return script;
}

/// Displays the first rows with the document and combines further rows while WebView is busy.
HRESULT GopherClient::PublishRows(const NativeAddress& target, std::string_view rows, bool final) {
    if (documentKey.empty() || !final && rows.empty()) {
        return S_OK;
    }
    if (rows.size() > 2 * MaximumPageSize || !final && publishedSize > 2 * MaximumPageSize - rows.size()) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    if (!final) {
        publishedSize += rows.size();
    }
    std::string opening;
    if (!streaming) {
        opening = PageHeader(target) + "<meta id=" + Utf8(documentKey) + " content=listing>";
        if (IsCapsule(target.protocol)) {
            opening += "<style>h1,h2,h3{display:inline;font:inherit}</style><body><pre id=gopher-content>";
        } else {
            opening += menuStyle;
            opening += listingStart.empty() ? "<body><pre id=gopher-menu>" : listingStart;
        }
        opening += rows;
        opening += "</pre>";
    }
    std::lock_guard<std::mutex> guard(progressLock);
    bool notify = !streaming || pendingRows.empty();
    if (!streaming) {
        header = std::move(opening);
        streaming = true;
    } else if (final) {
        pendingRows = rows;
        finalRows = true;
    } else {
        pendingRows += rows;
    }
    if (notify && !PostMessageW(progressWindow, GopherContentMessage, 0, 0)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    return S_OK;
}

/// Applies the final order and paging links to a progressively displayed listing.
HRESULT GopherClient::FinishRows(const NativeAddress& target, std::string& page, bool ordered) {
    if (streaming) {
        size_t first = page.find('>', page.find("<pre"));
        if (first == page.npos) {
            return E_UNEXPECTED;
        }
        std::string_view rows(page);
        rows.remove_prefix(first + 1);
        if (ordered) {
            if (publishedSize > rows.size()) {
                return E_UNEXPECTED;
            }
            rows.remove_prefix(publishedSize);
        }
        HRESULT result = PublishRows(target, rows, !ordered);
        if (FAILED(result)) {
            return result;
        }
    }
    page += "</pre>";
    body = std::move(page);
    return S_OK;
}

/// Waits for room in the document update queue and stops on timeout or cancellation.
HRESULT GopherClient::QueuePart(std::string opening, std::wstring script) {
    std::unique_lock<std::mutex> guard(progressLock);
    while (!canceled && parts.size() >= MaximumPendingParts) {
        std::cv_status status = partConsumed.wait_for(guard, std::chrono::milliseconds(NetworkTimeout));
        if (status == std::cv_status::timeout && parts.size() >= MaximumPendingParts) {
            return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        }
    }
    if (canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (!opening.empty()) {
        header = std::move(opening);
    }
    parts.push_back(std::move(script));
    if (parts.size() == 1 && !PostMessageW(progressWindow, GopherContentMessage, 0, 0)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    return S_OK;
}

/// Sends only new bytes. Menu selectors and their labels stay together across network reads.
HRESULT GopherClient::Publish(const NativeAddress& target, bool final) {
    bool gopher = IsGopher(target.protocol) && !ftpFile;
    if (!streaming) {
        const wchar_t* image = ImageMime(body);
        if (image) {
            mime = image;
        }
    }
    bool menu = gopher && mime.empty() && (target.type == '1' || target.type == '7');
    bool headings = !menu && mime.empty() && IsMarkdown();
    size_t length = body.size();
    if (!final && mime.empty()) {
        if (menu || headings) {
            length = body.rfind('\n') + 1;
            if (menu && !length && body.size() > MaximumLineSize) {
                return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
            }
        } else {
            length = TextBoundary(body);
        }
        if (!length) {
            return S_OK;
        }
    }
    std::string opening;
    std::string data;
    std::string_view input(body.data(), length);
    if (!streaming) {
        opening = PageHeader(target) + "<meta id=" + Utf8(documentKey) + " content=\"";
        if (!mime.empty()) {
            opening += Utf8(mime) + "\"><body><img id=gopher-content>";
        } else if (menu) {
            opening += "menu\">";
        } else {
            opening += headings ? "markdown" : "text";
            opening += "\"><body><pre id=gopher-content>";
        }
    }
    if (menu) {
        HRESULT result = AppendMenu(data, input, target, menuRows);
        if (FAILED(result)) {
            return result;
        }
        if (!streaming) {
            opening += menuStyle + "<body><pre id=gopher-menu>";
        }
    } else if (mime.empty()) {
        if (!gopher && !readerType.empty()) {
            data = MimeMessage::DecodeTextPart(input, readerType);
        } else {
            data = Utf8(DecodeText(input));
        }
        if (headings) {
            data = markdown.Render(data);
        }
    }
    if (mime.empty()) {
        if (!streaming) {
            streamedDocument = opening;
        }
        streamedDocument += menu || headings ? data : Escape(data);
        if (streamedDocument.size() > MaximumPageSize) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        if (!streaming) {
            opening = streamedDocument + "</pre>";
            input = {};
        } else {
            input = data;
        }
    }
    std::wstring script = PagePart(input, final);
    if (script.empty()) {
        return E_FAIL;
    }
    HRESULT queued = QueuePart(std::move(opening), std::move(script));
    if (FAILED(queued)) {
        return queued;
    }
    body.erase(0, length);
    if (final && mime.empty()) {
        streamedDocument += "</pre>";
        body = std::move(streamedDocument);
    }
    streaming = true;
    return S_OK;
}

/// Sends the selector over the requested transport and publishes each part of the reply as it arrives.
HRESULT GopherClient::FetchGopher(SOCKET connection, HANDLE file, const NativeAddress& target) {
    FtpChannel channel(connection, canceled);
    if (target.protocol == NativeProtocol::Gophers) {
        HRESULT secured = channel.Secure(target.host);
        if (FAILED(secured)) {
            return secured;
        }
    }
    std::string request = target.selector;
    if (target.type == '7') {
        request += '\t';
        request += target.query;
    }
    request += "\r\n";
    HRESULT result = channel.Send(request);
    if (FAILED(result)) {
        return result;
    }
    ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    std::vector<char> buffer(65536);
    bool text = target.type == '1' || target.type == '0' || target.type == '7';
    bool preview = !file && !text && target.type != 'h';
    bool first = true;
    bool lineStart = true;
    int buffered = 0;
    while (!canceled) {
        int capacity = static_cast<int>(buffer.size()) - buffered;
        int count = 0;
        result = channel.Receive(buffer.data() + buffered, capacity, count);
        if (FAILED(result)) {
            return result;
        }
        if (progressWindow && first && !buffered && count > 0) {
            if (proxy.proxyMode == ProxyMode::Direct) {
                ReportProgress(TXT_DOWNLOADING_FROM_SERVER, serverAddress);
            } else {
                ReportProgress(TXT_DOWNLOADING_PAGE);
            }
        }
        if (!file && count) {
            AppendSource(std::string_view(buffer.data() + buffered, count));
        }
        bool finished = !count;
        count += buffered;
        buffered = 0;
        if (first && count) {
            std::string_view sample(buffer.data(), count);
            if ((text || !file)
                    && !finished
                    && count < 16
                    && (!text || sample.find('\n') == sample.npos)) {
                buffered = count;
                continue;
            }
            first = false;
            if (ImageMime(sample) || BinaryContent(sample)) {
                text = false;
                preview = !file;
            }
        }
        int length = count;
        if (text) {
            length = DecodeLines(buffer.data(), count, lineStart, buffered, finished);
        }
        if (length) {
            if (preview) {
                result = WriteFtpData(target.selector, buffer.data(), length);
            } else {
                result = WriteData(file, buffer.data(), length);
            }
        }
        if (result != S_OK) {
            return result;
        }
        if (finished) {
            if (preview && !ftpStream) {
                return DescribeFtpFile(target.selector);
            }
            if (streaming) {
                return Publish(target, true);
            }
            return S_OK;
        }
        if (!file
                && !preview
                && !documentKey.empty()
                && target.type != 'h'
                && length
                && (streaming || target.type != '0' || !FeedPreview::MayBeFeed(body))) {
            result = Publish(target, false);
            if (FAILED(result)) {
                return result;
            }
        }
        if (buffered) {
            memmove(buffer.data(), buffer.data() + count - buffered, buffered);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Connects to the target directly or through the configured proxy tunnel.
HRESULT GopherClient::OpenConnection(NativeAddress& target, SOCKET& connection) {
    NativeAddress server = target;
    if (proxy.proxyMode == ProxyMode::Manual) {
        server.host = proxy.proxyHost;
        if (server.host.starts_with(L'[') && server.host.ends_with(L']')) {
            server.host = server.host.substr(1, server.host.size() - 2);
        }
        server.port = static_cast<unsigned short>(proxy.proxyPort);
    }
    unsigned short* selectedPort = nullptr;
    if (target.automaticFtps && !ftpsPort && proxy.proxyMode == ProxyMode::Direct) {
        selectedPort = &target.port;
    }
    HRESULT result = ConnectServer(server.host, server.port, connection, selectedPort);
    if (SUCCEEDED(result) && proxy.proxyMode == ProxyMode::Manual) {
        result = OpenTunnel(connection, proxy.proxyProtocol, target, canceled);
    }
    return result;
}

/// Tries implicit FTPS when automatic selection permits it and retains the chosen port for login retries.
HRESULT GopherClient::FetchFtp(NativeAddress& target, SOCKET& connection, HANDLE file) {
    bool automatic = target.automaticFtps && !ftpsPort;
    while (!canceled) {
        HRESULT result = OpenConnection(target, connection);
        bool tryImplicit = proxy.proxyMode == ProxyMode::Manual;
        if (SUCCEEDED(result)) {
            ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
            FtpClient ftp(*this, connection);
            result = ftp.Fetch(target, file);
            tryImplicit = result == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED) && !ftpAuthenticated;
            if (automatic && result == HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE)) {
                ftpsPort = target.port;
            }
        }
        if (!automatic || !tryImplicit || target.port == ImplicitFtpsPort) {
            return result;
        }
        if (connection != INVALID_SOCKET) {
            closesocket(connection);
            connection = INVALID_SOCKET;
        }
        target.port = ImplicitFtpsPort;
        automatic = false;
        ftpsPort = ImplicitFtpsPort;
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Retains authenticated credentials for the matching server session.
void GopherClient::RememberFtpLogin() {
    ftpAuthenticated = true;
    if (ftpSession && ftpLogin) {
        ftpSession->credentials.store(ftpLogin);
    }
}

/// Runs the transfer in the background and returns to the UI thread for login prompts.
winrt::Windows::Foundation::IAsyncOperation<int32_t> GopherClient::FetchAsync(HANDLE file) {
    winrt::apartment_context ui;
    if (ftpSession) {
        serverKey = ftpSession->serverKey;
        ftpsPort = ftpSession->ftpsPort;
        ftpLogin = ftpSession->credentials.load();
    }
    while (!canceled) {
        co_await winrt::resume_background();
        HRESULT result = Fetch(file);
        if (!ftpSession
                || result != HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE)
                || ftpAuthenticated
                || canceled) {
            co_return result;
        }
        co_await ui;
        if (progressWindow) {
            while (!canceled && IsWindow(progressWindow) && !CanShowTabDialog(progressWindow)) {
                loginReady.attach(CreateEventW(nullptr, FALSE, FALSE, nullptr));
                if (!loginReady) {
                    co_return HRESULT_FROM_WIN32(GetLastError());
                }
                co_await winrt::resume_on_signal(loginReady.get());
                co_await ui;
                loginReady.close();
            }
        } else {
            while (!canceled && IsWindow(downloadWindow) && !CanShowTabDialog(downloadWindow)) {
                co_await winrt::resume_after(std::chrono::milliseconds(100));
                co_await ui;
            }
        }
        if (canceled || !IsWindow(loginOwner)) {
            break;
        }
        std::wstring server = ftpSession->server;
        if (ftpsPort) {
            if (ftpSession->ftpsPort && ftpSession->ftpsPort != ftpsPort) {
                co_return TRUST_E_SUBJECT_NOT_TRUSTED;
            }
            server += L":" + std::to_wstring(ftpsPort);
        }
        bool gemini = server.starts_with(GeminiPrefix);
        if (gemini || server.starts_with(SftpPrefix) || server.starts_with(ScpPrefix)) {
            if (serverKey.empty() || !ftpSession->serverKey.empty() && ftpSession->serverKey != serverKey) {
                co_return TRUST_E_SUBJECT_NOT_TRUSTED;
            }
            if (ftpSession->serverKey.empty()) {
                std::wstring prompt = T(TXT_SFTP_TRUST_KEY);
                prompt += L"\n\n" + server + L"\nSHA256:" + serverKey;
                UINT flags = MB_YESNO | MB_ICONQUESTION;
                if (MessageBoxW(loginOwner, prompt.c_str(), PRODUCT_NAME, flags) != IDYES || canceled) {
                    break;
                }
                ftpSession->serverKey = serverKey;
            }
            if (gemini) {
                continue;
            }
        }
        ftpSession->ftpsPort = ftpsPort;
        std::shared_ptr<const FtpCredentials> current = ftpLogin;
        if (!ftpSession->credentials.compare_exchange_strong(current, nullptr) && current) {
            ftpLogin = current;
            continue;
        }
        std::shared_ptr<FtpCredentials> input = std::make_shared<FtpCredentials>();
        if (ftpLogin) {
            input->userName = ftpLogin->userName;
        }
        FtpLoginForm form;
        if (!form.Show(loginOwner, server, *input)) {
            break;
        }
        ftpLogin = input;
    }
    co_return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Dispatches the parsed address to its native protocol client.
HRESULT GopherClient::Fetch(HANDLE file) {
    NativeAddress target;
    if (!ParseAddress(address, target)) {
        return E_INVALIDARG;
    }
    if (target.protocol == NativeProtocol::Scp && target.type == '1' && !downloadWindow) {
        return E_INVALIDARG;
    }
    if (target.type == '7' && target.query.empty()) {
        if (file) {
            return E_INVALIDARG;
        }
        mime = L"text/html; charset=utf-8";
        inputForm = true;
        std::string submit = Utf8(T(TXT_GOPHER_SUBMIT));
        body = PageHeader(target) + "<form method=get><input name=q autofocus required>"
            " <button type=submit>" + Escape(submit) + "</button></form>";
        return S_OK;
    }
    if (IsWorkingOffline()) {
        return HRESULT_FROM_WIN32(ERROR_NETWORK_UNREACHABLE);
    }
    if (target.automaticFtps && ftpsPort) {
        target.port = ftpsPort;
    }
    HRESULT result = ResolveProxy(target, proxy);
    if (FAILED(result)) {
        return result;
    }
    if (proxy.proxyMode != ProxyMode::Direct
            && (target.protocol == NativeProtocol::Tftp || target.protocol == NativeProtocol::Fsp)) {
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    WSADATA data = {};
    int status = WSAStartup(MAKEWORD(2, 2), &data);
    if (status) {
        return HRESULT_FROM_WIN32(status);
    }
    SOCKET connection = INVALID_SOCKET;
    try {
        if (IsWebDav(target.protocol)) {
            WebDavClient client(*this);
            result = client.Fetch(target, file);
        } else if (target.protocol == NativeProtocol::Fsp) {
            FspClient client(*this);
            result = client.Fetch(target, file);
        } else if (target.protocol == NativeProtocol::Tftp) {
            TftpClient client(*this);
            result = client.Fetch(target, file);
        } else if (target.protocol == NativeProtocol::Ftp || target.protocol == NativeProtocol::Ftps) {
            result = FetchFtp(target, connection, file);
        } else {
            result = OpenConnection(target, connection);
        }
        if (SUCCEEDED(result) && (IsMailbox(target.protocol) || target.protocol == NativeProtocol::Nntp)) {
            MailClient mail(*this, target, connection);
            result = mail.Fetch(file);
        } else if (SUCCEEDED(result) && IsCapsule(target.protocol)) {
            CapsuleClient capsule(*this);
            result = capsule.Fetch(target, connection, file);
        } else if (SUCCEEDED(result)
                && (target.protocol == NativeProtocol::Sftp || target.protocol == NativeProtocol::Scp)) {
            ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
            SshClient ssh(*this);
            result = ssh.Fetch(target, connection, file);
        } else if (SUCCEEDED(result) && IsGopher(target.protocol)) {
            result = FetchGopher(connection, file, target);
        }
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        result = E_OUTOFMEMORY;
    }
    if (connection != INVALID_SOCKET) {
        closesocket(connection);
    }
    WSACleanup();
    if (canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (result == S_OK && file == INVALID_HANDLE_VALUE && !downloadFile && downloadDirectory.empty()) {
        return WriteDownload(nullptr, 0, true);
    }
    if (result == S_OK && IsGopher(target.protocol) && !file && !streaming && !ftpFile) {
        result = FormatPage(target);
    }
    return result;
}

/// Signals the waiting transfer that the login prompt has finished.
void GopherClient::ResumeLogin() const {
    if (loginReady && !SetEvent(loginReady.get())) {
        OutputDebugStringW(PRODUCT_NAME L": could not resume the pending server login.\n");
    }
}

/// Tracks the SSH socket so cancellation can interrupt a blocking library call.
void GopherClient::SetSshConnection(SOCKET connection) {
    std::lock_guard<std::mutex> guard(progressLock);
    sshConnection = connection;
    if (canceled && connection != INVALID_SOCKET) {
        shutdown(connection, SD_BOTH);
    }
}

/// Stops the transfer and wakes readers waiting for queued document updates.
void GopherClient::Cancel() {
    std::lock_guard<std::mutex> guard(progressLock);
    canceled = true;
    if (sshConnection != INVALID_SOCKET) {
        shutdown(sshConnection, SD_BOTH);
    }
    ResumeLogin();
    partConsumed.notify_one();
}

/// Returns E_PENDING during delivery, S_OK for a page, S_FALSE for a download, or the transfer error.
HRESULT GopherClient::PageResult() const {
    return pageResult;
}

/// Returns the last HTTP status from a WebDAV request, or zero if no response is available.
int GopherClient::HttpStatus() const {
    return httpStatus.load();
}

/// Returns the protocol status to display instead of a generic navigation result.
const std::wstring& GopherClient::ServerStatus() const {
    return serverStatus;
}

/// Allows a generated search or input form to change only the query of its original resource.
bool GopherClient::AllowsFormTarget(std::wstring_view target) const {
    if (!inputForm) {
        return true;
    }
    std::wstring_view resource(address);
    return resource.substr(0, resource.find_first_of(L"?#")) == target.substr(0, target.find_first_of(L"?#"));
}

/// Returns the number of bytes received by the transfer so far.
INT64 GopherClient::Received() const {
    return received.load();
}

/// Builds the WebView resource response from the completed native request.
HRESULT GopherClient::Respond(HRESULT result, const std::string& content, const std::wstring& contentType) {
    if (result != S_OK) {
        if (IsGopherAddress(address)
            && (result == HRESULT_FROM_WIN32(ERROR_BAD_FORMAT)
                || result == HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE))) {
            pageResult = S_FALSE;
        } else {
            pageResult = result;
        }
        ComPtr<ICoreWebView2WebResourceResponse> empty;
        result = environment->CreateWebResourceResponse(nullptr, 204, L"No Content",
            L"Cache-Control: no-store", &empty);
        if (SUCCEEDED(result)) {
            result = arguments->put_Response(empty.Get());
        }
        return result;
    }
    if (content.size() > 2 * MaximumPageSize
            || contentType.empty()
            || contentType.find_first_of(L"\r\n") != contentType.npos
            || contentType.find(L'\0') != contentType.npos) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    std::wstring headers = L"Content-Type: " + contentType + L"\r\nCache-Control: no-store\r\n"
        L"X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
        L"Content-Security-Policy: default-src 'none'; script-src 'none'; object-src 'none'; "
        L"frame-src 'none'; connect-src 'none'; style-src 'unsafe-inline'; img-src data:";
    if (pageResult == E_PENDING) {
        headers += L" blob:";
    }
    if (contentType.starts_with(L"audio/") || contentType.starts_with(L"video/")) {
        headers += L"; media-src 'self'";
    }
    headers += L"; base-uri 'none'; form-action ";
    if (inputForm) {
        headers.append(address, 0, address.find(L':') + 1);
    } else {
        headers += L"'self'";
    }
    headers += L"; frame-ancestors 'none'";
    headers += L"\r\nContent-Disposition: inline";
    ComPtr<IStream> stream;
    if (pageResult != E_PENDING) {
        stream = ftpStream;
    }
    if (stream) {
        result = stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr);
        if (FAILED(result)) {
            return result;
        }
    } else {
        const BYTE* bytes = reinterpret_cast<const BYTE*>(content.data());
        stream.Attach(SHCreateMemStream(bytes, static_cast<UINT>(content.size())));
        if (!stream) {
            return E_OUTOFMEMORY;
        }
    }
    ComPtr<ICoreWebView2WebResourceResponse> response;
    result = environment->CreateWebResourceResponse(stream.Get(), 200, L"OK", headers.c_str(), &response);
    if (SUCCEEDED(result)) {
        result = arguments->put_Response(response.Get());
    }
    return result;
}

/// Delivers the native response and completes the deferred WebView request.
void GopherClient::CompleteResponse(HRESULT result, const std::string& content,
        const std::wstring& contentType) {
    if (!canceled) {
        try {
            result = Respond(result, content, contentType);
        } catch (const std::exception& error) {
            OutputDebugStringA(error.what());
            result = E_OUTOFMEMORY;
        }
        if (FAILED(result)) {
            pageResult = result;
            OutputDebugStringW(PRODUCT_NAME L": could not deliver the native response.\n");
        }
    }
    if (progressWindow
            && !canceled
            && SUCCEEDED(result)
            && (pageResult == S_OK || pageResult == E_PENDING)) {
        SendMessageW(progressWindow, NativeDocumentMessage, reinterpret_cast<WPARAM>(this), 0);
    }
    if (FAILED(deferral->Complete())) {
        pageResult = E_FAIL;
        OutputDebugStringW(PRODUCT_NAME L": completing the native request failed.\n");
    }
    deferral.Reset();
    arguments.Reset();
    environment.Reset();
}

/// Takes the pending document header once while holding the progress lock.
std::string GopherClient::TakeHeader() {
    std::lock_guard<std::mutex> guard(progressLock);
    return std::exchange(header, {});
}

/// Starts delivery of the document when its initial header is available.
void GopherClient::StartDocument() {
    std::string opening = TakeHeader();
    if (!opening.empty()) {
        pageResult = E_PENDING;
        CompleteResponse(S_OK, opening, L"text/html; charset=utf-8");
    }
}

/// Takes the next page update and signals that the queue has room for another part.
std::wstring GopherClient::NextPart() {
    std::unique_lock<std::mutex> guard(progressLock);
    if (!pendingRows.empty() || finalRows) {
        std::string rows = std::exchange(pendingRows, {});
        bool last = std::exchange(finalRows, false);
        guard.unlock();
        std::wstring script = PagePart(rows, last);
        if (script.empty()) {
            pageResult = E_FAIL;
        }
        return script;
    }
    if (parts.empty()) {
        return {};
    }
    std::wstring script = std::move(parts.front());
    parts.pop_front();
    partConsumed.notify_one();
    return script;
}

/// Checks the result of a page update and notifies the tab that the script has finished.
HRESULT GopherClient::ScriptCompleted(const std::weak_ptr<GopherClient>& client, HRESULT result,
        LPCWSTR value) {
    std::shared_ptr<GopherClient> current = client.lock();
    if (current && !current->canceled) {
        current->sending = false;
        if (SUCCEEDED(result) && value && *value == L'"') {
            try {
                winrt::hstring html = winrt::Windows::Data::Json::JsonValue::Parse(value).GetString();
                if (html.size() > 2 * MaximumPageSize) {
                    current->pageResult = HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
                } else {
                    std::string document = Utf8(html);
                    if (document.empty() || document.size() > 2 * MaximumPageSize) {
                        current->pageResult = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
                    } else {
                        current->renderedPage = std::make_shared<const std::string>(std::move(document));
                    }
                }
            } catch (const winrt::hresult_error& error) {
                OutputDebugStringW(PRODUCT_NAME L": could not read the native history document.\n");
                OutputDebugStringW(error.message().c_str());
                current->pageResult = error.code();
            } catch (const std::exception& error) {
                OutputDebugStringA(error.what());
                current->pageResult = E_OUTOFMEMORY;
            }
        } else if (FAILED(result) || !value || wcscmp(value, L"true") != 0) {
            current->pageResult = FAILED(result) ? result : E_FAIL;
        }
        PostMessageW(current->progressWindow, GopherContentMessage, 0, 0);
    }
    return S_OK;
}

/// Reports whether the initial document has been supplied to WebView.
bool GopherClient::HasDocument() const {
    return hasDocument;
}

/// WebView receives a complete initial document and consumes one update at a time after navigation.
void GopherClient::Deliver(ICoreWebView2* browser, bool ready) {
    if (deferral) {
        StartDocument();
    }
    if (ready) {
        hasDocument = true;
    }
    if (!hasDocument || sending || pageResult != E_PENDING || canceled) {
        return;
    }
    if (transferResult != S_OK && transferResult != E_PENDING) {
        pageResult = transferResult;
        if (IsGopherAddress(address) && pageResult == HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE)) {
            pageResult = S_FALSE;
        }
        return;
    }
    std::wstring script;
    try {
        script = NextPart();
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        Cancel();
        pageResult = E_OUTOFMEMORY;
        return;
    }
    if (script.empty()) {
        if (pageResult == E_PENDING) {
            pageResult = transferResult;
        }
        return;
    }
    sending = true;
    HRESULT result = browser->ExecuteScript(script.c_str(), callback.Get());
    if (FAILED(result)) {
        sending = false;
        pageResult = result;
    }
}

/// Retains the response before the protocol parser changes any lines or builds a preview.
void GopherClient::AppendSource(std::string_view bytes) {
    if (pageSource || sourceOverflow || ftpStream || IsBinaryPage()) {
        return;
    }
    if (bytes.size() > 2 * MaximumPageSize - sourceBytes.size()) {
        sourceOverflow = true;
        std::string().swap(sourceBytes);
        return;
    }
    sourceBytes.append(bytes);
}

/// Keeps the received text and available response headers separate from the rendered document.
void GopherClient::FinishSource() {
    if (sourceOverflow || ftpStream || IsBinaryPage()) {
        std::string().swap(sourceBytes);
        return;
    }
    if (!sourceBytes.empty()) {
        int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sourceBytes.data(),
            static_cast<int>(sourceBytes.size()), nullptr, 0);
        if (!length || HasUtf16Bom(sourceBytes)) {
            sourceBytes = MimeMessage::DecodeTextPart(sourceBytes, readerType);
        }
    }
    if (sourceBytes.size() > 2 * MaximumPageSize - sourceHeaders.size()) {
        std::string().swap(sourceBytes);
        return;
    }
    if (!sourceHeaders.empty()) {
        sourceBytes.insert(0, sourceHeaders);
    }
    pageSource = std::make_shared<const std::string>(std::move(sourceBytes));
}

/// Opens a response as inert text, sharing the existing stream for large documents.
NativePageResponse GopherClient::PageSource() const {
    NativePageResponse snapshot;
    if (pageSource || ftpStream && !IsBinaryPage()) {
        snapshot.storage = ftpStorage;
        snapshot.stream = ftpStream;
        snapshot.document = pageSource;
        snapshot.mime = L"text/plain; charset=utf-8";
    }
    return snapshot;
}

/// Returns the sorted group list shared by all pages of this server response.
std::shared_ptr<const std::vector<NewsGroup>> GopherClient::NewsGroups() const {
    return newsGroups;
}

/// Keeps the original document type even when WebView receives a generated HTML preview.
PageContent GopherClient::GetPageContent() const {
    if (documentContent != PageContent::Unknown) {
        return documentContent;
    }
    return PageContentFromMime(mime);
}

/// Reports the native transport of a completed transfer, including optional mail and news upgrades.
const wchar_t* GopherClient::Transport() const {
    const NativeService* service = FindService(address);
    if (!service || transferResult != S_OK) {
        return L"";
    }
    switch (service->protocol) {
        case NativeProtocol::Gophers:
        case NativeProtocol::Ftps:
        case NativeProtocol::Gemini:
        case NativeProtocol::Davs:
        case NativeProtocol::WebDavs:
        case NativeProtocol::Imap:
        case NativeProtocol::Imaps:
        case NativeProtocol::Pop3s:
            return L"TLS";
        case NativeProtocol::Nntp:
        case NativeProtocol::Pop3:
            if (mailTls) {
                return L"TLS";
            }
            return L"TCP";
        case NativeProtocol::Sftp:
        case NativeProtocol::Scp:
            return L"SSH";
        case NativeProtocol::Fsp:
        case NativeProtocol::Tftp:
            return L"UDP";
        default:
            return L"TCP";
    }
}

/// Returns the recorded numeric address of a direct connection without another DNS lookup.
std::wstring_view GopherClient::Endpoint() const {
    if (transferResult != S_OK
            || proxy.proxyMode != ProxyMode::Direct
            || serverAddress.find_first_not_of(L"0123456789ABCDEFabcdef.:%") != std::wstring::npos) {
        return {};
    }
    return serverAddress;
}

/// Identifies media previews that do not belong in the text history.
bool GopherClient::IsBinaryPage() const {
    return mime.starts_with(L"image/") && mime != L"image/svg+xml"
        || mime.starts_with(L"audio/")
        || mime.starts_with(L"video/")
        || mime == L"application/pdf";
}

/// Shares a single server listing across NNTP group pages and keeps other queries distinct.
static std::wstring NativePageKey(const std::wstring& address) {
    std::wstring key = BuildNavigationTarget(address.substr(0, address.find(L'#')));
    if (key.starts_with(NntpPrefix)) {
        size_t path = key.find(L'/', ARRAYSIZE(NntpPrefix) - 1);
        if (path != key.npos && key[path + 1] == L'?') {
            key.resize(path + 1);
        }
    }
    return key;
}

/// Looks up the first article page in the server's sorted group list.
static const NewsGroup* CachedNewsGroup(const NativePages& nativePages, const std::wstring& key) {
    size_t path = key.find(L'/', ARRAYSIZE(NntpPrefix) - 1);
    std::wstring server = key.substr(0, path + 1);
    std::map<std::wstring, NativePageResponse>::const_iterator page = nativePages.find(server);
    if (page == nativePages.end() || !page->second.newsGroups) {
        return nullptr;
    }
    NativeAddress target;
    if (!ParseAddress(key, target)) {
        return nullptr;
    }
    if (target.selector.ends_with('/')) {
        target.selector.pop_back();
    }
    const std::vector<NewsGroup>& groups = *page->second.newsGroups;
    std::vector<NewsGroup>::const_iterator group = std::ranges::lower_bound(groups, target.selector,
        NewsGroup::Less, &NewsGroup::name);
    if (group != groups.end() && group->name == target.selector) {
        return &*group;
    }
    return nullptr;
}

/// Returns a completed text document without starting another transfer.
NativePageResponse GopherClient::CachedPage(const std::wstring& url, const std::wstring& id) {
    const NativePages& nativePages = pageCaches[id];
    bool source = IsNativeSource(url);
    std::wstring key = NativePageKey(source ? url.substr(wcslen(ViewSourcePrefix)) : url);
    std::map<std::wstring, NativePageResponse>::const_iterator page = nativePages.find(key);
    if (page == nativePages.end()) {
        return {};
    }
    if (!source) {
        if (page->second.newsStatus != NewsStatus::Unchecked) {
            const NewsGroup* group = CachedNewsGroup(nativePages, key);
            if (group) {
                NewsStatus status = std::atomic_ref(group->status).load();
                bool full = status == NewsStatus::Full;
                bool cachedFull = page->second.newsStatus == NewsStatus::Full;
                if (status != NewsStatus::Unchecked && full != cachedFull) {
                    return {};
                }
            }
        }
        return page->second;
    }
    NativePageResponse snapshot;
    if (page->second.source || page->second.stream) {
        snapshot.storage = page->second.storage;
        snapshot.stream = page->second.stream;
        snapshot.document = page->second.source;
        snapshot.mime = L"text/plain; charset=utf-8";
    }
    return snapshot;
}

/// Releases all native text documents when the session ends or the user clears the cache.
void GopherClient::ClearPageCache(const std::wstring& id) {
    pageCaches.erase(id);
}

/// Shares completed text documents between tabs without retaining their WebViews.
void GopherClient::CachePage(const std::wstring& url) const {
    if (pageResult != S_OK
            || transferResult != S_OK
            || inputForm
            || IsBinaryPage()
            || !renderedPage && !ftpStream) {
        return;
    }
    try {
        std::wstring key = NativePageKey(url);
        if (key.empty()) {
            return;
        }
        NativePages& nativePages = pageCaches[profileId];
        NativePageResponse snapshot;
        snapshot.storage = ftpStorage;
        snapshot.stream = ftpStream;
        snapshot.document = renderedPage;
        snapshot.source = pageSource;
        snapshot.newsGroups = newsGroups;
        snapshot.newsStatus = newsStatus;
        if (newsStatus != NewsStatus::Unchecked) {
            const NewsGroup* group = CachedNewsGroup(nativePages, key);
            if (group) {
                group->SetAvailable(newsStatus == NewsStatus::Full);
            }
        }
        snapshot.mime = streaming || convertHtml ? L"text/html; charset=utf-8" : mime;
        snapshot.ftpFile = ftpFile;
        snapshot.mailTls = mailTls;
        snapshot.endpoint = Endpoint();
        snapshot.content = GetPageContent();
        nativePages.insert_or_assign(std::move(key), std::move(snapshot));
    } catch (const std::exception& error) {
        OutputDebugStringW(PRODUCT_NAME L": could not cache the native page.\n");
        OutputDebugStringA(error.what());
    }
}

/// Uses the declared media type or the filename for services that return plain text.
bool GopherClient::IsMarkdown() const {
    if (readerType.empty()) {
        return MarkdownPreview::IsFile(address);
    }
    if (MarkdownPreview::IsType(DecodeText(readerType))) {
        return true;
    }
    return _strnicmp(readerType.c_str(), "text/plain", 10) == 0 && MarkdownPreview::IsFile(address);
}

/// Applies the same heading format to documents received without incremental updates.
std::string GopherClient::PreviewDocument() {
    if (mime.starts_with(L"text/plain") && IsMarkdown()) {
        NativeAddress target;
        if (!ParseAddress(address, target)) {
            return {};
        }
        std::string text = MimeMessage::DecodeTextPart(body, "text/plain");
        return PageHeader(target) + "<body><pre>" + markdown.Render(text) + "</pre>";
    }
    return FeedPreview::Render(body, address, documentContent);
}

/// Queues the text conversion of a native document or an HTML message.
HRESULT GopherClient::PrepareTextPage(const std::shared_ptr<GopherClient>& client) {
    NativeAddress target;
    if (!ParseAddress(address, target)) {
        return E_INVALIDARG;
    }
    if (!IsMailbox(target.protocol) && target.protocol != NativeProtocol::Nntp) {
        body = PageHeader(target) + "<body><template id=reader-body>" + Escape(body) + "</template>";
    }
    std::wstring script;
    HRESULT result = RequestPolicy::LoadDocumentScript(IDR_TEXT_PAGE_SCRIPT, script);
    if (FAILED(result)) {
        return result;
    }
    constexpr std::wstring_view token = L"__PAGE_STYLE__";
    size_t style = script.find(token);
    if (style == script.npos) {
        return E_FAIL;
    }
    script.replace(style, token.size(), DecodeText(pageStyle));
    script += L"\n;!document.querySelector('template#reader-body') && '<!doctype html>' + "
        L"document.documentElement.outerHTML";
    std::weak_ptr<GopherClient> current = client;
    callback = Microsoft::WRL::Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        std::bind_front(&GopherClient::ScriptCompleted, current));
    if (!callback) {
        return E_OUTOFMEMORY;
    }
    parts.push_back(std::move(script));
    pageResult = E_PENDING;
    return S_OK;
}

/// Fetches the document asynchronously and prepares its normal or source view.
winrt::fire_and_forget GopherClient::LoadPage(std::shared_ptr<GopherClient> client, bool source) {
    winrt::apartment_context ui;
    HRESULT result = E_FAIL;
    try {
        result = co_await client->FetchAsync();
        if (result == S_OK && !client->pageSource) {
            client->FinishSource();
        }
        if (result == S_OK && source) {
            if (client->IsBinaryPage() || !client->pageSource && !client->ftpStream) {
                result = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
            }
            client->convertHtml = false;
            client->mime = L"text/plain; charset=utf-8";
            client->renderedPage = client->pageSource;
        } else if (result == S_OK && !client->streaming) {
            if (client->decodeText && !client->ftpStream) {
                client->body = MimeMessage::DecodeTextPart(client->body, client->readerType);
                if (!client->convertHtml) {
                    client->mime = L"text/plain; charset=utf-8";
                }
            }
            if (client->body.size() > 2 * MaximumPageSize) {
                result = HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
            } else if (client->convertHtml) {
                result = client->PrepareTextPage(client);
            } else if (!client->ftpStream
                    && (client->mime == L"application/xml" || client->mime.starts_with(L"text/plain"))) {
                std::string page = client->PreviewDocument();
                if (!page.empty()) {
                    client->renderedPage = std::make_shared<const std::string>(std::move(page));
                    client->mime = L"text/html; charset=utf-8";
                }
            }
        }
        if (result == S_OK
                && !client->renderedPage
                && !client->ftpStream
                && !client->convertHtml
                && !client->IsBinaryPage()) {
            if (client->pageSource && *client->pageSource == client->body) {
                client->renderedPage = client->pageSource;
            } else {
                client->renderedPage = std::make_shared<const std::string>(std::move(client->body));
            }
        }
    } catch (const winrt::hresult_error& error) {
        result = error.code();
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        result = E_OUTOFMEMORY;
    }
    try {
        co_await ui;
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(error.message().c_str());
        co_return;
    }
    client->transferResult = result;
    if (client->deferral) {
        if (client->streaming && result == S_OK && !client->canceled) {
            client->StartDocument();
        } else if (client->renderedPage) {
            client->CompleteResponse(result, *client->renderedPage, client->mime);
        } else {
            client->CompleteResponse(result, client->body, client->mime);
        }
    } else if (!client->canceled) {
        PostMessageW(client->progressWindow, GopherContentMessage, 0, 0);
    }
    std::string().swap(client->body);
}

/// Connects a deferred WebView request to a native transfer or a saved source snapshot.
HRESULT GopherClient::Show(const std::shared_ptr<GopherClient>& client, ICoreWebView2Environment* environment,
        ICoreWebView2WebResourceRequestedEventArgs* arguments, HWND owner, bool source,
        NativePageResponse snapshot) {
    static const std::string style = MenuStyle();
    client->menuStyle = style;
    client->pageStyle = Utf8(PageStyle());
    client->progressWindow = owner;
    if (snapshot.newsGroups) {
        client->newsGroups = std::move(snapshot.newsGroups);
        NativeAddress target;
        HRESULT result;
        if (ParseAddress(client->address, target)) {
            result = MailClient::GroupPage(*client, target);
        } else {
            result = E_INVALIDARG;
        }
        if (result == E_PENDING) {
            snapshot.mime.clear();
        } else if (FAILED(result)) {
            return result;
        } else {
            snapshot.document = std::make_shared<const std::string>(std::move(client->body));
        }
    }
    if (owner && snapshot.mime.empty() && !source) {
        std::weak_ptr<GopherClient> current = client;
        client->callback = Microsoft::WRL::Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            std::bind_front(&GopherClient::ScriptCompleted, current));
        if (!client->callback) {
            return E_OUTOFMEMORY;
        }
        client->documentKey = L"gopher-part-" + std::to_wstring(++nextDocument);
    }
    HRESULT result = arguments->GetDeferral(&client->deferral);
    if (SUCCEEDED(result)) {
        client->arguments = arguments;
        client->environment = environment;
        client->pageSource = std::move(snapshot.source);
        if (!snapshot.mime.empty()) {
            client->ftpStorage = std::move(snapshot.storage);
            if (snapshot.stream) {
                result = snapshot.stream->Clone(&client->ftpStream);
                if (FAILED(result)) {
                    client->CompleteResponse(result, client->body, snapshot.mime);
                    return S_OK;
                }
            }
            client->ftpFile = snapshot.ftpFile;
            client->mailTls = snapshot.mailTls;
            client->serverAddress = std::move(snapshot.endpoint);
            client->documentContent = snapshot.content;
            client->mime = std::move(snapshot.mime);
            client->renderedPage = std::move(snapshot.document);
            client->transferResult = S_OK;
            const std::string& content = client->renderedPage ? *client->renderedPage : client->body;
            client->CompleteResponse(S_OK, content, client->mime);
        } else {
            LoadPage(client, source);
        }
    }
    return result;
}
