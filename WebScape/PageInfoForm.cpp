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

#include "PageInfoForm.h"
#include "BrowserDialogs.h"
#include "ConnectionStatus.h"
#include "Localization.h"
#include "SettingsStorage.h"
#include <windowsx.h>
#include "SystemDialogTemplate.h"
#include APPLICATION_HEADER
#include "resource.h"
#include <commctrl.h>
#include <cryptuiapi.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <algorithm>
#include <utility>

#pragma comment(lib, "Cryptui.lib")

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;

static constexpr UINT PAGE_MEDIA_SAVED = WM_APP + 93;
static constexpr UINT PAGE_PREVIEW_READY = WM_APP + 94;
static constexpr UINT PAGE_INFO_LAYOUT = WM_APP + 111;
static constexpr UINT_PTR PreviewResizeTimer = 1;
static constexpr int SplitScale = 10000;
static constexpr int FooterButtons[] = { IDCANCEL, IDC_PAGE_CERTIFICATE, IDC_PAGE_MEDIA_SAVE };
static std::vector<ComPtr<PageInfoForm>> informationWindows;

static constexpr wchar_t InspectDocument[] = LR"JS(
(() => {
    const navigation = performance.getEntriesByType('navigation')[0];
    return {encoding: document.characterSet, mode: document.compatMode, mime: document.contentType,
        size: navigation?.decodedBodySize || 0};
})()
)JS";

static constexpr wchar_t InspectMedia[] = LR"JS(
(async () => {
    const media = [];
    const add = (url, mime, width = 0, height = 0) => {
        if (!url) {
            return;
        }
        try {
            const address = new URL(url, document.baseURI);
            if (address.href === document.URL && !/^(image|audio|video)\//i.test(document.contentType)) {
                return;
            }
            media.push({url: address.href, mime, width, height});
        } catch (error) {
            console.debug('Ignoring invalid media address', error.message);
        }
    };
    const inspect = root => {
        for (const node of root.querySelectorAll(
            'img,svg image,input[type=image],video,audio,embed,object,link[rel~=icon],[style]')) {
            switch (node.localName) {
                case 'img':
                    add(node.currentSrc || node.src, 'image/', node.naturalWidth, node.naturalHeight);
                    break;
                case 'image':
                    add(node.href.baseVal, 'image/');
                    break;
                case 'input':
                    add(node.src, 'image/');
                    break;
                case 'video':
                    add(node.poster, 'image/');
                    add(node.currentSrc || node.src, 'video/', node.videoWidth, node.videoHeight);
                    break;
                case 'audio':
                    add(node.currentSrc || node.src, 'audio/');
                    break;
                case 'link':
                    add(node.href, node.type || 'image/');
                    break;
                case 'embed':
                case 'object':
                    if (/^(image|audio|video)\//i.test(node.type)) {
                        add(node.src || node.data, node.type);
                    }
                    break;
            }
            if (node.style) {
                const urls = node.style.backgroundImage.matchAll(/url\((["']?)(.*?)\1\)/g);
                for (const match of urls) {
                    add(match[2], 'image/');
                }
            }
        }
        for (const node of root.querySelectorAll('*')) {
            if (node.shadowRoot) {
                inspect(node.shadowRoot);
            }
        }
    };
    inspect(document);
    const blobs = new Map();
    for (const item of media) {
        if (!item.url.startsWith('blob:')) {
            continue;
        }
        if (!blobs.has(item.url)) {
            const info = {available: false};
            try {
                const response = await fetch(item.url);
                info.available = response.ok;
                info.bytes = Number(response.headers.get('Content-Length')) || -1;
                const type = response.headers.get('Content-Type')?.split(';')[0];
                if (type) {
                    info.mime = type;
                }
                await response.body?.cancel();
            } catch (error) {
                console.debug('Media object unavailable as a file', error.message);
            }
            blobs.set(item.url, info);
        }
        Object.assign(item, blobs.get(item.url));
    }
    return {media};
})()
)JS";

/// Appends a named detail only when the browser supplied a value.
static void AppendDetail(std::wstring& text, const wchar_t* label, std::wstring_view value) {
    if (!value.empty()) {
        std::wstring_view caption(label);
        text += caption;
        if (!caption.ends_with(L':') && !caption.ends_with(L'：')) {
            text += L':';
        }
        text += L' ';
        text += value;
        text += L"\r\n";
    }
}

/// Looks up a string value in an optional result.
static std::wstring TextField(const JsonObject& object, const wchar_t* key) {
    if (object) {
        return std::wstring(object.GetNamedString(key, L""));
    }
    return {};
}

/// Specifies the image, audio and video MIME families shown in the media table.
static bool IsMedia(std::wstring_view mime) {
    return mime.starts_with(L"image/") || mime.starts_with(L"audio/") || mime.starts_with(L"video/");
}

/// Decodes a certificate as sent by the active Chromium connection.
static PCCERT_CONTEXT DecodeCertificate(const std::wstring& certificate) {
    DWORD length = 0;
    BOOL measured = CryptStringToBinaryW(certificate.c_str(), 0, CRYPT_STRING_BASE64, nullptr, &length,
        nullptr, nullptr);
    if (!measured) {
        return nullptr;
    }
    std::vector<BYTE> bytes(length);
    if (!CryptStringToBinaryW(certificate.c_str(), 0, CRYPT_STRING_BASE64, bytes.data(), &length,
            nullptr, nullptr)) {
        return nullptr;
    }
    return CertCreateCertificateContext(X509_ASN_ENCODING, bytes.data(), length);
}

/// Creates a preview at the display size and reports the original dimensions.
static HBITMAP CreatePreview(std::span<const BYTE> bytes, HWND control, UINT& width, UINT& height) {
    if (bytes.empty() || bytes.size() > MAXDWORD) {
        return nullptr;
    }
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));
    if (!stream) {
        return nullptr;
    }
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory1, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    if (SUCCEEDED(result)) {
        result = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
            &decoder);
    }
    if (SUCCEEDED(result)) {
        result = decoder->GetFrame(0, &frame);
    }
    if (FAILED(result)
            || FAILED(frame->GetSize(&width, &height))
            || !width
            || !height
            || width > 32768
            || height > 32768) {
        return nullptr;
    }
    RECT bounds = {};
    GetClientRect(control, &bounds);
    double scale = std::min({ 1.0, static_cast<double>(bounds.right) / width,
        static_cast<double>(bounds.bottom) / height });
    UINT x = std::max(1U, static_cast<UINT>(width * scale));
    UINT y = std::max(1U, static_cast<UINT>(height * scale));
    result = factory->CreateBitmapScaler(&scaler);
    if (SUCCEEDED(result)) {
        result = scaler->Initialize(frame.Get(), x, y, WICBitmapInterpolationModeFant);
    }
    if (SUCCEEDED(result)) {
        result = factory->CreateFormatConverter(&converter);
    }
    if (SUCCEEDED(result)) {
        result = converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
            nullptr, 0, WICBitmapPaletteTypeCustom);
    }
    if (FAILED(result)) {
        return nullptr;
    }
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = static_cast<LONG>(x);
    info.bmiHeader.biHeight = -static_cast<LONG>(y);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap && FAILED(converter->CopyPixels(nullptr, x * 4, x * y * 4, static_cast<BYTE*>(bits)))) {
        DeleteObject(bitmap);
        bitmap = nullptr;
    }
    return bitmap;
}

