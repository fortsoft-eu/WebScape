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
#include "DownloadsForm.h"
#include "ConnectionStatus.h"
#include "Localization.h"
#include "SystemDialogTemplate.h"
#include "TabControl.h"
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

static constexpr wchar_t InspectDocument[] = LR"JS(
(() => {
    const media = [];
    const add = (url, mime, width = 0, height = 0) => {
        if (!url) {
            return;
        }
        try {
            media.push({url: new URL(url, document.baseURI).href, mime, width, height});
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
    const navigation = performance.getEntriesByType('navigation')[0];
    return {encoding: document.characterSet, mode: document.compatMode, mime: document.contentType,
        modified: document.lastModified, size: navigation?.decodedBodySize || 0, media};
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

/// Opens the information dialog for the currently displayed document.
void PageInfoForm::Show(HWND owner, HINSTANCE module, ICoreWebView2* view, const std::wstring& uri,
        const std::wstring& name, const ConnectionStatus* connection) {
    DLGTEMPLATE* definition = LoadSystemDialogTemplate(module, IDD_PAGE_INFO, owner);
    if (!definition) {
        MessageBoxW(owner, T(TXT_VALUE_UNAVAILABLE), FormatWindowTitle(TXT_PAGE_INFO).c_str(),
            MB_OK | MB_ICONERROR);
        return;
    }
    browser = view;
    address = uri;
    title = name;
    if (connection) {
        response = connection->GetDocumentResponse(uri);
        security = connection->GetVisibleSecurity();
    }
    INT_PTR shown = DialogBoxIndirectParamW(module, definition, owner, DialogProc,
        reinterpret_cast<LPARAM>(this));
    HeapFree(GetProcessHeap(), 0, definition);
    if (shown == -1) {
        MessageBoxW(owner, T(TXT_VALUE_UNAVAILABLE), FormatWindowTitle(TXT_PAGE_INFO).c_str(),
            MB_OK | MB_ICONERROR);
    }
}

/// Initializes the tab control, media list and localized captions.
bool PageInfoForm::Initialize() {
    tabs = GetDlgItem(window, IDC_PAGE_INFO_TABS);
    list = GetDlgItem(window, IDC_PAGE_MEDIA);
    if (!tabs || !list || !InstallBorderlessTabHandler(tabs)) {
        return false;
    }
    SetWindowPos(tabs, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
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
    RECT bounds = {};
    GetClientRect(list, &bounds);
    const wchar_t* captions[] = { T(TXT_ADDRESS), L"MIME", T(TXT_MEDIA_SIZE), T(TXT_MEDIA_DIMENSIONS) };
    const int widths[] = { 48, 23, 12, 15 };
    for (int i = 0; i < static_cast<int>(ARRAYSIZE(captions)); ++i) {
        LVCOLUMNW column = {};
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = const_cast<PWSTR>(captions[i]);
        column.cx = MulDiv(bounds.right, widths[i], 100);
        if (ListView_InsertColumn(list, i, &column) < 0) {
            return false;
        }
    }
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    SelectPage();
    UpdateDetails();
    UpdateSecurity();
    CenterBrowserDialog(window);
    Call(Step::Enable, L"Page.enable", L"{}");
    return true;
}

/// Switches the controls visible on the selected page.
void PageInfoForm::SelectPage() const {
    int selected = TabCtrl_GetCurSel(tabs);
    ShowWindow(GetDlgItem(window, IDC_PAGE_DETAILS), selected == 0 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_SECURITY), selected == 1 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_CERTIFICATE), selected == 1 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(list, selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_MEDIA_DETAILS), selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_MEDIA_PREVIEW), selected == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(window, IDC_PAGE_MEDIA_SAVE), selected == 2 ? SW_SHOWNA : SW_HIDE);
}

/// Updates the general page details from the document and its response.
void PageInfoForm::UpdateDetails() {
    std::wstring text;
    AppendDetail(text, T(TXT_PAGE_TITLE), title);
    AppendDetail(text, T(TXT_ADDRESS), address);
    std::wstring type = TextField(document, L"mime");
    AppendDetail(text, L"MIME", type.empty() ? TextField(response, L"mimeType") : type);
    AppendDetail(text, T(TXT_PAGE_ENCODING), TextField(document, L"encoding"));
    AppendDetail(text, T(TXT_PAGE_RENDERING), TextField(document, L"mode"));
    if (document) {
        INT64 size = static_cast<INT64>(document.GetNamedNumber(L"size", 0));
        if (size > 0) {
            AppendDetail(text, T(TXT_MEDIA_SIZE), ShowSize(size));
        }
        AppendDetail(text, T(TXT_PAGE_MODIFIED), TextField(document, L"modified"));
    }
    SetDlgItemTextW(window, IDC_PAGE_DETAILS, text.c_str());
}

/// Displays Chromium's security assessment and details of the current HTTP connection.
void PageInfoForm::UpdateSecurity() {
    std::wstring text;
    AppendDetail(text, T(TXT_ADDRESS), address);
    std::wstring state = response ? TextField(security, L"securityState") : std::wstring();
    if (state.empty()) {
        state = TextField(response, L"securityState");
    }
    if (state == L"secure" && !address.starts_with(L"http://")) {
        text += T(TXT_CONNECTION_SECURE);
    } else if (state == L"insecure"
            || state == L"neutral"
            || state == L"insecure-broken"
            || address.starts_with(L"http://")) {
        text += T(TXT_CONNECTION_INSECURE);
    } else {
        text += T(TXT_VALUE_UNAVAILABLE);
    }
    text += L"\r\n\r\n";
    if (security && response) {
        JsonArray issues = security.GetNamedArray(L"securityStateIssueIds", JsonArray{ nullptr });
        if (issues) {
            for (const IJsonValue& issue : issues) {
                winrt::hstring name = issue.GetString();
                if (std::wstring_view(name).find(L"mixed-content") != std::wstring_view::npos) {
                    text += T(TXT_MIXED_CONTENT);
                    text += L"\r\n";
                    break;
                }
            }
        }
    }
    AppendDetail(text, L"HTTP", TextField(response, L"protocol"));
    AppendDetail(text, L"IP", TextField(response, L"remoteIPAddress"));
    JsonObject tls = response ? response.GetNamedObject(L"securityDetails", nullptr) : nullptr;
    if (tls) {
        std::wstring protocol = TextField(tls, L"protocol");
        std::wstring cipher = TextField(tls, L"cipher");
        std::wstring group = TextField(tls, L"keyExchangeGroup");
        if (!group.empty()) {
            if (!cipher.empty()) {
                cipher += L" · ";
            }
            cipher += group;
        }
        if (protocol == L"QUIC") {
            AppendDetail(text, L"QUIC", cipher);
        } else {
            if (!cipher.empty()) {
                protocol += L" · " + cipher;
            }
            AppendDetail(text, L"TLS", protocol);
        }
        AppendDetail(text, L"CN", TextField(tls, L"subjectName"));
        AppendDetail(text, T(TXT_CERTIFICATE_ISSUER), TextField(tls, L"issuer"));
    }
    EnableWindow(GetDlgItem(window, IDC_PAGE_CERTIFICATE), !certificates.empty());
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
        if (window) {
            Advance(reply);
        } else if (step == Step::Attach && reply) {
            Detach(TextField(reply, L"sessionId"));
        }
    } catch (const winrt::hresult_error& error) {
        wchar_t message[120] = {};
        swprintf_s(message, PRODUCT_NAME L": page information request failed (0x%08X).\n",
            static_cast<unsigned int>(error.code()));
        OutputDebugStringW(message);
        if (window) {
            collecting = false;
            step = Step::Done;
            UpdateMediaDetails();
        }
    }
    return S_OK;
}

/// Dispatches each inspector result to its corresponding step.
void PageInfoForm::Advance(const JsonObject& reply) {
    switch (step) {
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
            UpdateSecurity();
            step = Step::Done;
            break;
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

/// Inspects the DOM in a private script world belonging to the current frame.
void PageInfoForm::EvaluateFrame(const JsonObject& reply) {
    JsonObject parameters;
    parameters.SetNamedValue(L"contextId", reply.GetNamedValue(L"executionContextId"));
    parameters.SetNamedValue(L"expression", JsonValue::CreateStringValue(InspectDocument));
    parameters.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
    Call(Step::Inspect, L"Runtime.evaluate", parameters.Stringify().c_str(), frames[frameIndex - 1].session);
}

/// Merges inline media and image dimensions with the loaded resources.
void PageInfoForm::ReadFrame(const JsonObject& data) {
    if (frameIndex == 1) {
        document = data;
        UpdateDetails();
    }
    for (const IJsonValue& entry : data.GetNamedArray(L"media")) {
        JsonObject item = entry.GetObject();
        UINT width = static_cast<UINT>(item.GetNamedNumber(L"width", 0));
        UINT height = static_cast<UINT>(item.GetNamedNumber(L"height", 0));
        AddMedium(Medium{ TextField(item, L"url"), TextField(item, L"mime"), frameIndex - 1, -1,
            width, height });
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

/// Reads live document details in every frame and obtains the associated certificate chain.
void PageInfoForm::InspectNext() {
    if (frameIndex < frames.size()) {
        const Frame& frame = frames[frameIndex++];
        JsonObject parameters;
        parameters.SetNamedValue(L"frameId", JsonValue::CreateStringValue(frame.id));
        parameters.SetNamedValue(L"worldName", JsonValue::CreateStringValue(PRODUCT_NAME L"PageInfo"));
        Call(Step::World, L"Page.createIsolatedWorld", parameters.Stringify().c_str(), frame.session);
        return;
    }
    collecting = false;
    UpdateMediaDetails();
    JsonObject tls = response ? response.GetNamedObject(L"securityDetails", nullptr) : nullptr;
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
        step = Step::Done;
        UpdateSecurity();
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

/// Cancels pending media work and releases dialog-owned resources.
void PageInfoForm::Close() {
    if (saving) {
        saving->Close();
        saving.Reset();
    }
    if (previewing) {
        previewing->Close();
        previewing.Reset();
    }
    if (preview) {
        DeleteObject(preview);
        preview = nullptr;
    }
    for (const std::wstring& id : sessions) {
        Detach(id);
    }
    window = nullptr;
}

/// Starts a preview for the newly selected cached image.
void PageInfoForm::SelectMedium() {
    if (previewing) {
        previewing->Close();
        previewing.Reset();
    }
    if (preview) {
        SendDlgItemMessageW(window, IDC_PAGE_MEDIA_PREVIEW, STM_SETIMAGE, IMAGE_BITMAP, 0);
        DeleteObject(preview);
        preview = nullptr;
    }
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (row >= 0 && media[row].mime.starts_with(L"image/")) {
        const Medium& item = media[row];
        const Frame& frame = frames[item.frame];
        previewing = Microsoft::WRL::Make<ImageSaver>();
        if (previewing) {
            previewing->StartResource(browser.Get(), window, item.url, frame.id, frame.session, item.mime,
                PAGE_PREVIEW_READY);
        }
    }
    UpdateMediaDetails();
}

/// Displays a decoded preview without making another request to the website.
void PageInfoForm::UpdatePreview() {
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (row >= 0 && previewing && !previewing->Content().empty()) {
        Medium& item = media[row];
        item.bytes = static_cast<INT64>(previewing->Content().size());
        HWND picture = GetDlgItem(window, IDC_PAGE_MEDIA_PREVIEW);
        preview = CreatePreview(previewing->Content(), picture, item.width, item.height);
        SendMessageW(picture, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(preview));
        ListView_RedrawItems(list, row, row);
        previewing->Close();
        previewing.Reset();
        UpdateMediaDetails();
    }
}

/// Saves the original bytes of the selected resource using the existing download path.
void PageInfoForm::SaveMedium() {
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (row < 0 || saving) {
        return;
    }
    const Medium& item = media[row];
    const Frame& frame = frames[item.frame];
    saving = Microsoft::WRL::Make<ImageSaver>();
    if (saving) {
        EnableWindow(GetDlgItem(window, IDC_PAGE_MEDIA_SAVE), FALSE);
        saving->StartResource(browser.Get(), window, item.url, frame.id, frame.session, item.mime,
            PAGE_MEDIA_SAVED);
    }
}

/// Displays the selected source address and its media properties.
void PageInfoForm::UpdateMediaDetails() {
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    EnableWindow(GetDlgItem(window, IDC_PAGE_MEDIA_SAVE), row >= 0 && !saving);
    std::wstring text;
    if (row >= 0) {
        const Medium& item = media[row];
        text = item.url.substr(0, 2048);
        if (item.url.size() > text.size()) {
            text += L"…";
        }
    } else if (collecting) {
        text = T(TXT_NAVIGATION_LOADING);
    }
    SetDlgItemTextW(window, IDC_PAGE_MEDIA_DETAILS, text.c_str());
}

/// Handles tab changes and provides rows for the native virtual list.
INT_PTR PageInfoForm::Notify(const NMHDR& header) {
    if (header.hwndFrom == tabs && header.code == TCN_SELCHANGE) {
        SelectPage();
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
                    EndDialog(window, IDCANCEL);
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
                saving->Prompt(RecordImageDownload);
                saving->Close();
                saving.Reset();
                UpdateMediaDetails();
            }
            return TRUE;
        case PAGE_PREVIEW_READY:
            UpdatePreview();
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
            EndDialog(handle, IDCANCEL);
        }
        return TRUE;
    }
    PageInfoForm* form = reinterpret_cast<PageInfoForm*>(GetWindowLongPtrW(handle, DWLP_USER));
    if (form) {
        return form->HandleMessage(message, wParam, lParam);
    }
    return FALSE;
}
