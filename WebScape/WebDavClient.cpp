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
#include APPLICATION_HEADER
#include <shlwapi.h>
#include <xmllite.h>

using namespace NativeText;
using Microsoft::WRL::ComPtr;
using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

struct DavResponse {
    std::wstring href;
    std::wstring status;
    std::wstring propertyStatus;
    DWORD typeStatus = 0;
    bool folder = false;
    bool hasType = false;
    bool hasCollection = false;
};

static constexpr wchar_t DavNamespace[] = L"DAV:";
static constexpr char Properties[] = "<propfind xmlns=\"DAV:\"><prop><resourcetype/></prop></propfind>";

/// Takes ownership of the WinHTTP request and shares the transfer's cancellation flag.
WebDavRequest::WebDavRequest(HINTERNET handle, const std::atomic_bool& canceled)
        : handle(handle), canceled(canceled) {}

/// Closes the request before releasing the events used by its callbacks.
WebDavRequest::~WebDavRequest() {
    Close();
}

/// Returns the request handle for WinHTTP operations that inspect the response.
HINTERNET WebDavRequest::Get() const {
    return handle;
}

/// Creates completion events and registers the request as the context for WinHTTP callbacks.
HRESULT WebDavRequest::Initialize() {
    ready.attach(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    if (!ready) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    closed.attach(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(this);
    if (!closed || !WinHttpSetOption(handle, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context))) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD flags = WINHTTP_CALLBACK_FLAG_HANDLES
        | WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE
        | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE
        | WINHTTP_CALLBACK_FLAG_READ_COMPLETE
        | WINHTTP_CALLBACK_FLAG_SECURE_FAILURE
        | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR;
    if (WinHttpSetStatusCallback(handle, Notify, flags, 0) == WINHTTP_INVALID_STATUS_CALLBACK) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    registered = true;
    return S_OK;
}

/// Signals completion, read progress or failure and reports when WinHTTP releases the request handle.
void CALLBACK WebDavRequest::Notify(HINTERNET, DWORD_PTR context, DWORD status, void* info, DWORD length) {
    WebDavRequest* request = reinterpret_cast<WebDavRequest*>(context);
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
        SetEvent(request->closed.get());
        return;
    }
    if (status == WINHTTP_CALLBACK_STATUS_SECURE_FAILURE) {
        request->secureFailure = *static_cast<DWORD*>(info);
        return;
    }
    if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) {
        DWORD error = static_cast<WINHTTP_ASYNC_RESULT*>(info)->dwError;
        request->result = HRESULT_FROM_WIN32(error);
        if (error == ERROR_WINHTTP_SECURE_FAILURE) {
            DWORD flags = request->secureFailure.load();
            if (flags & WINHTTP_CALLBACK_STATUS_FLAG_CERT_REVOKED) {
                request->result = CERT_E_REVOKED;
            } else if (flags & WINHTTP_CALLBACK_STATUS_FLAG_CERT_CN_INVALID) {
                request->result = CERT_E_CN_NO_MATCH;
            } else if (flags & WINHTTP_CALLBACK_STATUS_FLAG_CERT_DATE_INVALID) {
                request->result = CERT_E_EXPIRED;
            } else if (flags & WINHTTP_CALLBACK_STATUS_FLAG_INVALID_CA) {
                request->result = SEC_E_UNTRUSTED_ROOT;
            }
        }
    } else if (status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) {
        request->received = length;
    } else if (status != WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE
            && status != WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE) {
        return;
    }
    SetEvent(request->ready.get());
}

/// Waits for the final handle notification so callbacks cannot outlive the request object.
void WebDavRequest::Close() {
    if (handle) {
        if (WinHttpCloseHandle(handle) && registered) {
            WaitForSingleObject(closed.get(), INFINITE);
        }
        handle = nullptr;
    }
}