/// Routes keyboard input through the native dialog manager for the active information window.
bool PageInfoForm::Translate(MSG& message) {
    if (informationWindows.empty()) {
        return false;
    }
    HWND root = GetAncestor(message.hwnd, GA_ROOT);
    for (const ComPtr<PageInfoForm>& form : informationWindows) {
        if (root && form->window == root) {
            return IsDialogMessageW(root, &message) != FALSE;
        }
    }
    return false;
}

/// Keeps the captured details visible without using the renderer of a replacement document.
void PageInfoForm::Disconnect(ICoreWebView2* view) {
    for (const ComPtr<PageInfoForm>& form : informationWindows) {
        if (view && form->connected && form->browser.Get() == view) {
            form->ReleaseDocument();
            form->UpdateMediaDetails();
            return;
        }
    }
}

/// Opens one modeless information window for the current document.
void PageInfoForm::Show(HWND owner, HINSTANCE module, ICoreWebView2* view, const std::wstring& uri,
        const std::wstring& name, ConnectionStatus* connection, std::wstring_view channel,
        std::wstring_view remote) {
    for (const ComPtr<PageInfoForm>& form : informationWindows) {
        if (form->connected && form->browser.Get() == view) {
            form->placement.BringToFront();
            return;
        }
    }
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(module, IDD_PAGE_INFO, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_VALUE_UNAVAILABLE), FormatWindowTitle(TXT_PAGE_INFO).c_str(),
            MB_OK | MB_ICONERROR);
        return;
    }
    browser = view;
    connectionStatus = connection;
    address = uri;
    title = name;
    transport = channel;
    endpoint = remote;
    size_t separator = address.find(L':');
    if (separator != std::wstring::npos) {
        protocol = address.substr(0, separator);
        std::transform(protocol.begin(), protocol.end(), protocol.begin(), towupper);
        if (protocol == L"GOPHER") {
            protocol = L"Gopher";
        } else if (protocol == L"GOPHERS") {
            protocol = L"Gophers";
        }
    }
    if (connection && (protocol == L"HTTP" || protocol == L"HTTPS")) {
        response = connection->GetDocumentResponse(uri);
        if (response) {
            security = connection->GetVisibleSecurity();
        }
    }
    HWND created = CreateDialogIndirectParamW(module, definition, nullptr, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (!created || !window) {
        MessageBoxW(owner, T(TXT_VALUE_UNAVAILABLE), FormatWindowTitle(TXT_PAGE_INFO).c_str(),
            MB_OK | MB_ICONERROR);
        return;
    }
    placement.SetDetectionOptions(WindowDetectionOptions::NoDetection);
    placement.SetUseWindowsDefaultLocation(true);
    placement.SetUseWindowsDefaultSize(true);
    if (!AttachWindowPlacement(placement, window, "PageInfoForm")) {
        DestroyWindow(window);
        MessageBoxW(owner, T(TXT_VALUE_UNAVAILABLE), FormatWindowTitle(TXT_PAGE_INFO).c_str(),
            MB_OK | MB_ICONERROR);
        return;
    }
    informationWindows.emplace_back(this);
    placement.Show();
}

/// Initializes the tab control, media list and localized captions.
bool PageInfoForm::Initialize() {
    tabs = GetDlgItem(window, IDC_PAGE_INFO_TABS);
    list = GetDlgItem(window, IDC_PAGE_MEDIA);
    if (!tabs
            || !list
            || !InstallBrowserEditHandler(GetDlgItem(window, IDC_PAGE_DETAILS))
            || !InstallBrowserEditHandler(GetDlgItem(window, IDC_PAGE_SECURITY))
            || !InstallBrowserEditHandler(GetDlgItem(window, IDC_PAGE_MEDIA_DETAILS))) {
        return false;
    }
    SetWindowTextW(window, FormatWindowTitle(TXT_PAGE_INFO).c_str());
    ApplyBrowserWindowIcons(window);
    SetDlgItemTextW(window, IDCANCEL, T(TXT_CLOSE));
    SetDlgItemTextW(window, IDC_PAGE_CERTIFICATE, T(TXT_VIEW_CERTIFICATE));
    std::wstring saveText = T(TXT_MENU_FILE_SAVEAS);
    size_t shortcut = saveText.find(L'\t');
    if (shortcut != std::wstring::npos) {
        saveText.resize(shortcut);
    }
    SetDlgItemTextW(window, IDC_PAGE_MEDIA_SAVE, saveText.c_str());
    const TextId pages[] = { TXT_GENERAL_TAB, TXT_PAGE_SECURITY, TXT_PAGE_MEDIA };
    for (TextId name : pages) {
        TCITEMW tab = {};
        tab.mask = TCIF_TEXT;
        tab.pszText = const_cast<PWSTR>(T(name));
        if (TabCtrl_InsertItem(tabs, TabCtrl_GetItemCount(tabs), &tab) < 0) {
            return false;
        }
    }
    const wchar_t* captions[] = { T(TXT_ADDRESS), L"MIME", T(TXT_MEDIA_SIZE), T(TXT_MEDIA_DIMENSIONS) };
    for (int i = 0; i < static_cast<int>(ARRAYSIZE(captions)); ++i) {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT;
        column.pszText = const_cast<PWSTR>(captions[i]);
        if (ListView_InsertColumn(list, i, &column) < 0) {
            return false;
        }
    }
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    horizontal = CreateSplitter();
    vertical = CreateSplitter();
    if (!horizontal || !vertical) {
        return false;
    }
    RestoreFormTab(tabs, L"PageInfoFormTab");
    SIZE ratio = {};
    DWORD bytes = sizeof(ratio);
    if (GetSettingsStorage().Read(L"PageInfoFormSplitters", REG_BINARY, &ratio, &bytes) == ERROR_SUCCESS
            && bytes == sizeof(ratio)
            && ratio.cx > 0
            && ratio.cx < SplitScale
            && ratio.cy > 0
            && ratio.cy < SplitScale) {
        previewRatio = ratio;
    }
    Layout();
    UpdateDetails();
    UpdateSecurity();
    UpdateMediaDetails();
    SelectPage();
    if (transport.empty()) {
        Call(Step::MainFrame, L"Page.getFrameTree", L"{}");
    } else {
        StartMedia();
    }
    return true;
}

