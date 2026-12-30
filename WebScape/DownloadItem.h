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

#include "DownloadsForm.h"
#include "DownloadManager.h"
#include "GopherClient.h"
#include "ConnectionStatus.h"

class DownloadsForm::DownloadItem final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2BytesReceivedChangedEventHandler,
        ICoreWebView2StateChangedEventHandler> {

public:
    explicit DownloadItem(DownloadsForm* owner);
    HRESULT Attach(const DownloadRequest& request, const std::wstring& path, DownloadManager* popup);
    HRESULT StartGopher(const DownloadRecord& source, const std::shared_ptr<GopherClient>& client);
    void TrackDownload(ConnectionStatus* connection);
    void UpdateDownloadStatus();
    void Restore(const DownloadRecord& record);
    HRESULT CreatePartial(const DownloadRecord& record);
    HRESULT ResumeTransfer(bool notify = true);
    bool Matches(const std::wstring& id) const;
    bool AllowsTransfer(const std::wstring& address) const;
    void ReceiveTransfer(const std::wstring& status, const std::wstring& data);
    void InterruptTransfer(COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON reason);
    void Close();
    const DownloadRecord& Record() const;
    bool CanOpen() const;
    bool CanPause() const;
    bool CanResume() const;
    bool CanCancel() const;
    bool CanRemove() const;
    INT64 Speed() const;
    HRESULT Pause();
    HRESULT Resume();
    HRESULT Cancel();
    void Refresh(bool checkFile);
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2DownloadOperation* sender, IUnknown* arguments) override;

private:
    winrt::fire_and_forget TransferGopher(winrt::handle file);
    void StopGopher();
    HRESULT ReadOperation(bool checkFile);
    void SampleSpeed();
    HRESULT PostTransfer(const wchar_t* command) const;
    HRESULT OpenPartial(DWORD disposition);
    HRESULT WritePartial(const std::wstring& data);
    HRESULT FinishTransfer();
    void ClosePartial();
    void ReleasePopup();
    static void Diagnose(const wchar_t* operation, HRESULT result);

    DownloadsForm* owner = nullptr;
    DownloadRecord record;
    std::shared_ptr<DownloadStage> stage;
    std::shared_ptr<GopherClient> gopher;
    HANDLE partial = INVALID_HANDLE_VALUE;
    std::wstring ticket;
    Microsoft::WRL::ComPtr<ICoreWebView2DownloadOperation> operation;
    Microsoft::WRL::ComPtr<DownloadManager> popupManager;
    Microsoft::WRL::ComPtr<ConnectionStatus> connection;
    EventRegistrationToken bytesToken = {};
    EventRegistrationToken stateToken = {};
    ULONGLONG lastProgress = 0;
    ULONGLONG sampleTime = 0;
    INT64 sampleBytes = 0;
    INT64 speed = 0;
    bool resumable = false;
    bool reportingDownload = false;
};
