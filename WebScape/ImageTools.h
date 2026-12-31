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
#include <wrl.h>
#include <WebView2.h>
#include <winrt/Windows.Data.Json.h>
#include <string>
#include <string_view>
#include <vector>
#include <span>
#include <memory>

inline constexpr UINT BrowserFaviconChangedMessage = WM_APP + 37;
inline constexpr UINT PAGE_SCREENSHOT_READY = WM_APP + 80;
inline constexpr UINT WEB_IMAGE_SAVE_READY = WM_APP + 73;
inline constexpr UINT ImageDragStartMessage = WM_APP + 96;

enum class SaveFolder {
    Downloads,
    Screenshots
};

struct DragImagePlacement {
    SIZE size = {};
    POINT offset = {};
};

std::wstring ResolveSaveFolder(SaveFolder folder);
void RememberSaveFolder(SaveFolder folder, const std::wstring& path);
HRESULT ChooseDownloadPath(HWND owner, const std::wstring& suggested, std::wstring& path,
    const std::wstring& extension = {});
HRESULT DragFile(HWND owner, const wchar_t* path, DWORD allowedEffects, std::wstring_view address = {},
    std::span<const BYTE> preview = {}, const DragImagePlacement& placement = {});
HRESULT SaveWindowScreenshot(HWND window);
HBITMAP DecodeFavicon(IStream* stream, int size, bool premultiply = false);

std::wstring ImagePageStyle();
void ApplyImagePageStyle(ICoreWebView2* view);

class ConnectionStatus;
class DownloadManager;
class DownloadStage;

struct ImageDocument {
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponseView> response;
    std::wstring address;
    std::wstring mime;
};

class ImageSaver final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
        ICoreWebView2WebResourceResponseViewGetContentCompletedHandler> {

public:
    void Start(ICoreWebView2* browser, HWND owner, const std::wstring& address,
        const std::wstring& frameAddress, UINT completed, bool mainFrame = false,
        const ImageDocument* document = nullptr);
    void StartResource(ICoreWebView2* browser, HWND owner, const std::wstring& address,
        const std::wstring& frameId, const std::wstring& session, const std::wstring& mimeType,
        const std::wstring& page, UINT completed, bool preview);
    bool SavePreview(UINT completed);
    bool HandleTimeout(UINT_PTR timer);
    std::span<const BYTE> Content() const;
    HRESULT CopyToClipboard() const;
    void Prompt(ConnectionStatus* connection, const DownloadManager* history = nullptr);
    bool CanDrag() const;
    HRESULT PrepareDragFile(std::wstring& path) const;
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, IStream* stream) override;

private:
    void ReadResource();
    void ReadFrameResource();
    HRESULT LoadMedium();
    HRESULT OpenStream(const winrt::Windows::Data::Json::JsonObject& resource);
    HRESULT ReadStream(const winrt::Windows::Data::Json::JsonObject& response);
    HRESULT ReadChunk();
    void CloseStream();
    HRESULT DecodeDataUrl();
    void Finish(HRESULT result);
    HRESULT Decode(const std::wstring& body, bool base64, bool append = false);
    HRESULT SaveFile(const std::wstring& path) const;
    HRESULT Call(const wchar_t* method, const wchar_t* arguments, bool waitForResult = true);
    std::wstring SuggestedName() const;

    HWND owner = nullptr;
    UINT completionMessage = 0;
    bool requestedInMainFrame = false;
    bool ownsSession = false;
    bool media = false;
    bool previewOnly = false;
    int stage = 0;
    HRESULT result = E_PENDING;
    std::wstring address;
    std::wstring frameAddress;
    std::wstring mime;
    std::wstring extension;
    std::wstring sessionId;
    std::wstring mediaFrame;
    std::wstring streamId;
    INT64 streamed = 0;
    std::shared_ptr<DownloadStage> staged;
    Microsoft::WRL::ComPtr<IStream> output;
    std::vector<BYTE> content;
    Microsoft::WRL::ComPtr<ICoreWebView2> browser;
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponseView> documentResponse;
};

class ImageDrag {

public:
    void Initialize(ICoreWebView2* view, HWND window);
    void Navigate(const std::wstring& target);
    static std::wstring DropTarget(const wchar_t* path);
    static void RemoveTemporaryFiles();
    const ImageDocument& GetDocument() const;
    bool HandleMessage(std::wstring_view message, const wchar_t* source);
    bool HandleTimeout(UINT_PTR timer);
    void Start();
    void Reset();
    void Close();

private:
    HRESULT ResponseReceived(ICoreWebView2* sender, ICoreWebView2WebResourceResponseReceivedEventArgs* args);
    HRESULT DragIntercepted(ICoreWebView2* sender, ICoreWebView2DevToolsProtocolEventReceivedEventArgs* args);
    void SetDocumentDrag(bool enabled);
    void Begin(std::wstring_view image, std::wstring_view link, const wchar_t* source,
        const DragImagePlacement& placement = {});

    HWND owner = nullptr;
    Microsoft::WRL::ComPtr<ICoreWebView2_2> browser;
    Microsoft::WRL::ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> documentDrags;
    ImageDocument document;
    EventRegistrationToken responseToken = {};
    EventRegistrationToken dragToken = {};
    Microsoft::WRL::ComPtr<ImageSaver> pending;
    std::wstring prefix;
    std::wstring dragAddress;
    std::wstring imageAddress;
    DragImagePlacement dragPlacement;
};

/// Delivers a captured page image to the native Save dialog on the window's message loop.
class PageScreenshot final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ExecuteScriptCompletedHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    HRESULT Start(ICoreWebView2Controller* controller, HWND window, bool fullPage);
    HRESULT Save(HWND window) const;
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT status, LPCWSTR json) override;

private:
    HRESULT CaptureFullPage(LPCWSTR json);

    HWND owner = nullptr;
    double zoom = 1;
    HRESULT result = E_PENDING;
    Microsoft::WRL::ComPtr<ICoreWebView2> browser;
    Microsoft::WRL::ComPtr<IStream> image;
};

class Favicon final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2FaviconChangedEventHandler,
        ICoreWebView2GetFaviconCompletedHandler> {

public:
    HRESULT Initialize(ICoreWebView2* browser, HWND owner);
    HBITMAP GetBitmap(int size, bool premultiply = false) const;
    std::wstring SaveImage(const std::wstring& address = {}) const;
    void RestoreImage(const std::wstring& data);
    void Notify() const;
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender, IUnknown* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, IStream* stream) override;

private:
    void Load();

    HWND owner = nullptr;
    bool restored = false;
    bool pending = false;
    bool refresh = false;
    std::wstring requestedUri;
    std::wstring imageAddress;
    Microsoft::WRL::ComPtr<ICoreWebView2_15> browser;
    Microsoft::WRL::ComPtr<IStream> image;
    EventRegistrationToken token{};
};