/// Creates a draggable separator above the tab background.
HWND PageInfoForm::CreateSplitter() {
    HWND handle = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | SS_NOTIFY | WS_CLIPSIBLINGS,
        0, 0, 0, 0, window, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (handle && !SetWindowSubclass(handle, SplitterProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
        DestroyWindow(handle);
        return nullptr;
    }
    return handle;
}

/// Captures the pointer only for the duration of a drag and saves the final proportions.
LRESULT CALLBACK PageInfoForm::SplitterProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR context) {
    PageInfoForm* form = reinterpret_cast<PageInfoForm*>(context);
    POINT point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    switch (message) {
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, handle == form->horizontal ? IDC_SIZENS : IDC_SIZEWE));
            return TRUE;
        case WM_LBUTTONDOWN:
            form->dragOffset = point;
            SetCapture(handle);
            return 0;
        case WM_MOUSEMOVE:
            if (GetCapture() == handle) {
                form->DragSplitter(handle, point);
            }
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == handle) {
                form->DragSplitter(handle, point);
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED:
            form->SaveSplitters();
            return 0;
        case WM_NCDESTROY:
            RemoveWindowSubclass(handle, SplitterProc, subclass);
            break;
    }
    return DefSubclassProc(handle, message, wParam, lParam);
}

/// Keeps the grab point under the pointer while both panes retain a usable minimum size.
void PageInfoForm::DragSplitter(HWND handle, POINT point) {
    MapWindowPoints(handle, window, &point, 1);
    RECT bounds = {};
    GetClientRect(handle, &bounds);
    RECT minimum = { 0, 0, 60, 32 };
    MapDialogRect(window, &minimum);
    if (handle == horizontal) {
        LONG total = mediaArea.bottom - mediaArea.top - bounds.bottom;
        LONG height = mediaArea.bottom - point.y + dragOffset.y - bounds.bottom;
        previewRatio.cy = MulDiv(std::clamp(height, minimum.bottom, total - minimum.bottom), SplitScale,
            total);
    } else {
        LONG total = mediaArea.right - mediaArea.left - bounds.right;
        LONG width = mediaArea.right - point.x + dragOffset.x - bounds.right;
        previewRatio.cx = MulDiv(std::clamp(width, minimum.right, total - minimum.right), SplitScale, total);
    }
    Layout();
}

/// Remembers the media layout independently of the current window size and DPI.
void PageInfoForm::SaveSplitters() const {
    SettingsStorage& storage = GetSettingsStorage();
    LONG result = storage.Write(L"PageInfoFormSplitters", REG_BINARY, &previewRatio, sizeof(previewRatio));
    if (result != ERROR_SUCCESS || !storage.Commit()) {
        OutputDebugStringW(PRODUCT_NAME L": could not save the media splitter positions.\n");
    }
}

