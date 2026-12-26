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

#include <winsock2.h>
#include <windows.h>
#ifndef SECURITY_WIN32
#define SECURITY_WIN32
#endif
#include <security.h>
#include <schannel.h>
#include <atomic>
#include <string>
#include <string_view>
#include <vector>

class GopherClient;

class FtpChannel {

public:
    FtpChannel(const SOCKET& connection, const std::atomic_bool& canceled);
    ~FtpChannel();
    FtpChannel(const FtpChannel&) = delete;
    FtpChannel& operator=(const FtpChannel&) = delete;
    HRESULT Secure(const std::wstring& host, FtpChannel* control = nullptr);
    HRESULT SecureGemini(const std::wstring& host, std::wstring& key);
    void CaptureSource(GopherClient& transfer);
    HRESULT ReadBytes(std::string& data, size_t length);
    HRESULT ReadLine(std::string& line, size_t limit = 65536, std::string* original = nullptr);
    HRESULT Send(std::string_view bytes);
    HRESULT Receive(char* buffer, int capacity, int& count);
    void Reset();

private:
    HRESULT Handshake(bool initial);
    HRESULT VerifyGeminiKey();
    HRESULT ReadSocket(char* buffer, int capacity, int& count) const;
    HRESULT ReceiveData(char* buffer, int capacity, int& count);
    HRESULT ReadEncrypted();
    HRESULT ReadPending();
    void KeepExtra(const SecBuffer& extra);
    HRESULT SendToken(SecBuffer& token) const;

    const SOCKET& connection;
    const std::atomic_bool& canceled;
    CredHandle credentials = {};
    CredHandle* sharedCredentials = nullptr;
    CtxtHandle context = {};
    SecPkgContext_StreamSizes sizes = {};
    std::wstring server;
    std::wstring* geminiKey = nullptr;
    GopherClient* source = nullptr;
    std::string pending;
    size_t cursor = 0;
    std::vector<char> encrypted;
    ULONG used = 0;
};
