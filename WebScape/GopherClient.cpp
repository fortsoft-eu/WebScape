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

#include <winsock2.h>
#include <ws2tcpip.h>
#include "GopherClient.h"
#include "FtpClient.h"
#include "CapsuleClient.h"
#include "UdpClients.h"
#include "WebDavClient.h"
#include "MailClient.h"
#include "MimeMessage.h"
#include "RequestPolicy.h"
#include "resource.h"
#include "DownloadFormat.h"
#include "WebScape.h"
#include "SettingsStorage.h"
#pragma warning(push)
#pragma warning(disable: 6385)
#include <WebView2EnvironmentOptions.h>
#pragma warning(pop)
#include <shlwapi.h>
#include <winhttp.h>
#include <wincodec.h>
#include <wincrypt.h>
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
using NativeSocket::TransferTimeout;

struct FtpDirectoryEntry {
    std::string_view name;
    std::wstring label;
    FtpEntryType type;
};

static constexpr size_t MaximumPageSize = 32 * 1024 * 1024;
static constexpr size_t PageBatchSize = 64 * 1024;
static constexpr size_t MaximumPendingParts = 8;
static constexpr int PageBatchInterval = 100;

static constexpr wchar_t AppendPagePart[] = LR"JS(
(function appendPart(key, encoded, last) {
    if (location.protocol !== 'gopher:') {
        return false;
    }
    function displayImage(state, bytes) {
        if (bytes.length) {
            state.parts.push(new Blob([bytes]));
        }
        const now = performance.now();
        if (!last && (state.busy || now < state.next)) {
            return;
        }
        state.busy = true;
        state.next = now + 200;
        const parts = state.parts.slice();
        if (!last && state.type === 'image/jpeg') {
            parts.push(new Uint8Array([0xFF, 0xD9]));
        }
        const url = URL.createObjectURL(new Blob(parts, { type: state.type }));
        const image = new Image();
        state.pending = image;
        function discard() {
            URL.revokeObjectURL(url);
            if (state.pending === image) {
                state.busy = false;
            }
        }
        function show() {
            image.onload = null;
            image.onerror = null;
            if (state.pending !== image) {
                discard();
                return;
            }
            if (state.url) {
                URL.revokeObjectURL(state.url);
            }
            state.url = url;
            state.busy = false;
            if (last) {
                image.className = 'ready';
            }
            state.node.replaceWith(image);
            state.node = image;
        }
        image.onload = show;
        image.onerror = last ? show : discard;
        image.src = url;
    }
    const token = Symbol.for(key);
    let state = document[token];
    if (!state) {
        const marker = document.getElementById(key);
        if (!marker) {
            return false;
        }
        const type = marker.content;
        if (type === 'html') {
            document.open();
        }
        const node = document.getElementById('gopher-content') || document.getElementById('gopher-menu');
        state = { type, node, parts: [], next: 0 };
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
        if (state.type === 'menu') {
            state.node.insertAdjacentHTML('beforeend', text);
        } else if (state.type === 'text') {
            state.node.append(text);
        } else {
            document.write(text);
            if (last) {
                document.close();
            }
        }
    }
    if (last) {
        delete document[token];
    }
    return true;
})
)JS";

static UINT64 nextDocument = 0;
static std::map<std::wstring, std::shared_ptr<FtpSession>> ftpSessions;