/// Sizes the tab area and footer from the client bounds, current font and native tab metrics.
void PageInfoForm::Layout() {
    if (!vertical || IsIconic(window)) {
        return;
    }
    RECT bounds = { 0, 0, 220, 125 };
    RECT inset = { 8, 3, 8, 3 };
    RECT gap = { 0, 0, 4, 2 };
    RECT padding = { 3, 3, 3, 3 };
    RECT minimum = { 0, 0, 43, 13 };
    MapDialogRect(window, &bounds);
    MapDialogRect(window, &inset);
    MapDialogRect(window, &gap);
    MapDialogRect(window, &padding);
    MapDialogRect(window, &minimum);
    SIZE button = { minimum.right, minimum.bottom };
    for (int id : FooterButtons) {
        SIZE preferred = PreferredButtonSize(GetDlgItem(window, id), button);
        button.cx = std::max(button.cx, preferred.cx);
    }
    bounds.right = std::max(bounds.right, 2 * button.cx + gap.right + 2 * padding.left);
    SendMessageW(tabs, TCM_ADJUSTRECT, TRUE, reinterpret_cast<LPARAM>(&bounds));
    RECT outer = {};
    RECT client = {};
    GetWindowRect(window, &outer);
    GetClientRect(window, &client);
    LONG tabWidth = client.right - 2 * inset.left;
    LONG tabHeight = client.bottom - inset.top - gap.bottom - button.cy - inset.bottom;
    minimumSize.cx = bounds.right - bounds.left + outer.right - outer.left - tabWidth;
    minimumSize.cy = bounds.bottom - bounds.top + outer.bottom - outer.top - tabHeight;
    SetWindowPos(tabs, HWND_BOTTOM, inset.left, inset.top, tabWidth, tabHeight, SWP_NOACTIVATE);
    RECT display = {};
    GetClientRect(tabs, &display);
    SendMessageW(tabs, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&display));
    MapWindowPoints(tabs, window, reinterpret_cast<POINT*>(&display), 2);
    InflateRect(&display, -padding.left, -padding.top);
    LONG contentWidth = display.right - display.left;
    LONG contentHeight = display.bottom - display.top;
    constexpr UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    for (int id : { IDC_PAGE_DETAILS, IDC_PAGE_SECURITY }) {
        SetWindowPos(GetDlgItem(window, id), nullptr, display.left, display.top, contentWidth, contentHeight,
            flags);
    }
    RECT pane = { 0, 0, 60, 32 };
    MapDialogRect(window, &pane);
    LONG width = contentWidth - gap.right;
    LONG height = contentHeight - gap.right;
    if (width < 2 * pane.right || height < 2 * pane.bottom) {
        return;
    }
    mediaArea = display;
    LONG previewWidth = std::clamp<LONG>(MulDiv(width, previewRatio.cx, SplitScale), pane.right,
        width - pane.right);
    LONG previewHeight = std::clamp<LONG>(MulDiv(height, previewRatio.cy, SplitScale), pane.bottom,
        height - pane.bottom);
    LONG mediaTop = display.bottom - previewHeight;
    LONG previewLeft = display.right - previewWidth;
    SetWindowPos(list, nullptr, display.left, display.top, contentWidth, height - previewHeight, flags);
    SetWindowPos(horizontal, nullptr, display.left, mediaTop - gap.right, contentWidth, gap.right, flags);
    SetWindowPos(vertical, nullptr, previewLeft - gap.right, mediaTop, gap.right, previewHeight, flags);
    SetWindowPos(GetDlgItem(window, IDC_PAGE_MEDIA_DETAILS), nullptr, display.left, mediaTop,
        width - previewWidth, previewHeight, flags);
    HWND picture = GetDlgItem(window, IDC_PAGE_MEDIA_PREVIEW);
    GetClientRect(picture, &bounds);
    SetWindowPos(picture, nullptr, previewLeft, mediaTop, previewWidth, previewHeight, flags);
    if (preview && (bounds.right != previewWidth || bounds.bottom != previewHeight)) {
        SetTimer(window, PreviewResizeTimer, 100, nullptr);
    }
    GetClientRect(list, &bounds);
    if (listWidth != bounds.right) {
        listWidth = bounds.right;
        const int widths[] = { 48, 23, 12, 15 };
        for (int i = 0; i < static_cast<int>(ARRAYSIZE(widths)); ++i) {
            ListView_SetColumnWidth(list, i, MulDiv(listWidth, widths[i], 100));
        }
    }
    LONG right = display.right - button.cx;
    LONG top = inset.top + tabHeight + gap.bottom;
    HWND close = GetDlgItem(window, IDCANCEL);
    for (int id : FooterButtons) {
        HWND control = GetDlgItem(window, id);
        LONG left = id == IDCANCEL ? right : right - gap.right - button.cx;
        SetWindowPos(control, nullptr, left, top, button.cx, button.cy, flags);
        if (id != IDCANCEL) {
            AlignControlBaseline(control, close);
        }
    }
}

/// Switches the controls visible on the selected page.
void PageInfoForm::SelectPage() const {
    int selected = TabCtrl_GetCurSel(tabs);
    ShowWindow(GetDlgItem(window, IDC_PAGE_DETAILS), selected == 0 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_SECURITY), selected == 1 ? SW_SHOWNA : SW_HIDE);
    bool certificate = selected == 1 && !certificates.empty();
    ShowWindow(GetDlgItem(window, IDC_PAGE_CERTIFICATE), certificate ? SW_SHOWNA : SW_HIDE);
    ShowWindow(list, selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(horizontal, selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(vertical, selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_MEDIA_DETAILS), selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_MEDIA_PREVIEW), selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_MEDIA_SAVE), selected == 2 ? SW_SHOWNA : SW_HIDE);
}

/// Displays document metadata without attributing the generated presentation to a native server.
void PageInfoForm::UpdateDetails() {
    std::wstring text;
    AppendDetail(text, T(TXT_PAGE_TITLE), title);
    AppendDetail(text, T(TXT_ADDRESS), address);
    if (transport.empty()) {
        std::wstring type = TextField(document, L"mime");
        AppendDetail(text, L"MIME", type.empty() ? TextField(response, L"mimeType") : type);
        AppendDetail(text, T(TXT_PAGE_ENCODING), TextField(document, L"encoding"));
        if (type == L"text/html") {
            AppendDetail(text, T(TXT_PAGE_RENDERING), TextField(document, L"mode"));
        }
        if (document) {
            INT64 size = static_cast<INT64>(document.GetNamedNumber(L"size", 0));
            if (size > 0) {
                AppendDetail(text, T(TXT_MEDIA_SIZE), ShowSize(size));
            }
        }
        JsonObject headers;
        if (response) {
            headers = response.GetNamedObject(L"headers", nullptr);
        } else {
            headers = nullptr;
        }
        if (headers) {
            using Header = winrt::Windows::Foundation::Collections::IKeyValuePair<winrt::hstring, IJsonValue>;
            for (const Header& item : headers) {
                if (!_wcsicmp(item.Key().c_str(), L"last-modified")) {
                    AppendDetail(text, T(TXT_PAGE_MODIFIED), item.Value().GetString());
                    break;
                }
            }
        }
    }
    SetDlgItemTextW(window, IDC_PAGE_DETAILS, text.c_str());
}

/// Formats the negotiated web version separately from the original application protocol.
static std::wstring ConnectionProtocol(const std::wstring& scheme, const std::wstring& transport,
        const JsonObject& response) {
    if (!transport.empty()) {
        return scheme + L" (" + transport + L")";
    }
    std::wstring version = TextField(response, L"protocol");
    if (version == L"h2") {
        version = L"2";
    } else if (version == L"h3") {
        version = L"3";
    } else if (version.starts_with(L"http/")) {
        version.erase(0, 5);
    } else {
        return scheme;
    }
    if (scheme == L"HTTP") {
        return L"HTTP/" + version;
    }
    return scheme + L" (HTTP/" + version + L")";
}

