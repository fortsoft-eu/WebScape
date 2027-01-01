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

#include "ImageTools.h"
#include "DownloadFormat.h"
#include "DownloadManager.h"
#include "DownloadsForm.h"
#include "ImageExport.h"
#include "SystemDialogTemplate.h"
#include <wincodec.h>
#include <dwmapi.h>
#include APPLICATION_HEADER
#include "Localization.h"
#include "NetworkLog.h"
#include "NetworkRules.h"
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <wincrypt.h>
#include <wrl/event.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <algorithm>
#include <charconv>
#include <climits>
#include <cstring>
#include <cwchar>
#include <map>
#include <new>
#include <utility>

#pragma comment(lib, "Crypt32.lib")
#pragma comment(lib, "Dwmapi.lib")

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;

static constexpr int MediaLoad = 4;
static constexpr int MediaRead = 5;
static std::map<std::wstring, std::wstring> draggedImages;

static HBITMAP DecodeThumbnail(IStream* stream, int size, bool premultiply, SIZE* dragSize);

static constexpr wchar_t ScreenshotLayoutScript[] = LR"JS(
    (function () {
        const root = document.scrollingElement || document.documentElement;
        const sheets = document.adoptedStyleSheets;
        const style = new CSSStyleSheet();
        style.replaceSync(":root{scrollbar-width:none!important}");
        sheets.push(style);
        try {
            return {
                width: Math.max(innerWidth, root.scrollWidth),
                height: Math.max(innerHeight, root.scrollHeight)
            };
        } finally {
            sheets.pop();
        }
    })()
)JS";

static constexpr wchar_t ImageDragScript[] = LR"JS(
    const host = window.chrome?.webview;
    if (!host || window !== window.top) {
        return;
    }
    const post = host.postMessage.bind(host);
    const getImageAddress = Function.prototype.call.bind(
        Object.getOwnPropertyDescriptor(HTMLImageElement.prototype, "currentSrc").get);
    const Image = HTMLImageElement;
    let pressedImage = null;
    let startX = 0;
    let startY = 0;
    let bounds = null;
    let started = false;
    function imageAt(event) {
        if (event.target instanceof Image) {
            return event.target;
        }
        return null;
    }
    function modified(event) {
        return event.altKey || event.ctrlKey || event.shiftKey || event.metaKey;
    }
    function start(image) {
        const url = getImageAddress(image) || image.src;
        if (!/^(https?:\/\/|data:image\/|blob:)/i.test(url)) {
            return false;
        }
        const link = image.closest("a[href]")?.href || "";
        const rect = image === pressedImage ? bounds : image.getBoundingClientRect();
        const scale = devicePixelRatio * (window.visualViewport?.scale || 1);
        const width = Math.round(rect.width * scale);
        const height = Math.round(rect.height * scale);
        const x = Math.round((startX - rect.left) * scale);
        const y = Math.round((startY - rect.top) * scale);
        started = true;
        pressedImage = null;
        post(prefix + [width, height, x, y].join(",") + "\n" + link + "\n" + url);
        return true;
    }
    window.addEventListener("pointerdown", function (event) {
        if (!event.isTrusted) {
            return;
        }
        started = false;
        pressedImage = event.button === 0 && !modified(event) ? imageAt(event) : null;
        bounds = pressedImage?.getBoundingClientRect();
        startX = event.clientX;
        startY = event.clientY;
    }, true);
    window.addEventListener("pointermove", function (event) {
        if (!event.isTrusted
                || !pressedImage
                || event.pointerType !== "mouse"
                || !(event.buttons & 1)
                || modified(event)
                || !document.contentType.startsWith("image/")) {
            return;
        }
        if (Math.abs(event.clientX - startX) * devicePixelRatio >= dragX
                || Math.abs(event.clientY - startY) * devicePixelRatio >= dragY) {
            start(pressedImage);
        }
    }, true);
    window.addEventListener("pointerup", function (event) {
        if (event.isTrusted) {
            pressedImage = null;
        }
    }, true);
    window.addEventListener("dragstart", function (event) {
        if (!event.isTrusted || event.defaultPrevented || modified(event)) {
            return;
        }
        let image = imageAt(event);
        if (!image
                && pressedImage
                && event.target instanceof HTMLAnchorElement
                && event.target.contains(pressedImage)) {
            image = pressedImage;
        }
        if (started || image && start(image)) {
            event.preventDefault();
        }
    }, true);
})();)JS";

/// Keeps standalone images at the top left even when the browser updates their inline zoom styles.
std::wstring ImagePageStyle() {
    return L":root{color-scheme:light dark;background-color:light-dark(ButtonFace,Canvas)!important}"
        L":root>body,:root>body>img{margin:0!important;background:transparent!important}:root>body>img{"
        L"flex:none!important;width:auto!important;height:auto!important;max-width:none!important;"
        L"max-height:none!important;display:block;transition:none!important;cursor:default!important;"
        L"user-select:none}";
}

/// Applies the image style only to a top-level image document.
void ApplyImagePageStyle(ICoreWebView2* view) {
    std::wstring script = LR"JS(if (document.contentType.startsWith("image/")) {
        const sheet = new CSSStyleSheet();
        sheet.replaceSync(")JS" + ImagePageStyle() + LR"JS(");
        document.adoptedStyleSheets.push(sheet);
        document.addEventListener("click", function (event) {
            if (event.target instanceof HTMLImageElement && event.target.parentNode === document.body) {
                event.stopPropagation();
            }
        }, true);
    })JS";
    HRESULT result = view->ExecuteScript(script.c_str(), nullptr);
    if (FAILED(result)) {
        LogNetworkDiagnostic(L"Could not apply the image page style. HRESULT " + std::to_wstring(result));
    }
}

/// Removes the fragment used to navigate within a document or image.
static std::wstring_view AddressWithoutFragment(std::wstring_view address) {
    return address.substr(0, address.find(L'#'));
}

/// Finds the WebView frame containing the requested image resource.
static std::wstring FindImageFrame(const JsonObject& tree, std::wstring_view address,
        unsigned int depth = 0) {
    if (depth >= 128) {
        return {};
    }
    JsonObject frame = tree.GetNamedObject(L"frame");
    winrt::hstring url = frame.GetNamedString(L"url");
    if (AddressWithoutFragment(url) == address) {
        return std::wstring(frame.GetNamedString(L"id"));
    }
    if (tree.HasKey(L"childFrames")) {
        for (const IJsonValue& child : tree.GetNamedArray(L"childFrames")) {
            std::wstring found = FindImageFrame(child.GetObject(), address, depth + 1);
            if (!found.empty()) {
                return found;
            }
        }
    }
    return {};
}

/// Finds the media type associated with the requested image.
static std::wstring FindImageMime(const JsonObject& tree, std::wstring_view address,
        unsigned int depth = 0) {
    if (depth >= 128) {
        return {};
    }
    JsonObject frame = tree.GetNamedObject(L"frame");
    winrt::hstring frameAddress = frame.GetNamedString(L"url");
    if (AddressWithoutFragment(frameAddress) == address) {
        return std::wstring(frame.GetNamedString(L"mimeType"));
    }
    if (tree.HasKey(L"resources")) {
        for (const IJsonValue& value : tree.GetNamedArray(L"resources")) {
            JsonObject resource = value.GetObject();
            winrt::hstring url = resource.GetNamedString(L"url");
            if (AddressWithoutFragment(url) == address) {
                return std::wstring(resource.GetNamedString(L"mimeType"));
            }
        }
    }
    if (tree.HasKey(L"childFrames")) {
        for (const IJsonValue& child : tree.GetNamedArray(L"childFrames")) {
            std::wstring found = FindImageMime(child.GetObject(), address, depth + 1);
            if (!found.empty()) {
                return found;
            }
        }
    }
    return {};
}

/// Starts retrieving the image from the current WebView document.
void ImageSaver::Start(ICoreWebView2* view, HWND window, const std::wstring& image, const std::wstring& frame,
        UINT completed, bool mainFrame, const ImageDocument* document) {
    browser = view;
    owner = window;
    completionMessage = completed;
    address = image;
    frameAddress = frame;
    requestedInMainFrame = mainFrame;
    if (document && document->response && document->address == AddressWithoutFragment(image)) {
        mime = document->mime;
        documentResponse = document->response;
        if (SUCCEEDED(documentResponse->GetContent(this))) {
            return;
        }
    }
    ReadResource();
}

