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

#include <windows.h>
#include <string>
#include <vector>

inline constexpr DWORD NetworkLogPreload = 64 * 1024;

struct NetworkLogPosition {
    FILETIME modified = {};
    DWORD volume = 0;
    UINT64 file = 0;
    LONGLONG offset = 0;
};

void LogBlockedRequest(const std::wstring& page, const std::wstring& address, const wchar_t* layer);
std::wstring FormatBlockedRequest(const std::wstring& page, const std::wstring& address,
    const wchar_t* layer);
void AppendNetworkLog(const std::wstring& text);
HRESULT ReadNetworkLog(NetworkLogPosition& position, std::wstring& text, bool& append,
    bool fromStart = false);
std::wstring NetworkLogPath();
void LogNetworkDiagnostic(const std::wstring& message);

inline constexpr UINT_PTR BLOCKED_REQUESTS_TIMER = 1;

struct BlockedRequest {
    std::wstring domain;
    std::wstring address;
    std::wstring layer;
    size_t count = 1;
};

void RecordBlockedRequest(const std::wstring& page, const std::wstring& address, const wchar_t* layer);
void StoreBlockedRequest(const std::wstring& page, const std::wstring& address, const wchar_t* layer);
const std::vector<BlockedRequest>& BlockedRequestsForSite(const std::wstring& site);
void WatchBlockedRequests(HWND window);
void UnwatchBlockedRequests(HWND window);
void FinishBlockedRequestsUpdate(HWND window);