/// Displays only the connection details applicable to the inspected document.
void PageInfoForm::UpdateSecurity() {
    std::wstring text;
    AppendDetail(text, T(TXT_ADDRESS), address);
    AppendDetail(text, T(TXT_PROTOCOL), ConnectionProtocol(protocol, transport, response));
    AppendDetail(text, L"IP", response ? TextField(response, L"remoteIPAddress") : endpoint);
    std::wstring state = TextField(security, L"securityState");
    if (state.empty()) {
        state = TextField(response, L"securityState");
    }
    if (protocol == L"HTTP" || transport == L"TCP" || transport == L"UDP") {
        text += T(TXT_CONNECTION_INSECURE);
    } else if (state == L"secure" || transport == L"TLS" || transport == L"SSH") {
        text += T(TXT_CONNECTION_SECURE);
    } else if (state == L"insecure" || state == L"neutral" || state == L"insecure-broken") {
        text += T(TXT_CONNECTION_INSECURE);
    } else if (protocol == L"HTTPS") {
        text += T(TXT_VALUE_UNAVAILABLE);
    }
    if (security) {
        JsonArray issues = security.GetNamedArray(L"securityStateIssueIds", JsonArray{ nullptr });
        if (issues) {
            for (const IJsonValue& issue : issues) {
                winrt::hstring name = issue.GetString();
                if (std::wstring_view(name).find(L"mixed-content") != std::wstring_view::npos) {
                    text += L"\r\n";
                    text += T(TXT_MIXED_CONTENT);
                    break;
                }
            }
        }
    }
    JsonObject tls;
    if (response) {
        tls = response.GetNamedObject(L"securityDetails", nullptr);
    } else {
        tls = nullptr;
    }
    if (tls) {
        text += L"\r\n\r\n";
        std::wstring version = TextField(tls, L"protocol");
        std::wstring cipher = TextField(tls, L"cipher");
        std::wstring group = TextField(tls, L"keyExchangeGroup");
        if (!group.empty()) {
            if (!cipher.empty()) {
                cipher += L" · ";
            }
            cipher += group;
        }
        AppendDetail(text, version.empty() ? L"TLS" : version.c_str(), cipher);
        AppendDetail(text, L"CN", TextField(tls, L"subjectName"));
        AppendDetail(text, T(TXT_CERTIFICATE_ISSUER), TextField(tls, L"issuer"));
    }
    SetDlgItemTextW(window, IDC_PAGE_SECURITY, text.c_str());
}

/// Opens Windows' certificate viewer using the certificate chain sent by Chromium.
void PageInfoForm::ShowCertificate() const {
    if (certificates.empty()) {
        return;
    }
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, nullptr);
    if (!store) {
        return;
    }
    PCCERT_CONTEXT leaf = nullptr;
    for (const std::wstring& encoded : certificates) {
        PCCERT_CONTEXT certificate = DecodeCertificate(encoded);
        if (certificate) {
            if (!leaf) {
                leaf = CertDuplicateCertificateContext(certificate);
            }
            CertAddCertificateContextToStore(store, certificate, CERT_STORE_ADD_USE_EXISTING, nullptr);
            CertFreeCertificateContext(certificate);
        }
    }
    if (leaf) {
        CRYPTUI_VIEWCERTIFICATE_STRUCTW view = {};
        view.dwSize = sizeof(view);
        view.hwndParent = window;
        view.dwFlags = CRYPTUI_DISABLE_EDITPROPERTIES | CRYPTUI_DISABLE_ADDTOSTORE;
        view.pCertContext = leaf;
        view.cStores = 1;
        view.rghStores = &store;
        BOOL propertiesChanged = FALSE;
        CryptUIDlgViewCertificateW(&view, &propertiesChanged);
        CertFreeCertificateContext(leaf);
    }
    CertCloseStore(store, 0);
}

/// Sends the next asynchronous page inspection command to the selected renderer.
void PageInfoForm::Call(Step next, const wchar_t* method, const wchar_t* parameters,
        const std::wstring& targetSession) {
    step = next;
    HRESULT status;
    if (targetSession.empty()) {
        status = browser->CallDevToolsProtocolMethod(method, parameters, this);
    } else {
        ComPtr<ICoreWebView2_11> api;
        status = browser.As(&api);
        if (SUCCEEDED(status)) {
            status = api->CallDevToolsProtocolMethodForSession(targetSession.c_str(), method,
                parameters, this);
        }
    }
    if (FAILED(status)) {
        Invoke(status, nullptr);
    }
}

/// Accepts a renderer reply or continues with the remaining available information.
HRESULT STDMETHODCALLTYPE PageInfoForm::Invoke(HRESULT result, LPCWSTR json) {
    try {
        JsonObject reply{ nullptr };
        if (SUCCEEDED(result) && json) {
            reply = JsonObject::Parse(json);
        }
        if (connected) {
            Advance(reply);
        } else if (step == Step::Attach) {
            Detach(TextField(reply, L"sessionId"));
            browser.Reset();
        }
    } catch (const winrt::hresult_error& error) {
        wchar_t message[120] = {};
        swprintf_s(message, PRODUCT_NAME L": page information request failed (0x%08X).\n",
            static_cast<unsigned int>(error.code()));
        OutputDebugStringW(message);
        if (connected) {
            step = Step::Done;
            UpdateMediaDetails();
        }
    }
    return S_OK;
}