/// Starts the DevTools sequence for reading an image from the loaded page.
void ImageSaver::ReadResource() {
    stage = -1;
    HRESULT status = Call(L"Page.enable", L"{}");
    if (FAILED(status)) {
        Finish(status);
    }
}

/// Reads the image bytes from the completed resource stream before continuing the save operation.
HRESULT STDMETHODCALLTYPE ImageSaver::Invoke(HRESULT status, IStream* stream) {
    if (!owner) {
        return S_OK;
    }
    ULARGE_INTEGER size = {};
    if (SUCCEEDED(status) && stream) {
        status = stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr);
        if (SUCCEEDED(status)) {
            status = IStream_Size(stream, &size);
        }
    }
    if (SUCCEEDED(status) && size.QuadPart > content.max_size()) {
        Finish(HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE));
        return S_OK;
    }
    if (SUCCEEDED(status) && !size.HighPart && size.LowPart) {
        try {
            content.resize(size.LowPart);
        } catch (const std::exception& error) {
            OutputDebugStringA(error.what());
            Finish(E_OUTOFMEMORY);
            return S_OK;
        }
        status = IStream_Read(stream, content.data(), size.LowPart);
        if (SUCCEEDED(status)) {
            Finish(S_OK);
            return S_OK;
        }
        content.clear();
    }
    ReadResource();
    return S_OK;
}

/// Reads a media resource from the exact frame that reported it.
void ImageSaver::StartResource(ICoreWebView2* view, HWND window, const std::wstring& uri,
        const std::wstring& frameId, const std::wstring& session, const std::wstring& mimeType,
        const std::wstring& page, UINT completed, bool preview) {
    browser = view;
    owner = window;
    completionMessage = completed;
    address = uri;
    frameAddress = page;
    mediaFrame = frameId;
    previewOnly = preview;
    mime = mimeType;
    media = true;
    sessionId = session;
    ReadFrameResource();
}

void ImageSaver::ReadFrameResource() {
    JsonObject request;
    request.SetNamedValue(L"frameId", JsonValue::CreateStringValue(mediaFrame));
    request.SetNamedValue(L"url", JsonValue::CreateStringValue(AddressWithoutFragment(address)));
    stage = 1;
    HRESULT status = Call(L"Page.getResourceContent", request.Stringify().c_str());
    if (FAILED(status)) {
        Invoke(status, static_cast<LPCWSTR>(nullptr));
    }
}

/// Reads a data URL locally, including percent-encoded binary bytes and Base64 payloads.
HRESULT ImageSaver::DecodeDataUrl() {
    std::wstring_view url = AddressWithoutFragment(address);
    size_t comma = url.find(L',');
    if (comma == url.npos || comma + 1 == url.size()) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    std::string body = winrt::to_string(url.substr(comma + 1));
    size_t written = 0;
    for (size_t i = 0; i < body.size(); ++i) {
        if (body[i] == '%' && i + 2 < body.size()) {
            const char* hex = body.data() + i + 1;
            unsigned char byte = 0;
            std::from_chars_result parsed = std::from_chars(hex, hex + 2, byte, 16);
            if (parsed.ec == std::errc{} && parsed.ptr == hex + 2) {
                body[written++] = static_cast<char>(byte);
                i += 2;
                continue;
            }
        }
        body[written++] = body[i];
    }
    body.resize(written);
    if (comma >= 7 && !_wcsnicmp(address.c_str() + comma - 7, L";base64", 7)) {
        return Decode(std::wstring(body.begin(), body.end()), true);
    }
    content.assign(body.begin(), body.end());
    return S_OK;
}

/// Loads a DOM-only resource in the original frame and session, respecting offline mode and site rules.
HRESULT ImageSaver::LoadMedium() {
    if (address.starts_with(L"data:")) {
        return DecodeDataUrl();
    }
    if (address.starts_with(L"https://") || address.starts_with(L"http://")) {
        if (IsWorkingOffline()) {
            return HRESULT_FROM_WIN32(ERROR_NETWORK_UNREACHABLE);
        }
        std::wstring host = CanonicalDomain(frameAddress);
        std::wstring site = RegistrableDomain(host);
        if (!RequestPolicy::Allows(address, site.empty() ? host : site, host)) {
            return E_ACCESSDENIED;
        }
    } else if (!address.starts_with(L"blob:")) {
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }
    JsonObject options;
    options.SetNamedValue(L"disableCache", JsonValue::CreateBooleanValue(false));
    options.SetNamedValue(L"includeCredentials", JsonValue::CreateBooleanValue(true));
    JsonObject request;
    request.SetNamedValue(L"frameId", JsonValue::CreateStringValue(mediaFrame));
    request.SetNamedValue(L"url", JsonValue::CreateStringValue(AddressWithoutFragment(address)));
    request.SetNamedValue(L"options", options);
    stage = MediaLoad;
    HRESULT status = Call(L"Network.loadNetworkResource", request.Stringify().c_str());
    if (FAILED(status)) {
        return status;
    }
    return E_PENDING;
}

/// Checks the response before opening a temporary file for an explicit save.
HRESULT ImageSaver::OpenStream(const JsonObject& resource) {
    streamId = resource.GetNamedString(L"stream", L"");
    int code = static_cast<int>(resource.GetNamedNumber(L"httpStatusCode", 200));
    if (!resource.GetNamedBoolean(L"success", false) || streamId.empty() || code != 200) {
        return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
    }
    JsonObject headers = resource.GetNamedObject(L"headers", JsonObject{ nullptr });
    if (headers) {
        using Header = winrt::Windows::Foundation::Collections::IKeyValuePair<winrt::hstring, IJsonValue>;
        for (const Header& entry : headers) {
            if (!_wcsicmp(entry.Key().c_str(), L"Content-Type")) {
                std::wstring type(entry.Value().GetString());
                type = type.substr(0, type.find(L';'));
                CharLowerBuffW(type.data(), static_cast<DWORD>(type.size()));
                if (type == L"text/html" || type == L"application/xhtml+xml") {
                    return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
                }
                if (type.starts_with(L"image/")
                        || type.starts_with(L"video/")
                        || type.starts_with(L"audio/")) {
                    mime = std::move(type);
                }
                break;
            }
        }
    }
    if (!previewOnly) {
        staged = std::make_shared<DownloadStage>();
        std::wstring file;
        winrt::check_hresult(staged->Prepare(file));
        winrt::check_hresult(SHCreateStreamOnFileEx(file.c_str(), STGM_WRITE | STGM_SHARE_EXCLUSIVE,
            FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &output));
    }
    return ReadChunk();
}

/// Requests one bounded block from the renderer.
HRESULT ImageSaver::ReadChunk() {
    JsonObject request;
    request.SetNamedValue(L"handle", JsonValue::CreateStringValue(streamId));
    request.SetNamedValue(L"size", JsonValue::CreateNumberValue(1024 * 1024));
    stage = MediaRead;
    HRESULT status = Call(L"IO.read", request.Stringify().c_str());
    if (FAILED(status)) {
        return status;
    }
    return E_PENDING;
}

/// Keeps preview pixels in memory but writes downloads to disk one block at a time.
HRESULT ImageSaver::ReadStream(const JsonObject& response) {
    std::wstring data(response.GetNamedString(L"data"));
    if (!data.empty()) {
        winrt::check_hresult(Decode(data, response.GetNamedBoolean(L"base64Encoded", false), previewOnly));
        if (output) {
            if (!streamed) {
                extension = DownloadExtension(mime, content);
            }
            ULONG bytes = static_cast<ULONG>(content.size());
            winrt::check_hresult(IStream_Write(output.Get(), content.data(), bytes));
            streamed += content.size();
            content.clear();
        }
    }
    if (!response.GetNamedBoolean(L"eof")) {
        return ReadChunk();
    }
    if (output) {
        winrt::check_hresult(output->Commit(STGC_DEFAULT));
    }
    if (!streamed && content.empty()) {
        return HRESULT_FROM_WIN32(ERROR_NO_DATA);
    }
    return S_OK;
}

/// Closes both ends of a media transfer on completion, failure or cancellation.
void ImageSaver::CloseStream() {
    if (media && owner) {
        KillTimer(owner, reinterpret_cast<UINT_PTR>(this));
    }
    output.Reset();
    if (browser && !streamId.empty()) {
        JsonObject request;
        request.SetNamedValue(L"handle", JsonValue::CreateStringValue(streamId));
        streamId.clear();
        HRESULT status = Call(L"IO.close", request.Stringify().c_str(), false);
        if (FAILED(status)) {
            OutputDebugStringW(PRODUCT_NAME L": could not close the media stream.\n");
        }
    }
}

