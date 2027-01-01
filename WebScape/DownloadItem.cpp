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

#include "DownloadItem.h"
#include "BrowserProfile.h"
#include "DownloadFormat.h"
#include "WebScape.h"
#include "ContentPolicy.h"
#include "NetworkRules.h"
#include "SettingsStorage.h"
#include <shlobj.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <winrt/Windows.Data.Json.h>

using Microsoft::WRL::ComPtr;
using winrt::Windows::Data::Json::JsonObject;
using winrt::Windows::Data::Json::JsonValue;

static constexpr DWORD DOWNLOAD_BLOCK_SIZE = 262144;
static UINT64 NextDownloadTicket = 0;

/// Creates a download item associated with the Downloads window.
DownloadsForm::DownloadItem::DownloadItem(DownloadsForm* owner) : owner(owner) {}

/// Starts a native transfer with one partial file or a separate destination for a directory tree.
HRESULT DownloadsForm::DownloadItem::StartGopher(const DownloadRecord& source,
        const std::shared_ptr<GopherClient>& client) {
    gopher = client;
    if (GopherClient::IsScpDirectory(source.address)) {
        record = source;
        SampleSpeed();
        TransferGopher(winrt::handle{});
        return S_OK;
    }
    HRESULT result = CreatePartial(source);
    if (FAILED(result)) {
        gopher.reset();
        return result;
    }
    HANDLE copy = nullptr;
    HANDLE process = GetCurrentProcess();
    if (!DuplicateHandle(process, partial, process, &copy, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        result = HRESULT_FROM_WIN32(GetLastError());
        StopGopher();
        return result;
    }
    SampleSpeed();
    TransferGopher(winrt::handle(copy));
    return S_OK;
}

/// Maps native file and protocol errors to the existing download status messages.
static COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON NativeDownloadError(HRESULT result) {
    if (result == TRUST_E_SUBJECT_NOT_TRUSTED
            || result == SEC_E_WRONG_PRINCIPAL
            || result == SEC_E_UNTRUSTED_ROOT
            || result == SEC_E_CERT_EXPIRED
            || result == CERT_E_CN_NO_MATCH
            || result == CERT_E_REVOKED
            || result == CERT_E_EXPIRED
            || result == HRESULT_FROM_WIN32(ERROR_WINHTTP_SECURE_FAILURE)) {
        return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_CERTIFICATE_PROBLEM;
    }
    if (HRESULT_FACILITY(result) != FACILITY_WIN32) {
        return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_FAILED;
    }
    switch (HRESULT_CODE(result)) {
        case ERROR_ACCESS_DENIED:
        case ERROR_FILE_EXISTS:
        case ERROR_ALREADY_EXISTS:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_ACCESS_DENIED;
        case ERROR_DISK_FULL:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_NO_SPACE;
        case ERROR_FILENAME_EXCED_RANGE:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_NAME_TOO_LONG;
        case ERROR_HANDLE_EOF:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_CONTENT_LENGTH_MISMATCH;
        case ERROR_INVALID_NAME:
        case ERROR_BAD_NET_RESP:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_BAD_CONTENT;
        case ERROR_TIMEOUT:
        case ERROR_WINHTTP_TIMEOUT:
        case WSAETIMEDOUT:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_TIMEOUT;
        case ERROR_ACCESS_DISABLED_BY_POLICY:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_SECURITY_CHECK_FAILED;
        default:
            return COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_FAILED;
    }
}

/// Keeps the download item alive while its native transfer is running.
winrt::fire_and_forget DownloadsForm::DownloadItem::TransferGopher(winrt::handle file) {
    ComPtr<DownloadItem> lifetime(this);
    std::shared_ptr<GopherClient> client = gopher;
    winrt::apartment_context ui;
    HRESULT result = E_FAIL;
    bool directory = !file;
    try {
        result = co_await client->ContinueDownload(file.get(), record.path);
    } catch (const winrt::hresult_error& error) {
        result = error.code();
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        result = E_OUTOFMEMORY;
    }
    file.close();
    try {
        co_await ui;
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(error.message().c_str());
        co_return;
    }
    if (!owner || client != gopher) {
        co_return;
    }
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        if (connection) {
            connection->SetMessage(T(TXT_CANCELED));
        }
        Cancel();
        co_return;
    }
    record.received = client->Received();
    bool network = FAILED(result);
    if (!network) {
        record.total = record.received;
        gopher.reset();
        if (directory) {
            BrowserContainer* scope = GetBrowserProfile().FindContainer(record.containerId);
            if (scope) {
                if (record.fromAddress) {
                    RememberBrowserHistory(scope->addressHistory, record.address);
                }
                scope->visits.Record(record.address, L"", nullptr);
            }
            speed = 0;
            record.state = COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED;
            record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE;
            owner->Changed(this, true);
            co_return;
        }
        result = FinishTransfer();
    }
    if (FAILED(result) && record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) {
        Diagnose(L"Download native resource", result);
        StopGopher();
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
        if (network) {
            record.reason = NativeDownloadError(result);
        } else {
            record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_FAILED;
        }
        owner->Changed(this, true);
    }
}

