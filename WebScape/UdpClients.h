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

#include "GopherClient.h"
#include <ws2tcpip.h>
#include <vector>

class FspClient {

public:
    explicit FspClient(GopherClient& transfer);
    ~FspClient();
    FspClient(const FspClient&) = delete;
    FspClient& operator=(const FspClient&) = delete;
    HRESULT Fetch(const NativeAddress& target, HANDLE file);

private:
    static constexpr BYTE Error = 0x40;
    static constexpr BYTE GetDirectory = 0x41;
    static constexpr BYTE GetFile = 0x42;
    static constexpr BYTE Goodbye = 0x4A;
    static constexpr BYTE Stat = 0x4D;
    static constexpr size_t HeaderSize = 12;
    static constexpr size_t BlockSize = 1024;

    HRESULT Transfer(const NativeAddress& target, HANDLE file);
    HRESULT Send(BYTE command, DWORD offset, std::string_view path) const;
    HRESULT Request(BYTE command, DWORD offset, std::string_view path);
    HRESULT ReadDirectory(const NativeAddress& target, const std::string& path);
    HRESULT ReadFile(const std::string& path, DWORD size, HANDLE file, bool known = true);

    GopherClient& transfer;
    SOCKET connection = INVALID_SOCKET;
    WORD key = 0;
    WORD sequence = 0;
    bool started = false;
    std::vector<char> buffer;
    std::string reply;
};

class TftpClient {

public:
    explicit TftpClient(GopherClient& transfer);
    ~TftpClient();
    TftpClient(const TftpClient&) = delete;
    TftpClient& operator=(const TftpClient&) = delete;
    HRESULT Fetch(const NativeAddress& target, HANDLE file);

private:
    static constexpr int DataSize = 512;
    static constexpr int HeaderSize = 4;
    static constexpr DWORD FirstRetry = 1000;
    static constexpr DWORD LastRetry = 8000;

    HRESULT Receive(const NativeAddress& target, HANDLE file, const ADDRINFOEXW& server);
    HRESULT SendPacket() const;
    HRESULT WriteBlock(const NativeAddress& target, HANDLE file, char* data, DWORD size);

    GopherClient& transfer;
    SOCKET connection = INVALID_SOCKET;
    SOCKADDR_INET peer = {};
    int peerSize = 0;
    bool started = false;
    bool carriageReturn = false;
    std::string packet;
};
