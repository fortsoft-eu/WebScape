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

#include "DownloadManager.h"
#include "DownloadFormat.h"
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
    bool saved = folder == SaveFolder::Screenshots
        ? SaveScreenshotFolder(directory)
        : SaveDownloadFolder(directory);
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
        std::filesystem::path directory(selected);
        record.path = (directory / AvailableDownloadName(directory, name)).native();
        RememberSaveFolder(SaveFolder::Downloads, record.path);
    }
    CoTaskMemFree(selected);
    return result;
}

/// Runs the native save dialog for a download or a web page.
static HRESULT ChooseFilePath(HWND owner, const std::wstring& suggested, bool html, std::wstring& path,
    UINT* fileType) {
    ComPtr<IFileSaveDialog> dialog;
    HRESULT result = CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (SUCCEEDED(result)) {
        result = dialog->SetOptions(FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT);
    }
    std::wstring directory;
    if (SUCCEEDED(result)) {
        directory = ResolveSaveFolder(SaveFolder::Downloads);
        std::filesystem::path fileName(PathFindFileNameW(suggested.c_str()));
        if (html) {
            fileName.replace_extension(L".html");
        }
        fileName = AvailableDownloadName(std::filesystem::path(directory), fileName);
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
        path = selected;
        RememberSaveFolder(SaveFolder::Downloads, path);
    }
    CoTaskMemFree(selected);
    return result;
}

/// Shows the native download dialog for a file with a suggested name.
HRESULT ChooseDownloadPath(HWND owner, const std::wstring& suggested, std::wstring& path,
        const std::wstring& extension) {
    std::wstring name = DownloadName(suggested, extension);
    HRESULT result = ChooseFilePath(owner, name, false, path, nullptr);
    if (SUCCEEDED(result)) {
        std::filesystem::path destination = DownloadName(path, extension);
        if (destination.native() != path) {
            std::filesystem::path directory = destination.parent_path();
            std::filesystem::path file = destination.filename();
            path = (directory / AvailableDownloadName(directory, file)).native();
        }
    }
    return result;
}