/// Cancels the native transfer and records the number of bytes already received.
void DownloadsForm::DownloadItem::StopGopher() {
    if (!gopher) {
        return;
    }
    gopher->Cancel();
    record.received = gopher->Received();
    gopher.reset();
    speed = 0;
    if (partial != INVALID_HANDLE_VALUE) {
        FILE_DISPOSITION_INFO disposition = { TRUE };
        if (!SetFileInformationByHandle(partial, FileDispositionInfo, &disposition, sizeof(disposition))) {
            Diagnose(L"Discard partial download", HRESULT_FROM_WIN32(GetLastError()));
        }
        ClosePartial();
    }
}

/// Attaches a new WebView download and subscribes to progress updates.
HRESULT DownloadsForm::DownloadItem::Attach(const DownloadRequest& request, const std::wstring& path,
        DownloadManager* popup) {
    operation = request.operation;
    stage = request.stage;
    record.path = path;
    PWSTR address = nullptr;
    HRESULT result = operation->get_Uri(&address);
    if (SUCCEEDED(result)) {
        record.containerId = request.containerId;
        record.address = address;
        result = ReadOperation(false);
    }
    CoTaskMemFree(address);
    if (SUCCEEDED(result) && record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        if (popup) {
            popup->FinishPopupDownload();
        }
        operation.Reset();
        return S_OK;
    }
    if (SUCCEEDED(result)) {
        result = operation->add_BytesReceivedChanged(this, &bytesToken);
    }
    if (SUCCEEDED(result)) {
        result = operation->add_StateChanged(this, &stateToken);
    }
    if (FAILED(result)) {
        Close();
    } else {
        popupManager = popup;
    }
    return result;
}

/// Associates the download with the connection status display.
void DownloadsForm::DownloadItem::TrackDownload(ConnectionStatus* status) {
    connection = status;
    UpdateDownloadStatus();
}

/// Notifies the status display when the download enters or leaves the active state.
void DownloadsForm::DownloadItem::UpdateDownloadStatus() {
    if (!connection) {
        return;
    }
    bool active = owner && record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    if (active != reportingDownload) {
        reportingDownload = active;
        connection->UpdateDownloads(active);
    }
    if (owner && record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        connection->SetMessage(T(TXT_DOWNLOADED));
    }
    if (!owner || CanRemove()) {
        connection.Reset();
    }
}

/// Restores a previously recorded download without an active WebView operation.
void DownloadsForm::DownloadItem::Restore(const DownloadRecord& saved) {
    record = saved;
    if (record.total <= 0 && record.received > 0) {
        record.total = record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? record.received : -1;
    }
    if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) {
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
        record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_SHUTDOWN;
    }
    if (!record.etag.empty()
            && record.state != COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED
            && record.reason != COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED) {
        std::wstring path = record.path + DOWNLOAD_PART_SUFFIX;
        WIN32_FILE_ATTRIBUTE_DATA data = {};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)
                && !(data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
            ULARGE_INTEGER length = {};
            length.HighPart = data.nFileSizeHigh;
            length.LowPart = data.nFileSizeLow;
            if (length.QuadPart <= static_cast<ULONGLONG>(record.total)) {
                record.received = static_cast<INT64>(length.QuadPart);
                resumable = true;
            }
        }
    }
}

