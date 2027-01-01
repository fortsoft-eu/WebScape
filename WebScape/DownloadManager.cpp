/**
 * This is open-source software licensed under the terms of the MIT License.
 *
 * Copyright (c) 2026-2027 Petr Červinka - FortSoft <cervinka@fortsoft.eu>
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

#include "DownloadManager.h"
#include "DownloadFormat.h"
#include "ConnectionStatus.h"
#include "GopherClient.h"
#include "Localization.h"
#include "DownloadsForm.h"
#include "SettingsStorage.h"
#include "WebScape.h"
#include <shobjidl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <filesystem>
#include <cerrno>
#include <iterator>

using Microsoft::WRL::ComPtr;

static const COMDLG_FILTERSPEC WebPageFormats[] = {
    COMDLG_FILTERSPEC{ L"HTML + CSS + JavaScript (*.html; *.htm)", L"*.html;*.htm" },
    COMDLG_FILTERSPEC{ L"MHTML (*.mhtml; *.mht)", L"*.mhtml;*.mht" },
    COMDLG_FILTERSPEC{ L"HTML (*.html; *.htm)", L"*.html;*.htm" }
};

static const COREWEBVIEW2_SAVE_AS_KIND WebPageKinds[] = {
    COREWEBVIEW2_SAVE_AS_KIND_COMPLETE,
    COREWEBVIEW2_SAVE_AS_KIND_SINGLE_FILE,
    COREWEBVIEW2_SAVE_AS_KIND_HTML_ONLY
};

/// Keeps the localized save error on the tab until the dialog closes, then starts the usual notice timer.
void ShowSaveError(HWND owner, ConnectionStatus* connection, const wchar_t* message) {
    std::wstring caption(message);
    size_t line = caption.find_first_of(L"\r\n");
    if (line != std::wstring::npos) {
        size_t next = caption.find_first_not_of(L"\r\n", line);
        caption.replace(line, next - line, L" ");
    }
    if (connection) {
        connection->SetHoveredLink(L"");
        connection->SetMessage(caption.c_str(), true);
    }
    MessageBoxW(GetAncestor(owner, GA_ROOT), message, PRODUCT_NAME, MB_OK | MB_ICONERROR);
    if (connection) {
        connection->Acknowledge(caption.c_str());
    }
}

/// Reports an error while resolving or remembering a save folder.
static void DiagnoseSaveFolder(HRESULT result) {
    if (FAILED(result)) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": remembering/restoring the save folder failed: 0x%08X\n",
            static_cast<unsigned int>(result));
        OutputDebugStringW(message);
    }
}

/// Resolves the last-used folder or the appropriate Windows known folder.
std::wstring ResolveSaveFolder(SaveFolder folder) {
    bool screenshot = folder == SaveFolder::Screenshots;
    std::wstring path = screenshot ? ReadScreenshotFolder() : ReadDownloadFolder();
    DWORD attributes = path.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && attributes & FILE_ATTRIBUTE_DIRECTORY) {
        return path;
    }
    PWSTR defaultPath = nullptr;
    REFKNOWNFOLDERID known = screenshot ? FOLDERID_Pictures : FOLDERID_Downloads;
    HRESULT result = SHGetKnownFolderPath(known, KF_FLAG_CREATE, nullptr, &defaultPath);
    path.clear();
    if (SUCCEEDED(result)) {
        path = defaultPath;
    }
    CoTaskMemFree(defaultPath);
    DiagnoseSaveFolder(result);
    return path;
}

/// Stores the chosen parent folder for downloads or screenshots.
void RememberSaveFolder(SaveFolder folder, const std::wstring& path) {
    std::wstring directory = std::filesystem::path(path).parent_path().native();
    bool saved;
    if (folder == SaveFolder::Screenshots) {
        saved = SaveScreenshotFolder(directory);
    } else {
        saved = SaveDownloadFolder(directory);
    }
    DiagnoseSaveFolder(saved ? S_OK : E_FAIL);
}

/// Starts the native save dialog in the current download folder.
static void SetDownloadDialogFolder(IFileDialog* dialog, const std::wstring& directory) {
    if (!directory.empty()) {
        ComPtr<IShellItem> folder;
        HRESULT result = SHCreateItemFromParsingName(directory.c_str(), nullptr, IID_PPV_ARGS(&folder));
        if (SUCCEEDED(result)) {
            result = dialog->SetFolder(folder.Get());
        }
        DiagnoseSaveFolder(result);
    }
}

/// Selects a parent folder and suggests an unused name for the incoming directory tree.
static HRESULT ChooseDownloadDirectory(HWND owner, const std::wstring& name, DownloadRecord& record) {
    if (!ValidDownloadName(name)) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
    }
    ComPtr<IFileOpenDialog> dialog;
    HRESULT result = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (SUCCEEDED(result)) {
        result = dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    }
    if (SUCCEEDED(result)) {
        dialog->SetTitle(record.address.c_str());
        SetDownloadDialogFolder(dialog.Get(), ResolveSaveFolder(SaveFolder::Downloads));
        result = dialog->Show(GetAncestor(owner, GA_ROOT));
    }
    ComPtr<IShellItem> item;
    if (SUCCEEDED(result)) {
        result = dialog->GetResult(&item);
    }
    PWSTR selected = nullptr;
    if (SUCCEEDED(result)) {
        result = item->GetDisplayName(SIGDN_FILESYSPATH, &selected);
    }
    if (SUCCEEDED(result)) {
        result = BuildDownloadPath(selected, name, record.path, {}, &GetDownloadsForm());
        if (SUCCEEDED(result)) {
            RememberSaveFolder(SaveFolder::Downloads, record.path);
        }
    }
    CoTaskMemFree(selected);
    return result;
}

/// Runs the native save dialog for a download or a web page.
static HRESULT ChooseFilePath(HWND owner, const std::wstring& suggested, std::wstring& path,
        const std::wstring& extension, UINT* fileType) {
    bool html = fileType != nullptr;
    ComPtr<IFileSaveDialog> dialog;
    HRESULT result = CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (SUCCEEDED(result)) {
        result = dialog->SetOptions(FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT);
    }
    std::wstring directory;
    if (SUCCEEDED(result)) {
        directory = ResolveSaveFolder(SaveFolder::Downloads);
        std::filesystem::path name(PathFindFileNameW(suggested.c_str()));
        if (html) {
            name.replace_extension(L".html");
        }
        std::filesystem::path fileName = AvailableDownloadName(directory, name, {}, &GetDownloadsForm());
        if (fileName.empty()) {
            fileName = AvailableDownloadName({}, name);
        }
        if (html) {
            fileName.replace_extension();
        }
        result = dialog->SetFileName(fileName.c_str());
    }
    if (SUCCEEDED(result) && html) {
        result = dialog->SetFileTypes(ARRAYSIZE(WebPageFormats), WebPageFormats);
        if (SUCCEEDED(result)) {
            result = dialog->SetFileTypeIndex(1);
        }
        if (SUCCEEDED(result)) {
            result = dialog->SetDefaultExtension(L"html");
        }
    }
    if (SUCCEEDED(result)) {
        SetDownloadDialogFolder(dialog.Get(), directory);
        result = dialog->Show(GetAncestor(owner, GA_ROOT));
    }
    if (SUCCEEDED(result) && html) {
        result = dialog->GetFileTypeIndex(fileType);
        if (SUCCEEDED(result) && (*fileType == 0 || *fileType > ARRAYSIZE(WebPageKinds))) {
            result = E_UNEXPECTED;
        }
    }
    ComPtr<IShellItem> item;
    if (SUCCEEDED(result)) {
        result = dialog->GetResult(&item);
    }
    PWSTR selected = nullptr;
    if (SUCCEEDED(result)) {
        result = item->GetDisplayName(SIGDN_FILESYSPATH, &selected);
    }
    if (SUCCEEDED(result)) {
        std::filesystem::path destination(selected);
        std::filesystem::path folder = destination.parent_path();
        std::filesystem::path confirmed = destination.filename();
        std::filesystem::path name = DownloadName(confirmed.native(), extension);
        result = BuildDownloadPath(folder, name, path, confirmed, &GetDownloadsForm());
        if (SUCCEEDED(result)) {
            RememberSaveFolder(SaveFolder::Downloads, path);
        }
    }
    CoTaskMemFree(selected);
    return result;
}

/// Shows the native download dialog for a file with a suggested name.
HRESULT ChooseDownloadPath(HWND owner, const std::wstring& suggested, std::wstring& path,
        const std::wstring& extension) {
    std::wstring base = AvailableDownloadName({}, PathFindFileNameW(suggested.c_str())).native();
    if (!ValidDownloadName(base)) {
        base = L"download";
    }
    std::wstring name = DownloadName(base, extension);
    if (!ValidDownloadName(name)) {
        name = L"download" + extension;
    }
    return ChooseFilePath(owner, name, path, extension, nullptr);
}

/// Discards only the temporary files belonging to this individual download.
DownloadStage::~DownloadStage() {
    Detach();
    if (!path.empty()) {
        DeleteFileW(path.c_str());
        DeleteFileW((path + L".crdownload").c_str());
    }
    if (!directory.empty()) {
        RemoveDirectoryW(directory.c_str());
    }
}

/// Reserves a separate temporary location for validation before replacing the selected file.
HRESULT DownloadStage::Prepare(std::wstring& file) {
    wchar_t temporary[MAX_PATH + 1] = {};
    DWORD length = GetTempPathW(ARRAYSIZE(temporary), temporary);
    if (!length || length >= ARRAYSIZE(temporary)) {
        return HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME);
    }
    GUID id = {};
    HRESULT result = CoCreateGuid(&id);
    wchar_t name[40] = {};
    if (FAILED(result) || !StringFromGUID2(id, name, ARRAYSIZE(name))) {
        return E_FAIL;
    }
    std::wstring folder = std::wstring(temporary) + name;
    if (!CreateDirectoryW(folder.c_str(), nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    directory = std::move(folder);
    path = directory + L"\\content.part";
    file = path;
    return S_OK;
}

/// Receives a single untyped response without repeating the request or guessing the file type.
HRESULT DownloadStage::Start(DownloadManager* manager, ICoreWebView2DownloadStartingEventArgs* arguments,
        ICoreWebView2DownloadOperation* download) {
    std::wstring file;
    HRESULT result = Prepare(file);
    if (FAILED(result)) {
        return result;
    }
    operation = download;
    result = arguments->put_ResultFilePath(file.c_str());
    if (SUCCEEDED(result)) {
        result = operation->add_BytesReceivedChanged(manager, &bytesToken);
    }
    if (SUCCEEDED(result)) {
        result = operation->add_StateChanged(manager, &stateToken);
    }
    return result;
}

/// Uses the prefix as soon as it is readable, including short files at completion.
HRESULT DownloadStage::Inspect(std::wstring& extension) const {
    COREWEBVIEW2_DOWNLOAD_STATE state = COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    HRESULT result = operation->get_State(&state);
    if (FAILED(result)) {
        return result;
    }
    if (state == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED) {
        return HRESULT_FROM_WIN32(ERROR_OPERATION_ABORTED);
    }
    if (state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        return ReadDownloadHeader(path, extension, true);
    }
    INT64 bytes = 0;
    result = operation->get_BytesReceived(&bytes);
    if (FAILED(result)) {
        return result;
    }
    if (bytes > 0 && bytes < static_cast<INT64>(DownloadHeaderSize) && HasFinalFile(bytes)) {
        return ReadDownloadHeader(path, extension, true);
    }
    if (bytes >= static_cast<INT64>(DownloadHeaderSize)) {
        result = ReadDownloadHeader(path + L".crdownload", extension, false);
        if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
            result = ReadDownloadHeader(path, extension, false);
        }
        if (SUCCEEDED(result)) {
            return result;
        }
    }
    return E_PENDING;
}

/// Checks that WebView has finished renaming and released the complete staged file.
bool DownloadStage::HasFinalFile(INT64 size) const {
    std::wstring partial = path + L".crdownload";
    if (GetFileAttributesW(partial.c_str()) != INVALID_FILE_ATTRIBUTES
            || GetLastError() != ERROR_FILE_NOT_FOUND) {
        return false;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    BY_HANDLE_FILE_INFORMATION info = {};
    bool ready = GetFileInformationByHandle(file, &info)
        && !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        && info.nNumberOfLinks == 1
        && info.nFileSizeHigh == static_cast<DWORD>(size >> 32)
        && info.nFileSizeLow == static_cast<DWORD>(size);
    CloseHandle(file);
    return ready;
}

/// Publishes the file under the confirmed name and applies the Windows attachment policy.
HRESULT DownloadStage::Publish(const std::wstring& destination, const std::wstring& address) {
    std::wstring checked;
    HRESULT result = BuildDownloadPath(directory, PathFindFileNameW(destination.c_str()), checked);
    if (FAILED(result)) {
        return result;
    }
    if (checked != path && !MoveFileExW(path.c_str(), checked.c_str(), MOVEFILE_WRITE_THROUGH)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    path = std::move(checked);
    result = CheckDownloadAttachment(path, address);
    if (FAILED(result)) {
        return result;
    }
    DWORD flags = MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH | MOVEFILE_REPLACE_EXISTING;
    if (!MoveFileExW(path.c_str(), destination.c_str(), flags)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    path.clear();
    return S_OK;
}

/// Stops prefix notifications before ownership passes to the downloads list.
void DownloadStage::Detach() {
    if (operation && bytesToken.value) {
        operation->remove_BytesReceivedChanged(bytesToken);
        bytesToken = {};
    }
    if (operation && stateToken.value) {
        operation->remove_StateChanged(stateToken);
        stateToken = {};
    }
    operation.Reset();
}

/// Stops a transfer whose save dialog was canceled.
void DownloadStage::Cancel() {
    ComPtr<ICoreWebView2DownloadOperation> download = operation;
    Detach();
    if (download) {
        download->Cancel();
    }
}

/// Cancels the pending download or Save As request.
static void CancelRequest(const DownloadRequest& request) {
    if (request.transfer) {
        request.transfer->Cancel();
    } else if (request.stage) {
        request.stage->Cancel();
    } else if (request.page) {
        request.page->put_Cancel(TRUE);
    } else if (request.arguments) {
        request.arguments->put_Cancel(TRUE);
    }
}

/// Registers WebView event handlers for downloads and the save dialog.
HRESULT DownloadManager::Initialize(ICoreWebView2* webView, HWND parent, RequestPolicy* rules) {
    owner = parent;
    policy = rules;
    HRESULT result = webView->QueryInterface(IID_PPV_ARGS(&browser));
    if (SUCCEEDED(result)) {
        result = browser->add_IsDefaultDownloadDialogOpenChanged(this, &dialogToken);
    }
    if (SUCCEEDED(result)) {
        result = browser->add_WebResourceResponseReceived(this, &responseToken);
    }
    if (SUCCEEDED(result)) {
        result = browser->add_DownloadStarting(this, &token);
    }
    return result;
}

/// Saves standalone images from the loaded response and delegates other pages to WebView.
HRESULT DownloadManager::ShowPageSave(ICoreWebView2ShowSaveAsUICompletedHandler* callback,
        const ImageDocument& document) {
    if (document.response) {
        return SavePageImage(&document);
    }
    if (!pageBrowser) {
        HRESULT result = browser.As(&pageBrowser);
        if (SUCCEEDED(result)) {
            result = pageBrowser->add_SaveAsUIShowing(this, &pageToken);
        }
        if (FAILED(result)) {
            pageBrowser.Reset();
            return result;
        }
    }
    return pageBrowser->ShowSaveAsUI(callback);
}

/// Queues a native save prompt and notifies the browser window.
HRESULT DownloadManager::QueuePrompt(const DownloadRequest& request) {
    try {
        pending.push_back(request);
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        CancelRequest(request);
        if (request.deferral) {
            request.deferral->Complete();
        }
        return E_OUTOFMEMORY;
    }
    if (request.stage) {
        pending.back().lastProgress = GetTickCount64();
        if (!SetTimer(owner, DownloadHeaderTimer, DOWNLOAD_SAMPLE_INTERVAL, nullptr)) {
            HRESULT result = HRESULT_FROM_WIN32(GetLastError());
            pending.pop_back();
            CancelRequest(request);
            return result;
        }
    }
    if (PostMessageW(owner, DownloadPromptMessage, TRUE, 0)) {
        return S_OK;
    }
    HRESULT result = HRESULT_FROM_WIN32(GetLastError());
    pending.pop_back();
    CancelRequest(request);
    if (request.deferral) {
        request.deferral->Complete();
    }
    return result;
}

/// Checks the request policy before starting a native download.
HRESULT DownloadManager::QueueGopher(const std::wstring& address, bool fromAddress, bool initiated) {
    if (!policy || !policy->AllowsLink(address, initiated)) {
        return E_ACCESSDENIED;
    }
    bool restored = !restoredAddress.empty() && restoredAddress == address;
    if (restored) {
        restoredAddress.clear();
        if (HasCompleted(address)) {
            return S_FALSE;
        }
    }
    if (active.source.address == address) {
        return S_OK;
    }
    for (const DownloadRequest& request : pending) {
        if (request.source.address == address) {
            return S_OK;
        }
    }
    if (IsWorkingOffline()) {
        return HRESULT_FROM_WIN32(ERROR_NETWORK_UNREACHABLE);
    }
    DownloadRequest request;
    request.containerId = policy->Container().id;
    request.source.address = address;
    request.checkHistory = restored;
    request.fromAddress = fromAddress;
    request.transfer = std::make_shared<GopherClient>(address, owner, policy->Container());
    GopherClient::BeginDownload(request.transfer, owner);
    return QueuePrompt(request);
}

/// Remembers the restored tab address for duplicate download detection.
void DownloadManager::SetRestoredAddress(const std::wstring& address) {
    restoredAddress = address;
}

/// Handles a new WebView download and queues its save prompt.
HRESULT STDMETHODCALLTYPE DownloadManager::Invoke(ICoreWebView2*,
    ICoreWebView2DownloadStartingEventArgs* arguments) {
    ComPtr<ICoreWebView2DownloadOperation> operation;
    HRESULT result = arguments->get_DownloadOperation(&operation);
    PWSTR address = nullptr;
    if (SUCCEEDED(result)) {
        result = operation->get_Uri(&address);
    }
    if (address && IsNativeAddress(GopherClient::DisplayAddress(address))) {
        CoTaskMemFree(address);
        return arguments->put_Cancel(TRUE);
    }
    bool allowed = SUCCEEDED(result) && address && policy && policy->Allows(address);
    bool fromAddress = allowed
        && SendMessageW(owner, DownloadResponseMessage, 0, reinterpret_cast<LPARAM>(address));
    bool restored = allowed
        && !restoredAddress.empty()
        && (restoredAddress == address || policy->GetPage() == address);
    if (restored) {
        restoredAddress.clear();
        if (HasCompleted(address)) {
            CoTaskMemFree(address);
            return arguments->put_Cancel(TRUE);
        }
    }
    if (!allowed) {
        CoTaskMemFree(address);
        result = arguments->put_Cancel(TRUE);
        PostMessageW(owner, DownloadPromptMessage, FALSE, 0);
        return result;
    }
    DownloadRequest request;
    request.containerId = policy->Container().id;
    request.checkHistory = restored;
    request.fromAddress = fromAddress;
    request.source.address = address;
    INT64 size = 0;
    if (SUCCEEDED(operation->get_TotalBytesToReceive(&size))) {
        request.source.size = size;
        for (std::vector<DownloadSource>::reverse_iterator source = sources.rbegin();
                source != sources.rend();
                ++source) {
            if (source->address == address && source->size == size) {
                request.source = *source;
                request.sourcePage = policy->GetPage();
                request.site = policy->GetSite();
                sources.erase(std::prev(source.base()));
                break;
            }
        }
    }
    CoTaskMemFree(address);
    request.operation = operation;
    PWSTR suggested = nullptr;
    PWSTR mime = nullptr;
    result = arguments->get_ResultFilePath(&suggested);
    if (SUCCEEDED(result) && suggested) {
        request.suggested = suggested;
        result = arguments->put_Handled(TRUE);
    } else {
        result = E_FAIL;
    }
    CoTaskMemFree(suggested);
    if (SUCCEEDED(operation->get_MimeType(&mime)) && mime) {
        request.extension = DownloadExtension(mime);
    }
    CoTaskMemFree(mime);
    if (SUCCEEDED(result) && request.extension.empty()) {
        request.stage = std::make_shared<DownloadStage>();
        result = request.stage->Start(this, arguments, operation.Get());
    } else if (SUCCEEDED(result)) {
        request.arguments = arguments;
        result = arguments->GetDeferral(&request.deferral);
    }
    if (FAILED(result)) {
        arguments->put_Cancel(TRUE);
        PostMessageW(owner, DownloadPromptMessage, FALSE, 0);
        return result;
    }
    return QueuePrompt(request);
}

/// Reads a response header while releasing the buffer allocated by WebView.
static std::wstring GetDownloadHeader(ICoreWebView2HttpResponseHeaders* headers, const wchar_t* name) {
    PWSTR value = nullptr;
    headers->GetHeader(name, &value);
    std::wstring text = value ? value : L"";
    CoTaskMemFree(value);
    return text;
}

/// Records validators of HTTP GET responses that can be downloaded by byte range.
HRESULT STDMETHODCALLTYPE DownloadManager::Invoke(ICoreWebView2*,
        ICoreWebView2WebResourceResponseReceivedEventArgs* arguments) {
    ComPtr<ICoreWebView2WebResourceRequest> request;
    ComPtr<ICoreWebView2WebResourceResponseView> response;
    ComPtr<ICoreWebView2HttpResponseHeaders> headers;
    int status = 0;
    if (FAILED(arguments->get_Response(&response))
            || FAILED(response->get_StatusCode(&status))
            || status != 200
            || FAILED(response->get_Headers(&headers))) {
        return S_OK;
    }
    std::wstring etag = GetDownloadHeader(headers.Get(), L"ETag");
    std::wstring ranges = GetDownloadHeader(headers.Get(), L"Accept-Ranges");
    std::wstring encoding = GetDownloadHeader(headers.Get(), L"Content-Encoding");
    if (etag.size() < 2
            || etag.front() != L'"'
            || etag.back() != L'"'
            || etag.find(L'"', 1) != etag.size() - 1
            || _wcsicmp(ranges.c_str(), L"bytes")
            || !encoding.empty() && _wcsicmp(encoding.c_str(), L"identity")) {
        return S_OK;
    }
    std::wstring length = GetDownloadHeader(headers.Get(), L"Content-Length");
    wchar_t* end = nullptr;
    errno = 0;
    INT64 size = wcstoll(length.c_str(), &end, 10);
    if (size <= 0 || *end || errno == ERANGE || FAILED(arguments->get_Request(&request))) {
        return S_OK;
    }
    PWSTR method = nullptr;
    PWSTR uri = nullptr;
    HRESULT result = request->get_Method(&method);
    if (SUCCEEDED(result)) {
        result = request->get_Uri(&uri);
    }
    if (SUCCEEDED(result) && method && !wcscmp(method, L"GET") && uri) {
        std::wstring address(uri);
        if (address.starts_with(L"https://") || address.starts_with(L"http://")) {
            if (sources.size() == 32) {
                sources.erase(sources.begin());
            }
            sources.push_back(DownloadSource{ address, etag, size });
        }
    }
    CoTaskMemFree(uri);
    CoTaskMemFree(method);
    return S_OK;
}

/// Resumes the save prompt when WebView makes the first bytes or the finished file available.
HRESULT STDMETHODCALLTYPE DownloadManager::Invoke(ICoreWebView2DownloadOperation* sender, IUnknown*) {
    for (DownloadRequest& request : pending) {
        if (request.stage && request.operation.Get() == sender) {
            request.lastProgress = GetTickCount64();
            if (owner && !prompting) {
                PostMessageW(owner, DownloadPromptMessage, TRUE, 0);
            }
            break;
        }
    }
    return S_OK;
}

/// Closes the WebView's default download dialog if it opens.
HRESULT STDMETHODCALLTYPE DownloadManager::Invoke(ICoreWebView2*, IUnknown*) {
    BOOL opened = FALSE;
    HRESULT result = browser->get_IsDefaultDownloadDialogOpen(&opened);
    if (SUCCEEDED(result) && opened) {
        result = browser->CloseDefaultDownloadDialog();
    }
    return result;
}

/// Defers the page save and queues the application's native prompt.
HRESULT STDMETHODCALLTYPE DownloadManager::Invoke(ICoreWebView2*,
    ICoreWebView2SaveAsUIShowingEventArgs* arguments) {
    DownloadRequest request;
    request.containerId = policy->Container().id;
    request.page = arguments;
    request.source.address = policy->GetPage();
    HRESULT result = arguments->GetDeferral(&request.deferral);
    if (SUCCEEDED(result)) {
        result = arguments->put_SuppressDefaultDialog(TRUE);
    }
    if (FAILED(result)) {
        CancelRequest(request);
        if (request.deferral) {
            request.deferral->Complete();
        }
        return result;
    }
    return QueuePrompt(request);
}

/// Saves an image document directly, without starting a second WebView download.
HRESULT DownloadManager::SavePageImage(const ImageDocument* document) {
    if (savingImage) {
        return S_OK;
    }
    PWSTR source = nullptr;
    HRESULT result = browser->get_Source(&source);
    if (SUCCEEDED(result)) {
        savingImage = Microsoft::WRL::Make<ImageSaver>();
        if (savingImage) {
            std::wstring address(source);
            savingImage->Start(browser.Get(), owner, address, address, PageImageReadyMessage, true, document);
        } else {
            result = E_OUTOFMEMORY;
        }
    }
    CoTaskMemFree(source);
    return result;
}

/// Prompts for the pending image once and records the completed save in download history.
void DownloadManager::PromptImage(bool deferred, ConnectionStatus* connection) {
    if (savingImage) {
        ComPtr<ImageSaver> saving;
        saving.Swap(savingImage);
        saving->Prompt(connection, deferred ? this : nullptr);
        saving->Close();
    }
}

/// Chooses and assigns the path and file type for a saved web page.
HRESULT DownloadManager::ChoosePagePath(ICoreWebView2SaveAsUIShowingEventArgs* arguments) {
    PWSTR mime = nullptr;
    HRESULT result = arguments->get_ContentMimeType(&mime);
    if (SUCCEEDED(result) && mime && !_wcsnicmp(mime, L"image/", 6)) {
        CoTaskMemFree(mime);
        result = arguments->put_Cancel(TRUE);
        if (SUCCEEDED(result)) {
            return SavePageImage(nullptr);
        }
        return result;
    }
    bool html = mime && (!_wcsicmp(mime, L"text/html") || !_wcsicmp(mime, L"application/xhtml+xml"));
    std::wstring extension;
    if (!html && mime) {
        extension = DownloadExtension(mime);
    }
    CoTaskMemFree(mime);
    PWSTR suggested = nullptr;
    if (SUCCEEDED(result)) {
        result = arguments->get_SaveAsFilePath(&suggested);
    }
    std::wstring path;
    COREWEBVIEW2_SAVE_AS_KIND kind = COREWEBVIEW2_SAVE_AS_KIND_DEFAULT;
    if (SUCCEEDED(result)) {
        const wchar_t* name;
        if (suggested && *suggested) {
            name = suggested;
        } else {
            name = PRODUCT_NAME;
        }
        if (html) {
            UINT fileType = 0;
            result = ChooseFilePath(owner, name, path, {}, &fileType);
            if (SUCCEEDED(result)) {
                kind = WebPageKinds[fileType - 1];
            }
        } else {
            result = ChooseDownloadPath(owner, name, path, extension);
        }
    }
    CoTaskMemFree(suggested);
    if (SUCCEEDED(result)) {
        if (owner) {
            result = arguments->put_SaveAsFilePath(path.c_str());
        } else {
            result = HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
    }
    if (SUCCEEDED(result)) {
        result = arguments->put_Kind(kind);
    }
    if (SUCCEEDED(result)) {
        result = arguments->put_AllowReplace(TRUE);
    }
    return result;
}

/// Prompts for a download path and adds the operation to the Downloads window.
HRESULT DownloadManager::PromptDownload(bool keepPopup, ConnectionStatus* connection) {
    if (active.transfer) {
        DownloadRecord record;
        record.containerId = active.containerId;
        record.address = active.source.address;
        std::wstring extension = active.extension;
        std::wstring suggested = GopherClient::FileName(record.address, extension);
        HRESULT result;
        if (GopherClient::IsScpDirectory(record.address)) {
            record.fromAddress = active.fromAddress;
            result = ChooseDownloadDirectory(owner, suggested, record);
        } else {
            result = ChooseDownloadPath(owner, suggested, record.path, extension);
        }
        if (FAILED(result)) {
            return result;
        }
        if (!owner) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        return GetDownloadsForm().AddGopher(record, active.transfer, connection);
    }
    std::wstring path;
    HRESULT result = ChooseDownloadPath(owner, active.suggested, path, active.extension);
    if (FAILED(result)) {
        return result;
    }
    if (!owner) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (!active.stage && !active.source.etag.empty()) {
        DownloadRecord record;
        record.containerId = active.containerId;
        record.address = active.source.address;
        record.path = path;
        record.total = active.source.size;
        record.etag = active.source.etag;
        record.page = active.sourcePage;
        record.site = active.site;
        result = GetDownloadsForm().AddResumable(record, connection);
        if (result != E_PENDING) {
            active.arguments->put_Cancel(TRUE);
            return result;
        }
    }
    if (active.stage) {
        COREWEBVIEW2_DOWNLOAD_STATE state = COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
        result = active.operation->get_State(&state);
        if (state == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED) {
            return HRESULT_FROM_WIN32(ERROR_OPERATION_ABORTED);
        }
        keepPopup = keepPopup && state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    } else {
        result = active.arguments->put_ResultFilePath(path.c_str());
    }
    if (SUCCEEDED(result)) {
        if (keepPopup) {
            ++popupDownloads;
        }
        result = GetDownloadsForm().Add(active, path, keepPopup ? this : nullptr, connection);
        if (SUCCEEDED(result) && active.stage) {
            active.stage->Detach();
        }
        if (FAILED(result) && keepPopup) {
            --popupDownloads;
        }
    }
    return result;
}

/// Rechecks stalled transfers for file type information before timing them out and notifying the owner.
void DownloadManager::CheckPendingHeaders() {
    ULONGLONG now = GetTickCount64();
    bool waiting = false;
    for (DownloadRequest& request : pending) {
        if (!request.stage || request.headerStatus != E_PENDING) {
            continue;
        }
        if (now - request.lastProgress < NetworkTimeout) {
            waiting = true;
            continue;
        }
        request.headerStatus = request.stage->Inspect(request.extension);
        if (request.headerStatus == E_PENDING) {
            request.headerStatus = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            request.stage->Cancel();
        }
        PostMessageW(owner, DownloadPromptMessage, TRUE, 0);
    }
    if (!waiting) {
        KillTimer(owner, DownloadHeaderTimer);
    }
}

/// Rechecks downloads that waited for their tab, including transfers still awaiting their first bytes.
void DownloadManager::DeferPrompts() {
    for (DownloadRequest& request : pending) {
        if (!request.fromAddress) {
            request.checkHistory = true;
        }
    }
}

/// Checks the download history associated with this tab.
bool DownloadManager::HasCompleted(const std::wstring& address) const {
    return !address.empty() && policy && GetDownloadsForm().HasCompleted(address, policy->Container().id);
}

/// Distinguishes save requests from notifications that only release a download popup.
bool DownloadManager::HasPendingPrompt() const {
    return !pending.empty();
}

/// Keeps a hidden popup alive until the last prompt and transfer have finished.
bool DownloadManager::CanClosePopup() const {
    return !prompting && pending.empty() && popupDownloads == 0;
}

/// Reads the interruption reason before canceling a staged download can replace it.
static std::wstring DownloadError(const DownloadRequest& request, HRESULT result) {
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return L"";
    }
    if (request.transfer && result == HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP)) {
        if (!request.transfer->ServerStatus().empty()) {
            return request.transfer->ServerStatus();
        }
        return T(TXT_THE_SERVER_SENT_AN_INVALID_RESPONSE);
    }
    if (result == HRESULT_FROM_WIN32(ERROR_OPERATION_ABORTED) && request.operation) {
        COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE;
        if (SUCCEEDED(request.operation->get_InterruptReason(&reason))
                && reason != COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE) {
            if (reason == COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED) {
                INT64 received = 0;
                if (FAILED(request.operation->get_BytesReceived(&received))
                        || received >= request.source.size) {
                    return T(TXT_CANCELED);
                }
                reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_CONTENT_LENGTH_MISMATCH;
            }
            return T(TXT_INTERRUPTED) + DownloadsForm::InterruptText(reason);
        }
    }
    wchar_t message[128] = {};
    swprintf_s(message, T(TXT_THE_DOWNLOAD_COULD_NOT_BE_PREPARED_HRESULT_0X),
        static_cast<unsigned int>(result));
    return message;
}

/// Processes the next deferred native save prompt.
bool DownloadManager::Prompt(bool keepPopup, ConnectionStatus* connection) {
    if (prompting || !owner || pending.empty()) {
        return false;
    }
    ComPtr<DownloadManager> lifetime(this);
    HRESULT readiness = S_OK;
    std::vector<DownloadRequest>::iterator next = pending.begin();
    while (next != pending.end()) {
        if (next->checkHistory && HasCompleted(next->source.address)) {
            readiness = HRESULT_FROM_WIN32(ERROR_CANCELLED);
            break;
        }
        if (next->transfer) {
            readiness = next->transfer->DownloadStatus(next->extension);
            if (readiness == HRESULT_FROM_WIN32(ERROR_CANCELLED) && connection) {
                int statusCode = next->transfer->HttpStatus();
                if (statusCode >= 400) {
                    connection->SetMessage(ConnectionStatus::HttpStatusMessage(statusCode).c_str());
                } else {
                    connection->SetMessage(T(TXT_CANCELED));
                }
            }
        } else if (next->stage) {
            if (next->headerStatus == E_PENDING) {
                next->headerStatus = next->stage->Inspect(next->extension);
            }
            readiness = next->headerStatus;
        } else {
            readiness = S_OK;
        }
        if (readiness != E_PENDING) {
            break;
        }
        ++next;
    }
    if (next == pending.end()) {
        return false;
    }
    prompting = true;
    active = std::move(*next);
    pending.erase(next);
    HRESULT result = readiness;
    if (SUCCEEDED(result)) {
        if (active.page) {
            result = ChoosePagePath(active.page.Get());
        } else {
            result = PromptDownload(keepPopup, connection);
        }
    }
    if (FAILED(result)) {
        std::wstring message = DownloadError(active, result);
        CancelRequest(active);
        if (owner && active.transfer && GopherClient::IsScpDirectory(active.source.address)) {
            SendMessageW(owner, DownloadResponseMessage, static_cast<WPARAM>(result),
                reinterpret_cast<LPARAM>(active.source.address.c_str()));
        }
        if (owner && !message.empty()) {
            ShowSaveError(owner, connection, message.c_str());
        }
    }
    if (active.deferral) {
        active.deferral->Complete();
    }
    active = {};
    prompting = false;
    if (!pending.empty() && owner) {
        PostMessageW(owner, DownloadPromptMessage, TRUE, 0);
    }
    return CanClosePopup();
}

/// Releases the popup download reference and signals completion when appropriate.
void DownloadManager::FinishPopupDownload() {
    --popupDownloads;
    if (owner && !popupDownloads) {
        PostMessageW(owner, DownloadPromptMessage, FALSE, 0);
    }
}

/// Detaches download handlers and completes pending requests during closure.
void DownloadManager::Close() {
    if (owner) {
        KillTimer(owner, DownloadHeaderTimer);
    }
    owner = nullptr;
    if (savingImage) {
        savingImage->Close();
        savingImage.Reset();
    }
    if (pageBrowser && pageToken.value) {
        pageBrowser->remove_SaveAsUIShowing(pageToken);
        pageToken = {};
    }
    if (browser && responseToken.value) {
        browser->remove_WebResourceResponseReceived(responseToken);
        responseToken = {};
    }
    sources.clear();
    if (browser && token.value) {
        browser->remove_DownloadStarting(token);
        token = {};
    }
    if (browser && dialogToken.value) {
        browser->remove_IsDefaultDownloadDialogOpenChanged(dialogToken);
        dialogToken = {};
    }
    for (const DownloadRequest& request : pending) {
        CancelRequest(request);
        if (request.deferral) {
            request.deferral->Complete();
        }
    }
    pending.clear();
    pageBrowser.Reset();
    browser.Reset();
    policy.Reset();
}