/// Waits for the current WinHTTP operation and closes the request if the transfer is canceled.
HRESULT WebDavRequest::Wait() {
    while (!canceled) {
        DWORD wait = WaitForSingleObject(ready.get(), 150);
        if (wait == WAIT_OBJECT_0 && !canceled) {
            return result;
        }
        if (wait == WAIT_FAILED) {
            HRESULT error = HRESULT_FROM_WIN32(GetLastError());
            Close();
            return error;
        }
    }
    Close();
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Sends the optional PROPFIND body and waits for the response headers.
HRESULT WebDavRequest::Send(bool list) {
    DWORD size = list ? sizeof(Properties) - 1 : 0;
    void* data = list ? const_cast<char*>(Properties) : nullptr;
    if (!WinHttpSendRequest(handle, nullptr, 0, data, size, size, reinterpret_cast<DWORD_PTR>(this))) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HRESULT sent = Wait();
    if (FAILED(sent)) {
        return sent;
    }
    if (!WinHttpReceiveResponse(handle, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    return Wait();
}

/// Reads one response chunk and returns the byte count reported by WinHTTP.
HRESULT WebDavRequest::Read(void* data, DWORD count, DWORD& bytes) {
    if (canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (!WinHttpReadData(handle, data, count, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HRESULT read = Wait();
    if (SUCCEEDED(read)) {
        bytes = received;
    }
    return read;
}

/// Binds WebDAV requests to the current native transfer.
WebDavClient::WebDavClient(GopherClient& transfer) : transfer(transfer) {}

/// Selects a supported authentication scheme and supplies the server credentials.
HRESULT WebDavClient::Authenticate(HINTERNET request) {
    DWORD schemes = 0;
    DWORD first = 0;
    DWORD endpoint = 0;
    if (!WinHttpQueryAuthSchemes(request, &schemes, &first, &endpoint)) {
        DWORD error = GetLastError();
        if (error == ERROR_INVALID_OPERATION || error == ERROR_WINHTTP_HEADER_NOT_FOUND) {
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        }
        return HRESULT_FROM_WIN32(error);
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
    std::vector<wchar_t> text;
    HRESULT result = transfer.ftpLogin->ReadPassword(text);
    if (FAILED(result)) {
        return result;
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
WebDavStream::WebDavStream(WebDavRequest& request, GopherClient& transfer)
        : request(request),
        transfer(transfer) {}

/// Bounds the entire response and stops reading when the navigation is canceled.
HRESULT STDMETHODCALLTYPE WebDavStream::Read(void* data, ULONG count, ULONG* read) {
    if (read) {
        *read = 0;
    }
    DWORD bytes = 0;
    HRESULT result = request.Read(data, count, bytes);
    if (FAILED(result)) {
        return result;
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

/// Extracts the three-digit HTTP status from a DAV response or property status line.
static DWORD DavStatus(std::wstring_view line) {
    size_t start = line.find_first_not_of(L" \t\r\n");
    if (start == line.npos || !line.substr(start).starts_with(L"HTTP/")) {
        return 0;
    }
    start = line.find(L' ', start);
    if (start == line.npos) {
        return 0;
    }
    start = line.find_first_not_of(L' ', start);
    if (start == line.npos || line.size() - start < 3) {
        return 0;
    }
    line.remove_prefix(start);
    if (line.size() > 3 && !iswspace(line[3])) {
        return 0;
    }
    DWORD code = 0;
    for (wchar_t ch : line.substr(0, 3)) {
        if (ch < L'0' || ch > L'9') {
            return 0;
        }
        code = code * 10 + ch - L'0';
    }
    return code;
}

/// Maps a failed WebDAV status to the corresponding transfer error.
static HRESULT DavError(DWORD status) {
    switch (status) {
        case 401:
            return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
        case 403:
            return E_ACCESSDENIED;
        case 404:
        case 410:
            return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        case 405:
        case 501:
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        case 408:
        case 504:
            return HRESULT_FROM_WIN32(ERROR_WINHTTP_TIMEOUT);
        case 423:
            return HRESULT_FROM_WIN32(ERROR_LOCK_VIOLATION);
        default:
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
}

/// Resolves an absolute path or HTTP URL and checks the transport, host and port against the DAV server.
static bool ParseDavUrl(const NativeAddress& target, std::wstring_view url, NativeAddress& resource) {
    if (url.empty() || url.starts_with(L"//") || url.find_first_of(L"\\\t\r\n") != url.npos) {
        return false;
    }
    std::wstring address = AddressPrefix(target);
    if (url.starts_with('/')) {
        address += Authority(target);
    } else {
        bool secure = target.protocol == NativeProtocol::Davs || target.protocol == NativeProtocol::WebDavs;
        std::wstring_view prefix = secure ? L"https://" : L"http://";
        if (url.size() < prefix.size() || _wcsnicmp(url.data(), prefix.data(), prefix.size())) {
            return false;
        }
        url.remove_prefix(prefix.size());
    }
    address += url;
    return ParseAddress(address, resource) && target.host == resource.host && target.port == resource.port;
}

/// Checks the requested resource's status and adds only its immediate children to the listing.
HRESULT WebDavClient::AddResource(const NativeAddress& target, const std::string& base,
        const DavResponse& response, bool& found, bool& collection) {
    NativeAddress resource;
    if (response.href.empty()) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    if (!ParseDavUrl(target, response.href, resource)) {
        return S_OK;
    }
    std::string& name = resource.selector;
    if (name.ends_with('/')) {
        name.pop_back();
    }
    bool self = name.empty() ? base.empty() : name + "/" == base;
    if (!self && (!name.starts_with(base) || name.find('/', base.size()) != name.npos)) {
        return S_OK;
    }
    DWORD status = response.status.empty() ? response.typeStatus : DavStatus(response.status);
    if (status < 200 || status >= 300) {
        if (self) {
            return DavError(status);
        }
        return S_OK;
    }
    found = true;
    if (self) {
        collection = collection || response.folder;
        return S_OK;
    }
    name.erase(0, base.size());
    collection = true;
    return transfer.AddDirectoryEntry(target, name, response.folder);
}

/// Tracks the DAV element path and publishes a resource when its response element ends.
HRESULT WebDavClient::ReadListing(WebDavRequest& request, const NativeAddress& target) {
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
    DavResponse response;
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
                response = DavResponse{};
            } else if (depth == 2 && path[2] == L"propstat") {
                response.propertyStatus.clear();
                response.hasType = false;
                response.hasCollection = false;
            } else if (depth == 4
                    && path[2] == L"propstat"
                    && path[3] == L"prop"
                    && path[4] == L"resourcetype") {
                response.hasType = true;
            } else if (depth == 5
                    && path[2] == L"propstat"
                    && path[3] == L"prop"
                    && path[4] == L"resourcetype"
                    && path[5] == L"collection") {
                response.hasCollection = true;
            }
        }
        if (!depth || path[1] != L"response") {
            continue;
        }
        if (node == XmlNodeType_Text || node == XmlNodeType_CDATA) {
            std::wstring* field;
            if (depth == 3 && path[2] == L"href") {
                field = &response.href;
            } else if (depth == 3 && path[2] == L"status") {
                field = &response.status;
            } else if (depth == 4 && path[2] == L"propstat" && path[3] == L"status") {
                field = &response.propertyStatus;
            } else {
                continue;
            }
            const wchar_t* value = nullptr;
            UINT length = 0;
            result = reader->GetValue(&value, &length);
            if (FAILED(result)) {
                return result;
            }
            if (!value || length > MaximumAddressLength - field->size()) {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            field->append(value, length);
        } else if (node == XmlNodeType_EndElement && depth == 3 && path[2] == L"propstat") {
            if (response.hasType) {
                response.typeStatus = DavStatus(response.propertyStatus);
                response.folder = response.hasCollection;
            }
        } else if (node == XmlNodeType_EndElement && depth == 2) {
            result = AddResource(target, base, response, found, collection);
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
HRESULT WebDavClient::ReadBody(WebDavRequest& request, const NativeAddress& target, bool list, HANDLE file) {
    transfer.ReportProgress(TXT_DOWNLOADING_PAGE);
    if (list) {
        return ReadListing(request, target);
    }
    ULONGLONG expected = 0;
    ULONGLONG total = 0;
    DWORD length = sizeof(expected);
    DWORD query = WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64;
    BOOL known = WinHttpQueryHeaders(request.Get(), query, nullptr, &expected, &length, nullptr);
    if (!known && GetLastError() != ERROR_WINHTTP_HEADER_NOT_FOUND) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    std::vector<char> buffer(65536);
    while (!transfer.canceled) {
        DWORD bytes = 0;
        HRESULT result = request.Read(buffer.data(), static_cast<DWORD>(buffer.size()), bytes);
        if (FAILED(result)) {
            return result;
        }
        total += bytes;
        if (known && (total > expected || !bytes && total != expected)) {
            return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
        }
        if (!bytes) {
            if (file || transfer.ftpStream) {
                return S_OK;
            }
            return transfer.DescribeFtpFile(target.selector);
        }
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

/// Resolves the redirect against the current request and rejects a different origin or a direct loop.
static HRESULT DavRedirect(HINTERNET request, NativeAddress& target, const std::wstring& path, bool secure) {
    std::wstring location(MaximumAddressLength, L'\0');
    DWORD size = static_cast<DWORD>(location.size() * sizeof(wchar_t));
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, nullptr, location.data(), &size, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!size) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    std::wstring base = secure ? L"https://" : L"http://";
    base += Authority(target) + path;
    DWORD length = static_cast<DWORD>(MaximumAddressLength);
    std::wstring address(length, L'\0');
    HRESULT result = UrlCombineW(base.c_str(), location.c_str(), address.data(), &length, 0);
    if (FAILED(result)) {
        return result;
    }
    address.resize(length);
    NativeAddress next;
    if (!ParseDavUrl(target, address, next) || next.path == target.path && next.query == target.query) {
        return HRESULT_FROM_WIN32(ERROR_WINHTTP_REDIRECT_FAILED);
    }
    target = std::move(next);
    return S_OK;
}

/// Requests a directory listing or a file and handles the server response.
HRESULT WebDavClient::Request(HINTERNET connection, NativeAddress& target, bool list, HANDLE file,
        unsigned int redirects) {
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
    if (!handle) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    WebDavRequest request(handle, transfer.canceled);
    DWORD disable = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
    DWORD policy = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
    if (!WinHttpSetOption(handle, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable))
            || !WinHttpSetOption(handle, WINHTTP_OPTION_AUTOLOGON_POLICY, &policy, sizeof(policy))) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    const wchar_t* headers = L"Depth: 1\r\nContent-Type: application/xml; charset=utf-8\r\n";
    if (list && !WinHttpAddRequestHeaders(handle, headers, MAXDWORD, WINHTTP_ADDREQ_FLAG_ADD)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HRESULT result = request.Initialize();
    if (FAILED(result)) {
        return result;
    }
    DWORD status = 0;
    bool authenticated = false;
    while (!transfer.canceled) {
        DWORD length = sizeof(status);
        DWORD query = WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER;
        transfer.httpStatus = 0;
        result = request.Send(list);
        if (FAILED(result)) {
            return result;
        }
        if (!WinHttpQueryHeaders(handle, query, nullptr, &status, &length, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        transfer.httpStatus = static_cast<int>(status);
        if (status != 401) {
            break;
        }
        if (authenticated) {
            return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
        }
        result = Authenticate(handle);
        if (FAILED(result)) {
            return result;
        }
        authenticated = true;
    }
    if (transfer.canceled) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (status == 301 || status == 302 || status == 307 || status == 308 || !list && status == 303) {
        if (redirects >= 10) {
            return HRESULT_FROM_WIN32(ERROR_WINHTTP_REDIRECT_FAILED);
        }
        result = DavRedirect(handle, target, path, secure);
        if (FAILED(result)) {
            return result;
        }
        request.Close();
        return Request(connection, target, list, file, redirects + 1);
    }
    if (list
            && !target.path.empty()
            && !target.path.ends_with('/')
            && (status == 405 || status == 403 || status == 501)) {
        return S_FALSE;
    }
    if (status != (list ? 207U : 200U)) {
        return DavError(status);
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
    result = ReadBody(request, target, list, file);
    if (authenticated && SUCCEEDED(result) && (!list || result == S_OK)) {
        transfer.RememberFtpLogin();
    }
    return result;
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
        proxy = transfer.proxy.proxyHost;
        if (proxy.find(L':') != proxy.npos && proxy.front() != L'[') {
            proxy = L"[" + proxy + L"]";
        }
        proxy += L":" + std::to_wstring(transfer.proxy.proxyPort);
    }
    const wchar_t* server = proxy.empty() ? nullptr : proxy.c_str();
    HINTERNET handle = WinHttpOpen(PRODUCT_NAME, access, server, nullptr, WINHTTP_FLAG_ASYNC);
    HttpHandle session(handle, WinHttpCloseHandle);
    if (!handle
            || !WinHttpSetTimeouts(handle, NetworkTimeout, NetworkTimeout, NetworkTimeout, NetworkTimeout)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    transfer.ReportProgress(TXT_CONNECTING_TO_SERVER, target.host);
    std::wstring host = Authority(target, false);
    HttpHandle connection(WinHttpConnect(handle, host.c_str(), target.port, 0), WinHttpCloseHandle);
    if (!connection) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    NativeAddress resource = target;
    if (!file) {
        HRESULT result = Request(connection.get(), resource, true, nullptr);
        if (result != S_FALSE) {
            return result;
        }
    }
    return Request(connection.get(), resource, false, file);
}