/// Reuses a finished or pending preview when the user requests the original image.
bool ImageSaver::SavePreview(UINT completed) {
    if (result == E_PENDING) {
        completionMessage = completed;
        return true;
    }
    return SUCCEEDED(result) && PostMessageW(owner, completed, 0, 0);
}

/// Ends a media request that has stopped making progress.
bool ImageSaver::HandleTimeout(UINT_PTR timer) {
    if (timer != reinterpret_cast<UINT_PTR>(this) || result != E_PENDING) {
        return false;
    }
    Finish(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
    return true;
}

/// Returns the media bytes after successful retrieval.
std::span<const BYTE> ImageSaver::Content() const {
    if (FAILED(result)) {
        return {};
    }
    return content;
}

/// Processes a completed DevTools command in the image retrieval sequence.
HRESULT STDMETHODCALLTYPE ImageSaver::Invoke(HRESULT status, LPCWSTR json) {
    if (!owner || result != E_PENDING) {
        if (browser && stage == MediaLoad && SUCCEEDED(status) && json) {
            JsonObject response{ nullptr };
            if (JsonObject::TryParse(json, response) && response.HasKey(L"resource")) {
                streamId = response.GetNamedObject(L"resource").GetNamedString(L"stream", L"");
                CloseStream();
            }
            browser.Reset();
        }
        return S_OK;
    }
    bool missing = media && stage == 1 && FAILED(status);
    if (FAILED(status) && !missing) {
        if (json) {
            OutputDebugStringW(json);
        }
        Finish(status);
        return S_OK;
    }
    if (stage < 0) {
        stage = 0;
        if (documentResponse) {
            ComPtr<ICoreWebView2WebResourceResponseView> original = std::move(documentResponse);
            if (SUCCEEDED(original->GetContent(this))) {
                return S_OK;
            }
        }
        status = Call(L"Page.getResourceTree", L"{}");
        if (FAILED(status)) {
            Finish(status);
        }
        return S_OK;
    }
    try {
        if (missing) {
            status = LoadMedium();
            if (status != E_PENDING) {
                Finish(status);
            }
            return S_OK;
        }
        JsonObject response = JsonObject::Parse(json);
        if (stage == 0) {
            JsonObject tree = response.GetNamedObject(L"frameTree");
            std::wstring frame;
            if (requestedInMainFrame) {
                frame = std::wstring(tree.GetNamedObject(L"frame").GetNamedString(L"id"));
            } else {
                frame = FindImageFrame(tree, AddressWithoutFragment(frameAddress));
            }
            std::wstring resourceAddress(AddressWithoutFragment(address));
            if (mime.empty()) {
                mime = FindImageMime(tree, resourceAddress);
            }
            if (frame.empty()) {
                if (!sessionId.empty()) {
                    Finish(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
                    return S_OK;
                }
                stage = 2;
                status = Call(L"Target.getTargets", L"{}");
                if (FAILED(status)) {
                    Finish(status);
                }
                return S_OK;
            }
            mediaFrame = std::move(frame);
            if (completionMessage == ImageDragStartMessage) {
                media = true;
                previewOnly = true;
            }
            ReadFrameResource();
        } else if (stage == 2) {
            std::wstring target;
            std::wstring_view document = AddressWithoutFragment(frameAddress);
            for (const IJsonValue& value : response.GetNamedArray(L"targetInfos")) {
                JsonObject information = value.GetObject();
                winrt::hstring url = information.GetNamedString(L"url");
                if (AddressWithoutFragment(url) == document) {
                    target = information.GetNamedString(L"targetId");
                    break;
                }
            }
            if (target.empty()) {
                Finish(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
                return S_OK;
            }
            JsonObject request;
            request.SetNamedValue(L"targetId", JsonValue::CreateStringValue(target));
            request.SetNamedValue(L"flatten", JsonValue::CreateBooleanValue(true));
            stage = 3;
            status = Call(L"Target.attachToTarget", request.Stringify().c_str());
            if (FAILED(status)) {
                Finish(status);
            }
        } else if (stage == 3) {
            sessionId = response.GetNamedString(L"sessionId");
            ownsSession = true;
            stage = -1;
            status = Call(L"Page.enable", L"{}");
            if (FAILED(status)) {
                Finish(status);
            }
        } else {
            if (stage == MediaLoad) {
                status = OpenStream(response.GetNamedObject(L"resource"));
            } else if (stage == MediaRead) {
                status = ReadStream(response);
            } else {
                status = Decode(std::wstring(response.GetNamedString(L"content")),
                    response.GetNamedBoolean(L"base64Encoded"));
                if (media && (FAILED(status) || content.empty())) {
                    content.clear();
                    status = LoadMedium();
                }
            }
            if (status != E_PENDING) {
                Finish(status);
            }
        }
    } catch (const winrt::hresult_error& error) {
        Finish(error.code());
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        Finish(E_OUTOFMEMORY);
    }
    return S_OK;
}

/// Decodes the retrieved image data for saving or dragging.
HRESULT ImageSaver::Decode(const std::wstring& body, bool base64, bool append) {
    if (!append) {
        content.clear();
    }
    if (!base64) {
        std::string bytes = winrt::to_string(body);
        content.insert(content.end(), bytes.begin(), bytes.end());
        return S_OK;
    }
    DWORD size = 0;
    BOOL decoded = CryptStringToBinaryW(body.c_str(), static_cast<DWORD>(body.size()), CRYPT_STRING_BASE64,
        nullptr, &size, nullptr, nullptr);
    if (!decoded) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    size_t offset = content.size();
    if (size > content.max_size() - offset) {
        return E_OUTOFMEMORY;
    }
    content.resize(offset + size);
    decoded = CryptStringToBinaryW(body.c_str(), static_cast<DWORD>(body.size()), CRYPT_STRING_BASE64,
        content.data() + offset, &size, nullptr, nullptr);
    if (!decoded) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    content.resize(offset + size);
    return S_OK;
}

/// Records the result and notifies the owner that retrieval has finished.
void ImageSaver::Finish(HRESULT status) {
    CloseStream();
    if (media && SUCCEEDED(status) && content.empty() && !streamed) {
        status = HRESULT_FROM_WIN32(ERROR_NO_DATA);
    }
    result = status;
    if (SUCCEEDED(status) && !content.empty()) {
        extension = DownloadExtension(mime, content);
        if (extension.empty()) {
            std::wstring name = SuggestedName();
            const wchar_t* suffix = PathFindExtensionW(name.c_str());
            if (IsImageExtension(suffix)) {
                extension = suffix;
                CharLowerBuffW(extension.data(), static_cast<DWORD>(extension.size()));
            }
        }
    }
    if (FAILED(status)) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": reading image resource at step %d failed: 0x%08X\n", stage,
            static_cast<unsigned int>(status));
        OutputDebugStringW(message);
    }
    if (owner && !PostMessageW(owner, completionMessage, 0, 0)) {
        OutputDebugStringW(PRODUCT_NAME L": dispatching the image save request failed.\n");
    }
}

/// Derives a suggested local filename from the image URL and type.
std::wstring ImageSaver::SuggestedName() const {
    std::wstring name = address.substr(0, address.find_first_of(L"?#"));
    size_t slash = name.find_last_of(L"/\\");
    if (slash != std::wstring::npos) {
        name.erase(0, slash + 1);
    }
    if (name.empty() || address.starts_with(L"data:") || address.starts_with(L"blob:")) {
        name = media ? L"media" : L"obrazek";
    }
    return name;
}

/// Writes the retrieved image bytes to the chosen local file.
HRESULT ImageSaver::SaveFile(const std::wstring& path) const {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD written = 0;
    BOOL saved = WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
    HRESULT status = saved ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    if (saved && written != content.size()) {
        status = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }
    CloseHandle(file);
    if (FAILED(status)) {
        DeleteFileW(path.c_str());
    }
    return status;
}

/// Reports whether the retrieved image can be offered as a local drag file.
bool ImageSaver::CanDrag() const {
    return SUCCEEDED(result) && !content.empty() && IsImageExtension(extension.c_str());
}

/// Creates the temporary local image file used for dragging.
HRESULT ImageSaver::PrepareDragFile(std::wstring& path) const {
    if (!CanDrag()) {
        return E_FAIL;
    }
    wchar_t temporary[MAX_PATH + 1] = {};
    DWORD length = GetTempPathW(ARRAYSIZE(temporary), temporary);
    if (!length || length >= ARRAYSIZE(temporary)) {
        return HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME);
    }
    GUID id = {};
    HRESULT status = CoCreateGuid(&id);
    wchar_t name[40] = {};
    if (FAILED(status) || !StringFromGUID2(id, name, ARRAYSIZE(name))) {
        return E_FAIL;
    }
    std::wstring file = std::wstring(temporary) + name + extension;
    status = SaveFile(file);
    if (FAILED(status)) {
        return status;
    }
    bool embedded = address.starts_with(L"data:") || address.starts_with(L"blob:");
    status = CheckDownloadAttachment(file, embedded ? frameAddress : address);
    if (FAILED(status)) {
        DeleteFileW(file.c_str());
        return status;
    }
    path = std::move(file);
    return S_OK;
}

