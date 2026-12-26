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
#include <winhttp.h>

class WebDavStream final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ISequentialStream> {

public:
    WebDavStream(HINTERNET request, GopherClient& transfer);
    HRESULT STDMETHODCALLTYPE Read(void* data, ULONG count, ULONG* read) override;
    HRESULT STDMETHODCALLTYPE Write(const void* data, ULONG count, ULONG* written) override;

private:
    HINTERNET request;
    GopherClient& transfer;
    size_t received = 0;
};

class WebDavClient {

public:
    explicit WebDavClient(GopherClient& transfer);
    HRESULT Fetch(const NativeAddress& target, HANDLE file);

private:
    HRESULT Request(HINTERNET connection, const NativeAddress& target, bool list, HANDLE file);
    HRESULT Authenticate(HINTERNET request);
    HRESULT ReadListing(HINTERNET request, const NativeAddress& target);
    HRESULT AddResource(const NativeAddress& target, const std::string& base, const std::wstring& url,
        bool folder, bool& collection);
    void ReadHeaders(HINTERNET request);
    HRESULT ReadBody(HINTERNET request, const NativeAddress& target, bool list, HANDLE file);

    GopherClient& transfer;
    bool secure = false;
};
