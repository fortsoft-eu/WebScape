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

#include "WebDavClient.h"
#include "FtpClient.h"
#include "WebScape.h"
#include <xmllite.h>

using namespace NativeText;
using Microsoft::WRL::ComPtr;
using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

static constexpr wchar_t DavNamespace[] = L"DAV:";
static constexpr char Properties[] = "<propfind xmlns=\"DAV:\"><prop><resourcetype/></prop></propfind>";

/// Binds WebDAV requests to the current native transfer.
WebDavClient::WebDavClient(GopherClient& transfer) : transfer(transfer) {}

/// Selects a supported authentication scheme and supplies the server credentials.
HRESULT WebDavClient::Authenticate(HINTERNET request) {
    DWORD schemes = 0;
    DWORD first = 0;
    DWORD endpoint = 0;
    if (!WinHttpQueryAuthSchemes(request, &schemes, &first, &endpoint)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD scheme = WINHTTP_AUTH_SCHEME_DIGEST;
    if (!(schemes & scheme)) {
        scheme = WINHTTP_AUTH_SCHEME_BASIC;
    }
    if (endpoint != WINHTTP_AUTH_TARGET_SERVER || !(schemes & scheme)) {
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    if (!transfer.ftpLogin) {
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    std::vector<char> password;
    HRESULT result = transfer.ftpLogin->ReadPassword(password);
    if (FAILED(result)) {
        return result;
    }
    int size = static_cast<int>(password.size());
    std::vector<wchar_t> text(size);
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, password.data(), -1, text.data(), size);
    SecureZeroMemory(password.data(), password.size());
    if (!length) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    BOOL set = WinHttpSetCredentials(request, endpoint, scheme, transfer.ftpLogin->userName.c_str(),
        text.data(), nullptr);
    if (set) {
        result = S_OK;
    } else {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    SecureZeroMemory(text.data(), text.size() * sizeof(wchar_t));
    return result;
}

/// Supplies the XML reader with the next available part of the multistatus response.
WebDavStream::WebDavStream(HINTERNET request, GopherClient& transfer)
        : request(request),
        transfer(transfer) {}

/// Bounds the entire response and stops reading when the navigation is canceled.
HRESULT STDMETHODCALLTYPE WebDavStream::Read(void* data, ULONG count, ULONG* read) {
    if (read) {
        *read = 0;
    }
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    DWORD bytes = 0;
    if (!WinHttpReadData(request, data, count, &bytes)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    received += bytes;
    if (received > 32 * 1024 * 1024) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    if (bytes) {
        try {
            transfer.AppendSource(std::string_view(static_cast<const char*>(data), bytes));
        } catch (const std::exception& error) {
            OutputDebugStringA(error.what());
            return E_OUTOFMEMORY;
        }
    }
    if (read) {
        *read = bytes;
    }
    if (bytes || !count) {
        return S_OK;
    }
    return S_FALSE;
}

/// Keeps the response stream read-only.
HRESULT STDMETHODCALLTYPE WebDavStream::Write(const void*, ULONG, ULONG* written) {
    if (written) {
        *written = 0;
    }
    return STG_E_ACCESSDENIED;
}

/// Extracts the child resource name from a WebDAV response URL.
static std::string ResourceName(std::string url) {
    url.resize(std::min(url.find_first_of("?#"), url.size()));
    size_t authority = url.find("://");
    if (authority != url.npos) {
        size_t slash = url.find('/', authority + 3);
        if (slash == url.npos) {
            return {};
        }
        url.erase(0, slash);
    }
    std::string path;
    if (!DecodeSelector(url, path)) {
        return {};
    }
    if (path.starts_with('/')) {
        path.erase(0, 1);
    }
    if (path.ends_with('/')) {
        path.pop_back();
    }
    return path;
}

/// Adds only direct descendants of this collection to the common directory listing.
HRESULT WebDavClient::AddResource(const NativeAddress& target, const std::string& base,
        const std::wstring& url, bool folder, bool& collection) {
    std::string name = ResourceName(Utf8(url));
    if (name.empty() || name + "/" == base) {
        collection = collection || folder;
        return S_OK;
    }
    if (!name.starts_with(base)) {
        return S_OK;
    }
    name.erase(0, base.size());
    collection = true;
    return transfer.AddDirectoryEntry(target, name, folder);
}

/// Tracks the DAV element path and publishes a resource when its response element ends.
HRESULT WebDavClient::ReadListing(HINTERNET request, const NativeAddress& target) {
    ComPtr<WebDavStream> stream = Microsoft::WRL::Make<WebDavStream>(request, transfer);
    if (!stream) {
        return E_OUTOFMEMORY;
    }
    ComPtr<IXmlReader> reader;
    HRESULT result = CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void**>(reader.GetAddressOf()),
        nullptr);
    if (SUCCEEDED(result)) {
        result = reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit);
    }
    if (SUCCEEDED(result)) {
        result = reader->SetProperty(XmlReaderProperty_MaxElementDepth, 32);
    }
    if (SUCCEEDED(result)) {
        result = reader->SetInput(stream.Get());
    }
    if (FAILED(result)) {
        return result;
    }
    std::string base = target.selector;
    if (!base.empty() && !base.ends_with('/')) {
        base += '/';
    }
    bool collection = base.empty() || target.selector.ends_with('/');
    bool found = false;
    bool folder = false;
    std::wstring href;
    std::wstring path[6];
    XmlNodeType node = XmlNodeType_None;
    while ((result = reader->Read(&node)) == S_OK) {
        if (transfer.canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        UINT depth = 0;
        result = reader->GetDepth(&depth);
        if (FAILED(result)) {
            return result;
        }
        if (depth >= ARRAYSIZE(path)) {
            continue;
        }
        if (node == XmlNodeType_Element) {
            const wchar_t* uri = nullptr;
            const wchar_t* name = nullptr;
            result = reader->GetNamespaceUri(&uri, nullptr);
            if (SUCCEEDED(result)) {
                result = reader->GetLocalName(&name, nullptr);
            }
            if (FAILED(result)) {
                return result;
            }
            path[depth] = uri && !wcscmp(uri, DavNamespace) ? name : L"";
            if (!depth && path[0] != L"multistatus") {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            if (depth == 1) {
                href.clear();
                folder = false;
            }
        }
        if (!depth || path[1] != L"response") {
            continue;
        }
        if (depth == 3 && path[2] == L"href" && (node == XmlNodeType_Text || node == XmlNodeType_CDATA)) {
            const wchar_t* value = nullptr;
            UINT length = 0;
            result = reader->GetValue(&value, &length);
            if (FAILED(result)) {
                return result;
            }
            if (!value || length > MaximumAddressLength - href.size()) {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            href.append(value, length);
        } else if (depth == 5
                && node == XmlNodeType_Element
                && path[2] == L"propstat"
                && path[3] == L"prop"
                && path[4] == L"resourcetype"
                && path[5] == L"collection") {
            folder = true;
        } else if (depth == 1 && node == XmlNodeType_EndElement) {
            found = true;
            result = AddResource(target, base, href, folder, collection);
            if (FAILED(result)) {
                return result;
            }
        }
    }
    if (FAILED(result)) {
        return result;
    }
    if (!found) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    if (!collection) {
        return S_FALSE;
    }
    return transfer.FormatDirectory(target, true);
}

/// Retains the response headers supplied by WinHTTP for the final WebDAV resource.
void WebDavClient::ReadHeaders(HINTERNET request) {
    transfer.sourceHeaders.clear();
    transfer.sourceBytes.clear();
    transfer.sourceOverflow = false;
    DWORD size = 0;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, nullptr, nullptr, &size, nullptr);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || !size || size > 1024 * 1024) {
        return;
    }
    std::wstring headers(size / sizeof(wchar_t), L'\0');
    BOOL obtained = WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, nullptr, headers.data(),
        &size, nullptr);
    if (obtained) {
        headers.resize(size / sizeof(wchar_t));
        transfer.sourceHeaders = Utf8(headers);
    }
}

/// Reads the directory from the network stream or delivers a preview or download.
HRESULT WebDavClient::ReadBody(HINTERNET request, const NativeAddress& target, bool list, HANDLE file) {
    transfer.ReportProgress(TXT_DOWNLOADING_PAGE);
    if (list) {
        return ReadListing(request, target);
    }
    std::vector<char> buffer(65536);
    while (!transfer.canceled) {
        DWORD bytes = 0;
        BOOL received = WinHttpReadData(request, buffer.data(), static_cast<DWORD>(buffer.size()), &bytes);
        if (!received) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        if (!bytes) {
            if (file || transfer.ftpStream) {
                return S_OK;
            }
            return transfer.DescribeFtpFile(target.selector);
        }
        HRESULT result;
        if (file) {
            result = transfer.WriteData(file, buffer.data(), bytes);
        } else {
            result = transfer.WriteFtpData(target.selector, buffer.data(), bytes);
        }
        if (result != S_OK) {
            return result;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Requests a directory listing or a file and handles the server response.
HRESULT WebDavClient::Request(HINTERNET connection, const NativeAddress& target, bool list, HANDLE file) {
    std::wstring path = L"/" + DecodeText(target.path);
    if (!target.query.empty()) {
        path += L"?" + DecodeText(target.query);
    }
    DWORD flags = WINHTTP_FLAG_ESCAPE_DISABLE;
    if (secure) {
        flags |= WINHTTP_FLAG_SECURE;
    }
    const wchar_t* verb = list ? L"PROPFIND" : L"GET";
    const wchar_t* accepted[] = { L"text/plain", L"text/html;q=0.9", L"*/*;q=0.8", nullptr };
    const wchar_t** types = list || file ? nullptr : accepted;
    HINTERNET handle = WinHttpOpenRequest(connection, verb, path.c_str(), nullptr, nullptr, types, flags);
    HttpHandle request(handle, WinHttpCloseHandle);
    if (!handle) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD disable = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
    DWORD policy = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
    if (!WinHttpSetOption(handle, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable))
            || !WinHttpSetOption(handle, WINHTTP_OPTION_AUTOLOGON_POLICY, &policy, sizeof(policy))) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    const wchar_t* headers = L"Depth: 1\r\nContent-Type: application/xml; charset=utf-8\r\n";
    DWORD size = list ? sizeof(Properties) - 1 : 0;
    DWORD status = 0;
    bool authenticated = false;
    while (!transfer.canceled) {
        DWORD length = sizeof(status);
        DWORD query = WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER;
        BOOL sent = WinHttpSendRequest(handle, list ? headers : nullptr, list ? -1L : 0,
            list ? const_cast<char*>(Properties) : nullptr, size, size, 0);
        if (!sent
                || !WinHttpReceiveResponse(handle, nullptr)
                || !WinHttpQueryHeaders(handle, query, nullptr, &status, &length, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        if (status != 401) {
            break;
        }
        if (authenticated) {
            return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
        }
        HRESULT result = Authenticate(handle);
        if (FAILED(result)) {
            return result;
        }
        authenticated = true;
    }
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (list && !target.path.empty() && !target.path.ends_with('/')) {
        if (status == 301 || status == 302 || status == 307 || status == 308) {
            NativeAddress directory = target;
            directory.path += '/';
            directory.selector += '/';
            return Request(connection, directory, true, nullptr);
        }
        if (status == 405 || status == 403 || status == 501) {
            return S_FALSE;
        }
    }
    if (status == 404) {
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    if (status == 403) {
        return E_ACCESSDENIED;
    }
    if (status != (list ? 207U : 200U)) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    if (authenticated) {
        transfer.RememberFtpLogin();
    }
    if (!list) {
        wchar_t type[1024] = {};
        DWORD length = sizeof(type);
        BOOL found = WinHttpQueryHeaders(handle, WINHTTP_QUERY_CONTENT_TYPE, nullptr, type, &length, nullptr);
        if (found) {
            transfer.readerType = Utf8(type);
        }
    }
    if (!file) {
        ReadHeaders(handle);
    }
    return ReadBody(handle, target, list, file);
}

/// Opens the WinHTTP session and connection for the selected WebDAV scheme.
HRESULT WebDavClient::Fetch(const NativeAddress& target, HANDLE file) {
    secure = target.protocol == NativeProtocol::Davs || target.protocol == NativeProtocol::WebDavs;
    DWORD access = WINHTTP_ACCESS_TYPE_NO_PROXY;
    std::wstring proxy;
    if (transfer.proxy.proxyMode == ProxyMode::Manual) {
        if (transfer.proxy.proxyProtocol != ProxyProtocol::Http) {
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        }
        access = WINHTTP_ACCESS_TYPE_NAMED_PROXY;
        proxy = transfer.proxy.proxyHost + L":" + std::to_wstring(transfer.proxy.proxyPort);
    }
    HINTERNET handle = WinHttpOpen(PRODUCT_NAME, access, proxy.empty() ? nullptr : proxy.c_str(), nullptr, 0);
    HttpHandle session(handle, WinHttpCloseHandle);
    if (!handle
            || !WinHttpSetTimeouts(handle, NetworkTimeout, NetworkTimeout, NetworkTimeout, NetworkTimeout)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    transfer.ReportProgress(TXT_CONNECTING_TO_SERVER, target.host);
    HttpHandle connection(WinHttpConnect(handle, target.host.c_str(), target.port, 0), WinHttpCloseHandle);
    if (!connection) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    if (!file) {
        HRESULT result = Request(connection.get(), target, true, nullptr);
        if (result != S_FALSE) {
            return result;
        }
    }
    return Request(connection.get(), target, false, file);
}