/// Converts the selected resource at its original size to a top-down clipboard bitmap with alpha.
static HRESULT ClipboardBitmap(std::span<const BYTE> bytes, HGLOBAL& memory) {
    if (bytes.empty() || bytes.size() > MAXUINT) {
        return E_INVALIDARG;
    }
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));
    if (!stream) {
        return E_OUTOFMEMORY;
    }
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapSource> source;
    HRESULT status = CoCreateInstance(CLSID_WICImagingFactory1, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    if (SUCCEEDED(status)) {
        status = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
            &decoder);
    }
    if (SUCCEEDED(status)) {
        status = decoder->GetFrame(0, &frame);
    }
    if (SUCCEEDED(status)) {
        status = WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, frame.Get(), &source);
    }
    UINT width = 0;
    UINT height = 0;
    if (SUCCEEDED(status)) {
        status = source->GetSize(&width, &height);
    }
    if (FAILED(status)) {
        return status;
    }
    if (!width
            || !height
            || width > 32768
            || height > 32768
            || height > (MAXUINT - sizeof(BITMAPV5HEADER)) / (4 * width)) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    UINT stride = width * 4;
    UINT size = stride * height;
    memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(BITMAPV5HEADER) + size);
    if (!memory) {
        return E_OUTOFMEMORY;
    }
    BITMAPV5HEADER* header = static_cast<BITMAPV5HEADER*>(GlobalLock(memory));
    if (!header) {
        return E_OUTOFMEMORY;
    }
    header->bV5Size = sizeof(*header);
    header->bV5Width = static_cast<LONG>(width);
    header->bV5Height = -static_cast<LONG>(height);
    header->bV5Planes = 1;
    header->bV5BitCount = 32;
    header->bV5Compression = BI_BITFIELDS;
    header->bV5SizeImage = size;
    header->bV5RedMask = 0x00FF0000;
    header->bV5GreenMask = 0x0000FF00;
    header->bV5BlueMask = 0x000000FF;
    header->bV5AlphaMask = 0xFF000000;
    header->bV5CSType = LCS_sRGB;
    status = source->CopyPixels(nullptr, stride, size, reinterpret_cast<BYTE*>(header + 1));
    GlobalUnlock(memory);
    return status;
}

/// Transfers the decoded image to Windows only after the entire bitmap has been prepared.
HRESULT ImageSaver::CopyToClipboard() const {
    if (FAILED(result)) {
        return result;
    }
    HGLOBAL memory = nullptr;
    HRESULT status = ClipboardBitmap(content, memory);
    if (SUCCEEDED(status)) {
        if (OpenClipboard(owner)) {
            if (EmptyClipboard() && SetClipboardData(CF_DIBV5, memory)) {
                memory = nullptr;
            } else {
                status = CLIPBRD_E_CANT_SET;
            }
            CloseClipboard();
        } else {
            status = CLIPBRD_E_CANT_OPEN;
        }
    }
    if (memory) {
        GlobalFree(memory);
    }
    return status;
}

/// Prompts for a path and saves the retrieved image.
void ImageSaver::Prompt(ConnectionStatus* connection, const DownloadManager* history) {
    if (history && history->HasCompleted(address)) {
        return;
    }
    HRESULT status = result;
    std::wstring path;
    if (SUCCEEDED(status)) {
        status = ChooseDownloadPath(owner, SuggestedName(), path, extension);
    }
    DownloadStage download;
    if (SUCCEEDED(status) && !staged) {
        std::wstring temporary;
        status = download.Prepare(temporary);
        if (SUCCEEDED(status)) {
            status = SaveFile(temporary);
        }
    }
    if (SUCCEEDED(status)) {
        bool embedded = address.starts_with(L"data:") || address.starts_with(L"blob:");
        DownloadStage& prepared = staged ? *staged : download;
        status = prepared.Publish(path, embedded ? frameAddress : address);
    }
    if (SUCCEEDED(status)) {
        status = RecordImageDownload(browser.Get(), address, path, staged ? streamed : content.size());
    }
    if (FAILED(status) && status != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        wchar_t message[256] = {};
        if (media) {
            swprintf_s(message, L"%ls\n\nHRESULT: 0x%08X", T(TXT_MEDIA_SAVE_FAILED),
                static_cast<unsigned int>(status));
        } else {
            swprintf_s(message, T(TXT_THE_IMAGE_COULD_NOT_BE_SAVED), static_cast<unsigned int>(status));
        }
        ShowSaveError(owner, connection, message);
    }
}

/// Releases the browser ownership and ends the pending image operation.
void ImageSaver::Close() {
    CloseStream();
    owner = nullptr;
    staged.reset();
    if (browser && ownsSession && !sessionId.empty()) {
        JsonObject request;
        request.SetNamedValue(L"sessionId", JsonValue::CreateStringValue(sessionId));
        HRESULT status = browser->CallDevToolsProtocolMethod(L"Target.detachFromTarget",
            request.Stringify().c_str(), nullptr);
        if (FAILED(status)) {
            OutputDebugStringW(PRODUCT_NAME L": disconnecting the image frame session failed.\n");
        }
        sessionId.clear();
    }
    documentResponse.Reset();
    if (stage != MediaLoad) {
        browser.Reset();
    }
    content.clear();
}

/// Sends a DevTools command for the current image retrieval stage.
HRESULT ImageSaver::Call(const wchar_t* method, const wchar_t* arguments, bool waitForResult) {
    if (media
            && waitForResult
            && !SetTimer(owner, reinterpret_cast<UINT_PTR>(this), NetworkTimeout, nullptr)) {
        return E_FAIL;
    }
    ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* handler = waitForResult ? this : nullptr;
    if (sessionId.empty()) {
        return browser->CallDevToolsProtocolMethod(method, arguments, handler);
    }
    ComPtr<ICoreWebView2_11> sessions;
    HRESULT status = browser.As(&sessions);
    if (SUCCEEDED(status)) {
        status = sessions->CallDevToolsProtocolMethodForSession(sessionId.c_str(), method, arguments,
            handler);
    }
    return status;
}

/// Adds a native Unicode string format to the shell data object.
static HRESULT AddDragText(IDataObject* data, CLIPFORMAT format, std::wstring_view text) {
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (text.size() + 1) * sizeof(wchar_t));
    if (!memory) {
        return E_OUTOFMEMORY;
    }
    void* buffer = GlobalLock(memory);
    if (!buffer) {
        DWORD error = GetLastError();
        GlobalFree(memory);
        return HRESULT_FROM_WIN32(error);
    }
    std::memcpy(buffer, text.data(), text.size() * sizeof(wchar_t));
    GlobalUnlock(memory);
    FORMATETC formatInfo = { format, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM storage = {};
    storage.tymed = TYMED_HGLOBAL;
    storage.hGlobal = memory;
    HRESULT result = data->SetData(&formatInfo, &storage, TRUE);
    if (FAILED(result)) {
        ReleaseStgMedium(&storage);
    }
    return result;
}