/// Cancels the pending download or Save As request.
static void CancelRequest(const DownloadRequest& request) {
    if (request.page) {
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

/// Starts the page's Save As operation with the application's callback.
HRESULT DownloadManager::ShowPageSave(ICoreWebView2ShowSaveAsUICompletedHandler* callback) {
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
    pending.push_back(request);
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
HRESULT DownloadManager::QueueGopher(const std::wstring& address) {
    if (!policy || !policy->Allows(address)) {
        return E_ACCESSDENIED;
    }
    if (!restoredAddress.empty() && restoredAddress == address) {
        restoredAddress.clear();
        if (GetDownloadsForm().HasCompleted(address)) {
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
    DownloadRequest request;
    request.source.address = address;
    request.transfer = std::make_shared<GopherClient>(address, owner);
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
    if (allowed && !restoredAddress.empty() && (restoredAddress == address || policy->GetPage() == address)) {
        restoredAddress.clear();
        if (GetDownloadsForm().HasCompleted(address)) {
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
    INT64 size = 0;
    if (SUCCEEDED(operation->get_TotalBytesToReceive(&size))) {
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
    request.arguments = arguments;
    result = arguments->put_Handled(TRUE);
    if (SUCCEEDED(result)) {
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
    request.page = arguments;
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
HRESULT DownloadManager::SavePageImage(ICoreWebView2SaveAsUIShowingEventArgs* arguments) {
    HRESULT result = arguments->put_Cancel(TRUE);
    if (FAILED(result) || savingImage) {
        return result;
    }
    PWSTR source = nullptr;
    result = browser->get_Source(&source);
    if (SUCCEEDED(result)) {
        savingImage = Microsoft::WRL::Make<ImageSaver>();
        if (savingImage) {
            std::wstring address(source);
            savingImage->Start(browser.Get(), owner, address, address, PageImageReadyMessage, true);
        } else {
            result = E_OUTOFMEMORY;
        }
    }
    CoTaskMemFree(source);
    return result;
}

/// Prompts for the pending image once and records the completed save in download history.
void DownloadManager::PromptImage() {
    if (savingImage) {
        ComPtr<ImageSaver> saving;
        saving.Swap(savingImage);
        saving->Prompt(RecordImageDownload);
        saving->Close();
    }
}

/// Chooses and assigns the path and file type for a saved web page.
HRESULT DownloadManager::ChoosePagePath(ICoreWebView2SaveAsUIShowingEventArgs* arguments) {
    PWSTR mime = nullptr;
    HRESULT result = arguments->get_ContentMimeType(&mime);
    if (SUCCEEDED(result) && mime && !_wcsnicmp(mime, L"image/", 6)) {
        CoTaskMemFree(mime);
        return SavePageImage(arguments);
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
        const wchar_t* name = suggested && *suggested ? suggested : PRODUCT_NAME;
        if (html) {
            UINT fileType = 0;
            result = ChooseFilePath(owner, name, true, path, &fileType);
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
    if (!active.arguments) {
        DownloadRecord record;
        record.address = active.source.address;
        std::wstring extension;
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        if (client && policy->GetPage() == record.address) {
            extension = client->ImageSuffix();
        }
        std::wstring suggested = GopherClient::FileName(record.address, extension);
        HRESULT result = GopherClient::IsScpDirectory(record.address)
            ? ChooseDownloadDirectory(owner, suggested, record)
            : ChooseDownloadPath(owner, suggested, record.path, extension);
        if (FAILED(result)) {
            return result;
        }
        if (!owner) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        return GetDownloadsForm().AddGopher(record, active.transfer, connection);
    }
    ComPtr<ICoreWebView2DownloadOperation> operation;
    HRESULT result = active.arguments->get_DownloadOperation(&operation);
    PWSTR suggested = nullptr;
    if (SUCCEEDED(result)) {
        result = active.arguments->get_ResultFilePath(&suggested);
    }
    std::wstring path;
    if (SUCCEEDED(result)) {
        PWSTR mime = nullptr;
        std::wstring extension;
        if (SUCCEEDED(operation->get_MimeType(&mime)) && mime) {
            extension = DownloadExtension(mime);
        }
        CoTaskMemFree(mime);
        result = ChooseDownloadPath(owner, suggested, path, extension);
    }
    CoTaskMemFree(suggested);
    if (FAILED(result)) {
        return result;
    }
    if (!owner) {
        return HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    if (!active.source.etag.empty()) {
        DownloadRecord record;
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
    result = active.arguments->put_ResultFilePath(path.c_str());
    if (SUCCEEDED(result)) {
        if (keepPopup) {
            ++popupDownloads;
        }
        result = GetDownloadsForm().Add(operation.Get(), path, keepPopup ? this : nullptr, connection);
        if (FAILED(result) && keepPopup) {
            --popupDownloads;
        }
    }
    return result;
}

/// Processes the next deferred native save prompt.
bool DownloadManager::Prompt(bool keepPopup, ConnectionStatus* connection) {
    if (prompting || !owner) {
        return false;
    }
    if (pending.empty()) {
        return popupDownloads == 0;
    }
    ComPtr<DownloadManager> lifetime(this);
    prompting = true;
    active = pending.front();
    pending.erase(pending.begin());
    HRESULT result = active.page ? ChoosePagePath(active.page.Get()) : PromptDownload(keepPopup, connection);
    if (FAILED(result)) {
        CancelRequest(active);
        if (owner && result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            wchar_t message[128] = {};
            swprintf_s(message, T(TXT_THE_DOWNLOAD_COULD_NOT_BE_PREPARED_HRESULT_0X),
                static_cast<unsigned int>(result));
            MessageBoxW(GetAncestor(owner, GA_ROOT), message, PRODUCT_NAME, MB_OK | MB_ICONERROR);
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
    return pending.empty() && popupDownloads == 0;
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
