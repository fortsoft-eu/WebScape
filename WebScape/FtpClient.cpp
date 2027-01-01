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
#include "FtpClient.h"
#include "BrowserDialogs.h"
#include "DownloadFormat.h"
#include "DownloadsForm.h"
#include "Localization.h"
#include "SystemDialogTemplate.h"
#include APPLICATION_HEADER
#include "resource.h"
#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <thread>
#include <wincrypt.h>

static constexpr char SshHostKeyMethods[] = "ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521,"
    "rsa-sha2-512,rsa-sha2-256";
static constexpr size_t MaximumReplySize = 65536;
static constexpr UINT LoginMetricsMessage = WM_APP + 25;

/// Unprotects a temporary copy of the session password for authentication.
HRESULT FtpCredentials::ReadPassword(std::vector<char>& buffer) const {
    buffer = protectedPassword;
    DWORD size = static_cast<DWORD>(buffer.size());
    if (!CryptUnprotectMemory(buffer.data(), size, CRYPTPROTECTMEMORY_SAME_PROCESS)) {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        SecureZeroMemory(buffer.data(), size);
        return result;
    }
    if (strnlen_s(buffer.data(), size) == size || strpbrk(buffer.data(), "\r\n")) {
        SecureZeroMemory(buffer.data(), size);
        return E_INVALIDARG;
    }
    return S_OK;
}

/// Converts a temporary UTF-8 password to UTF-16 and clears the intermediate buffer.
HRESULT FtpCredentials::ReadPassword(std::vector<wchar_t>& buffer) const {
    buffer.resize(protectedPassword.size());
    std::vector<char> password;
    HRESULT result = ReadPassword(password);
    if (FAILED(result)) {
        return result;
    }
    int size = static_cast<int>(buffer.size());
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, password.data(), -1, buffer.data(), size)) {
        result = HRESULT_FROM_WIN32(GetLastError());
        SecureZeroMemory(buffer.data(), buffer.size() * sizeof(wchar_t));
    }
    SecureZeroMemory(password.data(), password.size());
    return result;
}

/// Connects the control and data channels to the transfer's cancellation state.
FtpClient::FtpClient(GopherClient& transfer, SOCKET control)
    : transfer(transfer),
    control(control),
    controlChannel(this->control, transfer.canceled),
    dataChannel(data, transfer.canceled) {}

/// Closes the remaining data connection when the FTP client is released.
FtpClient::~FtpClient() {
    CloseData();
}

/// Resets the data channel before closing its socket.
void FtpClient::CloseData() {
    if (data != INVALID_SOCKET) {
        dataChannel.Reset();
        closesocket(data);
        data = INVALID_SOCKET;
    }
}