/// Returns the current record displayed by the Downloads window.
const DownloadRecord& DownloadsForm::DownloadItem::Record() const {
    return record;
}

/// Enables access to the destination only after a successful transfer.
bool DownloadsForm::DownloadItem::CanOpen() const {
    return record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED && !record.path.empty();
}

/// Reports whether the active download can be paused.
bool DownloadsForm::DownloadItem::CanPause() const {
    return (operation || !ticket.empty()) && record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
}

/// Reports whether the download is eligible to resume.
bool DownloadsForm::DownloadItem::CanResume() const {
    return resumable;
}

/// Reports whether an active download can be canceled.
bool DownloadsForm::DownloadItem::CanCancel() const {
    return gopher || CanPause() || CanResume();
}

/// Reports whether the record can be removed from the download list.
bool DownloadsForm::DownloadItem::CanRemove() const {
    return record.state != COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS && !CanResume();
}

/// Returns the current transfer rate estimate.
INT64 DownloadsForm::DownloadItem::Speed() const {
    return speed;
}

/// Pauses the associated WebView download.
HRESULT DownloadsForm::DownloadItem::Pause() {
    if (!CanPause()) {
        return E_UNEXPECTED;
    }
    if (!ticket.empty()) {
        InterruptTransfer(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_PAUSED);
        return S_OK;
    }
    return operation->Pause();
}

/// Resumes the associated WebView download.
HRESULT DownloadsForm::DownloadItem::Resume() {
    if (!CanResume()) {
        return E_UNEXPECTED;
    }
    if (!record.etag.empty()) {
        return ResumeTransfer();
    }
    lastProgress = GetTickCount64();
    return operation->Resume();
}

/// Cancels the associated WebView download.
HRESULT DownloadsForm::DownloadItem::Cancel() {
    if (!CanCancel()) {
        return E_UNEXPECTED;
    }
    if (gopher) {
        StopGopher();
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
        record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED;
        owner->Changed(this, true);
        return S_OK;
    }
    if (record.etag.empty()) {
        return operation->Cancel();
    }
    std::wstring path = record.path + DOWNLOAD_PART_SUFFIX;
    InterruptTransfer(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED);
    if (!DeleteFileW(path.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    record.etag.clear();
    record.page.clear();
    record.site.clear();
    resumable = false;
    owner->Changed(this, true);
    return S_OK;
}

/// Reads the current progress and state from WebView.
HRESULT DownloadsForm::DownloadItem::ReadOperation(bool checkFile) {
    HRESULT result = operation->get_State(&record.state);
    if (FAILED(result)) {
        return result;
    }
    INT64 previous = record.received;
    HRESULT received = operation->get_BytesReceived(&record.received);
    if (!lastProgress || record.received != previous) {
        lastProgress = GetTickCount64();
    }
    HRESULT total = operation->get_TotalBytesToReceive(&record.total);
    Diagnose(L"Read downloaded bytes", received);
    Diagnose(L"Read download size", total);
    if (checkFile
            && stage
            && record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS
            && SUCCEEDED(received)
            && SUCCEEDED(total)
            && record.received > 0
            && (record.total <= 0 || record.received == record.total)
            && stage->HasFinalFile(record.received)) {
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED;
    }
    record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE;
    resumable = false;
    if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED && stage) {
        result = stage->Publish(record.path, record.address);
        stage.reset();
        if (FAILED(result)) {
            Diagnose(L"Publish the downloaded file", result);
            record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
            if (result == HRESULT_FROM_WIN32(ERROR_ACCESS_DISABLED_BY_POLICY)) {
                record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_SECURITY_CHECK_FAILED;
            } else {
                record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_FAILED;
            }
            return result;
        }
    } else if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        PWSTR path = nullptr;
        HRESULT pathResult = operation->get_ResultFilePath(&path);
        if (SUCCEEDED(pathResult) && path && *path) {
            record.path = path;
        }
        CoTaskMemFree(path);
        Diagnose(L"Read the completed download path", pathResult);
    } else if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED) {
        Diagnose(L"Read download interruption reason", operation->get_InterruptReason(&record.reason));
        BOOL canResume = FALSE;
        HRESULT resumeResult = operation->get_CanResume(&canResume);
        Diagnose(L"Determine whether the download can resume", resumeResult);
        resumable = SUCCEEDED(resumeResult) && canResume;
    }
    if (record.total <= 0) {
        record.total = record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? record.received : -1;
    }
    SampleSpeed();
    return S_OK;
}