/// Dispatches each inspector result to its corresponding step.
void PageInfoForm::Advance(const JsonObject& reply) {
    switch (step) {
        case Step::MainFrame:
            if (reply) {
                JsonObject main = reply.GetNamedObject(L"frameTree").GetNamedObject(L"frame");
                CreateWorld(Step::DetailsWorld, TextField(main, L"id"));
            } else {
                ReadCertificate();
            }
            break;
        case Step::DetailsWorld:
            if (reply) {
                EvaluateFrame(reply);
            } else {
                ReadCertificate();
            }
            break;
        case Step::Details:
            if (reply && !reply.HasKey(L"exceptionDetails")) {
                document = reply.GetNamedObject(L"result").GetNamedObject(L"value");
                UpdateDetails();
            }
            ReadCertificate();
            break;
        case Step::Enable:
            Call(Step::Tree, L"Page.getResourceTree", L"{}", session);
            break;
        case Step::Tree:
            if (reply) {
                ReadTree(reply.GetNamedObject(L"frameTree"));
                ListView_SetItemCountEx(list, static_cast<int>(media.size()), LVSICF_NOSCROLL);
            }
            if (session.empty()) {
                Call(Step::Targets, L"Target.getTargets", L"{}");
            } else {
                AttachNext();
            }
            break;
        case Step::Targets:
            if (reply) {
                for (const IJsonValue& entry : reply.GetNamedArray(L"targetInfos")) {
                    JsonObject target = entry.GetObject();
                    if (TextField(target, L"type") == L"iframe") {
                        std::wstring parent = TextField(target, L"parentFrameId");
                        if (parent.empty()) {
                            parent = TextField(target, L"parentId");
                        }
                        targets.push_back(Target{ TextField(target, L"targetId"), std::move(parent) });
                    }
                }
            }
            AttachNext();
            break;
        case Step::Attach:
            session = TextField(reply, L"sessionId");
            if (session.empty()) {
                AttachNext();
            } else {
                sessions.push_back(session);
                Call(Step::Enable, L"Page.enable", L"{}", session);
            }
            break;
        case Step::World:
            if (!reply) {
                InspectNext();
                break;
            }
            EvaluateFrame(reply);
            break;
        case Step::Inspect:
            if (reply && !reply.HasKey(L"exceptionDetails")) {
                ReadFrame(reply.GetNamedObject(L"result").GetNamedObject(L"value"));
                ListView_SetItemCountEx(list, static_cast<int>(media.size()), LVSICF_NOSCROLL);
            }
            InspectNext();
            break;
        case Step::Certificate:
            if (reply) {
                JsonArray chain = reply.GetNamedArray(L"tableNames", JsonArray{ nullptr });
                if (chain) {
                    for (const IJsonValue& key : chain) {
                        certificates.emplace_back(key.GetString());
                    }
                }
            }
            FinishDetails();
            break;
        case Step::Ready:
        case Step::Done:
            break;
    }
}

/// Parses media and child frames already loaded by the current renderer.
void PageInfoForm::ReadTree(const JsonObject& tree) {
    std::wstring id = TextField(tree.GetNamedObject(L"frame"), L"id");
    if (id.empty() || !frameIds.insert(id).second) {
        return;
    }
    size_t frame = frames.size();
    frames.push_back(Frame{ std::move(id), session });
    if (tree.HasKey(L"resources")) {
        for (const IJsonValue& entry : tree.GetNamedArray(L"resources")) {
            JsonObject resource = entry.GetObject();
            std::wstring mime = TextField(resource, L"mimeType");
            std::wstring type = TextField(resource, L"type");
            if (!resource.GetNamedBoolean(L"failed", false)
                    && !resource.GetNamedBoolean(L"canceled", false)
                    && (IsMedia(mime) || type == L"Image" || type == L"Media")) {
                INT64 size = static_cast<INT64>(resource.GetNamedNumber(L"contentSize", -1));
                std::wstring url = TextField(resource, L"url");
                AddMedium(Medium{ std::move(url), std::move(mime), frame, size > 0 ? size : -1 });
            }
        }
    }
    if (tree.HasKey(L"childFrames")) {
        for (const IJsonValue& entry : tree.GetNamedArray(L"childFrames")) {
            ReadTree(entry.GetObject());
        }
    }
}

/// Creates a private script world in the requested frame.
void PageInfoForm::CreateWorld(Step next, const std::wstring& id, const std::wstring& targetSession) {
    JsonObject parameters;
    parameters.SetNamedValue(L"frameId", JsonValue::CreateStringValue(id));
    parameters.SetNamedValue(L"worldName", JsonValue::CreateStringValue(PRODUCT_NAME L"PageInfo"));
    Call(next, L"Page.createIsolatedWorld", parameters.Stringify().c_str(), targetSession);
}

/// Inspects the DOM in a private script world belonging to the current frame.
void PageInfoForm::EvaluateFrame(const JsonObject& reply) {
    JsonObject parameters;
    parameters.SetNamedValue(L"contextId", reply.GetNamedValue(L"executionContextId"));
    bool details = step == Step::DetailsWorld;
    const wchar_t* script = details ? InspectDocument : InspectMedia;
    parameters.SetNamedValue(L"expression", JsonValue::CreateStringValue(script));
    parameters.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
    if (details) {
        Call(Step::Details, L"Runtime.evaluate", parameters.Stringify().c_str());
    } else {
        parameters.SetNamedValue(L"awaitPromise", JsonValue::CreateBooleanValue(true));
        Call(Step::Inspect, L"Runtime.evaluate", parameters.Stringify().c_str(),
            frames[frameIndex - 1].session);
    }
}

/// Merges inline media and image dimensions with the loaded resources.
void PageInfoForm::ReadFrame(const JsonObject& data) {
    for (const IJsonValue& entry : data.GetNamedArray(L"media")) {
        JsonObject item = entry.GetObject();
        UINT width = static_cast<UINT>(item.GetNamedNumber(L"width", 0));
        UINT height = static_cast<UINT>(item.GetNamedNumber(L"height", 0));
        AddMedium(Medium{
            TextField(item, L"url"),
            TextField(item, L"mime"),
            frameIndex - 1,
            static_cast<INT64>(item.GetNamedNumber(L"bytes", -1)),
            width,
            height,
            item.GetNamedBoolean(L"available", true)
        });
    }
}

/// Keeps one row per media address and fills in any newer metadata.
void PageInfoForm::AddMedium(Medium item) {
    if (item.url.empty()) {
        return;
    }
    if (item.url.starts_with(L"data:")) {
        size_t end = item.url.find_first_of(L";,", 5);
        if (end != std::wstring::npos) {
            item.mime = item.url.substr(5, end - 5);
        }
    }
    std::pair<std::unordered_map<std::wstring, size_t>::iterator, bool> position =
        urls.emplace(item.url, media.size());
    if (position.second) {
        media.push_back(std::move(item));
    } else {
        Medium& current = media[position.first->second];
        if (!current.width && item.width) {
            current.width = item.width;
            current.height = item.height;
        }
        if (item.bytes > 0) {
            current.bytes = item.bytes;
            current.frame = item.frame;
        }
        if (current.bytes <= 0 || item.available) {
            current.available = item.available;
        }
        if (current.mime.empty() || current.mime.ends_with(L'/')) {
            current.mime = std::move(item.mime);
        }
    }
}