static HRESULT SetDragPreview(HWND owner, IDataObject* data, std::span<const BYTE> preview,
        const DragImagePlacement& placement) {
    ComPtr<IDragSourceHelper> helper;
    HRESULT result = CoCreateInstance(CLSID_DragDropHelper, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&helper));
    if (FAILED(result)) {
        return result;
    }
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(preview.data(), static_cast<UINT>(preview.size())));
    if (!stream) {
        return E_OUTOFMEMORY;
    }
    int size = MulDiv(200, GetSystemDialogDpi(owner), USER_DEFAULT_SCREEN_DPI);
    bool positioned = placement.size.cx > 0 && placement.size.cy > 0;
    if (positioned) {
        size = std::min<int>(size, std::max(placement.size.cx, placement.size.cy));
    }
    SHDRAGIMAGE image = {};
    image.crColorKey = CLR_NONE;
    image.hbmpDragImage = DecodeThumbnail(stream.Get(), size, false, &image.sizeDragImage);
    if (!image.hbmpDragImage) {
        return E_FAIL;
    }
    int width = image.sizeDragImage.cx;
    int height = image.sizeDragImage.cy;
    if (positioned) {
        int x = MulDiv(placement.offset.x, width, placement.size.cx);
        int y = MulDiv(placement.offset.y, height, placement.size.cy);
        image.ptOffset = POINT{ std::clamp(x, 0, width - 1), std::clamp(y, 0, height - 1) };
    } else {
        image.ptOffset = POINT{ width / 2, height / 2 };
    }
    result = helper->InitializeFromBitmap(&image, data);
    if (FAILED(result)) {
        DeleteObject(image.hbmpDragImage);
    }
    return result;
}

/// Performs the shell drag, including the source link when available.
static HRESULT DragShellItem(HWND owner, const wchar_t* path, DWORD allowedEffects, std::wstring_view address,
        std::span<const BYTE> preview, const DragImagePlacement& placement) {
    ComPtr<IShellItem> item;
    HRESULT result = SHCreateItemFromParsingName(path, nullptr, IID_PPV_ARGS(&item));
    if (FAILED(result)) {
        return result;
    }
    ComPtr<IDataObject> data;
    result = item->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data));
    if (FAILED(result)) {
        return result;
    }
    if (!address.empty()) {
        CLIPFORMAT urlFormat = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(CFSTR_INETURLW));
        if (!urlFormat || FAILED(AddDragText(data.Get(), urlFormat, address))) {
            OutputDebugStringW(PRODUCT_NAME L": adding the URL to the file drag failed.\n");
        }
        if (FAILED(AddDragText(data.Get(), CF_UNICODETEXT, address))) {
            OutputDebugStringW(PRODUCT_NAME L": adding the text to the file drag failed.\n");
        }
    }
    if (!preview.empty()) {
        if (FAILED(SetDragPreview(owner, data.Get(), preview, placement))) {
            OutputDebugStringW(PRODUCT_NAME L": could not set the image drag preview.\n");
        }
        if (GetAsyncKeyState(VK_LBUTTON) >= 0) {
            return DRAGDROP_S_CANCEL;
        }
    }
    DWORD effect = DROPEFFECT_NONE;
    return SHDoDragDrop(owner, data.Get(), nullptr, allowedEffects, &effect);
}

/// Starts a native drag of a local file from the page or Downloads window.
HRESULT DragFile(HWND owner, const wchar_t* path, DWORD allowedEffects, std::wstring_view address,
        std::span<const BYTE> preview, const DragImagePlacement& placement) {
    HRESULT result = OleInitialize(nullptr);
    if (FAILED(result)) {
        return result;
    }
    result = DragShellItem(owner, path, allowedEffects, address, preview, placement);
    OleUninitialize();
    return result;
}

/// Sets up browser messaging for loading and dragging page images.
void ImageDrag::Initialize(ICoreWebView2* view, HWND window) {
    GUID key = {};
    wchar_t identifier[40] = {};
    HRESULT result = CoCreateGuid(&key);
    if (FAILED(result) || !StringFromGUID2(key, identifier, ARRAYSIZE(identifier))) {
        OutputDebugStringW(PRODUCT_NAME L": creating the image drag identifier failed.\n");
        return;
    }
    prefix = std::wstring(PRODUCT_NAME L"-image-drag:") + identifier + L":";
    std::wstring script = L"(() => { const prefix = \"" + prefix + L"\";";
    script += L"const dragX = " + std::to_wstring(GetSystemMetrics(SM_CXDRAG)) + L";";
    script += L"const dragY = " + std::to_wstring(GetSystemMetrics(SM_CYDRAG)) + L";";
    script += ImageDragScript;
    result = view->AddScriptToExecuteOnDocumentCreated(script.c_str(), nullptr);
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": adding the image drag script failed.\n");
        return;
    }
    result = view->QueryInterface(IID_PPV_ARGS(&browser));
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": opening the browser for image dragging failed.\n");
        return;
    }
    owner = window;
    ComPtr<ICoreWebView2WebResourceResponseReceivedEventHandler> handler =
        Microsoft::WRL::Callback<ICoreWebView2WebResourceResponseReceivedEventHandler>(
            this, &ImageDrag::ResponseReceived);
    if (!handler || FAILED(browser->add_WebResourceResponseReceived(handler.Get(), &responseToken))) {
        OutputDebugStringW(PRODUCT_NAME L": tracking image documents failed.\n");
    }
}

/// Resets the image drag state and tracks the new document address.
void ImageDrag::Navigate(const std::wstring& target) {
    SetDocumentDrag(false);
    Reset();
    document = ImageDocument{};
    document.address = AddressWithoutFragment(target);
}

/// Returns the current main document for image saves and dragging.
const ImageDocument& ImageDrag::GetDocument() const {
    return document;
}

/// Checks the main document response for an image that can be dragged directly from its tab.
HRESULT ImageDrag::ResponseReceived(ICoreWebView2*,
        ICoreWebView2WebResourceResponseReceivedEventArgs* args) {
    if (document.address.empty() || document.response) {
        return S_OK;
    }
    ComPtr<ICoreWebView2WebResourceRequest> request;
    PWSTR uri = nullptr;
    HRESULT result = args->get_Request(&request);
    if (SUCCEEDED(result)) {
        result = request->get_Uri(&uri);
    }
    bool matches = SUCCEEDED(result) && uri && AddressWithoutFragment(uri) == document.address;
    CoTaskMemFree(uri);
    if (matches) {
        ComPtr<ICoreWebView2WebResourceResponseView> response;
        ComPtr<ICoreWebView2HttpResponseHeaders> headers;
        PWSTR type = nullptr;
        result = args->get_Response(&response);
        if (SUCCEEDED(result)) {
            result = response->get_Headers(&headers);
        }
        if (SUCCEEDED(result)) {
            result = headers->GetHeader(L"Content-Type", &type);
        }
        if (SUCCEEDED(result) && type && !_wcsnicmp(type, L"image/", 6)) {
            document.response = response;
            document.mime.assign(type, wcscspn(type, L"; "));
            CharLowerBuffW(document.mime.data(), static_cast<DWORD>(document.mime.size()));
            if (document.address.starts_with(L"https://") || document.address.starts_with(L"http://")) {
                SetDocumentDrag(true);
            }
        } else {
            document.address.clear();
        }
        CoTaskMemFree(type);
    }
    return S_OK;
}

void ImageDrag::SetDocumentDrag(bool enabled) {
    if (!enabled && !documentDrags) {
        return;
    }
    HRESULT result = S_OK;
    if (enabled) {
        result = browser->GetDevToolsProtocolEventReceiver(L"Input.dragIntercepted", &documentDrags);
        if (SUCCEEDED(result)) {
            ComPtr<ICoreWebView2DevToolsProtocolEventReceivedEventHandler> handler =
                Microsoft::WRL::Callback<ICoreWebView2DevToolsProtocolEventReceivedEventHandler>(
                    this, &ImageDrag::DragIntercepted);
            if (handler) {
                result = documentDrags->add_DevToolsProtocolEventReceived(handler.Get(), &dragToken);
            } else {
                result = E_OUTOFMEMORY;
            }
        }
    }
    if (SUCCEEDED(result)) {
        const wchar_t* options = enabled ? LR"({"enabled":true})" : LR"({"enabled":false})";
        result = browser->CallDevToolsProtocolMethod(L"Input.setInterceptDrags", options, nullptr);
    }
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": configuring image document dragging failed.\n");
    }
    if (documentDrags && (!enabled || FAILED(result))) {
        if (dragToken.value) {
            documentDrags->remove_DevToolsProtocolEventReceived(dragToken);
            dragToken = {};
        }
        documentDrags.Reset();
    }
}

HRESULT ImageDrag::DragIntercepted(ICoreWebView2* sender,
        ICoreWebView2DevToolsProtocolEventReceivedEventArgs*) {
    HRESULT result = sender->CallDevToolsProtocolMethod(L"Input.cancelDragging", L"{}", nullptr);
    if (document.response) {
        Begin(document.address, document.address, document.address.c_str());
    }
    return result;
}

