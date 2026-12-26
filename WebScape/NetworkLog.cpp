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

#include "NetworkLog.h"
#include APPLICATION_HEADER
#include "Localization.h"
#include <shlobj.h>
#include <urlmon.h>
#include <wrl.h>
#include <winrt/base.h>
#include <new>
#include <map>
#include "NetworkRules.h"

using RequestKey = std::pair<std::wstring, std::wstring>;

struct SiteBlockedRequests {
    std::vector<BlockedRequest> entries;
    std::map<RequestKey, size_t> index;
};

static constexpr UINT BLOCKED_REQUESTS_UPDATE_INTERVAL = 80;
static std::map<std::wstring, SiteBlockedRequests> Requests;
static std::map<HWND, bool> Watchers;

static std::wstring LogPath;

/// Reports a network log file error to the debugger.
static void DiagnoseNetworkLog(DWORD error) {
    wchar_t message[128] = {};
    swprintf_s(message, PRODUCT_NAME L": network log file operation failed: %lu\n", error);
    OutputDebugStringW(message);
}

/// Resolves the local path of the application's network log.
std::wstring NetworkLogPath() {
    if (!LogPath.empty()) {
        return LogPath;
    }
    PWSTR localData = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localData);
    if (FAILED(result)) {
        DiagnoseNetworkLog(static_cast<DWORD>(result));
        return {};
    }
    std::wstring directory = std::wstring(localData) + L"\\" PRODUCT_PATH;
    CoTaskMemFree(localData);
    int error = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (error != ERROR_SUCCESS && error != ERROR_ALREADY_EXISTS) {
        DiagnoseNetworkLog(error);
        return {};
    }
    LogPath = directory + L"\\Network.log";
    return LogPath;
}

/// Prepares a text value for inclusion in a single log entry.
static std::wstring LogField(const std::wstring& value) {
    std::wstring result = value;
    for (wchar_t& character : result) {
        if (character < L' ') {
            character = L' ';
        }
    }
    return result;
}

/// Extracts and formats the host for the network log.
static std::wstring LogDomain(const std::wstring& address) {
    Microsoft::WRL::ComPtr<IUri> uri;
    HRESULT result = CreateUri(address.c_str(), Uri_CREATE_CANONICALIZE, 0, &uri);
    BSTR host = nullptr;
    if (SUCCEEDED(result)) {
        result = uri->GetHost(&host);
    }
    std::wstring domain = SUCCEEDED(result) && host ? host : L"";
    SysFreeString(host);
    return LogField(domain);
}

/// Appends a UTF-8 entry to the network log.
void AppendNetworkLog(const std::wstring& line) {
    if (line.empty()) {
        return;
    }
    std::wstring path = NetworkLogPath();
    if (path.empty()) {
        return;
    }
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line.c_str(),
        static_cast<int>(line.size()), nullptr, 0, nullptr, nullptr);
    if (size == 0) {
        DiagnoseNetworkLog(GetLastError());
        return;
    }
    std::string bytes(size, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line.c_str(), static_cast<int>(line.size()),
        bytes.data(), size, nullptr, nullptr);
    HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        DiagnoseNetworkLog(GetLastError());
        return;
    }
    DWORD written = 0;
    BOOL success = WriteFile(file, bytes.data(), size, &written, nullptr);
    if (!success || written != static_cast<DWORD>(size)) {
        DiagnoseNetworkLog(success ? ERROR_WRITE_FAULT : GetLastError());
    }
    CloseHandle(file);
}

/// Logs a blocked network request with its source page and blocker.
void LogBlockedRequest(const std::wstring& page, const std::wstring& address, const wchar_t* layer) {
    AppendNetworkLog(FormatBlockedRequest(page, address, layer));
}

