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
#include "FtpChannel.h"
#include <libssh2.h>
#include <libssh2_sftp.h>
#include <vector>

struct FtpCredentials {
    HRESULT ReadPassword(std::vector<char>& buffer) const;
    HRESULT ReadPassword(std::vector<wchar_t>& buffer) const;

    std::wstring userName;
    std::vector<char> protectedPassword;
};

struct FtpSession {
    std::wstring server;
    std::wstring serverKey;
    unsigned short ftpsPort = 0;
    std::atomic_bool requiresTls = false;
    std::atomic<std::shared_ptr<const FtpCredentials>> credentials;
};

enum class FtpEntryType {
    Unknown,
    File,
    Directory
};

class FtpClient {

public:
    FtpClient(GopherClient& transfer, SOCKET control);
    ~FtpClient();
    FtpClient(const FtpClient&) = delete;
    FtpClient& operator=(const FtpClient&) = delete;
    HRESULT Fetch(const NativeAddress& target, HANDLE file);
    static std::string_view EntryName(std::string_view line, bool machine, FtpEntryType& type);

private:
    HRESULT ReadResponse();
    HRESULT Command(const std::string& command);
    HRESULT SendPassword();
    HRESULT Login(const NativeAddress& target);
    HRESULT ChangeDirectory(std::string_view path);
    HRESULT OpenData(const NativeAddress& target);
    HRESULT ReceiveData(const NativeAddress& target, HANDLE file, const std::string* preview = nullptr,
        bool machine = true);
    HRESULT FetchFile(const NativeAddress& target, const std::string& name, HANDLE file);
    HRESULT StartTransfer(const NativeAddress& target, const std::string& command);
    HRESULT ResponseError(HRESULT result) const;
    void CloseData();

    GopherClient& transfer;
    SOCKET control;
    SOCKET data = INVALID_SOCKET;
    FtpChannel controlChannel;
    FtpChannel dataChannel;
    int code = 0;
    std::string buffered;
    std::string response;
};

class SshClient {

public:
    explicit SshClient(GopherClient& transfer);
    ~SshClient();
    SshClient(const SshClient&) = delete;
    SshClient& operator=(const SshClient&) = delete;
    HRESULT Fetch(NativeAddress& target, SOCKET& connection, HANDLE file);

private:
    struct ScpEntry {
        char type = 0;
        INT64 size = 0;
        std::wstring name;
    };

    int Handshake(SOCKET connection);
    HRESULT VerifyServer();
    HRESULT Authenticate();
    HRESULT ReadDirectory(const NativeAddress& target, const std::string& path);
    HRESULT ReadFile(const std::string& path, HANDLE file);
    HRESULT ReadScp(const std::string& path, HANDLE file);
    HRESULT AcknowledgeScp() const;
    HRESULT ReadScpEntry(ScpEntry& entry) const;
    HRESULT ReceiveScpData(INT64 remaining, HANDLE file, const std::string& path);
    void SaveScpTree(HRESULT& result);
    HRESULT SaveScpFile(std::wstring path, INT64 size);
    HRESULT SaveScpDirectory(const std::wstring& directory, unsigned int depth);
    HRESULT FinishScp() const;
    HRESULT TransferError() const;

    GopherClient& transfer;
    LIBSSH2_SESSION* session = nullptr;
    LIBSSH2_CHANNEL* channel = nullptr;
    LIBSSH2_SFTP* sftp = nullptr;
    LIBSSH2_SFTP_HANDLE* handle = nullptr;
    size_t scpEntries = 0;
};

class FtpLoginForm {

public:
    bool Show(HWND owner, const std::wstring& server, FtpCredentials& input);

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static void Layout(HWND window);
    bool Initialize(HWND window);
    bool ReadInput(HWND window) const;

    std::wstring caption;
    FtpCredentials* credentials = nullptr;
};
