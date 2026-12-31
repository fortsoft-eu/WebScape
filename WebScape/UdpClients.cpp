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
#include "UdpClients.h"
#include <algorithm>
#include <chrono>
#include <functional>

static std::timed_mutex serverLocks[64];

/// Allocates the FSP packet buffer and initializes the request sequence.
FspClient::FspClient(GopherClient& transfer) : transfer(transfer), buffer(65536) {
    sequence = static_cast<WORD>(GetTickCount64());
}

/// Closes the FSP socket when the client is released.
FspClient::~FspClient() {
    if (connection != INVALID_SOCKET) {
        closesocket(connection);
    }
}

/// Computes the FSP packet checksum using the supplied initial sum.
static BYTE Checksum(std::string_view packet, unsigned int sum) {
    for (unsigned char ch : packet) {
        sum += ch;
    }
    return static_cast<BYTE>(sum + (sum >> 8));
}

/// Reads a network-order 32-bit value from a packet without assuming alignment.
static DWORD ReadNumber(const char* data) {
    DWORD value = 0;
    memcpy(&value, data, sizeof(value));
    return ntohl(value);
}

/// Tries resolved UDP endpoints until an FSP session starts or a nonrecoverable error occurs.
HRESULT FspClient::Fetch(const NativeAddress& target, HANDLE file) {
    transfer.ReportProgress(TXT_LOOKING_UP_SERVER, target.host);
    ADDRINFOEXW* addresses = nullptr;
    int status = NativeSocket::Resolve(target.host, target.port, SOCK_DGRAM, &addresses);
    if (status) {
        return HRESULT_FROM_WIN32(status);
    }
    std::unique_ptr<ADDRINFOEXW, decltype(&FreeAddrInfoExW)> resolved(addresses, FreeAddrInfoExW);
    HRESULT result = HRESULT_FROM_WIN32(WSAEHOSTUNREACH);
    for (ADDRINFOEXW* entry = addresses; entry && !transfer.canceled; entry = entry->ai_next) {
        connection = socket(entry->ai_family, SOCK_DGRAM, IPPROTO_UDP);
        if (connection == INVALID_SOCKET) {
            result = HRESULT_FROM_WIN32(WSAGetLastError());
            continue;
        }
        int size = static_cast<int>(entry->ai_addrlen);
        wchar_t host[NI_MAXHOST] = {};
        status = GetNameInfoW(entry->ai_addr, size, host, ARRAYSIZE(host), nullptr, 0, NI_NUMERICHOST);
        transfer.serverAddress = status ? target.host : host;
        transfer.ReportProgress(TXT_CONNECTING_TO_SERVER, transfer.serverAddress);
        u_long mode = 1;
        if (connect(connection, entry->ai_addr, size) || ioctlsocket(connection, FIONBIO, &mode)) {
            result = HRESULT_FROM_WIN32(WSAGetLastError());
        } else {
            result = Transfer(target, file);
            bool unreachable = result == HRESULT_FROM_WIN32(WSAECONNRESET)
                || result == HRESULT_FROM_WIN32(WSAECONNREFUSED)
                || result == HRESULT_FROM_WIN32(WSAEHOSTUNREACH)
                || result == HRESULT_FROM_WIN32(WSAENETUNREACH);
            if (started || !unreachable) {
                return result;
            }
        }
        closesocket(connection);
        connection = INVALID_SOCKET;
    }
    return result;
}

/// Builds and sends an FSP request with the current session key and sequence.
HRESULT FspClient::Send(BYTE command, DWORD offset, std::string_view path) const {
    char packet[HeaderSize + BlockSize] = {};
    size_t size = command == Goodbye ? 0 : path.size() + 1;
    if (size > BlockSize) {
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }
    packet[0] = static_cast<char>(command);
    WORD serial = htons(sequence);
    WORD length = htons(static_cast<WORD>(size));
    DWORD position = htonl(offset);
    memcpy(packet + 2, &key, sizeof(key));
    memcpy(packet + 4, &serial, sizeof(serial));
    memcpy(packet + 6, &length, sizeof(length));
    memcpy(packet + 8, &position, sizeof(position));
    if (size) {
        memcpy(packet + HeaderSize, path.data(), path.size());
    }
    int bytes = static_cast<int>(HeaderSize + size);
    std::string_view data(packet, bytes);
    packet[1] = static_cast<char>(Checksum(data, bytes));
    if (send(connection, packet, bytes, 0) != bytes) {
        return HRESULT_FROM_WIN32(WSAGetLastError());
    }
    return S_OK;
}