/// Maps the current FTP reply to an error while preserving an earlier transport failure.
HRESULT FtpClient::ResponseError(HRESULT result) const {
    if (FAILED(result)) {
        return result;
    }
    switch (code) {
        case 421:
            transfer.serverStatus = transfer.address.starts_with(FtpsPrefix) ? L"FTPS 421 — " : L"FTP 421 — ";
            transfer.serverStatus += T(TXT_THE_SERVER_IS_UNAVAILABLE);
            return HRESULT_FROM_WIN32(ERROR_CONNECTION_ABORTED);
        case 425:
        case 426:
            return HRESULT_FROM_WIN32(ERROR_CONNECTION_ABORTED);
        case 430:
        case 530:
        case 532:
            return E_ACCESSDENIED;
        case 450:
        case 550:
            return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        case 500:
        case 501:
        case 502:
        case 504:
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        default:
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
}

/// A multiline response ends only at the original three-digit code followed by a space.
HRESULT FtpClient::ReadResponse() {
    code = 0;
    std::string terminator;
    size_t bytes = 0;
    ULONGLONG start = GetTickCount64();
    while (!transfer.canceled) {
        if (GetTickCount64() - start >= NetworkTimeout) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
        }
        size_t end = buffered.find('\n');
        if (end == std::string::npos) {
            if (bytes + buffered.size() >= MaximumReplySize) {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            size_t offset = buffered.size();
            buffered.resize(offset + MaximumReplySize);
            int count = 0;
            HRESULT result = controlChannel.Receive(buffered.data() + offset, MaximumReplySize, count);
            if (FAILED(result)) {
                buffered.resize(offset);
                return result;
            }
            buffered.resize(offset + count);
            if (!count) {
                return HRESULT_FROM_WIN32(WSAECONNRESET);
            }
            continue;
        }
        bytes += end + 1;
        if (bytes > MaximumReplySize) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        response.assign(buffered, 0, end);
        buffered.erase(0, end + 1);
        if (response.ends_with('\r')) {
            response.pop_back();
        }
        if (response.find('\0') != response.npos || response.find('\r') != response.npos) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        if (!terminator.empty()) {
            if (response.starts_with(terminator)) {
                return S_OK;
            }
            continue;
        }
        if (response.size() < 3 || response.find_first_not_of("0123456789") < 3) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        std::from_chars(response.data(), response.data() + 3, code);
        if (response.size() == 3 || response[3] == ' ') {
            return S_OK;
        }
        if (response[3] != '-') {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        terminator = response.substr(0, 3) + " ";
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Sends a single validated FTP command and reads its complete reply.
HRESULT FtpClient::Command(const std::string& command) {
    if (command.find_first_of("\r\n") != std::string::npos || command.find('\0') != std::string::npos) {
        return E_INVALIDARG;
    }
    std::string request;
    for (char byte : command) {
        if (static_cast<unsigned char>(byte) == 0xFF) {
            request += byte;
        }
        request += byte;
    }
    request += "\r\n";
    HRESULT result = controlChannel.Send(request);
    if (FAILED(result)) {
        return result;
    }
    return ReadResponse();
}

/// Sends the anonymous or session password and clears temporary credential data.
HRESULT FtpClient::SendPassword() {
    if (!transfer.ftpLogin) {
        return Command("PASS anonymous@");
    }
    const std::vector<char>& password = transfer.ftpLogin->protectedPassword;
    DWORD size = static_cast<DWORD>(password.size());
    std::vector<char> request(password.size() + 7);
    memcpy(request.data(), password.data(), size);
    if (!CryptUnprotectMemory(request.data(), size, CRYPTPROTECTMEMORY_SAME_PROCESS)) {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        SecureZeroMemory(request.data(), request.size());
        return result;
    }
    size_t length = strnlen_s(request.data(), size);
    if (length == size || strpbrk(request.data(), "\r\n")) {
        SecureZeroMemory(request.data(), request.size());
        return E_INVALIDARG;
    }
    memmove(request.data() + 5, request.data(), length);
    memcpy(request.data(), "PASS ", 5);
    memcpy(request.data() + length + 5, "\r\n", 2);
    std::string_view command(request.data(), length + 7);
    HRESULT result = controlChannel.Send(command);
    SecureZeroMemory(request.data(), request.size());
    if (FAILED(result)) {
        return result;
    }
    return ReadResponse();
}

/// Negotiates the requested transport and signs in with anonymous or supplied credentials.
HRESULT FtpClient::Login(const NativeAddress& target) {
    bool tls = target.protocol == NativeProtocol::Ftps;
    HRESULT result = S_OK;
    if (tls && target.port == ImplicitFtpsPort) {
        result = controlChannel.Secure(target.host);
        if (FAILED(result)) {
            return result;
        }
    }
    result = ReadResponse();
    if (SUCCEEDED(result) && code == 120) {
        result = ReadResponse();
    }
    if (FAILED(result) || code != 220) {
        return ResponseError(result);
    }
    if (tls && target.port != ImplicitFtpsPort) {
        result = Command("AUTH TLS");
        if (FAILED(result) || code != 234) {
            return ResponseError(result);
        }
        if (!buffered.empty()) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        result = controlChannel.Secure(target.host);
        if (FAILED(result)) {
            return result;
        }
    }
    if (tls && !transfer.ftpLogin) {
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    std::string user = transfer.ftpLogin ? winrt::to_string(transfer.ftpLogin->userName) : "anonymous";
    result = Command("USER " + user);
    if (SUCCEEDED(result) && code == 331) {
        result = SendPassword();
    }
    if (SUCCEEDED(result) && (code == 430 || code == 530 || code == 550)) {
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    if (FAILED(result) || code != 230) {
        return ResponseError(result);
    }
    transfer.RememberFtpLogin();
    if (tls) {
        result = Command("PBSZ 0");
        if (FAILED(result) || code != 200) {
            return ResponseError(result);
        }
        result = Command("PROT P");
        if (FAILED(result) || code != 200) {
            return ResponseError(result);
        }
    }
    result = Command(target.netAscii ? "TYPE A" : "TYPE I");
    if (FAILED(result) || code != 200) {
        return ResponseError(result);
    }
    return S_OK;
}

/// Changes the remote working directory one path component at a time.
HRESULT FtpClient::ChangeDirectory(std::string_view path) {
    while (!path.empty()) {
        size_t end = path.find('/');
        std::string folder(path.substr(0, end));
        if (folder.empty()) {
            folder = "/";
        }
        HRESULT result = Command("CWD " + folder);
        if (FAILED(result) || code != 250) {
            return ResponseError(result);
        }
        path.remove_prefix(end == std::string_view::npos ? path.size() : end + 1);
    }
    return S_OK;
}

/// Extracts the data port from a passive mode reply.
static unsigned short PassivePort(std::string_view response, bool extended) {
    size_t start = response.find('(');
    if (start == std::string_view::npos) {
        return 0;
    }
    response.remove_prefix(start + 1);
    size_t end = response.find(')');
    if (end == std::string_view::npos) {
        return 0;
    }
    response = response.substr(0, end);
    if (extended) {
        if (response.size() < 5
                || response[1] != response.front()
                || response[2] != response.front()
                || response.back() != response.front()) {
            return 0;
        }
        const char* last = response.data() + response.size() - 1;
        unsigned short port = 0;
        std::from_chars_result parsed = std::from_chars(response.data() + 3, last, port);
        if (parsed.ec != std::errc() || parsed.ptr != last) {
            return 0;
        }
        return port;
    }
    unsigned char numbers[6] = {};
    const char* next = response.data();
    const char* last = next + response.size();
    for (unsigned char& number : numbers) {
        if (next != response.data()) {
            if (next == last || *next != ',') {
                return 0;
            }
            ++next;
        }
        std::from_chars_result parsed = std::from_chars(next, last, number);
        if (parsed.ec != std::errc()) {
            return 0;
        }
        next = parsed.ptr;
    }
    if (next != last) {
        return 0;
    }
    return static_cast<unsigned short>(numbers[4] * 256 + numbers[5]);
}

/// The data connection uses the control peer, never a host supplied in a PASV response.
HRESULT FtpClient::OpenData(const NativeAddress& target) {
    NativeAddress endpoint;
    endpoint.protocol = target.protocol;
    if (transfer.proxy.proxyMode == ProxyMode::Direct) {
        SOCKADDR_STORAGE peer = {};
        int length = sizeof(peer);
        if (getpeername(control, reinterpret_cast<sockaddr*>(&peer), &length) == SOCKET_ERROR) {
            return HRESULT_FROM_WIN32(WSAGetLastError());
        }
        wchar_t host[NI_MAXHOST] = {};
        int status = GetNameInfoW(reinterpret_cast<sockaddr*>(&peer), length, host, ARRAYSIZE(host),
            nullptr, 0, NI_NUMERICHOST);
        if (status) {
            return HRESULT_FROM_WIN32(status);
        }
        endpoint.host = host;
    } else {
        endpoint.host = target.host;
    }
    HRESULT result = Command("EPSV");
    bool extended = code == 229;
    if (SUCCEEDED(result) && code >= 400 && endpoint.host.find(L':') == std::wstring::npos) {
        result = Command("PASV");
    }
    if (FAILED(result) || !extended && code != 227) {
        return ResponseError(result);
    }
    endpoint.port = PassivePort(response, extended);
    if (endpoint.port < 1024) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    return transfer.OpenConnection(endpoint, data);
}

/// Opens the passive data channel and starts the requested transfer.
HRESULT FtpClient::StartTransfer(const NativeAddress& target, const std::string& command) {
    HRESULT result = OpenData(target);
    if (FAILED(result)) {
        return result;
    }
    result = Command(command);
    if (FAILED(result) || code != 125 && code != 150) {
        CloseData();
        return ResponseError(result);
    }
    if (target.protocol == NativeProtocol::Ftps) {
        return dataChannel.Secure(target.host, &controlChannel);
    }
    return S_OK;
}

/// Reads the data connection and checks the final reply on the control connection.
HRESULT FtpClient::ReceiveData(const NativeAddress& target, HANDLE file, const std::string* preview,
        bool machine) {
    if (transfer.proxy.proxyMode == ProxyMode::Direct) {
        transfer.ReportProgress(TXT_DOWNLOADING_FROM_SERVER, transfer.serverAddress);
    } else {
        transfer.ReportProgress(TXT_DOWNLOADING_PAGE);
    }
    std::vector<char> buffer(65536);
    while (!transfer.canceled) {
        int count = 0;
        HRESULT result = dataChannel.Receive(buffer.data(), static_cast<int>(buffer.size()), count);
        if (FAILED(result)) {
            return result;
        }
        if (!count) {
            CloseData();
            result = ReadResponse();
            if (FAILED(result) || code != 226 && code != 250) {
                return ResponseError(result);
            }
            return S_OK;
        }
        if (preview) {
            result = transfer.WriteFtpData(*preview, buffer.data(), count);
        } else if (file) {
            result = transfer.WriteData(file, buffer.data(), count);
        } else {
            transfer.AppendSource(std::string_view(buffer.data(), count));
            result = transfer.WriteDirectory(target, machine, buffer.data(), count);
        }
        if (result != S_OK) {
            return result;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Requests a remote file for preview or download.
HRESULT FtpClient::FetchFile(const NativeAddress& target, const std::string& name, HANDLE file) {
    if (name.empty()) {
        return E_INVALIDARG;
    }
    HRESULT result = StartTransfer(target, "RETR " + name);
    if (FAILED(result)) {
        return result;
    }
    if (file) {
        return ReceiveData(target, file);
    }
    result = ReceiveData(target, nullptr, &name);
    if (result != S_OK || transfer.ftpStream) {
        return result;
    }
    return transfer.DescribeFtpFile(name);
}

/// Logs in and selects a directory listing or a file transfer for the requested path.
HRESULT FtpClient::Fetch(const NativeAddress& target, HANDLE file) {
    HRESULT result = Login(target);
    if (FAILED(result)) {
        return result;
    }
    std::string_view path(target.selector);
    size_t start = path.rfind('/') + 1;
    result = ChangeDirectory(path.substr(0, start));
    if (FAILED(result)) {
        return result;
    }
    std::string name(path.substr(start));
    if (file || target.type == '9') {
        return FetchFile(target, name, file);
    }
    if (!name.empty()) {
        result = ChangeDirectory(name);
        if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && code == 550) {
            return FetchFile(target, name, nullptr);
        }
        if (FAILED(result)) {
            return result;
        }
    }
    bool machine = true;
    result = StartTransfer(target, "MLSD");
    if (result == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)
            || result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
        machine = false;
        result = Command("TYPE A");
        if (FAILED(result) || code != 200) {
            return ResponseError(result);
        }
        result = StartTransfer(target, "LIST");
    }
    if (SUCCEEDED(result)) {
        result = ReceiveData(target, nullptr, nullptr, machine);
    }
    if (SUCCEEDED(result)) {
        result = transfer.FormatDirectory(target, machine);
    }
    return result;
}

/// Compares FTP listing fields without regard to character case.
static bool Matches(std::string_view field, std::string_view value) {
    return field.size() == value.size() && _strnicmp(field.data(), value.data(), value.size()) == 0;
}

/// Extracts the entry name and type from a machine-readable directory listing.
static std::string_view MachineEntry(std::string_view line, FtpEntryType& type) {
    size_t separator = line.find(' ');
    if (separator == std::string_view::npos) {
        return {};
    }
    std::string_view facts = line.substr(0, separator);
    while (!facts.empty()) {
        size_t end = facts.find(';');
        if (end == std::string_view::npos) {
            break;
        }
        std::string_view field = facts.substr(0, end);
        if (Matches(field, "type=cdir") || Matches(field, "type=pdir")) {
            return {};
        }
        if (Matches(field, "type=dir")) {
            type = FtpEntryType::Directory;
        } else if (Matches(field, "type=file")) {
            type = FtpEntryType::File;
        }
        facts.remove_prefix(end + 1);
    }
    return line.substr(separator + 1);
}

/// Consumes one whitespace-delimited field from the directory listing.
static std::string_view NextField(std::string_view& line) {
    size_t end = line.find_first_of(" \t");
    std::string_view field = line.substr(0, end);
    size_t next = line.find_first_not_of(" \t", end);
    line.remove_prefix(next == std::string_view::npos ? line.size() : next);
    return field;
}

/// Parses the entry name and type from the selected FTP listing format.
std::string_view FtpClient::EntryName(std::string_view line, bool machine, FtpEntryType& type) {
    type = FtpEntryType::Unknown;
    if (machine) {
        return MachineEntry(line, type);
    }
    std::string_view first = NextField(line);
    if (first.size() >= 10 && (first[0] == 'd' || first[0] == '-' || first[0] == 'l')) {
        if (first[0] == 'd') {
            type = FtpEntryType::Directory;
        } else if (first[0] == '-') {
            type = FtpEntryType::File;
        }
        for (int field = 0; field < 7; ++field) {
            NextField(line);
        }
        if (first[0] == 'l') {
            line = line.substr(0, line.rfind(" -> "));
        }
        return line;
    }
    if (first.size() >= 8 && (first[2] == '-' || first[2] == '/')) {
        NextField(line);
        std::string_view size = NextField(line);
        if (Matches(size, "<DIR>")) {
            type = FtpEntryType::Directory;
            return line;
        }
        if (!size.empty() && size.find_first_not_of("0123456789") == std::string_view::npos) {
            type = FtpEntryType::File;
            return line;
        }
    }
    return {};
}

/// Attaches the SSH client to the current SFTP or SCP transfer.
SshClient::SshClient(GopherClient& transfer) : transfer(transfer) {}

/// Releases the SCP channel or SFTP handles before closing the SSH session.
SshClient::~SshClient() {
    if (session) {
        libssh2_session_set_timeout(session, 1000);
        if (channel) {
            libssh2_channel_free(channel);
        }
        if (handle) {
            libssh2_sftp_close_handle(handle);
        }
        if (sftp) {
            libssh2_sftp_shutdown(sftp);
        }
        libssh2_session_disconnect(session, "");
        libssh2_session_free(session);
    }
    transfer.SetSshConnection(INVALID_SOCKET);
}

/// Initializes the SSH library and schedules cleanup when the process exits.
static int InitializeSsh() {
    int result = libssh2_init(0);
    if (!result) {
        std::atexit(libssh2_exit);
    }
    return result;
}

/// Translates the current SSH transfer failure into a browser error.
HRESULT SshClient::TransferError() const {
    int error = libssh2_session_last_errno(session);
    if (error == LIBSSH2_ERROR_TIMEOUT || error == LIBSSH2_ERROR_SOCKET_TIMEOUT) {
        return HRESULT_FROM_WIN32(WSAETIMEDOUT);
    }
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (error == LIBSSH2_ERROR_METHOD_NONE
            || error == LIBSSH2_ERROR_METHOD_NOT_SUPPORTED
            || error == LIBSSH2_ERROR_CHANNEL_REQUEST_DENIED) {
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    if (error == LIBSSH2_ERROR_SOCKET_RECV
            || error == LIBSSH2_ERROR_SOCKET_SEND
            || error == LIBSSH2_ERROR_SOCKET_DISCONNECT) {
        return HRESULT_FROM_WIN32(ERROR_CONNECTION_ABORTED);
    }
    if (error == LIBSSH2_ERROR_SFTP_PROTOCOL && sftp) {
        switch (libssh2_sftp_last_error(sftp)) {
            case LIBSSH2_FX_NO_SUCH_FILE:
            case LIBSSH2_FX_NO_SUCH_PATH:
                return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
            case LIBSSH2_FX_PERMISSION_DENIED:
                return E_ACCESSDENIED;
            case LIBSSH2_FX_OP_UNSUPPORTED:
                return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
            case LIBSSH2_FX_CONNECTION_LOST:
                return HRESULT_FROM_WIN32(ERROR_CONNECTION_ABORTED);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
}

/// Records the SSH host key fingerprint on first contact and rejects a changed key.
HRESULT SshClient::VerifyServer() {
    const char* hash = libssh2_hostkey_hash(session, LIBSSH2_HOSTKEY_HASH_SHA256);
    if (!hash) {
        return TRUST_E_SUBJECT_NOT_TRUSTED;
    }
    wchar_t encoded[48] = {};
    DWORD length = ARRAYSIZE(encoded);
    DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    BOOL converted = CryptBinaryToStringW(reinterpret_cast<const BYTE*>(hash), 32, flags, encoded, &length);
    if (!converted) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    std::wstring fingerprint(encoded, length);
    while (fingerprint.ends_with(L'=')) {
        fingerprint.pop_back();
    }
    if (transfer.serverKey.empty()) {
        transfer.serverKey = fingerprint;
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    if (transfer.serverKey != fingerprint) {
        return TRUST_E_SUBJECT_NOT_TRUSTED;
    }
    return S_OK;
}

/// Authenticates the SSH session using the credentials supplied for this server.
HRESULT SshClient::Authenticate() {
    if (!transfer.ftpLogin) {
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    std::string user = winrt::to_string(transfer.ftpLogin->userName);
    unsigned int userSize = static_cast<unsigned int>(user.size());
    const char* methods = libssh2_userauth_list(session, user.data(), userSize);
    if (!methods) {
        if (libssh2_userauth_authenticated(session)) {
            transfer.RememberFtpLogin();
            return S_OK;
        }
        return TransferError();
    }
    std::string available = "," + std::string(methods) + ",";
    if (available.find(",password,") == std::string::npos) {
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    std::vector<char> password = transfer.ftpLogin->protectedPassword;
    DWORD size = static_cast<DWORD>(password.size());
    if (!CryptUnprotectMemory(password.data(), size, CRYPTPROTECTMEMORY_SAME_PROCESS)) {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        SecureZeroMemory(password.data(), size);
        return result;
    }
    size_t length = strnlen_s(password.data(), size);
    if (length == size) {
        SecureZeroMemory(password.data(), size);
        return E_INVALIDARG;
    }
    int error = libssh2_userauth_password_ex(session, user.data(), userSize, password.data(),
        static_cast<unsigned int>(length), nullptr);
    SecureZeroMemory(password.data(), size);
    if (error == LIBSSH2_ERROR_AUTHENTICATION_FAILED) {
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    if (error) {
        return TransferError();
    }
    transfer.RememberFtpLogin();
    return S_OK;
}

/// Reads a remote file into the download destination or the document preview.
HRESULT SshClient::ReadFile(const std::string& path, HANDLE file) {
    handle = libssh2_sftp_open(sftp, path.c_str(), LIBSSH2_FXF_READ, 0);
    if (!handle) {
        return TransferError();
    }
    std::vector<char> buffer(65536);
    while (!transfer.canceled) {
        ssize_t bytes = libssh2_sftp_read(handle, buffer.data(), buffer.size());
        if (bytes < 0) {
            return TransferError();
        }
        if (static_cast<size_t>(bytes) > buffer.size()) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        if (!bytes) {
            if (file || transfer.ftpStream) {
                return S_OK;
            }
            return transfer.DescribeFtpFile(path);
        }
        DWORD size = static_cast<DWORD>(bytes);
        HRESULT result = file
            ? transfer.WriteData(file, buffer.data(), size)
            : transfer.WriteFtpData(path, buffer.data(), size);
        if (result != S_OK) {
            return result;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Enumerates remote names and attributes for the common directory listing.
HRESULT SshClient::ReadDirectory(const NativeAddress& target, const std::string& path) {
    handle = libssh2_sftp_opendir(sftp, path.c_str());
    if (!handle) {
        return TransferError();
    }
    std::vector<char> name(32768);
    std::vector<char> description(256 * 1024);
    size_t entries = 0;
    while (!transfer.canceled) {
        LIBSSH2_SFTP_ATTRIBUTES attributes = {};
        int length = libssh2_sftp_readdir_ex(handle, name.data(), name.size(), description.data(),
            description.size(), &attributes);
        if (length < 0) {
            return TransferError();
        }
        if (!length) {
            return transfer.FormatDirectory(target, true);
        }
        if (static_cast<size_t>(length) > name.size() || ++entries > NativeText::MaximumListingEntries) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        std::string_view entry(name.data(), length);
        std::string_view listing(description.data());
        transfer.AppendSource(listing.empty() ? entry : listing);
        transfer.AppendSource("\n");
        if (entry == "."
                || entry == ".."
                || entry.find_first_of("/\\\r\n") != std::string_view::npos
                || entry.find('\0') != std::string_view::npos) {
            continue;
        }
        std::string line = "type=unknown; ";
        if (attributes.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS) {
            if (LIBSSH2_SFTP_S_ISDIR(attributes.permissions)) {
                line = "type=dir; ";
            } else if (LIBSSH2_SFTP_S_ISREG(attributes.permissions)) {
                line = "type=file; ";
            }
        }
        line += entry;
        line += '\n';
        DWORD size = static_cast<DWORD>(line.size());
        HRESULT result = transfer.WriteDirectory(target, true, line.data(), size);
        if (FAILED(result)) {
            return result;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Confirms a received SCP record to the remote sender.
HRESULT SshClient::AcknowledgeScp() const {
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (libssh2_channel_write(channel, "", 1) != 1) {
        return TransferError();
    }
    return S_OK;
}

/// Reads a bounded SCP control line and validates its type, mode, size and local filename.
HRESULT SshClient::ReadScpEntry(ScpEntry& entry) const {
    std::string line;
    while (true) {
        if (transfer.canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        char ch = 0;
        ssize_t count = libssh2_channel_read(channel, &ch, 1);
        if (count < 0) {
            return TransferError();
        }
        if (ch == '\n') {
            break;
        }
        if (count != 1 || ch == '\0' || line.size() >= 4096) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        line += ch;
    }
    if (line.starts_with('\x01') || line.starts_with('\x02')) {
        std::string_view message(line);
        message.remove_prefix(1);
        if (message.starts_with("scp: ")) {
            message.remove_prefix(5);
        }
        if (!message.empty() && message.find('\r') == message.npos) {
            transfer.serverStatus = L"SCP " + std::to_wstring(line[0]) + L" ";
            transfer.serverStatus += NativeText::DecodeText(message);
        }
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    if (line == "E") {
        entry.type = 'E';
        return S_OK;
    }
    if (line.size() < 9
            || line[0] != 'C' && line[0] != 'D'
            || line.find_first_not_of("01234567", 1) != 5
            || line[5] != ' ') {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    entry.type = line[0];
    const char* end = line.data() + line.size();
    std::from_chars_result parsed = std::from_chars(line.data() + 6, end, entry.size);
    if (parsed.ec != std::errc()
            || parsed.ptr == end
            || *parsed.ptr != ' '
            || entry.size < 0
            || entry.type == 'D' && entry.size != 0) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    entry.name = NativeText::DecodeText(std::string_view(parsed.ptr + 1, end));
    if (!ValidDownloadName(entry.name)) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
    }
    return S_OK;
}

/// Reads exactly the announced payload and keeps the trailing SCP status out of the file.
HRESULT SshClient::ReceiveScpData(INT64 remaining, HANDLE file, const std::string& path) {
    if (remaining < 0 || remaining > INT64_MAX - transfer.Received()) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    std::vector<char> buffer(65536);
    while (remaining > 0) {
        if (transfer.canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        size_t count = static_cast<size_t>(std::min<INT64>(remaining, buffer.size()));
        ssize_t bytes = libssh2_channel_read(channel, buffer.data(), count);
        if (transfer.canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        if (bytes < 0) {
            return TransferError();
        }
        if (static_cast<size_t>(bytes) > count) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        if (!bytes) {
            return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
        }
        DWORD size = static_cast<DWORD>(bytes);
        HRESULT result;
        if (file) {
            result = transfer.WriteData(file, buffer.data(), size);
        } else {
            result = transfer.WriteFtpData(path, buffer.data(), size);
        }
        if (result != S_OK) {
            return result;
        }
        remaining -= bytes;
    }
    char status = 0;
    ssize_t count = libssh2_channel_read(channel, &status, 1);
    if (count < 0) {
        return TransferError();
    }
    if (count != 1 || status != 0) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    return AcknowledgeScp();
}

/// Saves one directory entry without replacing files and applies the usual download checks.
HRESULT SshClient::SaveScpFile(std::wstring path, INT64 size) {
    std::wstring partial = path + DOWNLOAD_PART_SUFFIX;
    HANDLE output = CreateFileW(partial.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (output == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    winrt::handle file(output);
    HRESULT result = AcknowledgeScp();
    if (SUCCEEDED(result)) {
        result = ReceiveScpData(size, file.get(), std::string{});
    }
    if (SUCCEEDED(result) && !FlushFileBuffers(file.get())) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    file.close();
    if (SUCCEEDED(result)) {
        result = CompleteDownloadFile(path, false);
    }
    if (FAILED(result)) {
        DeleteFileW(partial.c_str());
        return result;
    }
    result = CheckDownloadAttachment(path, transfer.address);
    if (FAILED(result)) {
        DeleteFileW(path.c_str());
        return HRESULT_FROM_WIN32(ERROR_ACCESS_DISABLED_BY_POLICY);
    }
    return S_OK;
}

/// Creates and holds a new directory while receiving its children, including empty subdirectories.
HRESULT SshClient::SaveScpDirectory(const std::wstring& directory, unsigned int depth) {
    if (depth >= 64) {
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }
    if (!CreateDirectoryW(directory.c_str(), nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD flags = FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT;
    HANDLE opened = CreateFileW(directory.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, flags, nullptr);
    if (opened == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    winrt::handle folder(opened);
    BY_HANDLE_FILE_INFORMATION info = {};
    if (!GetFileInformationByHandle(folder.get(), &info)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            || info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    HRESULT result = AcknowledgeScp();
    while (SUCCEEDED(result)) {
        ScpEntry entry;
        result = ReadScpEntry(entry);
        if (FAILED(result)) {
            return result;
        }
        if (entry.type == 'E') {
            return AcknowledgeScp();
        }
        if (++scpEntries > NativeText::MaximumListingEntries) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        std::wstring child;
        result = BuildDownloadPath(directory, entry.name, child);
        if (FAILED(result)) {
            return result;
        }
        if (entry.type == 'D') {
            result = SaveScpDirectory(child, depth + 1);
        } else {
            result = SaveScpFile(std::move(child), entry.size);
        }
    }
    return result;
}

/// Requires the sender to finish after the requested item and report a successful exit.
HRESULT SshClient::FinishScp() const {
    if (libssh2_channel_send_eof(channel)) {
        return TransferError();
    }
    char extra = 0;
    ssize_t count = libssh2_channel_read(channel, &extra, 1);
    if (count < 0) {
        return TransferError();
    }
    if (count || !libssh2_channel_eof(channel)) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    if (libssh2_channel_wait_closed(channel)) {
        return TransferError();
    }
    if (libssh2_channel_get_exit_status(channel)) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    return S_OK;
}

/// Receives the directory tree on a thread with a single-threaded COM apartment for shell operations.
void SshClient::SaveScpTree(HRESULT& result) {
    result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(result)) {
        return;
    }
    try {
        result = SaveScpDirectory(transfer.downloadDirectory, 0);
    } catch (const winrt::hresult_error& error) {
        result = error.code();
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        result = E_OUTOFMEMORY;
    }
    CoUninitialize();
}

/// Checks the requested SCP name and type before accepting a file or prompting for a directory destination.
HRESULT SshClient::ReadScp(const std::string& path, HANDLE file) {
    channel = libssh2_channel_open_session(session);
    if (!channel) {
        return TransferError();
    }
    bool recursive = path.ends_with('/');
    std::string_view item(path);
    if (recursive) {
        item.remove_suffix(1);
    }
    std::string command = recursive ? "scp -rf \"" : "scp -f \"";
    command += item;
    command += '"';
    int mode = LIBSSH2_CHANNEL_EXTENDED_DATA_IGNORE;
    int status = libssh2_channel_handle_extended_data2(channel, mode);
    if (status || libssh2_channel_exec(channel, command.c_str())) {
        return TransferError();
    }
    HRESULT result = AcknowledgeScp();
    ScpEntry root;
    if (SUCCEEDED(result)) {
        result = ReadScpEntry(root);
    }
    if (FAILED(result)) {
        return result;
    }
    item.remove_prefix(item.rfind('/') + 1);
    char expected = recursive ? 'D' : 'C';
    if (root.type != expected || root.name != NativeText::DecodeText(item)) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    if (recursive) {
        result = transfer.WaitForDownloadTarget();
        if (FAILED(result)) {
            return result;
        }
        std::thread worker(&SshClient::SaveScpTree, this, std::ref(result));
        worker.join();
    } else {
        result = AcknowledgeScp();
        if (SUCCEEDED(result)) {
            result = ReceiveScpData(root.size, file, path);
        }
    }
    if (result != S_OK) {
        return result;
    }
    result = FinishScp();
    if (FAILED(result) || file || transfer.ftpStream || !transfer.downloadDirectory.empty()) {
        return result;
    }
    return transfer.DescribeFtpFile(path);
}

/// Configures host key preferences and timeouts before starting the SSH handshake.
int SshClient::Handshake(SOCKET connection) {
    transfer.SetSshConnection(connection);
    session = libssh2_session_init();
    if (!session) {
        return LIBSSH2_ERROR_ALLOC;
    }
    int error = libssh2_session_method_pref(session, LIBSSH2_METHOD_HOSTKEY, SshHostKeyMethods);
    if (error) {
        return error;
    }
    libssh2_session_set_timeout(session, NetworkTimeout);
    libssh2_session_set_read_timeout(session, NetworkTimeout / 1000);
    return libssh2_session_handshake(session, connection);
}

/// Opens a verified SSH session and reads the requested file or directory.
HRESULT SshClient::Fetch(NativeAddress& target, SOCKET& connection, HANDLE file) {
    static const int initialized = InitializeSsh();
    if (initialized) {
        return E_FAIL;
    }
    int error = Handshake(connection);
    if (error == LIBSSH2_ERROR_KEY_EXCHANGE_FAILURE && !transfer.canceled) {
        libssh2_session_free(session);
        session = nullptr;
        transfer.SetSshConnection(INVALID_SOCKET);
        closesocket(connection);
        connection = INVALID_SOCKET;
        HRESULT connected = transfer.OpenConnection(target, connection);
        if (FAILED(connected)) {
            return connected;
        }
        error = Handshake(connection);
    }
    if (error == LIBSSH2_ERROR_ALLOC) {
        return E_OUTOFMEMORY;
    }
    if (error) {
        return TransferError();
    }
    HRESULT result = VerifyServer();
    if (SUCCEEDED(result) && !transfer.canceled) {
        result = Authenticate();
    }
    if (FAILED(result)) {
        return result;
    }
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (transfer.proxy.proxyMode == ProxyMode::Direct) {
        transfer.ReportProgress(TXT_DOWNLOADING_FROM_SERVER, transfer.serverAddress);
    } else {
        transfer.ReportProgress(TXT_DOWNLOADING_PAGE);
    }
    std::string path = "/" + target.selector;
    if (target.protocol == NativeProtocol::Scp) {
        return ReadScp(path, file);
    }
    sftp = libssh2_sftp_init(session);
    if (!sftp) {
        return TransferError();
    }
    if (file || target.type == '9') {
        return ReadFile(path, file);
    }
    if (!path.ends_with('/')) {
        LIBSSH2_SFTP_ATTRIBUTES attributes = {};
        if (libssh2_sftp_stat(sftp, path.c_str(), &attributes)) {
            return TransferError();
        }
        if (attributes.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS
                && LIBSSH2_SFTP_S_ISREG(attributes.permissions)) {
            return ReadFile(path, nullptr);
        }
    }
    return ReadDirectory(target, path);
}

/// Prompts for credentials using the server protocol and the previous login state.
bool FtpLoginForm::Show(HWND owner, const std::wstring& server, FtpCredentials& input) {
    credentials = &input;
    TextId title = input.userName.empty() ? TXT_FTP_LOGIN : TXT_FTP_LOGIN_FAILED;
    caption = T(title);
    size_t protocol = caption.find(L"FTP");
    size_t separator = server.find(L"://");
    std::wstring scheme = server.substr(0, separator);
    std::transform(scheme.begin(), scheme.end(), scheme.begin(), towupper);
    if (protocol != std::wstring::npos) {
        caption.replace(protocol, 3, scheme);
    }
    caption = server.substr(separator + 3) + L" — " + caption;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(instance, IDD_FTP_LOGIN, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return false;
    }
    INT_PTR result = DialogBoxIndirectParamW(instance, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (result == -1) {
        MessageBoxW(owner, T(TXT_DIALOG_OPEN_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    }
    return result == IDOK;
}

/// Positions the login labels, edit fields and buttons using the dialog metrics.
void FtpLoginForm::Layout(HWND window) {
    HWND user = GetDlgItem(window, IDC_FTP_USER);
    HWND password = GetDlgItem(window, IDC_FTP_PASSWORD);
    HWND ok = GetDlgItem(window, IDOK);
    HWND cancel = GetDlgItem(window, IDCANCEL);
    UpdateEditMetrics(user);
    UpdateEditMetrics(password);
    AlignSettingsControl(user, GetDlgItem(window, IDC_FTP_USER_LABEL));
    AlignSettingsControl(password, GetDlgItem(window, IDC_FTP_PASSWORD_LABEL));
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(ok, WM_GETFONT, 0, 0));
    SIZE minimum = DialogUnits(font, 43, 12);
    SIZE confirm = PreferredButtonSize(ok, minimum);
    SIZE dismiss = PreferredButtonSize(cancel, minimum);
    LONG width = std::max(confirm.cx, dismiss.cx);
    LONG height = std::max(confirm.cy, dismiss.cy);
    SIZE gap = DialogUnits(font, 5, 8);
    RECT client = {};
    GetClientRect(window, &client);
    LONG right = ControlRect(password, window).right;
    LONG top = client.bottom - gap.cy - height;
    PlaceControl(cancel, right - width, top, width, height);
    PlaceControl(ok, right - 2 * width - gap.cx, top, width, height);
    AlignControlBaseline(cancel, ok);
}

/// Initializes the login dialog and restores the previously entered user name.
bool FtpLoginForm::Initialize(HWND window) {
    ApplyBrowserWindowIcons(window);
    SetWindowTextW(window, caption.c_str());
    SetDlgItemTextW(window, IDC_FTP_USER_LABEL, T(TXT_FTP_USER));
    SetDlgItemTextW(window, IDC_FTP_PASSWORD_LABEL, T(TXT_FTP_PASSWORD));
    SetDlgItemTextW(window, IDOK, T(TXT_OK));
    SetDlgItemTextW(window, IDCANCEL, T(TXT_CANCEL));
    HWND user = GetDlgItem(window, IDC_FTP_USER);
    HWND password = GetDlgItem(window, IDC_FTP_PASSWORD);
    SendMessageW(password, EM_SETPASSWORDCHAR, L'*', 0);
    SetWindowTextW(user, credentials->userName.c_str());
    EnableWindow(GetDlgItem(window, IDOK), !credentials->userName.empty());
    Layout(window);
    CenterBrowserDialog(window);
    if (!InstallBrowserEditHandler(user) || !InstallBrowserEditHandler(password)) {
        MessageBoxW(window, T(TXT_DIALOG_INPUT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        EndDialog(window, IDCANCEL);
        return true;
    }
    if (!credentials->userName.empty()) {
        SetFocus(password);
        return false;
    }
    return true;
}

/// Captures the user name and protects the entered password for the browser session.
bool FtpLoginForm::ReadInput(HWND window) const {
    credentials->userName = GetControlText(GetDlgItem(window, IDC_FTP_USER));
    if (credentials->userName.empty() || credentials->userName.find_first_of(L"\r\n") != std::wstring::npos) {
        return false;
    }
    HWND edit = GetDlgItem(window, IDC_FTP_PASSWORD);
    int length = GetWindowTextLengthW(edit);
    constexpr DWORD block = CRYPTPROTECTMEMORY_BLOCK_SIZE;
    DWORD size = (3 * length + block) / block * block;
    std::vector<char>& password = credentials->protectedPassword;
    password.resize(size);
    std::vector<wchar_t> text(length + 1);
    int copied = GetWindowTextW(edit, text.data(), length + 1);
    bool valid = copied == length && !wcspbrk(text.data(), L"\r\n");
    if (valid) {
        valid = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), -1, password.data(),
            static_cast<int>(size), nullptr, nullptr) > 0;
    }
    SecureZeroMemory(text.data(), text.size() * sizeof(wchar_t));
    if (!valid || !CryptProtectMemory(password.data(), size, CRYPTPROTECTMEMORY_SAME_PROCESS)) {
        SecureZeroMemory(password.data(), size);
        return false;
    }
    return true;
}

/// Dispatches login dialog messages and handles acceptance or cancellation.
INT_PTR CALLBACK FtpLoginForm::DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    FtpLoginForm* form = reinterpret_cast<FtpLoginForm*>(GetWindowLongPtrW(window, DWLP_USER));
    if (message == WM_INITDIALOG) {
        form = reinterpret_cast<FtpLoginForm*>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        return form->Initialize(window);
    }
    if (!form) {
        return FALSE;
    }
    if (message == WM_COMMAND) {
        if (LOWORD(wParam) == IDC_FTP_USER && HIWORD(wParam) == EN_CHANGE) {
            int length = GetWindowTextLengthW(GetDlgItem(window, IDC_FTP_USER));
            EnableWindow(GetDlgItem(window, IDOK), length > 0);
            return TRUE;
        }
        if (LOWORD(wParam) == IDOK) {
            if (!form->ReadInput(window)) {
                MessageBoxW(window, T(TXT_DIALOG_INPUT_FAILED), PRODUCT_NAME, MB_OK | MB_ICONERROR);
                return TRUE;
            }
            EndDialog(window, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(window, IDCANCEL);
            return TRUE;
        }
    }
    if (message == WM_CLOSE) {
        EndDialog(window, IDCANCEL);
        return TRUE;
    }
    if (message == WM_DPICHANGED) {
        PostMessageW(window, LoginMetricsMessage, 0, 0);
    } else if (message == WM_SETFONT || message == WM_THEMECHANGED || message == LoginMetricsMessage) {
        Layout(window);
    } else if (message == WM_DESTROY) {
        SetDlgItemTextW(window, IDC_FTP_PASSWORD, L"");
    }
    return FALSE;
}