/// Updates the transfer-rate estimate for both WebView and restartable downloads.
void DownloadsForm::DownloadItem::SampleSpeed() {
    ULONGLONG now = GetTickCount64();
    ULONGLONG elapsed = now - sampleTime;
    if (record.state != COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS
            || record.total > 0 && record.received >= record.total
            || !sampleTime
            || record.received < sampleBytes) {
        speed = 0;
        sampleTime = now;
        sampleBytes = record.received;
    } else if (elapsed >= DOWNLOAD_SAMPLE_INTERVAL) {
        speed = (record.received - sampleBytes) * 1000 / static_cast<INT64>(elapsed);
        sampleTime = now;
        sampleBytes = record.received;
    }
}

/// Refreshes the download when WebView reports a state or progress change.
HRESULT STDMETHODCALLTYPE DownloadsForm::DownloadItem::Invoke(ICoreWebView2DownloadOperation*, IUnknown*) {
    Refresh(false);
    return S_OK;
}

/// Updates transfer progress and handles a change to the WebView operation's state.
void DownloadsForm::DownloadItem::Refresh(bool checkFile) {
    if (!operation) {
        if (!ticket.empty() && GetTickCount64() - lastProgress >= NetworkTimeout) {
            InterruptTransfer(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_TIMEOUT);
            return;
        }
        if (gopher) {
            record.received = gopher->Received();
        }
        if (owner && (gopher || !ticket.empty())) {
            SampleSpeed();
            owner->Changed(this, false);
        }
        return;
    }
    ComPtr<DownloadItem> lifetime(this);
    COREWEBVIEW2_DOWNLOAD_STATE previousState = record.state;
    COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON previousReason = record.reason;
    bool previousResumable = resumable;
    HRESULT result = ReadOperation(checkFile);
    if (checkFile
            && owner
            && record.state == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS
            && GetTickCount64() - lastProgress >= NetworkTimeout) {
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
        record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_TIMEOUT;
        speed = 0;
        owner->Changed(this, true);
        Close();
        return;
    }
    if (FAILED(result)) {
        Diagnose(L"Read download progress", result);
        if (owner && record.state == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED && !resumable) {
            owner->Changed(this, true);
            Close();
        }
        return;
    }
    if (owner) {
        owner->Changed(this, previousState != record.state
            || previousReason != record.reason
            || previousResumable != resumable);
    }
    if (record.state == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED) {
        Close();
    } else if (CanRemove()) {
        ReleasePopup();
    }
}

/// Records an error while querying or controlling the download.
void DownloadsForm::DownloadItem::Diagnose(const wchar_t* action, HRESULT result) {
    if (FAILED(result)) {
        wchar_t message[256] = {};
        swprintf_s(message, PRODUCT_NAME L": %ls failed: 0x%08X\n", action,
            static_cast<unsigned int>(result));
        OutputDebugStringW(message);
    }
}

/// Releases the browser popup retained for the download.
void DownloadsForm::DownloadItem::ReleasePopup() {
    if (popupManager) {
        popupManager->FinishPopupDownload();
        popupManager.Reset();
    }
}

/// Unsubscribes WebView notifications and releases the download operation.
void DownloadsForm::DownloadItem::Close() {
    if (CanCancel()) {
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
        record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_SHUTDOWN;
    }
    if (!ticket.empty()) {
        Diagnose(L"Stop download", PostTransfer(L"stop"));
        ticket.clear();
    }
    StopGopher();
    ClosePartial();
    owner = nullptr;
    UpdateDownloadStatus();
    if (operation && bytesToken.value) {
        Diagnose(L"Disconnect download byte events", operation->remove_BytesReceivedChanged(bytesToken));
        bytesToken = {};
    }
    if (operation && stateToken.value) {
        Diagnose(L"Disconnect download state events", operation->remove_StateChanged(stateToken));
        stateToken = {};
    }
    if (operation && (stage || record.reason == COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_TIMEOUT)) {
        Diagnose(L"Cancel download", operation->Cancel());
    }
    operation.Reset();
    stage.reset();
    ReleasePopup();
    resumable = false;
    speed = 0;
}

