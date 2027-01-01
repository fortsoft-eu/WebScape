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

#pragma once

#include "RequestPolicy.h"
#include "ImageTools.h"
#include <windows.h>
#include <shobjidl.h>
#include <wrl.h>
#include <WebView2.h>
#include <memory>
#include <string>
#include <vector>

inline constexpr UINT DownloadPromptMessage = WM_APP + 32;
inline constexpr UINT PageImageReadyMessage = WM_APP + 33;
inline constexpr UINT DownloadResponseMessage = WM_APP + 119;
inline constexpr UINT_PTR DownloadHeaderTimer = 7;

void ShowSaveError(HWND owner, ConnectionStatus* connection, const wchar_t* message);

struct DownloadSource {
    std::wstring address;
    std::wstring etag;
    INT64 size = 0;
};

class DownloadStage {

public:
    ~DownloadStage();
    HRESULT Prepare(std::wstring& file);
    HRESULT Start(DownloadManager* manager, ICoreWebView2DownloadStartingEventArgs* arguments,
        ICoreWebView2DownloadOperation* download);
    HRESULT Inspect(std::wstring& extension) const;
    bool HasFinalFile(INT64 size) const;
    HRESULT Publish(const std::wstring& destination, const std::wstring& address);
    void Detach();
    void Cancel();

private:
    Microsoft::WRL::ComPtr<ICoreWebView2DownloadOperation> operation;
    EventRegistrationToken bytesToken = {};
    EventRegistrationToken stateToken = {};
    std::wstring directory;
    std::wstring path;
};

struct DownloadRequest {
    std::wstring containerId;
    bool checkHistory = false;
    bool fromAddress = false;
    ULONGLONG lastProgress = 0;
    HRESULT headerStatus = E_PENDING;
    DownloadSource source;
    std::wstring suggested;
    std::wstring extension;
    std::shared_ptr<DownloadStage> stage;
    Microsoft::WRL::ComPtr<ICoreWebView2DownloadOperation> operation;
    std::shared_ptr<GopherClient> transfer;
    std::wstring sourcePage;
    std::wstring site;
    Microsoft::WRL::ComPtr<ICoreWebView2DownloadStartingEventArgs> arguments;
    Microsoft::WRL::ComPtr<ICoreWebView2SaveAsUIShowingEventArgs> page;
    Microsoft::WRL::ComPtr<ICoreWebView2Deferral> deferral;
};

class DownloadManager final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
    ICoreWebView2DownloadStartingEventHandler,
    ICoreWebView2BytesReceivedChangedEventHandler,
    ICoreWebView2StateChangedEventHandler,
    ICoreWebView2IsDefaultDownloadDialogOpenChangedEventHandler,
    ICoreWebView2SaveAsUIShowingEventHandler,
    ICoreWebView2WebResourceResponseReceivedEventHandler> {

public:
    HRESULT Initialize(ICoreWebView2* browser, HWND owner, RequestPolicy* policy);
    HRESULT ShowPageSave(ICoreWebView2ShowSaveAsUICompletedHandler* callback, const ImageDocument& document);
    HRESULT QueueGopher(const std::wstring& address, bool fromAddress = false, bool initiated = false);
    void SetRestoredAddress(const std::wstring& address);
    void CheckPendingHeaders();
    void DeferPrompts();
    bool HasCompleted(const std::wstring& address) const;
    bool HasPendingPrompt() const;
    bool CanClosePopup() const;
    bool Prompt(bool keepPopup, ConnectionStatus* connection);
    void PromptImage(bool deferred, ConnectionStatus* connection);
    void FinishPopupDownload();
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2DownloadStartingEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender, IUnknown* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2DownloadOperation* sender, IUnknown* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2SaveAsUIShowingEventArgs* arguments) override;

    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2WebResourceResponseReceivedEventArgs* arguments) override;

private:
    HRESULT ChoosePagePath(ICoreWebView2SaveAsUIShowingEventArgs* arguments);
    HRESULT SavePageImage(const ImageDocument* document);
    HRESULT QueuePrompt(const DownloadRequest& request);
    HRESULT PromptDownload(bool keepPopup, ConnectionStatus* connection);

    HWND owner = nullptr;
    bool prompting = false;
    size_t popupDownloads = 0;
    std::wstring restoredAddress;
    Microsoft::WRL::ComPtr<ICoreWebView2_9> browser;
    Microsoft::WRL::ComPtr<ICoreWebView2_25> pageBrowser;
    Microsoft::WRL::ComPtr<RequestPolicy> policy;
    Microsoft::WRL::ComPtr<ImageSaver> savingImage;
    std::vector<DownloadRequest> pending;
    DownloadRequest active;
    std::vector<DownloadSource> sources;
    EventRegistrationToken responseToken{};
    EventRegistrationToken token{};
    EventRegistrationToken dialogToken{};
    EventRegistrationToken pageToken{};
};