/// Attaches only to child renderers that belong to this page.
void PageInfoForm::AttachNext() {
    for (std::vector<Target>::iterator target = targets.begin(); target != targets.end(); ++target) {
        if (frameIds.count(target->parent) && !frameIds.count(target->id)) {
            JsonObject parameters;
            parameters.SetNamedValue(L"targetId", JsonValue::CreateStringValue(target->id));
            parameters.SetNamedValue(L"flatten", JsonValue::CreateBooleanValue(true));
            targets.erase(target);
            Call(Step::Attach, L"Target.attachToTarget", parameters.Stringify().c_str());
            return;
        }
    }
    InspectNext();
}

/// Reads live media details in each frame of the document.
void PageInfoForm::InspectNext() {
    if (frameIndex < frames.size()) {
        const Frame& frame = frames[frameIndex++];
        CreateWorld(Step::World, frame.id, frame.session);
        return;
    }
    step = Step::Done;
    UpdateMediaDetails();
}

/// Obtains the certificate chain independently of the media list.
void PageInfoForm::ReadCertificate() {
    JsonObject tls;
    if (response) {
        tls = response.GetNamedObject(L"securityDetails", nullptr);
    } else {
        tls = nullptr;
    }
    if (tls && security) {
        JsonObject details = security.GetNamedObject(L"certificateSecurityState", nullptr);
        if (details
                && TextField(details, L"subjectName") == TextField(tls, L"subjectName")
                && TextField(details, L"issuer") == TextField(tls, L"issuer")) {
            for (const IJsonValue& key : details.GetNamedArray(L"certificate")) {
                certificates.emplace_back(key.GetString());
            }
        }
    }
    if (certificates.empty() && tls && address.starts_with(L"https://")) {
        std::wstring origin = address.substr(0, address.find_first_of(L"/?#", 8));
        JsonObject parameters;
        parameters.SetNamedValue(L"origin", JsonValue::CreateStringValue(origin));
        Call(Step::Certificate, L"Network.getCertificate", parameters.Stringify().c_str());
    } else {
        FinishDetails();
    }
}

/// Enables the certificate viewer and honors a tab change during the initial requests.
void PageInfoForm::FinishDetails() {
    step = Step::Ready;
    if (!certificates.empty() && TabCtrl_GetCurSel(tabs) == 1) {
        ShowWindow(GetDlgItem(window, IDC_PAGE_CERTIFICATE), SW_SHOWNA);
    }
    StartMedia();
}

/// Starts the resource scan once, after the initial requests and only on the Media tab.
void PageInfoForm::StartMedia() {
    if (connected && step == Step::Ready && TabCtrl_GetCurSel(tabs) == 2) {
        Call(Step::Enable, L"Page.enable", L"{}");
    }
}

/// Releases the inspector session in the child renderer.
void PageInfoForm::Detach(const std::wstring& id) const {
    if (!id.empty()) {
        JsonObject parameters;
        parameters.SetNamedValue(L"sessionId", JsonValue::CreateStringValue(id));
        browser->CallDevToolsProtocolMethod(L"Target.detachFromTarget",
            parameters.Stringify().c_str(), nullptr);
    }
}

/// Stops live inspection when the original document is replaced or its tab is closed.
void PageInfoForm::ReleaseDocument() {
    connected = false;
    connectionStatus.Reset();
    if (previewing && previewing.Get() != saving.Get()) {
        previewing->Close();
    }
    previewing.Reset();
    if (saving) {
        saving->Close();
        saving.Reset();
    }
    for (const std::wstring& id : sessions) {
        Detach(id);
    }
    sessions.clear();
    if (step != Step::Attach) {
        browser.Reset();
    }
}

/// Releases the preview after the window stops using the document.
void PageInfoForm::Close() {
    if (connected) {
        ReleaseDocument();
    }
    if (preview) {
        SendDlgItemMessageW(window, IDC_PAGE_MEDIA_PREVIEW, STM_SETIMAGE, IMAGE_BITMAP, 0);
        DeleteObject(preview);
        preview = nullptr;
    }
    window = nullptr;
}

/// Starts a preview in the frame that owns the selected image.
void PageInfoForm::SelectMedium() {
    if (previewing && previewing.Get() != saving.Get()) {
        previewing->Close();
    }
    previewing.Reset();
    if (preview) {
        SendDlgItemMessageW(window, IDC_PAGE_MEDIA_PREVIEW, STM_SETIMAGE, IMAGE_BITMAP, 0);
        DeleteObject(preview);
        preview = nullptr;
    }
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (connected && row >= 0 && media[row].available && media[row].mime.starts_with(L"image/")) {
        const Medium& item = media[row];
        const Frame& frame = frames[item.frame];
        previewing = Microsoft::WRL::Make<ImageSaver>();
        if (previewing) {
            previewing->StartResource(browser.Get(), window, item.url, frame.id, frame.session, item.mime,
                address, PAGE_PREVIEW_READY, true);
        }
    }
    UpdateMediaDetails();
}

/// Rescales the selected image from its original bytes when the preview area changes.
void PageInfoForm::UpdatePreview() {
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (row >= 0 && previewing && !previewing->Content().empty()) {
        Medium& item = media[row];
        item.bytes = static_cast<INT64>(previewing->Content().size());
        HWND picture = GetDlgItem(window, IDC_PAGE_MEDIA_PREVIEW);
        HBITMAP replacement = CreatePreview(previewing->Content(), picture, item.width, item.height);
        SendMessageW(picture, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(replacement));
        if (preview) {
            DeleteObject(preview);
        }
        preview = replacement;
        ListView_RedrawItems(list, row, row);
        UpdateMediaDetails();
    }
}

/// Saves the original bytes of the selected resource using the existing download path.
void PageInfoForm::SaveMedium() {
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (!connected || row < 0 || saving || !media[row].available) {
        return;
    }
    const Medium& item = media[row];
    const Frame& frame = frames[item.frame];
    if (previewing && previewing->SavePreview(PAGE_MEDIA_SAVED)) {
        saving = previewing;
    } else {
        saving = Microsoft::WRL::Make<ImageSaver>();
        if (!saving) {
            return;
        }
        saving->StartResource(browser.Get(), window, item.url, frame.id, frame.session, item.mime,
            address, PAGE_MEDIA_SAVED, false);
    }
    EnableWindow(GetDlgItem(window, IDC_PAGE_MEDIA_SAVE), FALSE);
}