/// Opens and measures the download's own file alongside the selected destination.
HRESULT DownloadsForm::DownloadItem::OpenPartial(DWORD disposition) {
    std::wstring path = record.path + DOWNLOAD_PART_SUFFIX;
    DWORD access;
    if (gopher) {
        access = GENERIC_WRITE | DELETE;
    } else {
        access = GENERIC_WRITE;
    }
    HANDLE file = CreateFileW(path.c_str(), access, FILE_SHARE_READ, nullptr, disposition,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    BY_HANDLE_FILE_INFORMATION information = {};
    LARGE_INTEGER end = {};
    HRESULT result = S_OK;
    if (!GetFileInformationByHandle(file, &information) || !SetFilePointerEx(file, end, &end, FILE_END)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    } else if (information.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT
            || record.total >= 0 && end.QuadPart > record.total) {
        result = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    if (FAILED(result)) {
        CloseHandle(file);
    } else {
        partial = file;
        record.received = end.QuadPart;
    }
    return result;
}

/// Creates a new partial file without replacing an existing file in the user's directory.
HRESULT DownloadsForm::DownloadItem::CreatePartial(const DownloadRecord& source) {
    record = source;
    return OpenPartial(CREATE_NEW);
}

/// Releases the current partial file while retaining its saved bytes.
void DownloadsForm::DownloadItem::ClosePartial() {
    if (partial != INVALID_HANDLE_VALUE) {
        CloseHandle(partial);
        partial = INVALID_HANDLE_VALUE;
    }
}

/// Identifies replies and network requests belonging to the current attempt.
bool DownloadsForm::DownloadItem::Matches(const std::wstring& id) const {
    return !ticket.empty() && ticket == id;
}

/// Checks a download request against the original page context and current network rules.
bool DownloadsForm::DownloadItem::AllowsTransfer(const std::wstring& address) const {
    return record.address == address
        && RequestPolicy::Allows(address, record.site, CanonicalDomain(record.page));
}

/// Sends a download command to the internal policy page with the current attempt identifier.
HRESULT DownloadsForm::DownloadItem::PostTransfer(const wchar_t* command) const {
    try {
        JsonObject request;
        request.SetNamedValue(L"download", JsonValue::CreateStringValue(command));
        request.SetNamedValue(L"id", JsonValue::CreateStringValue(ticket));
        bool start = !wcscmp(command, L"start");
        if (start) {
            request.SetNamedValue(L"url", JsonValue::CreateStringValue(record.address));
            request.SetNamedValue(L"page", JsonValue::CreateStringValue(record.page));
            request.SetNamedValue(L"etag", JsonValue::CreateStringValue(record.etag));
            request.SetNamedValue(L"offset", JsonValue::CreateStringValue(std::to_wstring(record.received)));
            request.SetNamedValue(L"total", JsonValue::CreateStringValue(std::to_wstring(record.total)));
            const BrowserSettings& settings = GetBrowserSettings();
            std::wstring host = CanonicalDomain(record.page.empty() ? record.address : record.page);
            bool cookies = settings.SiteEnabled(host, &ExtensionRule::cookies, settings.cookies);
            request.SetNamedValue(L"cookies", JsonValue::CreateBooleanValue(cookies));
        }
        return PostDownloadMessage(record.containerId, std::wstring(request.Stringify()), start);
    } catch (const winrt::hresult_error& error) {
        return error.code();
    }
}

/// Starts or resumes an HTTP transfer from the actual size of its partial file.
HRESULT DownloadsForm::DownloadItem::ResumeTransfer(bool notify) {
    if (!AllowsTransfer(record.address)) {
        return E_ACCESSDENIED;
    }
    if (partial == INVALID_HANDLE_VALUE) {
        HRESULT result = OpenPartial(OPEN_EXISTING);
        if (FAILED(result)) {
            return result;
        }
    }
    if (record.received == record.total) {
        return FinishTransfer();
    }
    ticket = std::to_wstring(++NextDownloadTicket);
    HRESULT result = PostTransfer(L"start");
    if (FAILED(result)) {
        ticket.clear();
        ClosePartial();
        return result;
    }
    record.state = COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE;
    resumable = false;
    speed = 0;
    sampleTime = GetTickCount64();
    lastProgress = sampleTime;
    sampleBytes = record.received;
    if (notify) {
        owner->Changed(this, true);
    }
    return S_OK;
}

/// Stops the transfer while keeping its current partial file available for continuation.
void DownloadsForm::DownloadItem::InterruptTransfer(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason) {
    if (!ticket.empty()) {
        Diagnose(L"Stop download", PostTransfer(L"stop"));
        ticket.clear();
    }
    ClosePartial();
    record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
    record.reason = reason;
    resumable = reason != COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED;
    speed = 0;
    owner->Changed(this, true);
}

/// Validates and writes a single bounded batch to the destination volume.
HRESULT DownloadsForm::DownloadItem::WritePartial(const std::wstring& data) {
    if (data.empty() || data.size() > (DOWNLOAD_BLOCK_SIZE + 2) / 3 * 4) {
        return E_INVALIDARG;
    }
    std::vector<BYTE> bytes(DOWNLOAD_BLOCK_SIZE);
    DWORD size = static_cast<DWORD>(bytes.size());
    if (!CryptStringToBinaryW(data.c_str(), static_cast<DWORD>(data.size()), CRYPT_STRING_BASE64,
            bytes.data(), &size, nullptr, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!size || size > record.total - record.received) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    DWORD written = 0;
    if (!WriteFile(partial, bytes.data(), size, &written, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    record.received += written;
    if (written == size) {
        return S_OK;
    }
    return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
}

/// Completes the download by renaming it in place and applying Windows attachment handling.
HRESULT DownloadsForm::DownloadItem::FinishTransfer() {
    if (!FlushFileBuffers(partial)) {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        ClosePartial();
        return result;
    }
    ClosePartial();
    HRESULT published = CompleteDownloadFile(record.path);
    if (FAILED(published)) {
        return published;
    }
    record.etag.clear();
    record.page.clear();
    record.site.clear();
    ticket.clear();
    resumable = false;
    speed = 0;
    HRESULT result = CheckDownloadAttachment(record.path, record.address);
    if (SUCCEEDED(result)) {
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED;
        record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE;
    } else {
        DeleteFileW(record.path.c_str());
        record.state = COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED;
        record.reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_SECURITY_CHECK_FAILED;
    }
    owner->Changed(this, true);
    return result;
}

/// Handles a validated response, written batch or network failure from the policy page.
void DownloadsForm::DownloadItem::ReceiveTransfer(const std::wstring& status, const std::wstring& data) {
    HRESULT result = S_OK;
    COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NETWORK_FAILED;
    if (status == L"data") {
        lastProgress = GetTickCount64();
        result = WritePartial(data);
        if (SUCCEEDED(result)) {
            SampleSpeed();
            owner->Changed(this, false);
            result = PostTransfer(L"read");
        } else if (result == HRESULT_FROM_WIN32(ERROR_DISK_FULL)) {
            reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_NO_SPACE;
        } else {
            reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_FAILED;
        }
    } else if (status == L"end" && record.received == record.total) {
        result = FinishTransfer();
        reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_FILE_FAILED;
    } else if (status == L"changed") {
        result = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_BAD_CONTENT;
    } else if (status == L"end") {
        result = HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
        reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_CONTENT_LENGTH_MISMATCH;
    } else if (status == L"denied") {
        result = E_ACCESSDENIED;
        reason = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_SERVER_FORBIDDEN;
    } else {
        result = HRESULT_FROM_WIN32(ERROR_CONNECTION_ABORTED);
    }
    if (FAILED(result) && !record.etag.empty()) {
        Diagnose(L"Continue download", result);
        InterruptTransfer(reason);
    }
}