/// Initializes a native request and associates it with the appropriate server session.
GopherClient::GopherClient(const std::wstring& url, HWND owner)
        : address(url), proxy(StartupBrowserSettings()) {
    NativeAddress target;
    if (ParseAddress(address, target)
        && (IsFtpAddress(address)
            || target.protocol == NativeProtocol::Scp
            || IsWebDav(target.protocol)
            || IsMailbox(target.protocol)
            || target.protocol == NativeProtocol::Nntp
            || target.protocol == NativeProtocol::Gemini)) {
        std::wstring server = AddressPrefix(target) + Authority(target, true);
        std::shared_ptr<FtpSession>& session = ftpSessions[server];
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
        result = schemes[index]->put_HasAuthorityComponent(TRUE);
        if (FAILED(result)) {
            return result;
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
    } else if (target.protocol != NativeProtocol::Gopher) {
        normalized += DecodeText(EncodeSelector(target.selector));
        if (target.netAscii) {
            normalized += L";mode=netascii";
        } else if (target.type == '9' && IsFtpAddress(normalized)) {
            normalized += L";type=i";
        }
    } else if (target.type != '1' || !target.selector.empty()) {
        normalized += static_cast<wchar_t>(target.type);
        normalized += DecodeText(EncodeSelector(target.selector));
    }
    if (target.protocol == NativeProtocol::Gopher && !target.query.empty()) {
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

/// Determines whether a selector should be downloaded instead of opened as a document.
bool GopherClient::IsDownload(const std::wstring& address) {
    NativeAddress target;
    if (!ParseAddress(address, target)) {
        return false;
    }
    if (IsMailbox(target.protocol) || target.protocol == NativeProtocol::Nntp) {
        return target.query.starts_with("part=");
    }
    if (target.protocol == NativeProtocol::Scp && target.type == '1') {
        return true;
    }
    if (target.protocol != NativeProtocol::Gopher) {
        if (target.type != '9') {
            return false;
        }
        std::wstring name = DecodeText(target.selector);
        return PathMatchSpecW(name.c_str(), L"*.zip;*.rar;*.7z;*.tar;*.gz;*.tgz;*.bz2;*.xz;*.zst;*.cab;"
            L"*.iso;*.exe;*.msi;*.dll;*.sys;*.deb;*.rpm;*.jar;*.apk;*.doc;*.docx;*.xls;*.xlsx;*.ppt;*.pptx");
    }
    if (target.type == '9') {
        std::wstring selector = DecodeText(target.selector);
        return !PathMatchSpecW(selector.c_str(), L"*.bmp;*.gif;*.jpe;*.jpeg;*.jfif;*.jpg;*.png;*.webp");
    }
    return std::string_view("017gIph").find(target.type) == std::string_view::npos;
}

/// Reports whether the completed transfer represents a file on a remote server.
bool GopherClient::IsFtpFile() const {
    return transferResult == S_OK && ftpFile;
}

/// Returns the filename suffix for a successfully received image.
std::wstring GopherClient::ImageSuffix() const {
    if (transferResult == S_OK && mime.starts_with(L"image/")) {
        return DownloadExtension(mime);
    }
    return {};
}

/// Derives a suggested local filename from the remote address.
std::wstring GopherClient::FileName(const std::wstring& address, std::wstring& extension) {
    NativeAddress target;
    ParseAddress(address, target);
    std::wstring name = DecodeText(target.selector);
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
    if (extension.empty()) {
        switch (target.type) {
            case '0':
                extension = L".txt";
                break;
            case 'g':
                extension = L".gif";
                break;
            case 'p':
                extension = L".png";
                break;
            case 'h':
                extension = L".html";
                break;
            case 'P':
                extension = L".pdf";
                break;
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
        proxy.proxyProtocol = server[5] == L'5' ? ProxyProtocol::Socks5 : ProxyProtocol::Socks4;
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
        BOOL resolved = WinHttpGetProxyForUrl(session, url.c_str(), &options, &info);
        DWORD error = resolved ? ERROR_SUCCESS : GetLastError();
        WinHttpCloseHandle(session);
        if (resolved) {
            list = info.lpszProxy ? info.lpszProxy : L"";
            exceptions = info.lpszProxyBypass ? info.lpszProxyBypass : L"";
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

/// Waits for socket readiness while checking cancellation and the transfer deadline.
HRESULT NativeSocket::WaitSocket(SOCKET connection, bool write, const std::atomic_bool& canceled,
        bool pending) {
    ULONGLONG deadline = GetTickCount64() + TransferTimeout;
    while (!canceled) {
        WSAPOLLFD request = {};
        request.fd = connection;
        request.events = write ? POLLWRNORM : POLLRDNORM;
        int ready = WSAPoll(&request, 1, pending ? PageBatchInterval : 200);
        if (ready == SOCKET_ERROR) {
            return HRESULT_FROM_WIN32(WSAGetLastError());
        }
        if (ready) {
            return S_OK;
        }
        if (pending) {
            return S_FALSE;
        }
        if (GetTickCount64() >= deadline) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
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

/// Resolves the server address and reports connection progress to the owning tab.
HRESULT GopherClient::ConnectServer(const std::wstring& host, unsigned short port, SOCKET& connection) {
    if (progressWindow) {
        ReportProgress(TXT_LOOKING_UP_SERVER, host);
    }
    ADDRINFOW hints = {};
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    ADDRINFOW* addresses = nullptr;
    std::wstring service = std::to_wstring(port);
    int status = GetAddrInfoW(host.c_str(), service.c_str(), &hints, &addresses);
    if (status) {
        return HRESULT_FROM_WIN32(status);
    }
    std::unique_ptr<ADDRINFOW, decltype(&FreeAddrInfoW)> resolved(addresses, FreeAddrInfoW);
    HRESULT result = HRESULT_FROM_WIN32(WSAEHOSTUNREACH);
    for (ADDRINFOW* entry = resolved.get(); entry && !canceled; entry = entry->ai_next) {
        if (progressWindow) {
            wchar_t numeric[NI_MAXHOST] = {};
            status = GetNameInfoW(entry->ai_addr, static_cast<socklen_t>(entry->ai_addrlen),
                numeric, ARRAYSIZE(numeric), nullptr, 0, NI_NUMERICHOST);
            serverAddress = status == 0 ? numeric : host;
            ReportProgress(TXT_CONNECTING_TO_SERVER, serverAddress);
        }
        SOCKET candidate = socket(entry->ai_family, SOCK_STREAM, IPPROTO_TCP);
        if (candidate == INVALID_SOCKET) {
            result = HRESULT_FROM_WIN32(WSAGetLastError());
            continue;
        }
        u_long mode = 1;
        int error = 0;
        if (ioctlsocket(candidate, FIONBIO, &mode) == SOCKET_ERROR) {
            error = WSAGetLastError();
        } else if (connect(candidate, entry->ai_addr, static_cast<int>(entry->ai_addrlen)) == SOCKET_ERROR) {
            error = WSAGetLastError();
        }
        result = HRESULT_FROM_WIN32(error);
        if (error == WSAEWOULDBLOCK) {
            result = WaitSocket(candidate, true, canceled);
            if (SUCCEEDED(result)) {
                int length = sizeof(error);
                int read = getsockopt(candidate, SOL_SOCKET, SO_ERROR,
                    reinterpret_cast<char*>(&error), &length);
                result = HRESULT_FROM_WIN32(read == SOCKET_ERROR ? WSAGetLastError() : error);
            }
        }
        if (SUCCEEDED(result)) {
            connection = candidate;
            break;
        }
        closesocket(candidate);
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
            return HRESULT_FROM_WIN32(sent ? WSAGetLastError() : WSAECONNRESET);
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
            return HRESULT_FROM_WIN32(count ? WSAGetLastError() : WSAECONNRESET);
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
        if (selector.starts_with("https://") || selector.starts_with("http://")) {
            return Utf8(DecodeText(selector));
        }
        if (IsNativeAddress(DecodeText(selector))) {
            return Utf8(GopherClient::Normalize(DecodeText(selector)));
        }
        return {};
    }
    if (std::string_view("01245679+TgIphsd;:<PXM").find(type) == std::string_view::npos) {
        return {};
    }
    NativeAddress target;
    if (host.empty() || host == "+") {
        target.host = current.host;
        target.port = current.port;
    } else if (!ParseServer(DecodeText(host), target)) {
        return {};
    }
    if (!port.empty() && port != "+" && !ParsePort(DecodeText(port), target.port)) {
        return {};
    }
    return "gopher://" + Utf8(Authority(target)) + "/" + type + EncodeSelector(selector);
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
    if (link.empty()) {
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
        "inline-start:calc(24px / var(--gopher-scale,1))}a[class]::before{content:'';display:inline-block;"
        "zoom:calc(1 / var(--gopher-scale,1));width:16px;height:16px;margin-inline:-24px 8px;vertical-align:"
        "middle;background:var(--gopher-icon) no-repeat}@media print{body{--gopher-scale:1}a[class]::before{"
        "background:none;content:var(--gopher-icon);line-height:0}}";
    constexpr int indices[] = { FullFolderIconIndex, DocumentIconIndex, PdfIconIndex };
    for (int index : indices) {
        std::string image = MenuImage(index);
        if (!image.empty()) {
            style += "a.i" + std::to_string(index) + "::before{--gopher-icon:url(data:image/png;base64,"
                + image + ")}";
        }
    }
    style += "</style>";
    return style;
}

/// Applies the selected background color and optional centered text width.
std::wstring GopherClient::PageStyle() {
    const BrowserSettings& settings = GetBrowserSettings();
    COLORREF color = settings.gopherBackgroundColor;
    wchar_t text[8] = {};
    swprintf_s(text, L"#%02X%02X%02X", GetRValue(color), GetGValue(color), GetBValue(color));
    std::wstring style = L"body{background-color:";
    style += text;
    style += L"}";
    if (settings.wrapText) {
        style += L"body{max-width:" + std::to_wstring(settings.wrapWidth) +
            L"px;margin-inline:auto!important;padding-inline:8px}body,pre{overflow-wrap:normal!important;"
            L"word-break:normal;hyphens:none}pre{white-space:pre-wrap!important}";
    }
    return style;
}

/// Builds the document header with the server title and page styles.
std::string GopherClient::PageHeader(const NativeAddress& target) const {
    std::string title = Utf8(Authority(target));
    if (!target.selector.empty()) {
        title += " " + Utf8(DecodeText(target.selector));
    }
    std::string markup = "<!doctype html><meta charset=utf-8><title>" + Escape(title) +
        "</title><style>" + Utf8(TextStyle) + "body{margin:1em}pre{white-space:pre-wrap;overflow-wrap:"
        "anywhere}input,button{font:inherit}</style>";
    if (!mime.starts_with(L"image/")) {
        markup += "<style id=page-presentation>" + pageStyle + "</style>";
    }
    return markup;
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
static const wchar_t* FtpDocumentType(const std::wstring& name, std::string_view bytes) {
    const wchar_t* image = ImageMime(bytes);
    if (image) {
        return image;
    }
    if (bytes.starts_with("%PDF-")
            || PathMatchSpecW(name.c_str(), L"*.pdf") && bytes.substr(0, 1024).find("%PDF-") != bytes.npos) {
        return L"application/pdf";
    }
    if (PathMatchSpecW(name.c_str(), L"*.mp3")) {
        return L"audio/mpeg";
    }
    if (PathMatchSpecW(name.c_str(), L"*.ogg;*.oga;*.opus")) {
        return L"audio/ogg";
    }
    if (PathMatchSpecW(name.c_str(), L"*.wav")) {
        return L"audio/wav";
    }
    if (PathMatchSpecW(name.c_str(), L"*.flac")) {
        return L"audio/flac";
    }
    if (PathMatchSpecW(name.c_str(), L"*.m4a")) {
        return L"audio/mp4";
    }
    if (PathMatchSpecW(name.c_str(), L"*.mp4;*.m4v")) {
        return L"video/mp4";
    }
    if (PathMatchSpecW(name.c_str(), L"*.webm")) {
        return L"video/webm";
    }
    if (PathMatchSpecW(name.c_str(), L"*.ogv")) {
        return L"video/ogg";
    }
    bool utf16 = HasUtf16Bom(bytes);
    if (!utf16) {
        std::span<const BYTE> header(reinterpret_cast<const BYTE*>(bytes.data()), bytes.size());
        if (BinaryContent(bytes) || !DownloadExtension(L"", header).empty()) {
            return nullptr;
        }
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
    if (utf16 || bytes.empty()) {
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
    const wchar_t* type = FtpDocumentType(DecodeText(name), body);
    if (!type) {
        return S_FALSE;
    }
    mime = type;
    ftpFile = true;
    if (mime != L"text/html" && mime != L"application/xhtml+xml" && readerType.empty()) {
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
    bool plain = format == "text/plain";
    if (!plain
            && format != "text/html"
            && format != "application/xhtml+xml"
            && mime != L"text/html"
            && mime != L"application/xhtml+xml") {
        return S_OK;
    }
    if (!mime.starts_with(L"text/") && mime != L"application/xhtml+xml") {
        return S_OK;
    }
    convertHtml = !plain;
    decodeText = true;
    mime = plain ? L"text/plain" : L"text/html; charset=utf-8";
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

/// Buffers a small file in memory and switches to a stream for larger previews.
HRESULT GopherClient::WriteFtpData(const std::string& name, const char* data, DWORD size) {
    if (!ftpStream) {
        if (body.size() + size <= MaximumPageSize) {
            constexpr size_t headerSize = 8192;
            bool inspect = body.size() < headerSize && body.size() + size >= headerSize;
            HRESULT result = WriteData(nullptr, data, size);
            if (SUCCEEDED(result) && inspect && !FtpDocumentType(DecodeText(name), body)) {
                return S_FALSE;
            }
            return result;
        }
        HRESULT result = OpenFtpStream(name);
        if (result != S_OK) {
            return result;
        }
    }
    HRESULT result = WriteStreamData(ftpStream.Get(), data, size);
    if (SUCCEEDED(result)) {
        received += size;
    }
    return result;
}

/// Splits the menu into individual rows and appends their HTML representation.
static HRESULT AppendMenu(std::string& page, std::string_view rest, const NativeAddress& target) {
    while (!rest.empty()) {
        size_t end = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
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
    page += "<a class=i" + std::to_string(index) + " href=\"" + Escape(link) + "\">";
    page += Escape(Utf8(entry.label)) + "</a>\n";
}

/// Adds a valid child name to the common directory listing format.
HRESULT GopherClient::AddDirectoryEntry(std::string_view name, bool directory) {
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
    return WriteData(nullptr, line.data(), static_cast<DWORD>(line.size()));
}

/// Parses and sorts a remote directory listing before rendering its links.
HRESULT GopherClient::FormatDirectory(const NativeAddress& target, bool machine) {
    mime = L"text/html; charset=utf-8";
    std::string page = PageHeader(target) + menuStyle + "<pre id=gopher-menu>";
    std::string base = Utf8(AddressPrefix(target)) + Utf8(Authority(target)) + "/";
    base += EncodeSelector(target.selector);
    if (!base.ends_with('/')) {
        base += '/';
    }
    if (!target.selector.empty()) {
        size_t parent = base.rfind('/', base.size() - 2);
        page += "<a class=i" + std::to_string(FullFolderIconIndex) + " href=\"";
        page += Escape(base.substr(0, parent + 1)) + "\">..</a>\n";
    }
    std::vector<FtpDirectoryEntry> entries;
    std::string_view remaining(body);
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
    page += "</pre>";
    body.swap(page);
    return S_OK;
}

/// Builds the response for a Gopher image, text file or menu.
HRESULT GopherClient::FormatPage(const NativeAddress& target) {
    const wchar_t* image = ImageMime(body);
    if (image) {
        mime = image;
        return S_OK;
    }
    if (target.type == 'I' || target.type == 'g' || target.type == 'p' || target.type == '9') {
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }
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
    HRESULT result = AppendMenu(page, body, target);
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
    if (file) {
        DWORD written = 0;
        if (!WriteFile(file, data, size, &written, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        if (written != size) {
            return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        }
    } else {
        if (received.load() + size > static_cast<INT64>(MaximumPageSize)) {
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

/// Waits for room in the document update queue and stops on timeout or cancellation.
HRESULT GopherClient::QueuePart(std::string opening, std::wstring script) {
    std::unique_lock<std::mutex> guard(progressLock);
    while (!canceled && parts.size() >= MaximumPendingParts) {
        std::cv_status status = partConsumed.wait_for(guard, std::chrono::milliseconds(TransferTimeout));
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
    if (!streaming) {
        const wchar_t* image = ImageMime(body);
        if (image) {
            mime = image;
        } else if (target.type == 'I' || target.type == 'g' || target.type == 'p' || target.type == '9') {
            return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
        }
    }
    bool menu = mime.empty() && (target.type == '1' || target.type == '7');
    size_t length = body.size();
    if (!final && mime.empty()) {
        if (menu) {
            size_t end = body.rfind('\n');
            if (end == std::string::npos) {
                return S_OK;
            }
            length = end + 1;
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
            opening += Utf8(mime) + "\"><style>html,body{height:100%}body{display:flex;margin:0;"
                "background:#0E0E0E}img{margin:auto;max-width:100%;max-height:100%;background:hsl(0 0% 25%);"
                "user-select:none}img.ready{background:hsl(0 0% 90%)}</style><body><img id=gopher-content>";
        } else if (menu) {
            opening += "menu\">";
        } else if (target.type == '0') {
            opening += "text\"><body><pre id=gopher-content></pre>";
        } else {
            opening += "html\"><body>";
        }
    }
    if (menu) {
        HRESULT result = AppendMenu(data, input, target);
        if (FAILED(result)) {
            return result;
        }
        if (!streaming) {
            opening += menuStyle + "<body><pre id=gopher-menu></pre>";
        }
        formattedSize += data.size();
        if (formattedSize > MaximumPageSize) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        input = data;
    } else if (mime.empty()) {
        data = Utf8(DecodeText(input));
        input = data;
    }
    const BYTE* bytes = reinterpret_cast<const BYTE*>(input.data());
    std::string encoded = Base64(bytes, static_cast<DWORD>(input.size()));
    if (encoded.empty() && !input.empty()) {
        return E_FAIL;
    }
    std::wstring script = AppendPagePart;
    script += L"('" + documentKey + L"','";
    script.append(encoded.begin(), encoded.end());
    script += final ? L"',true)" : L"',false)";
    HRESULT queued = QueuePart(std::move(opening), std::move(script));
    if (FAILED(queued)) {
        return queued;
    }
    body.erase(0, length);
    streaming = true;
    return S_OK;
}

/// Receives Gopher data and publishes incremental updates when streaming is enabled.
HRESULT GopherClient::Receive(SOCKET connection, HANDLE file, const NativeAddress& target) {
    std::vector<char> buffer(65536);
    bool text = target.type == '1' || target.type == '0' || target.type == '7';
    bool first = true;
    bool lineStart = true;
    ULONGLONG updated = GetTickCount64();
    size_t pending = 0;
    int buffered = 0;
    while (!canceled) {
        if (pending && (pending >= PageBatchSize || GetTickCount64() - updated >= PageBatchInterval)) {
            HRESULT published = Publish(target, false);
            if (FAILED(published)) {
                return published;
            }
            pending = 0;
            updated = GetTickCount64();
        }
        HRESULT result = WaitSocket(connection, false, canceled, pending != 0);
        if (result == S_FALSE) {
            continue;
        }
        if (FAILED(result)) {
            return result;
        }
        int capacity = static_cast<int>(buffer.size()) - buffered;
        int count = recv(connection, buffer.data() + buffered, capacity, 0);
        if (count == SOCKET_ERROR) {
            return HRESULT_FROM_WIN32(WSAGetLastError());
        }
        if (progressWindow && first && !buffered && count > 0) {
            if (proxy.proxyMode == ProxyMode::Direct) {
                ReportProgress(TXT_DOWNLOADING_FROM_SERVER, serverAddress);
            } else {
                ReportProgress(TXT_DOWNLOADING_PAGE);
            }
        }
        bool finished = !count;
        count += buffered;
        buffered = 0;
        if (first && count) {
            std::string_view sample(buffer.data(), count);
            if ((text || !file)
                    && !finished
                    && count < 16
                    && !sample.ends_with(".\r\n")
                    && !sample.ends_with(".\n")) {
                buffered = count;
                continue;
            }
            first = false;
            if (ImageMime(sample)) {
                text = false;
            } else if (BinaryContent(sample)) {
                if (!file) {
                    return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
                }
                text = false;
            }
        }
        int length = count;
        if (text) {
            length = DecodeLines(buffer.data(), count, lineStart, buffered, finished);
        }
        if (length) {
            result = WriteData(file, buffer.data(), length);
        }
        if (FAILED(result)) {
            return result;
        }
        if (finished) {
            if (streaming) {
                return Publish(target, true);
            }
            return S_OK;
        }
        if (!file && !documentKey.empty()) {
            pending += length;
        }
        if (buffered) {
            memmove(buffer.data(), buffer.data() + count - buffered, buffered);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Connects to the target directly or through the configured proxy tunnel.
HRESULT GopherClient::OpenConnection(const NativeAddress& target, SOCKET& connection) {
    NativeAddress server = target;
    if (proxy.proxyMode == ProxyMode::Manual) {
        server.host = proxy.proxyHost;
        if (server.host.starts_with(L'[') && server.host.ends_with(L']')) {
            server.host = server.host.substr(1, server.host.size() - 2);
        }
        server.port = static_cast<unsigned short>(proxy.proxyPort);
    }
    HRESULT result = ConnectServer(server.host, server.port, connection);
    if (SUCCEEDED(result) && proxy.proxyMode == ProxyMode::Manual) {
        result = OpenTunnel(connection, proxy.proxyProtocol, target, canceled);
    }
    return result;
}

/// Retains authenticated credentials for the matching server session.
void GopherClient::RememberFtpLogin() {
    ftpAuthenticated = true;
    if (ftpSession && ftpLogin) {
        ftpSession->credentials.store(ftpLogin);
    }
}

/// Runs the transfer in the background and returns to the UI thread for login prompts.
winrt::Windows::Foundation::IAsyncOperation<int32_t> GopherClient::FetchAsync(HANDLE file,
        std::wstring directory) {
    winrt::apartment_context ui;
    downloadDirectory = std::move(directory);
    if (ftpSession) {
        serverKey = ftpSession->serverKey;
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
            while (!canceled && IsWindow(loginOwner) && !IsWindowEnabled(loginOwner)) {
                co_await winrt::resume_after(std::chrono::milliseconds(100));
                co_await ui;
            }
        }
        if (canceled || !IsWindow(loginOwner)) {
            break;
        }
        std::wstring_view server = ftpSession->server;
        bool gemini = server.starts_with(GeminiPrefix);
        if (gemini || server.starts_with(SftpPrefix) || server.starts_with(ScpPrefix)) {
            if (serverKey.empty() || !ftpSession->serverKey.empty() && ftpSession->serverKey != serverKey) {
                co_return TRUST_E_SUBJECT_NOT_TRUSTED;
            }
            if (ftpSession->serverKey.empty()) {
                std::wstring prompt = T(TXT_SFTP_TRUST_KEY);
                prompt += L"\n\n" + ftpSession->server + L"\nSHA256:" + serverKey;
                UINT flags = MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2;
                if (MessageBoxW(loginOwner, prompt.c_str(), PRODUCT_NAME, flags) != IDYES || canceled) {
                    break;
                }
                ftpSession->serverKey = serverKey;
            }
            if (gemini) {
                continue;
            }
        }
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
        if (!form.Show(loginOwner, ftpSession->server, *input)) {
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
    if (target.protocol == NativeProtocol::Scp && target.type == '1' && downloadDirectory.empty()) {
        return E_INVALIDARG;
    }
    if (target.type == '7' && target.query.empty()) {
        if (file) {
            return E_INVALIDARG;
        }
        mime = L"text/html; charset=utf-8";
        std::string submit = Utf8(T(TXT_GOPHER_SUBMIT));
        body = PageHeader(target) + "<form method=get><input name=q autofocus required>"
            " <button type=submit>" + Escape(submit) + "</button></form>";
        return S_OK;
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
        } else if (SUCCEEDED(result)
                && (target.protocol == NativeProtocol::Ftp || target.protocol == NativeProtocol::Ftps)) {
            ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
            FtpClient ftp(*this, connection);
            result = ftp.Fetch(target, file);
        } else if (SUCCEEDED(result) && target.protocol == NativeProtocol::Gopher) {
            std::string request = target.selector;
            if (target.type == '7') {
                request += '\t';
                request += target.query;
            }
            request += "\r\n";
            result = SendAll(connection, request, canceled);
            if (SUCCEEDED(result)) {
                ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
                result = Receive(connection, file, target);
            }
        }
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        result = E_OUTOFMEMORY;
    }
    if (connection != INVALID_SOCKET) {
        closesocket(connection);
    }
    WSACleanup();
    if (SUCCEEDED(result) && target.protocol == NativeProtocol::Gopher && !file && !streaming) {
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

/// Stops the transfer and wakes readers waiting for queued document updates.
void GopherClient::Cancel() {
    std::lock_guard<std::mutex> guard(progressLock);
    canceled = true;
    ResumeLogin();
    partConsumed.notify_one();
}

/// Returns E_PENDING during delivery, S_OK for a page, S_FALSE for a download, or the transfer error.
HRESULT GopherClient::PageResult() const {
    return pageResult;
}

/// Returns the number of bytes received by the transfer so far.
INT64 GopherClient::Received() const {
    return received.load();
}

/// Builds the WebView resource response from the completed native request.
HRESULT GopherClient::Respond(HRESULT result, const std::string& content, const std::wstring& contentType) {
    if (result != S_OK) {
        if (address.starts_with(GopherPrefix)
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
    std::wstring headers = L"Content-Type: " + contentType + L"\r\nCache-Control: no-store\r\n"
        L"X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
        L"Content-Security-Policy: default-src 'none'; script-src 'none'; "
        L"style-src 'unsafe-inline'; img-src data:";
    if (pageResult == E_PENDING) {
        headers += L" blob:";
    }
    if (contentType.starts_with(L"audio/") || contentType.starts_with(L"video/")) {
        headers += L"; media-src 'self'";
    }
    headers += L"; base-uri 'none'; form-action 'self'; frame-ancestors 'none'";
    if (!address.starts_with(GopherPrefix)) {
        headers += L"\r\nContent-Disposition: inline";
    }
    ComPtr<IStream> stream = ftpStream;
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
    if (!canceled && SUCCEEDED(result) && (pageResult == S_OK || pageResult == E_PENDING)) {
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
    std::lock_guard<std::mutex> guard(progressLock);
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
        if (FAILED(result) || !value || wcscmp(value, L"true") != 0) {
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
    if (FAILED(transferResult) && transferResult != E_PENDING) {
        pageResult = transferResult;
        if (pageResult == HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE)) {
            pageResult = S_FALSE;
        }
        return;
    }
    std::wstring script = NextPart();
    if (script.empty()) {
        pageResult = transferResult;
        return;
    }
    sending = true;
    HRESULT result = browser->ExecuteScript(script.c_str(), callback.Get());
    if (FAILED(result)) {
        sending = false;
        pageResult = result;
    }
}

/// Returns the retained source snapshot for the current native document.
std::shared_ptr<const std::string> GopherClient::PageSource() const {
    return pageSource;
}

/// Queues the text conversion of a native document or an HTML message.
HRESULT GopherClient::PrepareTextPage(const std::shared_ptr<GopherClient>& client) {
    NativeAddress target;
    if (!ParseAddress(address, target)) {
        return E_INVALIDARG;
    }
    if (!IsMailbox(target.protocol) && target.protocol != NativeProtocol::Nntp) {
        pageSource = std::make_shared<const std::string>(std::move(body));
        body = PageHeader(target) + "<body><template id=reader-body>" + Escape(*pageSource) + "</template>";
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
    script += L"\n;!document.querySelector('template#reader-body')";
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
        if (result == S_OK && !client->streaming) {
            bool binary = client->mime.starts_with(L"image/") && client->mime != L"image/svg+xml"
                || client->mime.starts_with(L"audio/")
                || client->mime.starts_with(L"video/")
                || client->mime == L"application/pdf";
            if (client->decodeText && !client->ftpStream) {
                client->body = MimeMessage::DecodeTextPart(client->body, client->readerType);
                if (!client->convertHtml) {
                    client->mime = L"text/plain; charset=utf-8";
                }
            }
            if (source) {
                if (binary) {
                    result = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
                }
                client->mime = L"text/plain; charset=utf-8";
            } else if (client->convertHtml) {
                result = client->PrepareTextPage(client);
            } else if (!binary && !client->ftpStream) {
                client->pageSource = std::make_shared<const std::string>(std::move(client->body));
            }
        }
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
        if (client->streaming && SUCCEEDED(result) && !client->canceled) {
            client->StartDocument();
        } else {
            const std::string& content = client->pageSource ? *client->pageSource : client->body;
            client->CompleteResponse(result, content, client->mime);
        }
    } else if (!client->canceled) {
        PostMessageW(client->progressWindow, GopherContentMessage, 0, 0);
    }
    std::string().swap(client->body);
}

/// Connects a deferred WebView request to a native transfer or a saved source snapshot.
HRESULT GopherClient::Show(const std::shared_ptr<GopherClient>& client, ICoreWebView2Environment* environment,
        ICoreWebView2WebResourceRequestedEventArgs* arguments, HWND owner, bool source,
        std::shared_ptr<const std::string> snapshot) {
    static const std::string style = MenuStyle();
    client->menuStyle = style;
    client->pageStyle = Utf8(PageStyle());
    client->progressWindow = owner;
    if (!source && client->address.starts_with(GopherPrefix) && GetBrowserSettings().progressiveGopher) {
        std::weak_ptr<GopherClient> current = client;
        client->callback = Microsoft::WRL::Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            std::bind_front(&GopherClient::ScriptCompleted, current));
        if (client->callback) {
            client->documentKey = L"gopher-part-" + std::to_wstring(++nextDocument);
        }
    }
    HRESULT result = arguments->GetDeferral(&client->deferral);
    if (SUCCEEDED(result)) {
        client->arguments = arguments;
        client->environment = environment;
        if (source && snapshot) {
            client->CompleteResponse(S_OK, *snapshot, L"text/plain; charset=utf-8");
        } else {
            LoadPage(client, source);
        }
    }
    return result;
}