/// Reads the requested image on the drag gesture, using the original response for image documents.
bool ImageDrag::HandleMessage(std::wstring_view message, const wchar_t* source) {
    if (!browser || !source || !message.starts_with(prefix)) {
        return false;
    }
    message.remove_prefix(prefix.size());
    size_t separator = message.find(L'\n');
    if (separator == std::wstring_view::npos) {
        return true;
    }
    DragImagePlacement placement;
    int fields = _snwscanf_s(message.data(), separator, L"%9ld,%9ld,%9ld,%9ld", &placement.size.cx,
        &placement.size.cy, &placement.offset.x, &placement.offset.y);
    if (fields != 4) {
        placement = {};
    }
    message.remove_prefix(separator + 1);
    separator = message.find(L'\n');
    if (separator == std::wstring_view::npos) {
        return true;
    }
    std::wstring_view image = message.substr(separator + 1);
    if (!image.starts_with(L"https://")
            && !image.starts_with(L"http://")
            && !image.starts_with(L"data:image/")
            && !image.starts_with(L"blob:")) {
        return true;
    }
    Begin(image, message.substr(0, separator), source, placement);
    return true;
}

void ImageDrag::Begin(std::wstring_view image, std::wstring_view link, const wchar_t* source,
        const DragImagePlacement& placement) {
    Reset();
    pending = Microsoft::WRL::Make<ImageSaver>();
    if (!pending) {
        OutputDebugStringW(PRODUCT_NAME L": could not prepare the image drag.\n");
        return;
    }
    if (link.empty()) {
        link = image;
    }
    if (link.starts_with(L"https://") || link.starts_with(L"http://") || link.starts_with(L"ftp://")) {
        dragAddress = link;
    }
    imageAddress = image;
    dragPlacement = placement;
    const ImageDocument* imageDocument;
    if (AddressWithoutFragment(image) == AddressWithoutFragment(source)) {
        imageDocument = &document;
    } else {
        imageDocument = nullptr;
    }
    pending->Start(browser.Get(), owner, imageAddress, source, ImageDragStartMessage, true, imageDocument);
}

bool ImageDrag::HandleTimeout(UINT_PTR timer) {
    return pending && pending->HandleTimeout(timer);
}

/// Starts a native drag for the prepared local image file.
void ImageDrag::Start() {
    if (!pending || !pending->CanDrag()) {
        return;
    }
    ComPtr<ImageSaver> image = std::move(pending);
    if (GetAsyncKeyState(VK_LBUTTON) >= 0) {
        return;
    }
    std::wstring file;
    HRESULT result = image->PrepareDragFile(file);
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": preparing the temporary image file for dragging failed.\n");
        return;
    }
    draggedImages.emplace(file, std::move(imageAddress));
    std::wstring link = std::move(dragAddress);
    HRESULT dragged = DragFile(owner, file.c_str(), DROPEFFECT_COPY, link, image->Content(), dragPlacement);
    if (dragged != DRAGDROP_S_DROP) {
        draggedImages.erase(file);
        DeleteFileW(file.c_str());
    }
    if (FAILED(dragged)) {
        OutputDebugStringW(PRODUCT_NAME L": starting the native image drag failed.\n");
    }
}

std::wstring ImageDrag::DropTarget(const wchar_t* path) {
    std::map<std::wstring, std::wstring>::const_iterator found = draggedImages.find(path);
    if (found != draggedImages.end()) {
        return found->second;
    }
    return BuildFileTarget(path);
}