/// Retries an FSP request until a matching valid reply arrives or the transfer times out.
HRESULT FspClient::Request(BYTE command, DWORD offset, std::string_view path) {
    ++sequence;
    ULONGLONG deadline = GetTickCount64() + NetworkTimeout;
    ULONGLONG retry = 0;
    DWORD delay = 1350;
    while (!transfer.canceled) {
        ULONGLONG now = GetTickCount64();
        if (now >= deadline) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
        }
        if (now >= retry) {
            HRESULT result = Send(command, offset, path);
            if (FAILED(result)) {
                return result;
            }
            retry = now + delay;
            delay = std::min<DWORD>(delay + delay / 2, 60000);
        }
        WSAPOLLFD poll = { connection, POLLRDNORM, 0 };
        ULONGLONG wait = std::min(retry, deadline) - now;
        int ready = WSAPoll(&poll, 1, static_cast<int>(std::min<ULONGLONG>(wait, 150)));
        if (ready == SOCKET_ERROR) {
            return HRESULT_FROM_WIN32(WSAGetLastError());
        }
        if (!ready) {
            continue;
        }
        char* data = buffer.data();
        int count = recv(connection, data, static_cast<int>(buffer.size()), 0);
        if (count == SOCKET_ERROR) {
            int error = WSAGetLastError();
            if (error == WSAEWOULDBLOCK) {
                continue;
            }
            return HRESULT_FROM_WIN32(error);
        }
        if (count < static_cast<int>(HeaderSize)) {
            continue;
        }
        BYTE check = data[1];
        data[1] = 0;
        WORD serial = 0;
        WORD length = 0;
        memcpy(&serial, data + 4, sizeof(serial));
        memcpy(&length, data + 6, sizeof(length));
        length = ntohs(length);
        std::string_view packet(data, count);
        if (ntohs(serial) != sequence
                || length > packet.size() - HeaderSize
                || check != Checksum(packet, 0)
                || data[0] != command && data[0] != Error
                || data[0] != Error && command != Stat && ReadNumber(data + 8) != offset) {
            continue;
        }
        memcpy(&key, data + 2, sizeof(key));
        started = true;
        if (data[0] == Error) {
            if (command == Stat) {
                return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
            }
            return E_ACCESSDENIED;
        }
        if (length > BlockSize || length != packet.size() - HeaderSize) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        reply.assign(data + HeaderSize, length);
        return S_OK;
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Reads successive FSP directory blocks and collects their entries for display.
HRESULT FspClient::ReadDirectory(const NativeAddress& target, const std::string& path) {
    DWORD offset = 0;
    while (!transfer.canceled) {
        HRESULT result = Request(GetDirectory, offset, path);
        if (FAILED(result)) {
            return result;
        }
        if (reply.empty()) {
            return transfer.FormatDirectory(target, true);
        }
        for (size_t cursor = 0; cursor + 9 <= reply.size();) {
            BYTE type = reply[cursor + 8];
            if (!type) {
                return transfer.FormatDirectory(target, true);
            }
            if (type == 0x2A) {
                break;
            }
            size_t start = cursor + 9;
            size_t end = reply.find('\0', start);
            if (end == reply.npos || type != 1 && type != 2) {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            std::string_view name(reply.data() + start, end - start);
            size_t link = name.find('\n');
            if (link != name.npos) {
                name = name.substr(0, link);
            }
            if (name.empty() || name.find('\r') != name.npos) {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            transfer.AppendSource(name);
            transfer.AppendSource("\n");
            result = transfer.AddDirectoryEntry(target, name, type == 2);
            if (FAILED(result)) {
                return result;
            }
            cursor = (end + 4) & ~size_t{ 3 };
        }
        offset += static_cast<DWORD>(reply.size());
        if (offset > 32 * 1024 * 1024) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Requests file blocks by offset and sends them to the preview or download destination.
HRESULT FspClient::ReadFile(const std::string& path, DWORD size, HANDLE file, bool known) {
    DWORD offset = 0;
    while (offset < size) {
        HRESULT result = Request(GetFile, offset, path);
        if (FAILED(result)) {
            return result;
        }
        DWORD bytes = static_cast<DWORD>(reply.size());
        if (!bytes && !known) {
            break;
        }
        if (!bytes || bytes > size - offset) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        if (file) {
            result = transfer.WriteData(file, reply.data(), bytes);
        } else {
            result = transfer.WriteFtpData(path, reply.data(), bytes);
        }
        if (result != S_OK) {
            return result;
        }
        offset += bytes;
        if (!known && bytes < BlockSize) {
            break;
        }
    }
    if (file || transfer.ftpStream) {
        return S_OK;
    }
    return transfer.DescribeFtpFile(path);
}

/// Queries the remote FSP entry and dispatches a directory or file read.
HRESULT FspClient::Transfer(const NativeAddress& target, HANDLE file) {
    std::hash<std::wstring> hash;
    size_t index = hash(transfer.serverAddress) % ARRAYSIZE(serverLocks);
    std::unique_lock<std::timed_mutex> lock(serverLocks[index], std::defer_lock);
    ULONGLONG deadline = GetTickCount64() + NetworkTimeout;
    while (!lock.try_lock_for(std::chrono::milliseconds(100))) {
        if (GetTickCount64() >= deadline) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
        }
        if (transfer.canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    std::string path = "/" + target.selector;
    if (path.size() > 1 && path.ends_with('/')) {
        path.pop_back();
    }
    HRESULT result;
    if (!file && (target.selector.empty() || target.selector.ends_with('/'))) {
        result = ReadDirectory(target, path);
    } else {
        result = Request(Stat, 0, path);
        if (result == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)) {
            result = ReadFile(path, MAXDWORD, file, false);
            if (result == E_ACCESSDENIED && !file && !transfer.Received()) {
                result = ReadDirectory(target, path);
            }
        } else if (SUCCEEDED(result)) {
            transfer.ReportProgress(TXT_DOWNLOADING_FROM_SERVER, transfer.serverAddress);
            if (reply.size() != 9) {
                result = HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            } else if (!reply[8]) {
                result = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
            } else if (reply[8] == 2 && !file) {
                result = ReadDirectory(target, path);
            } else if (reply[8] == 1) {
                result = ReadFile(path, ReadNumber(reply.data() + 4), file);
            } else {
                result = E_ACCESSDENIED;
            }
        }
    }
    if (started) {
        ++sequence;
        Send(Goodbye, 0, {});
    }
    return result;
}

/// Binds the TFTP reader to the current native transfer.
TftpClient::TftpClient(GopherClient& transfer) : transfer(transfer) {}

/// Closes the TFTP socket when the client is released.
TftpClient::~TftpClient() {
    if (connection != INVALID_SOCKET) {
        closesocket(connection);
    }
}

/// Maps a TFTP error packet code to the corresponding transfer failure.
static HRESULT TransferError(unsigned short code) {
    switch (code) {
        case 1:
            return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        case 2:
            return E_ACCESSDENIED;
        case 3:
            return HRESULT_FROM_WIN32(ERROR_DISK_FULL);
        case 4:
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        default:
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
}

/// Compares server addresses independently of the transfer port chosen by the server.
static bool SameServer(const SOCKADDR_INET& first, const SOCKADDR_INET& second, bool checkPort) {
    if (first.si_family != second.si_family) {
        return false;
    }
    if (first.si_family == AF_INET) {
        return first.Ipv4.sin_addr.s_addr == second.Ipv4.sin_addr.s_addr
            && (!checkPort || first.Ipv4.sin_port == second.Ipv4.sin_port);
    }
    return first.Ipv6.sin6_scope_id == second.Ipv6.sin6_scope_id
        && IN6_ADDR_EQUAL(&first.Ipv6.sin6_addr, &second.Ipv6.sin6_addr)
        && (!checkPort || first.Ipv6.sin6_port == second.Ipv6.sin6_port);
}

/// Sends a TFTP error to the packet sender without changing the current transfer endpoint.
static void SendTransferError(SOCKET connection, const sockaddr* address, int length, WORD code,
        const char* message) {
    std::string error("\0\5", 2);
    WORD number = htons(code);
    error.append(reinterpret_cast<const char*>(&number), sizeof(number));
    error += message;
    int size = static_cast<int>(error.size()) + 1;
    if (sendto(connection, error.c_str(), size, 0, address, length) == SOCKET_ERROR) {
        OutputDebugStringW(PRODUCT_NAME L": could not send a TFTP error packet.\n");
    }
}

/// Sends a TFTP packet to the current transfer endpoint.
HRESULT TftpClient::SendPacket() const {
    const sockaddr* address = reinterpret_cast<const sockaddr*>(&peer);
    int size = static_cast<int>(packet.size());
    if (sendto(connection, packet.data(), size, 0, address, peerSize) == SOCKET_ERROR) {
        return HRESULT_FROM_WIN32(WSAGetLastError());
    }
    return S_OK;
}

/// Converts netascii line endings when requested and writes the received block.
HRESULT TftpClient::WriteBlock(const NativeAddress& target, HANDLE file, char* data, DWORD size) {
    if (target.netAscii) {
        DWORD used = 0;
        for (DWORD index = 0; index < size; ++index) {
            char byte = data[index];
            if (!carriageReturn || byte != '\0') {
                data[used++] = byte;
            }
            carriageReturn = byte == '\r';
        }
        size = used;
    }
    if (file) {
        return transfer.WriteData(file, data, size);
    }
    return transfer.WriteFtpData(target.selector, data, size);
}

/// Receives and acknowledges TFTP data blocks while handling retries and duplicate packets.
HRESULT TftpClient::Receive(const NativeAddress& target, HANDLE file, const ADDRINFOEXW& server) {
    if (!server.ai_addr || !server.ai_addrlen || server.ai_addrlen > sizeof(peer)) {
        return E_INVALIDARG;
    }
    peerSize = static_cast<int>(server.ai_addrlen);
    memcpy(&peer, server.ai_addr, peerSize);
    HRESULT result = SendPacket();
    if (FAILED(result)) {
        return result;
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    unsigned short expected = 1;
    DWORD delay = FirstRetry;
    ULONGLONG start = GetTickCount64();
    ULONGLONG retry = start + delay;
    while (!transfer.canceled) {
        ULONGLONG now = GetTickCount64();
        if (now - start >= NetworkTimeout) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
        }
        if (now >= retry) {
            result = SendPacket();
            if (FAILED(result)) {
                return result;
            }
            delay = std::min(delay * 2, LastRetry);
            retry = now + delay;
        }
        WSAPOLLFD poll = { connection, POLLRDNORM, 0 };
        int ready = WSAPoll(&poll, 1, 100);
        if (ready == SOCKET_ERROR) {
            return HRESULT_FROM_WIN32(WSAGetLastError());
        }
        if (!ready) {
            continue;
        }
        SOCKADDR_INET sender = {};
        int length = sizeof(sender);
        char data[HeaderSize + DataSize];
        sockaddr* address = reinterpret_cast<sockaddr*>(&sender);
        int count = recvfrom(connection, data, sizeof(data), 0, address, &length);
        if (count == SOCKET_ERROR) {
            int error = WSAGetLastError();
            if (error == WSAEWOULDBLOCK) {
                continue;
            }
            if (error == WSAECONNRESET) {
                return HRESULT_FROM_WIN32(ERROR_PORT_UNREACHABLE);
            }
            return HRESULT_FROM_WIN32(error);
        }
        if (length != peerSize || count < HeaderSize) {
            continue;
        }
        if (!SameServer(peer, sender, started)) {
            if (started && SameServer(peer, sender, false)) {
                SendTransferError(connection, address, length, 5, "Unknown transfer ID");
            }
            continue;
        }
        unsigned short code = 0;
        memcpy(&code, data + 2, sizeof(code));
        code = ntohs(code);
        if (data[0] == 0 && data[1] == 5) {
            started = true;
            return TransferError(code);
        }
        if (data[0] != 0 || data[1] != 3) {
            continue;
        }
        if (code != expected) {
            if (started && code == static_cast<unsigned short>(expected - 1)) {
                result = SendPacket();
                if (FAILED(result)) {
                    return result;
                }
            }
            continue;
        }
        if (!started) {
            peer = sender;
            started = true;
            transfer.ReportProgress(TXT_DOWNLOADING_FROM_SERVER, transfer.serverAddress);
        }
        DWORD size = count - HeaderSize;
        result = WriteBlock(target, file, data + HeaderSize, size);
        if (result != S_OK) {
            SendTransferError(connection, address, length, 0, "Transfer stopped");
            return result;
        }
        packet.assign(data, HeaderSize);
        packet[1] = 4;
        result = SendPacket();
        if (FAILED(result) || size < DataSize) {
            return result;
        }
        ++expected;
        delay = FirstRetry;
        start = GetTickCount64();
        retry = start + delay;
    }
    if (started) {
        const sockaddr* address = reinterpret_cast<const sockaddr*>(&peer);
        SendTransferError(connection, address, peerSize, 0, "Transfer cancelled");
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Builds a read request for the selected filename and TFTP transfer mode.
HRESULT TftpClient::Fetch(const NativeAddress& target, HANDLE file) {
    packet.assign("\0\1", 2);
    packet += target.selector;
    packet += '\0';
    packet += target.netAscii ? "netascii" : "octet";
    packet += '\0';
    if (packet.size() > DataSize) {
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }
    transfer.ReportProgress(TXT_LOOKING_UP_SERVER, target.host);
    ADDRINFOEXW* addresses = nullptr;
    int status = NativeSocket::Resolve(target.host, target.port, SOCK_DGRAM, &addresses);
    if (status) {
        return HRESULT_FROM_WIN32(status);
    }
    std::unique_ptr<ADDRINFOEXW, decltype(&FreeAddrInfoExW)> resolved(addresses, FreeAddrInfoExW);
    HRESULT result = HRESULT_FROM_WIN32(WSAEHOSTUNREACH);
    for (ADDRINFOEXW* entry = resolved.get(); entry && !transfer.canceled; entry = entry->ai_next) {
        if (entry->ai_addrlen > sizeof(peer)
                || entry->ai_family != AF_INET && entry->ai_family != AF_INET6) {
            continue;
        }
        connection = socket(entry->ai_family, SOCK_DGRAM, IPPROTO_UDP);
        if (connection == INVALID_SOCKET) {
            result = HRESULT_FROM_WIN32(WSAGetLastError());
            continue;
        }
        u_long nonblocking = 1;
        if (ioctlsocket(connection, FIONBIO, &nonblocking) == SOCKET_ERROR) {
            result = HRESULT_FROM_WIN32(WSAGetLastError());
            closesocket(connection);
            connection = INVALID_SOCKET;
            continue;
        }
        wchar_t numeric[NI_MAXHOST] = {};
        status = GetNameInfoW(entry->ai_addr, static_cast<socklen_t>(entry->ai_addrlen), numeric,
            ARRAYSIZE(numeric), nullptr, 0, NI_NUMERICHOST);
        transfer.serverAddress = status == 0 ? numeric : target.host;
        transfer.ReportProgress(TXT_CONNECTING_TO_SERVER, transfer.serverAddress);
        result = Receive(target, file, *entry);
        closesocket(connection);
        connection = INVALID_SOCKET;
        if (started) {
            break;
        }
    }
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (result == S_OK && !file && !transfer.ftpStream) {
        return transfer.DescribeFtpFile(target.selector);
    }
    return result;
}