/// Displays the selected source address and its media properties.
void PageInfoForm::UpdateMediaDetails() {
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    bool available = connected && row >= 0 && !saving && media[row].available;
    EnableWindow(GetDlgItem(window, IDC_PAGE_MEDIA_SAVE), available);
    std::wstring text;
    if (row >= 0) {
        const Medium& item = media[row];
        text = item.url.substr(0, 2048);
        if (item.url.size() > text.size()) {
            text += L"…";
        }
        if (!item.available) {
            text = std::wstring(T(TXT_MEDIA_NOT_FILE)) + L"\r\n" + text;
        }
    } else if (connected && step != Step::Done) {
        text = T(TXT_NAVIGATION_LOADING);
    }
    SetDlgItemTextW(window, IDC_PAGE_MEDIA_DETAILS, text.c_str());
}

/// Handles tab changes and provides rows for the native virtual list.
INT_PTR PageInfoForm::Notify(const NMHDR& header) {
    if (header.hwndFrom == tabs && header.code == TCN_SELCHANGE) {
        SelectPage();
        SaveFormTab(tabs, L"PageInfoFormTab");
        StartMedia();
        return TRUE;
    }
    if (header.hwndFrom != list) {
        return FALSE;
    }
    if (header.code == LVN_GETDISPINFOW) {
        const NMLVDISPINFOW& info = reinterpret_cast<const NMLVDISPINFOW&>(header);
        const LVITEMW& cell = info.item;
        if (!(cell.mask & LVIF_TEXT) || cell.iItem < 0 || static_cast<size_t>(cell.iItem) >= media.size()) {
            return FALSE;
        }
        const Medium& item = media[cell.iItem];
        std::wstring text;
        switch (cell.iSubItem) {
            case 0:
                text = item.url.substr(0, 512);
                if (item.url.size() > text.size()) {
                    text += L"…";
                }
                break;
            case 1:
                text = item.mime;
                break;
            case 2:
                if (item.bytes >= 0) {
                    text = ShowSize(item.bytes);
                }
                break;
            case 3:
                if (item.width && item.height) {
                    text = std::to_wstring(item.width) + L" × " + std::to_wstring(item.height);
                }
                break;
        }
        wcsncpy_s(cell.pszText, cell.cchTextMax, text.c_str(), _TRUNCATE);
    } else if (header.code == LVN_ITEMCHANGED) {
        const NMLISTVIEW& change = reinterpret_cast<const NMLISTVIEW&>(header);
        if ((change.uNewState ^ change.uOldState) & LVIS_SELECTED) {
            SelectMedium();
        }
    } else if (header.code == NM_DBLCLK) {
        SaveMedium();
    }
    return FALSE;
}

/// Receives commands and completion messages on the dialog thread.
INT_PTR PageInfoForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDCANCEL:
                    DestroyWindow(window);
                    return TRUE;
                case IDC_PAGE_MEDIA_SAVE:
                    SaveMedium();
                    return TRUE;
                case IDC_PAGE_CERTIFICATE:
                    ShowCertificate();
                    return TRUE;
            }
            break;
        case WM_NOTIFY:
            return Notify(*reinterpret_cast<NMHDR*>(lParam));
        case PAGE_MEDIA_SAVED:
            if (saving) {
                if (saving.Get() == previewing.Get() && !preview) {
                    UpdatePreview();
                }
                ComPtr<ImageSaver> download;
                download.Swap(saving);
                ComPtr<ConnectionStatus> currentStatus = connectionStatus;
                download->Prompt(currentStatus.Get());
                if (download.Get() != previewing.Get()) {
                    download->Close();
                }
                if (window) {
                    UpdateMediaDetails();
                }
            }
            return TRUE;
        case PAGE_PREVIEW_READY:
            UpdatePreview();
            return TRUE;
        case WM_SIZE:
            Layout();
            return TRUE;
        case WM_GETMINMAXINFO:
            if (minimumSize.cx && minimumSize.cy) {
                MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(lParam);
                limits->ptMinTrackSize = POINT{ minimumSize.cx, minimumSize.cy };
                return TRUE;
            }
            break;
        case WM_TIMER:
            if (wParam == PreviewResizeTimer) {
                KillTimer(window, PreviewResizeTimer);
                UpdatePreview();
                return TRUE;
            }
            if (saving && saving->HandleTimeout(wParam) || previewing && previewing->HandleTimeout(wParam)) {
                return TRUE;
            }
            break;
        case WM_DPICHANGED:
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            PostMessageW(window, PAGE_INFO_LAYOUT, 0, 0);
            break;
        case PAGE_INFO_LAYOUT:
            Layout();
            return TRUE;
        case WM_CLOSE:
            DestroyWindow(window);
            return TRUE;
        case WM_DESTROY:
            Close();
            break;
    }
    return FALSE;
}

/// Connects the native dialog to its instance.
INT_PTR CALLBACK PageInfoForm::DialogProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_INITDIALOG) {
        PageInfoForm* form = reinterpret_cast<PageInfoForm*>(lParam);
        form->window = handle;
        SetWindowLongPtrW(handle, DWLP_USER, reinterpret_cast<LONG_PTR>(form));
        if (!form->Initialize()) {
            DestroyWindow(handle);
            return FALSE;
        }
        return TRUE;
    }
    PageInfoForm* form = reinterpret_cast<PageInfoForm*>(GetWindowLongPtrW(handle, DWLP_USER));
    if (form && message == WM_NCDESTROY) {
        SetWindowLongPtrW(handle, DWLP_USER, 0);
        ComPtr<PageInfoForm> lifetime(form);
        std::erase(informationWindows, lifetime);
    } else if (form && form->window) {
        ComPtr<PageInfoForm> lifetime(form);
        return form->HandleMessage(message, wParam, lParam);
    }
    return FALSE;
}