void ImageDrag::RemoveTemporaryFiles() {
    for (const std::pair<const std::wstring, std::wstring>& item : draggedImages) {
        if (!DeleteFileW(item.first.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
            OutputDebugStringW(PRODUCT_NAME L": could not remove a temporary image file.\n");
        }
    }
    draggedImages.clear();
}

/// Clears the currently prepared image drag state.
void ImageDrag::Reset() {
    if (pending) {
        pending->Close();
        pending.Reset();
    }
    dragAddress.clear();
    imageAddress.clear();
}

/// Releases the browser and any pending image files or drag state.
void ImageDrag::Close() {
    SetDocumentDrag(false);
    Reset();
    if (browser && responseToken.value) {
        browser->remove_WebResourceResponseReceived(responseToken);
        responseToken = {};
    }
    document = ImageDocument{};
    owner = nullptr;
    browser.Reset();
}

/// Builds a suggested screenshot filename with the current timestamp.
static std::wstring TimestampedFileName(const wchar_t* extension) {
    SYSTEMTIME localTime{};
    GetLocalTime(&localTime);
    wchar_t name[96]{};
    swprintf_s(name, L"%s-%04u%02u%02u-%02u%02u%02u.%s", PRODUCT_NAME, localTime.wYear, localTime.wMonth,
        localTime.wDay, localTime.wHour, localTime.wMinute, localTime.wSecond, extension);
    return name;
}

/// Decodes one Chromium PNG into an image stream for Windows Imaging Component.
static HRESULT DecodeScreenshot(LPCWSTR json, IStream** stream) {
    winrt::hstring encoded = JsonObject::Parse(json).GetNamedString(L"data");
    DWORD length = 0;
    if (!CryptStringToBinaryW(encoded.c_str(), encoded.size(), CRYPT_STRING_BASE64, nullptr,
            &length, nullptr, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!length) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    std::vector<BYTE> bytes(length);
    if (!CryptStringToBinaryW(encoded.c_str(), encoded.size(), CRYPT_STRING_BASE64, bytes.data(),
            &length, nullptr, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    *stream = SHCreateMemStream(bytes.data(), length);
    if (*stream) {
        return S_OK;
    }
    return E_OUTOFMEMORY;
}

/// Reduces the page to an opaque GIF palette before passing it to the shared exact-color encoder.
static HRESULT QuantizeScreenshot(IWICImagingFactory* factory, IWICBitmapSource* source,
    IWICFormatConverter** output) {
    ComPtr<IWICPalette> palette;
    HRESULT result = factory->CreatePalette(&palette);
    if (SUCCEEDED(result)) {
        result = palette->InitializeFromBitmap(source, 256, FALSE);
    }
    ComPtr<IWICFormatConverter> indexed;
    if (SUCCEEDED(result)) {
        result = factory->CreateFormatConverter(&indexed);
    }
    if (SUCCEEDED(result)) {
        result = indexed->Initialize(source, GUID_WICPixelFormat8bppIndexed,
            WICBitmapDitherTypeErrorDiffusion, palette.Get(), 0, WICBitmapPaletteTypeCustom);
    }
    if (SUCCEEDED(result)) {
        *output = indexed.Detach();
    }
    return result;
}

/// Transfers a captured image to the shared encoder as top-down BGRA pixel data.
static HRESULT ExportScreenshot(IWICImagingFactory* factory, IWICBitmapSource* frame, const wchar_t* path,
        SnapshotFormat format) {
    UINT width = 0;
    UINT height = 0;
    HRESULT result = frame->GetSize(&width, &height);
    if (FAILED(result)) {
        return result;
    }
    if (!width || !height || width > MAXUINT / 4 || height > MAXUINT / (width * 4)) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    ComPtr<IWICBitmapSource> source(frame);
    ComPtr<IWICFormatConverter> indexed;
    if (format == SnapshotFormat::Gif) {
        result = QuantizeScreenshot(factory, frame, &indexed);
        if (SUCCEEDED(result)) {
            source = indexed;
        }
    }
    ComPtr<IWICFormatConverter> bgra;
    if (SUCCEEDED(result)) {
        result = factory->CreateFormatConverter(&bgra);
    }
    if (SUCCEEDED(result)) {
        result = bgra->Initialize(source.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
            nullptr, 0, WICBitmapPaletteTypeCustom);
    }
    if (FAILED(result)) {
        return result;
    }
    UINT stride = width * 4;
    UINT size = stride * height;
    std::vector<BYTE> pixels(size);
    result = bgra->CopyPixels(nullptr, stride, size, pixels.data());
    if (SUCCEEDED(result) && !ImageExport::Save(path, format, width, height, stride, pixels.data())) {
        result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }
    return result;
}

/// Starts an asynchronous capture of the current WebView.
HRESULT PageScreenshot::Start(ICoreWebView2Controller* controller, HWND window, bool fullPage) {
    owner = window;
    ComPtr<ICoreWebView2> view;
    HRESULT status = controller->get_CoreWebView2(&view);
    if (FAILED(status)) {
        return status;
    }
    if (!fullPage) {
        constexpr wchar_t parameters[] = LR"({"format":"png","fromSurface":true})";
        return view->CallDevToolsProtocolMethod(L"Page.captureScreenshot", parameters, this);
    }
    status = controller->get_ZoomFactor(&zoom);
    if (FAILED(status)) {
        return status;
    }
    browser = view;
    return view->ExecuteScript(ScreenshotLayoutScript, this);
}

/// Converts the scrollbar-free document dimensions from CSS pixels to WebView viewport units.
HRESULT PageScreenshot::CaptureFullPage(LPCWSTR json) {
    ComPtr<ICoreWebView2> view = std::move(browser);
    JsonObject size = JsonObject::Parse(json);
    double width = size.GetNamedNumber(L"width") * zoom;
    double height = size.GetNamedNumber(L"height") * zoom;
    JsonObject clip;
    clip.SetNamedValue(L"x", JsonValue::CreateNumberValue(0));
    clip.SetNamedValue(L"y", JsonValue::CreateNumberValue(0));
    clip.SetNamedValue(L"width", JsonValue::CreateNumberValue(width));
    clip.SetNamedValue(L"height", JsonValue::CreateNumberValue(height));
    clip.SetNamedValue(L"scale", JsonValue::CreateNumberValue(1));
    JsonObject request;
    request.SetNamedValue(L"format", JsonValue::CreateStringValue(L"png"));
    request.SetNamedValue(L"fromSurface", JsonValue::CreateBooleanValue(true));
    request.SetNamedValue(L"captureBeyondViewport", JsonValue::CreateBooleanValue(true));
    request.SetNamedValue(L"clip", clip);
    return view->CallDevToolsProtocolMethod(L"Page.captureScreenshot", request.Stringify().c_str(), this);
}

/// Processes the result of the pending screenshot capture.
HRESULT STDMETHODCALLTYPE PageScreenshot::Invoke(HRESULT status, LPCWSTR json) {
    if (!owner) {
        return S_OK;
    }
    result = status;
    if (SUCCEEDED(result)) {
        try {
            if (browser) {
                result = CaptureFullPage(json);
                if (SUCCEEDED(result)) {
                    return S_OK;
                }
            } else {
                result = DecodeScreenshot(json, &image);
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        } catch (const std::bad_alloc&) {
            result = E_OUTOFMEMORY;
        }
    }
    if (!PostMessageW(owner, PAGE_SCREENSHOT_READY, 0, 0)) {
        OutputDebugStringW(PRODUCT_NAME L": dispatching the page screenshot failed.\n");
    }
    return S_OK;
}

/// Uses the same destination, format list and encoder for page and window screenshots.
static HRESULT SaveScreenshot(HWND window, IWICImagingFactory* factory, IWICBitmapSource* source) {
    try {
        wchar_t path[MAX_PATH]{};
        wcscpy_s(path, TimestampedFileName(L"png").c_str());
        std::wstring initialDirectory = ResolveSaveFolder(SaveFolder::Screenshots);
        SnapshotFormat format = SnapshotFormat::Png;
        HRESULT status = ImageExport::ChoosePath(window, initialDirectory.c_str(), path, format);
        if (FAILED(status)) {
            return status;
        }
        RememberSaveFolder(SaveFolder::Screenshots, path);
        return ExportScreenshot(factory, source, path, format);
    } catch (const std::bad_alloc&) {
        return E_OUTOFMEMORY;
    }
}

/// Decodes the captured WebView image before offering the save dialog.
HRESULT PageScreenshot::Save(HWND window) const {
    if (FAILED(result)) {
        return result;
    }
    ComPtr<IWICImagingFactory> factory;
    HRESULT status = CoCreateInstance(CLSID_WICImagingFactory1, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    ComPtr<IWICBitmapDecoder> decoder;
    if (SUCCEEDED(status)) {
        status = factory->CreateDecoderFromStream(image.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
            &decoder);
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (SUCCEEDED(status)) {
        status = decoder->GetFrame(0, &frame);
    }
    if (FAILED(status)) {
        return status;
    }
    return SaveScreenshot(window, factory.Get(), frame.Get());
}

/// Prints the nonclient frame and the composited child windows into a private bitmap.
static HRESULT CaptureWindowBitmap(HWND window, IWICImagingFactory* factory, IWICBitmap** image,
        WICRect& visible) {
    RECT bounds = {};
    if (!GetWindowRect(window, &bounds)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    RECT frame = {};
    RECT area = bounds;
    HRESULT status = DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame));
    if (SUCCEEDED(status) && !IntersectRect(&area, &bounds, &frame)) {
        return E_FAIL;
    }
    visible.X = area.left - bounds.left;
    visible.Y = area.top - bounds.top;
    visible.Width = area.right - area.left;
    visible.Height = area.bottom - area.top;
    HDC screen = GetDC(window);
    if (!screen) {
        return E_FAIL;
    }
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, bounds.right - bounds.left, bounds.bottom - bounds.top);
    ReleaseDC(window, screen);
    status = E_OUTOFMEMORY;
    if (dc && bitmap) {
        HGDIOBJ original = SelectObject(dc, bitmap);
        status = E_FAIL;
        if (original) {
            BOOL printed = PrintWindow(window, dc, PW_RENDERFULLCONTENT);
            SelectObject(dc, original);
            if (printed) {
                status = factory->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapIgnoreAlpha, image);
            }
        }
    }
    if (dc) {
        DeleteDC(dc);
    }
    if (bitmap) {
        DeleteObject(bitmap);
    }
    return status;
}

/// Captures the visible frame, excluding the invisible resize margins and any overlapping applications.
HRESULT SaveWindowScreenshot(HWND window) {
    ComPtr<IWICImagingFactory> factory;
    HRESULT status = CoCreateInstance(CLSID_WICImagingFactory1, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    WICRect visible = {};
    ComPtr<IWICBitmap> image;
    if (SUCCEEDED(status)) {
        status = CaptureWindowBitmap(window, factory.Get(), &image, visible);
    }
    ComPtr<IWICBitmapClipper> clipper;
    if (SUCCEEDED(status)) {
        status = factory->CreateBitmapClipper(&clipper);
    }
    if (SUCCEEDED(status)) {
        status = clipper->Initialize(image.Get(), &visible);
    }
    if (FAILED(status)) {
        return status;
    }
    return SaveScreenshot(window, factory.Get(), clipper.Get());
}

/// Releases the browser reference and any pending capture state.
void PageScreenshot::Close() {
    owner = nullptr;
    browser.Reset();
}

/// Selects the favicon image frame closest to the requested dimensions.
static ComPtr<IWICBitmapFrameDecode> SelectFaviconFrame(IWICBitmapDecoder* decoder, UINT size) {
    ComPtr<IWICBitmapFrameDecode> selected;
    UINT count = 0;
    UINT bestSize = 0;
    bool bestShrinks = false;
    if (FAILED(decoder->GetFrameCount(&count))) {
        return selected;
    }
    for (UINT index = 0; index < count; ++index) {
        ComPtr<IWICBitmapFrameDecode> frame;
        UINT width = 0;
        UINT height = 0;
        if (FAILED(decoder->GetFrame(index, &frame))
                || FAILED(frame->GetSize(&width, &height))
                || width == 0
                || height == 0) {
            continue;
        }
        if (width == size && height == size) {
            return frame;
        }
        bool shrinks = width >= size && height >= size;
        UINT dimension = std::max(width, height);
        if (!selected
                || shrinks && !bestShrinks
                || shrinks == bestShrinks && (shrinks ? dimension < bestSize : dimension > bestSize)) {
            selected = frame;
            bestSize = dimension;
            bestShrinks = shrinks;
        }
    }
    return selected;
}

static HBITMAP DecodeThumbnail(IStream* stream, int size, bool premultiply, SIZE* dragSize) {
    if (!stream || size <= 0) {
        return nullptr;
    }
    LARGE_INTEGER start = {};
    if (FAILED(stream->Seek(start, STREAM_SEEK_SET, nullptr))) {
        return nullptr;
    }
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    ComPtr<IWICBitmapDecoder> decoder;
    if (SUCCEEDED(result)) {
        result = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
    }
    if (FAILED(result)) {
        return nullptr;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (dragSize) {
        if (FAILED(decoder->GetFrame(0, &frame))) {
            return nullptr;
        }
    } else {
        frame = SelectFaviconFrame(decoder.Get(), size);
        if (!frame) {
            return nullptr;
        }
    }
    UINT width = 0;
    UINT height = 0;
    result = frame->GetSize(&width, &height);
    if (FAILED(result) || !width || !height || width > INT_MAX || height > INT_MAX) {
        return nullptr;
    }
    UINT scaledWidth = size;
    UINT scaledHeight = size;
    if (width > height) {
        scaledHeight = std::max(1, MulDiv(static_cast<int>(height), size, static_cast<int>(width)));
    } else if (height > width) {
        scaledWidth = std::max(1, MulDiv(static_cast<int>(width), size, static_cast<int>(height)));
    }
    ComPtr<IWICBitmapSource> source(frame.Get());
    if (width != scaledWidth || height != scaledHeight) {
        ComPtr<IWICFormatConverter> premultiplied;
        result = factory->CreateFormatConverter(&premultiplied);
        if (SUCCEEDED(result)) {
            result = premultiplied->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
        }
        ComPtr<IWICBitmapScaler> scaler;
        if (SUCCEEDED(result)) {
            result = factory->CreateBitmapScaler(&scaler);
        }
        if (SUCCEEDED(result)) {
            result = scaler->Initialize(premultiplied.Get(), scaledWidth, scaledHeight,
                WICBitmapInterpolationModeFant);
        }
        if (FAILED(result)) {
            return nullptr;
        }
        source = scaler;
    }
    ComPtr<IWICFormatConverter> converter;
    result = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(result)) {
        const WICPixelFormatGUID& format = premultiply
            ? GUID_WICPixelFormat32bppPBGRA
            : GUID_WICPixelFormat32bppBGRA;
        result = converter->Initialize(source.Get(), format, WICBitmapDitherTypeNone, nullptr, 0.0,
            WICBitmapPaletteTypeCustom);
    }
    if (FAILED(result)) {
        return nullptr;
    }
    UINT bitmapWidth = dragSize ? scaledWidth : size;
    UINT bitmapHeight = dragSize ? scaledHeight : size;
    BITMAPINFO information = {};
    information.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    information.bmiHeader.biWidth = bitmapWidth;
    information.bmiHeader.biHeight = -static_cast<LONG>(bitmapHeight);
    information.bmiHeader.biPlanes = 1;
    information.bmiHeader.biBitCount = 32;
    information.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &information, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap) {
        return nullptr;
    }
    UINT stride = bitmapWidth * 4;
    UINT bytes = stride * bitmapHeight;
    UINT offset = (bitmapHeight - scaledHeight) / 2 * stride + (bitmapWidth - scaledWidth) / 2 * 4;
    if (!dragSize) {
        ZeroMemory(pixels, bytes);
    }
    BYTE* buffer = static_cast<BYTE*>(pixels);
    result = converter->CopyPixels(nullptr, stride, bytes - offset, buffer + offset);
    if (FAILED(result)) {
        DeleteObject(bitmap);
        return nullptr;
    }
    if (dragSize) {
        dragSize->cx = bitmapWidth;
        dragSize->cy = bitmapHeight;
    }
    return bitmap;
}

/// Resamples transparent pixels in premultiplied form and supplies straight alpha to the native image list.
HBITMAP DecodeFavicon(IStream* stream, int size, bool premultiply) {
    return DecodeThumbnail(stream, size, premultiply, nullptr);
}

/// Subscribes to favicon changes from the WebView.
HRESULT Favicon::Initialize(ICoreWebView2* webView, HWND parent) {
    owner = parent;
    HRESULT result = webView->QueryInterface(IID_PPV_ARGS(&browser));
    if (SUCCEEDED(result)) {
        result = browser->add_FaviconChanged(this, &token);
    }
    if (SUCCEEDED(result)) {
        Load();
    }
    return result;
}

/// Notifies the owner that the displayed favicon changed.
void Favicon::Notify() const {
    if (owner) {
        PostMessageW(GetAncestor(owner, GA_ROOT), BrowserFaviconChangedMessage,
            reinterpret_cast<WPARAM>(owner), 0);
    }
}

/// Requests the favicon for the current WebView address.
void Favicon::Load() {
    if (!browser) {
        return;
    }
    if (pending) {
        refresh = true;
        return;
    }
    PWSTR uri = nullptr;
    HRESULT result = browser->get_FaviconUri(&uri);
    requestedUri = SUCCEEDED(result) && uri ? uri : L"";
    CoTaskMemFree(uri);
    if (requestedUri.empty() && restored) {
        return;
    }
    if (requestedUri.empty()) {
        image.Reset();
        Notify();
        return;
    }
    pending = true;
    result = browser->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG, this);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
}

/// Responds to a WebView favicon-change notification.
HRESULT STDMETHODCALLTYPE Favicon::Invoke(ICoreWebView2*, IUnknown*) {
    Load();
    return S_OK;
}

/// Decodes or discards the favicon returned by the pending request.
HRESULT STDMETHODCALLTYPE Favicon::Invoke(HRESULT result, IStream* stream) {
    pending = false;
    if (!browser) {
        return S_OK;
    }
    PWSTR uri = nullptr;
    HRESULT currentResult = browser->get_FaviconUri(&uri);
    bool current = SUCCEEDED(currentResult) && uri && requestedUri == uri;
    CoTaskMemFree(uri);
    if (current) {
        restored = false;
        image = SUCCEEDED(result) ? stream : nullptr;
        PWSTR address = nullptr;
        HRESULT source = browser->get_Source(&address);
        imageAddress = SUCCEEDED(source) && address ? address : L"";
        CoTaskMemFree(address);
        Notify();
    }
    if (refresh || !current) {
        refresh = false;
        Load();
    }
    return S_OK;
}

/// Returns a bitmap of the favicon suitable for rendering.
HBITMAP Favicon::GetBitmap(int size, bool premultiply) const {
    return DecodeFavicon(image.Get(), size, premultiply);
}

/// Uses only the matching document's favicon when an address is specified for history.
std::wstring Favicon::SaveImage(const std::wstring& address) const {
    if (!image || !address.empty() && address != imageAddress) {
        return {};
    }
    STATSTG information = {};
    HRESULT result = image->Stat(&information, STATFLAG_NONAME);
    LARGE_INTEGER start = {};
    if (FAILED(result)
            || information.cbSize.QuadPart > 256 * 1024
            || FAILED(image->Seek(start, STREAM_SEEK_SET, nullptr))) {
        OutputDebugStringW(PRODUCT_NAME L": reading the saved tab icon failed.\n");
        return {};
    }
    std::vector<BYTE> bytes(information.cbSize.LowPart);
    ULONG read = 0;
    result = image->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &read);
    DWORD length = 0;
    DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    if (FAILED(result)
            || read != bytes.size()
            || !CryptBinaryToStringW(bytes.data(), read, flags, nullptr, &length)) {
        OutputDebugStringW(PRODUCT_NAME L": encoding the saved tab icon failed.\n");
        return {};
    }
    std::wstring data(length, L'\0');
    BOOL encoded = CryptBinaryToStringW(bytes.data(), read, flags, data.data(), &length);
    if (!encoded) {
        OutputDebugStringW(PRODUCT_NAME L": serializing the saved tab icon failed.\n");
        return {};
    }
    data.resize(length);
    return data;
}

/// Restores a cached favicon from the saved tab state.
void Favicon::RestoreImage(const std::wstring& data) {
    DWORD length = 0;
    BOOL decoded = CryptStringToBinaryW(data.c_str(), static_cast<DWORD>(data.size()), CRYPT_STRING_BASE64,
        nullptr, &length, nullptr, nullptr);
    if (!decoded || length == 0 || length > 256 * 1024) {
        OutputDebugStringW(PRODUCT_NAME L": decoding the saved tab icon failed.\n");
        return;
    }
    std::vector<BYTE> bytes(length);
    decoded = CryptStringToBinaryW(data.c_str(), static_cast<DWORD>(data.size()), CRYPT_STRING_BASE64,
        bytes.data(), &length, nullptr, nullptr);
    if (!decoded) {
        OutputDebugStringW(PRODUCT_NAME L": restoring the saved tab icon failed.\n");
        return;
    }
    image.Attach(SHCreateMemStream(bytes.data(), length));
    restored = image != nullptr;
}

/// Unsubscribes favicon notifications and releases the cached image.
void Favicon::Close() {
    owner = nullptr;
    if (browser && token.value) {
        browser->remove_FaviconChanged(token);
    }
    browser.Reset();
    image.Reset();
}