/// Builds a timestamped log entry for a blocked request.
std::wstring FormatBlockedRequest(const std::wstring& page, const std::wstring& address,
    const wchar_t* layer) {
    SYSTEMTIME time = {};
    GetLocalTime(&time);
    wchar_t timestamp[40] = {};
    swprintf_s(timestamp, L"%04u-%02u-%02u %02u:%02u:%02u.%03u", time.wYear, time.wMonth, time.wDay,
        time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
    return std::wstring(timestamp) + T(TXT_BLOCKED) + layer
        + T(TXT_DOMAIN_DOMENA_LABEL) + LogDomain(address)
        + T(TXT_LOG_ADDRESS_FIELD) + LogField(address)
        + T(TXT_LOG_SOURCE_FIELD) + LogField(page) + L"\r\n";
}

/// Writes a diagnostic message to the network log.
void LogNetworkDiagnostic(const std::wstring& message) {
    SYSTEMTIME time = {};
    GetLocalTime(&time);
    wchar_t timestamp[40] = {};
    swprintf_s(timestamp, L"%04u-%02u-%02u %02u:%02u:%02u.%03u", time.wYear, time.wMonth, time.wDay,
        time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
    std::wstring line = std::wstring(timestamp) + L" [uBlock Origin] " + message + L"\r\n";
    AppendNetworkLog(line);
}

/// Starts at a complete line when the preload limit cuts through a UTF-8 entry.
static size_t FirstLogEntry(const std::string& bytes) {
    size_t newline = bytes.find('\n');
    if (newline != std::string::npos && newline + 1 < bytes.size()) {
        return newline + 1;
    }
    size_t start = 1;
    while (start < bytes.size() && (bytes[start] & 0xC0) == 0x80) {
        ++start;
    }
    return start;
}

/// Reads the tail on first use and only the appended bytes on subsequent updates.
HRESULT ReadNetworkLog(NetworkLogPosition& position, std::wstring& text, bool& append,
        bool fromStart) try {
    std::wstring path = NetworkLogPath();
    if (path.empty()) {
        return E_FAIL;
    }
    winrt::file_handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE
        | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, nullptr));
    if (!file) {
        DWORD error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND) {
            return HRESULT_FROM_WIN32(error);
        }
        if (!position.offset) {
            return S_FALSE;
        }
        position = {};
        append = false;
        text.clear();
        return S_OK;
    }
    BY_HANDLE_FILE_INFORMATION info = {};
    if (!GetFileInformationByHandle(file.get(), &info)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    NetworkLogPosition next;
    next.volume = info.dwVolumeSerialNumber;
    next.file = static_cast<UINT64>(info.nFileIndexHigh) << 32 | info.nFileIndexLow;
    next.modified = info.ftLastWriteTime;
    LARGE_INTEGER size = {};
    size.HighPart = info.nFileSizeHigh;
    size.LowPart = info.nFileSizeLow;
    next.offset = size.QuadPart;
    bool same = position.volume == next.volume && position.file == next.file;
    if (same
            && position.offset == next.offset
            && CompareFileTime(&position.modified, &next.modified) == 0) {
        return S_FALSE;
    }
    LONGLONG added = next.offset - position.offset;
    append = same && position.offset && added > 0 && added <= NetworkLogPreload;
    LARGE_INTEGER start = {};
    if (append) {
        start.QuadPart = position.offset;
    } else if (!fromStart && next.offset > NetworkLogPreload) {
        start.QuadPart = next.offset - NetworkLogPreload - 1;
    }
    if (!SetFilePointerEx(file.get(), start, nullptr, FILE_BEGIN)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    bool limited = fromStart && next.offset > NetworkLogPreload;
    DWORD count = limited ? NetworkLogPreload : static_cast<DWORD>(next.offset - start.QuadPart);
    std::string bytes(count, '\0');
    DWORD read = 0;
    if (!ReadFile(file.get(), bytes.data(), count, &read, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (read != count) {
        return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
    }
    if (limited) {
        size_t newline = bytes.rfind('\n');
        if (newline != std::string::npos) {
            bytes.resize(newline + 1);
        } else {
            size_t last = bytes.size() - 1;
            while (last && (bytes[last] & 0xC0) == 0x80) {
                --last;
            }
            if (static_cast<BYTE>(bytes[last]) >= 0xC0) {
                bytes.resize(last);
            }
        }
    }
    size_t first = count > NetworkLogPreload ? FirstLogEntry(bytes) : 0;
    int length = static_cast<int>(bytes.size() - first);
    text.resize(length);
    if (length) {
        int decoded = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data() + first, length,
            text.data(), length);
        if (!decoded) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        text.resize(decoded);
    }
    position = next;
    return S_OK;
} catch (const std::bad_alloc&) {
    return E_OUTOFMEMORY;
}

/// Writes a block to the network log and records it for the site exceptions view.
void RecordBlockedRequest(const std::wstring& page, const std::wstring& address, const wchar_t* layer) {
    LogBlockedRequest(page, address, layer);
    /// Counts a block for the active site and schedules a refresh of its exceptions list.
    StoreBlockedRequest(page, address, layer);
}

/// Adds or updates the blocked request in the per-site index.
void StoreBlockedRequest(const std::wstring& page, const std::wstring& address, const wchar_t* layer) {
    std::wstring site = CanonicalDomain(page);
    std::wstring domain;
    if (address.starts_with(L"ws://") || address.starts_with(L"wss://")) {
        domain = CanonicalDomain(L"http" + address.substr(2));
    } else {
        domain = CanonicalDomain(address);
    }
    if (site.empty() || domain.empty()) {
        return;
    }
    SiteBlockedRequests& requests = Requests[site];
    RequestKey key(address, layer);
    std::map<RequestKey, size_t>::iterator existing = requests.index.find(key);
    if (existing == requests.index.end()) {
        requests.index.emplace(key, requests.entries.size());
        requests.entries.push_back(BlockedRequest{ domain, address, layer });
    } else {
        ++requests.entries[existing->second].count;
    }
    for (std::pair<HWND const, bool>& watcher : Watchers) {
        if (watcher.second) {
            continue;
        }
        watcher.second = SetTimer(watcher.first, BLOCKED_REQUESTS_TIMER, BLOCKED_REQUESTS_UPDATE_INTERVAL,
            nullptr) != 0;
        if (!watcher.second) {
            OutputDebugStringW(PRODUCT_NAME L": scheduling the blocked requests display failed.\n");
        }
    }
}

/// Returns the blocked requests recorded for the requested site.
const std::vector<BlockedRequest>& BlockedRequestsForSite(const std::wstring& site) {
    static const std::vector<BlockedRequest> empty;
    std::map<std::wstring, SiteBlockedRequests>::const_iterator found = Requests.find(site);
    if (found == Requests.end()) {
        return empty;
    }
    return found->second.entries;
}

/// Registers a window for coalesced updates to the blocked-request list.
void WatchBlockedRequests(HWND window) {
    Watchers.emplace(window, false);
}

/// Removes the window and cancels any queued refresh.
void UnwatchBlockedRequests(HWND window) {
    /// Stops the refresh timer and allows the next notification.
    FinishBlockedRequestsUpdate(window);
    Watchers.erase(window);
}

/// Finishes a batch of blocked request updates and notifies the observers.
void FinishBlockedRequestsUpdate(HWND window) {
    std::map<HWND, bool>::iterator watcher = Watchers.find(window);
    if (watcher != Watchers.end() && watcher->second) {
        KillTimer(window, BLOCKED_REQUESTS_TIMER);
        watcher->second = false;
    }
}
