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

#include "Localization.h"
#include "BrowserForm.h"
#include "BrowserPresets.h"
#include "GopherClient.h"
#include "FtpClient.h"
#include <urlmon.h>
#include "PageScripts.h"
#include "DownloadsForm.h"
#include "BrowserProfile.h"
#include "WebScape.h"
#include "SessionCookies.h"
#include "BrowserFrame.h"
#include "BrowserDialogs.h"
#include "NetworkRules.h"
#include "NetworkLog.h"
#include "StatusIndicators.h"
#include "resource.h"
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <algorithm>
#include <climits>
#include <wrl/event.h>
#include <set>
#include <span>
#include <windowsx.h>
#include <WebView2EnvironmentOptions.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include "SystemDialogTemplate.h"
#include <wincodec.h>
#include <winhttp.h>

using Microsoft::WRL::ComPtr;

struct ControlPlacement {
    HWND control;
    int x;
    int y;
    int width;
    int height;
    UINT flags = 0;
};

static const wchar_t WindowClassName[] = PRODUCT_ID L".BrowserWindow";
static constexpr UINT SaveFtpTargetCommand = 45021;
static constexpr UINT BROWSER_HISTORY_SELECTION = WM_APP + 70;
static constexpr UINT WebDialogMessage = WM_APP + 78;
static constexpr UINT_PTR TextPageTimer = 4;
static constexpr UINT_PTR NativePaintTimer = 5;
static constexpr UINT_PTR NavigationTimer = 6;
static constexpr UINT NativePaintTimeout = 3000;
static constexpr UINT TextPageTimeout = 2 * 60 * 1000;

/// Decodes a bundled navigation image at the requested size.
static HBITMAP LoadNavigationImage(IWICImagingFactory* factory, HINSTANCE instance, UINT resource, int size) {
    HRSRC information = FindResourceW(instance, MAKEINTRESOURCEW(resource), RT_RCDATA);
    if (!information) {
        return nullptr;
    }
    HGLOBAL loaded = LoadResource(instance, information);
    if (!loaded) {
        return nullptr;
    }
    const BYTE* bytes = static_cast<const BYTE*>(LockResource(loaded));
    UINT length = SizeofResource(instance, information);
    if (!bytes || length == 0) {
        return nullptr;
    }
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(bytes, length));
    if (!stream) {
        return nullptr;
    }
    ComPtr<IWICBitmapDecoder> decoder;
    HRESULT result =
        factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
    ComPtr<IWICBitmapFrameDecode> frame;
    if (SUCCEEDED(result)) {
        result = decoder->GetFrame(0, &frame);
    }
    ComPtr<IWICBitmapScaler> scaler;
    if (SUCCEEDED(result)) {
        result = factory->CreateBitmapScaler(&scaler);
    }
    if (SUCCEEDED(result)) {
        result = scaler->Initialize(frame.Get(), size, size, WICBitmapInterpolationModeFant);
    }
    ComPtr<IWICFormatConverter> converter;
    if (SUCCEEDED(result)) {
        result = factory->CreateFormatConverter(&converter);
    }
    if (SUCCEEDED(result)) {
        result = converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    }
    if (FAILED(result)) {
        return nullptr;
    }
    BITMAPINFO bitmapInformation = {};
    bitmapInformation.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInformation.bmiHeader.biWidth = size;
    bitmapInformation.bmiHeader.biHeight = -size;
    bitmapInformation.bmiHeader.biPlanes = 1;
    bitmapInformation.bmiHeader.biBitCount = 32;
    bitmapInformation.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &bitmapInformation, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (bitmap) {
        result = converter->CopyPixels(nullptr, size * 4, size * size * 4, static_cast<BYTE*>(pixels));
        if (FAILED(result)) {
            DeleteObject(bitmap);
            return nullptr;
        }
    }
    return bitmap;
}

/// Builds the navigation toolbar image list for the current DPI.
static HIMAGELIST CreateNavigationImages(HINSTANCE instance, UINT dpi) {
    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    if (FAILED(result)) {
        return nullptr;
    }
    int size = MulDiv(16, dpi, USER_DEFAULT_SCREEN_DPI);
    HIMAGELIST images = ImageList_Create(size, size, ILC_COLOR32, 3, 0);
    if (!images) {
        return nullptr;
    }
    const UINT resources[] = { IDR_NAV_BACK, IDR_NAV_FORWARD, IDR_NAV_UP };
    for (UINT resource : resources) {
        HBITMAP bitmap = LoadNavigationImage(factory.Get(), instance, resource, size);
        int index = -1;
        if (bitmap) {
            index = ImageList_Add(images, bitmap, nullptr);
            DeleteObject(bitmap);
        }
        if (index == -1) {
            ImageList_Destroy(images);
            return nullptr;
        }
    }
    return images;
}

/// Selects the localized tooltip for a navigation button.
static const wchar_t* NavigationTooltip(int command) {
    switch (command) {
        case ID_NAV_BACK:
            return T(TXT_TOOLTIP_NAV_BACK);
        case ID_NAV_FORWARD:
            return T(TXT_TOOLTIP_NAV_FORWARD);
        case ID_NAV_RELOAD:
            return T(TXT_TOOLTIP_NAV_RELOAD);
        case ID_NAV_STOP:
            return T(TXT_TOOLTIP_NAV_STOP);
        case ID_NAV_UP:
            return T(TXT_TOOLTIP_NAV_UP);
        default:
            return L"";
    }
}

/// Converts a WebView error status into a localized navigation message.
static const wchar_t* WebErrorDescription(COREWEBVIEW2_WEB_ERROR_STATUS error) {
    switch (error) {
        case COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_COMMON_NAME_IS_INCORRECT:
            return T(TXT_THE_SERVER_CERTIFICATE_DOES_NOT_MATCH_THE_SERVER);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_EXPIRED:
            return T(TXT_THE_SERVER_CERTIFICATE_HAS_EXPIRED);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CLIENT_CERTIFICATE_CONTAINS_ERRORS:
            return T(TXT_THE_CLIENT_CERTIFICATE_IS_INVALID);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_REVOKED:
            return T(TXT_THE_SERVER_CERTIFICATE_HAS_BEEN_REVOKED);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CERTIFICATE_IS_INVALID:
            return T(TXT_THE_SERVER_CERTIFICATE_IS_INVALID);
        case COREWEBVIEW2_WEB_ERROR_STATUS_SERVER_UNREACHABLE:
            return T(TXT_THE_SERVER_IS_UNAVAILABLE);
        case COREWEBVIEW2_WEB_ERROR_STATUS_TIMEOUT:
            return T(TXT_THE_REQUEST_TIMED_OUT);
        case COREWEBVIEW2_WEB_ERROR_STATUS_ERROR_HTTP_INVALID_SERVER_RESPONSE:
            return T(TXT_THE_SERVER_SENT_AN_INVALID_RESPONSE);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_ABORTED:
            return T(TXT_THE_CONNECTION_TO_THE_SERVER_WAS_INTERRUPTED);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_RESET:
            return T(TXT_THE_SERVER_CLOSED_THE_CONNECTION);
        case COREWEBVIEW2_WEB_ERROR_STATUS_DISCONNECTED:
            return T(TXT_THE_NETWORK_CONNECTION_WAS_INTERRUPTED);
        case COREWEBVIEW2_WEB_ERROR_STATUS_CANNOT_CONNECT:
            return T(TXT_COULD_NOT_CONNECT_TO_THE_SERVER);
        case COREWEBVIEW2_WEB_ERROR_STATUS_HOST_NAME_NOT_RESOLVED:
            return T(TXT_THE_SERVER_NAME_COULD_NOT_BE_RESOLVED_TO);
        case COREWEBVIEW2_WEB_ERROR_STATUS_REDIRECT_FAILED:
            return T(TXT_THE_REDIRECT_COULD_NOT_BE_COMPLETED);
        case COREWEBVIEW2_WEB_ERROR_STATUS_VALID_AUTHENTICATION_CREDENTIALS_REQUIRED:
            return T(TXT_THE_SERVER_REQUIRES_VALID_CREDENTIALS);
        case COREWEBVIEW2_WEB_ERROR_STATUS_VALID_PROXY_AUTHENTICATION_REQUIRED:
            return T(TXT_THE_PROXY_SERVER_REQUIRES_VALID_CREDENTIALS);
        default:
            return T(TXT_AN_UNEXPECTED_ERROR_OCCURRED);
    }
}

/// Formats the result reported after page navigation.
static std::wstring NavigationResultDescription(HRESULT result) {
    if (result == E_INVALIDARG) {
        return T(TXT_THE_ADDRESS_IS_INVALID_OR_USES_AN_UNSUPPORTED);
    }
    if (result == SEC_E_WRONG_PRINCIPAL || result == CERT_E_CN_NO_MATCH) {
        return T(TXT_THE_SERVER_CERTIFICATE_DOES_NOT_MATCH_THE_SERVER);
    }
    if (result == CERT_E_REVOKED) {
        return T(TXT_THE_SERVER_CERTIFICATE_HAS_BEEN_REVOKED);
    }
    if (result == HRESULT_FROM_WIN32(ERROR_WINHTTP_SECURE_FAILURE)) {
        return T(TXT_THE_SERVER_CERTIFICATE_IS_INVALID);
    }
    if (result == HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP)) {
        return T(TXT_THE_SERVER_SENT_AN_INVALID_RESPONSE);
    }
    if (result == HRESULT_FROM_WIN32(ERROR_CONNECTION_ABORTED)
            || result == HRESULT_FROM_WIN32(WSAECONNABORTED)) {
        return T(TXT_THE_CONNECTION_TO_THE_SERVER_WAS_INTERRUPTED);
    }
    if (result == HRESULT_FROM_WIN32(ERROR_TIMEOUT)
            || result == HRESULT_FROM_WIN32(ERROR_WINHTTP_TIMEOUT)
            || result == HRESULT_FROM_WIN32(WSAETIMEDOUT)) {
        return T(TXT_THE_REQUEST_TIMED_OUT);
    }
    PWSTR text = nullptr;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    DWORD code;
    if (HRESULT_FACILITY(result) == FACILITY_WIN32) {
        code = HRESULT_CODE(result);
    } else {
        code = result;
    }
    DWORD length = FormatMessageW(flags, nullptr, code, 0, reinterpret_cast<PWSTR>(&text), 0, nullptr);
    std::wstring description;
    if (length && text) {
        description = text;
    } else {
        description = T(TXT_AN_UNEXPECTED_ERROR_OCCURRED);
    }
    LocalFree(text);
    size_t end = description.find_last_not_of(L"\r\n ");
    if (end != std::wstring::npos) {
        description.resize(end + 1);
    }
    return description;
}

/// Fills the address or search combo box with its saved history entries.
static void PopulateBrowserHistory(HWND combo, const std::vector<std::wstring>& history) {
    if (!combo || history.empty() && SendMessageW(combo, CB_GETCOUNT, 0, 0) == 0) {
        return;
    }
    COMBOBOXINFO information = {};
    information.cbSize = sizeof(information);
    if (!GetComboBoxInfo(combo, &information) || !information.hwndItem) {
        return;
    }
    HWND input = information.hwndItem;
    std::wstring text = GetControlText(combo);
    DWORD start = 0;
    DWORD end = 0;
    SendMessageW(input, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    LRESULT modified = SendMessageW(input, EM_GETMODIFY, 0, 0);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    if (history.empty()) {
        RECT bounds = ControlRect(combo, GetParent(combo));
        SendMessageW(combo, CB_SETDROPPEDWIDTH, bounds.right - bounds.left, 0);
    }
    for (const std::wstring& item : history) {
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
    }
    SetWindowTextW(combo, text.c_str());
    SendMessageW(input, EM_SETSEL, start, end);
    SendMessageW(input, EM_SETMODIFY, modified, 0);
}

/// Initializes the browser page and its native control handles.
BrowserForm::BrowserForm(BrowserContainer& scope)
        : container(scope),
        window(nullptr),
        toolbar(nullptr),
        addressCombo(nullptr),
        searchCombo(nullptr),
        address(nullptr),
        search(nullptr),
        status(nullptr),
        instance(nullptr),
        font(nullptr),
        statusFont(nullptr),
        images(nullptr),
        dpi(USER_DEFAULT_SCREEN_DPI),
        navigationHeight(0),
        activeNavigation(0),
        closing(false),
        loading(false),
        favicon(Microsoft::WRL::Make<Favicon>()) {}

/// Releases the WebView and controls owned by the browser page.
BrowserForm::~BrowserForm() {
    DeleteObject(font);
    DeleteObject(statusFont);
    if (images) {
        ImageList_Destroy(images);
    }
}

/// Registers the native window class used by browser pages.
bool BrowserForm::Register(HINSTANCE instance) {
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = WindowClassName;
    return RegisterClassExW(&windowClass) != 0;
}

/// Creates the browser page and stores its initial navigation target.
bool BrowserForm::Create(HINSTANCE application, const std::wstring& target, int showCommand,
        ICoreWebView2Environment* sharedEnvironment, HWND parent, HWND sharedStatus,
        bool deferInitialization) {
    instance = application;
    status = sharedStatus;
    initialShowCommand = showCommand;
    initialTarget = BuildNavigationTarget(target);
    if (initialTarget.empty()) {
        initialTarget = target;
    }
    navigationTarget = initialTarget;
    navigationQueued = !initialTarget.empty() && !IsBlankPage(initialTarget);
    DWORD style;
    if (parent) {
        style = WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    } else {
        style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    }
    HWND created = CreateWindowExW(0, WindowClassName, PRODUCT_NAME, style,
        CW_USEDEFAULT, CW_USEDEFAULT, 1120, 760, parent, nullptr, instance, this);
    if (!created) {
        ReportError(T(TXT_CREATE_THE_MAIN_WINDOW), HRESULT_FROM_WIN32(GetLastError()));
        return false;
    }
    if (parent) {
        ShowWindow(created, showCommand);
    }
    return deferInitialization || Start(sharedEnvironment);
}

/// Starts WebView initialization, using the supplied environment when available.
bool BrowserForm::Start(ICoreWebView2Environment* sharedEnvironment) {
    if (initializationStarted) {
        return true;
    }
    if (closing || !window) {
        return false;
    }
    if (sharedEnvironment) {
        if (GetBrowserProfile().ForEnvironment(sharedEnvironment) != &container) {
            FailInitialization(T(TXT_START_WEBVIEW2), E_ACCESSDENIED);
            return false;
        }
        environment = sharedEnvironment;
    }
    if (restoringTab && lastLoadedTab.download && navigationQueued) {
        if (!toolbar) {
            return true;
        }
        if (GetDownloadsForm().HasCompleted(initialTarget, container.id)) {
            downloadAddress = initialTarget;
            navigationQueued = false;
            restoringTab = false;
        }
    }
    if (!popupRequest && !navigationQueued && pendingProfileClears.empty()) {
        if (!firstNavigationFinished) {
            PostMessageW(GetAncestor(window, GA_ROOT), BrowserInitializationMessage,
                reinterpret_cast<WPARAM>(window), S_OK);
            NotifyNavigationFinished();
        }
        return true;
    }
    HRESULT result = S_OK;
    if (navigationQueued || popupRequest) {
        result = StartContentPolicyPreparation();
        if (FAILED(result)) {
            FailInitialization(T(TXT_NETWORK_PROTECTION_PREPARATION_COULD_NOT_BE_STARTED), result);
            return false;
        }
    }
    initializationStarted = true;
    if (environment) {
        result = environment->CreateCoreWebView2Controller(window, this);
    } else {
        if (container.directory.empty()) {
            result = E_FAIL;
        } else {
            ComPtr<CoreWebView2EnvironmentOptions> options =
                Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
            if (!options) {
                result = E_OUTOFMEMORY;
            } else {
                result = options->put_AreBrowserExtensionsEnabled(TRUE);
                if (SUCCEEDED(result)) {
                    result = GopherClient::Register(options.Get());
                }
                if (SUCCEEDED(result)) {
                    std::wstring arguments = L"--enable-blink-features=PreferDefaultScrollbarStyles "
                        L"--disable-blink-features=FedCm --blink-settings=prefersDefaultScrollbarStyles=true "
                        L"--proxy-bypass-list=<-loopback> " + BuildProxyArguments(container.Connection());
                    result = options->put_AdditionalBrowserArguments(arguments.c_str());
                }
                if (SUCCEEDED(result)) {
                    AppLanguage language = StartupBrowserSettings().language;
                    result = options->put_Language(LanguageLocale(language));
                }
                if (SUCCEEDED(result)) {
                    result = CreateCoreWebView2EnvironmentWithOptions(nullptr, container.directory.c_str(),
                        options.Get(), this);
                }
            }
        }
    }
    if (FAILED(result)) {
        FailInitialization(T(TXT_START_WEBVIEW2), result);
        DestroyWindow(window);
        return false;
    }
    return true;
}

/// Connects a native browser window to its browser page instance.
LRESULT CALLBACK BrowserForm::WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
    BrowserForm* browser = reinterpret_cast<BrowserForm*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* creation = reinterpret_cast<CREATESTRUCTW*>(lParam);
        browser = static_cast<BrowserForm*>(creation->lpCreateParams);
        browser->window = handle;
        browser->AddRef();
        SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(browser));
    }
    if (!browser) {
        return DefWindowProcW(handle, message, wParam, lParam);
    }
    LRESULT result = browser->HandleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
        browser->window = nullptr;
        browser->Release();
    }
    return result;
}

/// Creates the navigation controls, address field and search field.
bool BrowserForm::CreateControls() {
    DWORD toolbarStyle = WS_CHILD
        | WS_CLIPSIBLINGS
        | TBSTYLE_FLAT
        | TBSTYLE_TOOLTIPS
        | CCS_NORESIZE
        | CCS_NOPARENTALIGN
        | CCS_NODIVIDER;
    toolbar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr, toolbarStyle,
        0, 0, 0, 0, window, nullptr, instance, nullptr);
    DWORD inputStyle = WS_CHILD | WS_CLIPSIBLINGS | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL;
    if (!fullScreen) {
        inputStyle |= WS_VISIBLE;
    }
    HHOOK inputCreation = SetWindowsHookExW(WH_CBT, ComboEditCreationProc, nullptr, GetCurrentThreadId());
    if (!inputCreation) {
        return false;
    }
    addressCombo = CreateWindowExW(0, WC_COMBOBOXW, L"", inputStyle, 0, 0, 0, 0,
        window, reinterpret_cast<HMENU>(IDC_ADDRESS), instance, nullptr);
    searchCombo = CreateWindowExW(0, WC_COMBOBOXW, L"", inputStyle, 0, 0, 0, 0,
        window, reinterpret_cast<HMENU>(IDC_SEARCH), instance, nullptr);
    if (!UnhookWindowsHookEx(inputCreation)) {
        ReportError(T(TXT_FINISH_CONFIGURING_THE_ADDRESS_AND_SEARCH_FIELDS),
            HRESULT_FROM_WIN32(GetLastError()));
        return false;
    }
    COMBOBOXINFO addressInformation = {};
    addressInformation.cbSize = sizeof(addressInformation);
    COMBOBOXINFO searchInformation = {};
    searchInformation.cbSize = sizeof(searchInformation);
    if (!GetComboBoxInfo(addressCombo, &addressInformation)
            || !GetComboBoxInfo(searchCombo, &searchInformation)) {
        return false;
    }
    address = addressInformation.hwndItem;
    search = searchInformation.hwndItem;
    if (!status) {
        status = CreateWindowExW(0, STATUSCLASSNAMEW, L"",
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | CCS_NODIVIDER,
            0, 0, 0, 0, window, nullptr, instance, nullptr);
        if (status && !InstallFlatStatusBarHandler(status)) {
            return false;
        }
    }
    if (!toolbar || !address || !search || !status) {
        return false;
    }
    SendMessageW(toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    const UINT commands[] = { ID_NAV_BACK, ID_NAV_FORWARD, ID_NAV_UP };
    for (int index = 0; index < ARRAYSIZE(commands); ++index) {
        TBBUTTON button = {};
        button.iBitmap = index;
        button.idCommand = commands[index];
        button.fsStyle = BTNS_BUTTON;
        SendMessageW(toolbar, TB_ADDBUTTONS, 1, reinterpret_cast<LPARAM>(&button));
    }
    HWND edits[] = { address, search };
    for (HWND edit : edits) {
        SendMessageW(edit, EM_SETLIMITTEXT, 32767, 0);
    }
    addressSuggestions.Attach(address, true, GetBrowserSettings().autoComplete);
    searchSuggestions.Attach(search, false, GetBrowserSettings().autoComplete);
    if (!SetWindowSubclass(address, InputProc, 0, reinterpret_cast<DWORD_PTR>(this))
            || !SetWindowSubclass(search, InputProc, 0, reinterpret_cast<DWORD_PTR>(this))
            || !SetWindowSubclass(addressCombo, ComboProc, 0, reinterpret_cast<DWORD_PTR>(this))
            || !SetWindowSubclass(searchCombo, ComboProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
        return false;
    }
    if (!InstallBrowserEditHandler(address, &addressCanRedo)
            || !InstallBrowserEditHandler(search, &searchCanRedo)) {
        return false;
    }
    UpdateSource(false, true);
    UpdateNavigation();
    if (!confirmedSearch.empty()) {
        SetWindowTextW(searchCombo, confirmedSearch.c_str());
    }
    UpdateMetrics();
    return true;
}

/// Resizes the input controls and fonts for the current display.
void BrowserForm::UpdateMetrics() {
    if (!address) {
        return;
    }
    if (!(GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD)) {
        ApplyBrowserWindowIcons(window);
    }
    dpi = GetSystemDialogDpi(window);
    NONCLIENTMETRICSW metrics = {};
    metrics.cbSize = sizeof(metrics);
    if (!GetUiNonClientMetrics(dpi, metrics)) {
        ReportError(T(TXT_LOAD_THE_SYSTEM_FONT), HRESULT_FROM_WIN32(GetLastError()));
        return;
    }
    bool ownsStatus = GetParent(status) == window;
    HFONT replacementStatus = ownsStatus ? CreateFontIndirectW(&metrics.lfStatusFont) : nullptr;
    HFONT replacement = CreateFontIndirectW(&metrics.lfMessageFont);
    if (!replacement || ownsStatus && !replacementStatus) {
        if (replacement) {
            DeleteObject(replacement);
        }
        if (replacementStatus) {
            DeleteObject(replacementStatus);
        }
        ReportError(T(TXT_CREATE_THE_FONT), E_OUTOFMEMORY);
        return;
    }
    SendMessageW(addressCombo, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(searchCombo, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(address, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    SendMessageW(search, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
    if (ownsStatus) {
        SendMessageW(status, WM_SETFONT, reinterpret_cast<WPARAM>(replacementStatus), TRUE);
    }
    DeleteObject(font);
    DeleteObject(statusFont);
    font = replacement;
    statusFont = replacementStatus;
    HIMAGELIST replacementImages = CreateNavigationImages(instance, dpi);
    if (replacementImages) {
        SendMessageW(toolbar, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(replacementImages));
        if (images) {
            ImageList_Destroy(images);
        }
        images = replacementImages;
    } else {
        ReportError(T(TXT_CREATE_NAVIGATION_ICONS), E_OUTOFMEMORY);
    }
    int buttonSize = MulDiv(24, dpi, USER_DEFAULT_SCREEN_DPI);
    SendMessageW(toolbar, TB_SETBUTTONSIZE, 0, MAKELPARAM(buttonSize, buttonSize));
    SendMessageW(toolbar, TB_AUTOSIZE, 0, 0);
    Layout();
    UpdateNativeIconScale();
    blankBackground = UsesDarkAppTheme() ? RGB(18, 18, 18) : GetSysColor(COLOR_BTNFACE);
    if (IsBlankPage(navigationTarget)) {
        UpdatePageBackground();
    }
}

/// Adjusts the browser page controls for full-screen viewing.
void BrowserForm::SetFullScreen(bool enabled) {
    if (fullScreen == enabled) {
        return;
    }
    fullScreen = enabled;
    if (!address) {
        return;
    }
    int command = enabled ? SW_HIDE : SW_SHOWNOACTIVATE;
    ShowWindow(addressCombo, command);
    ShowWindow(searchCombo, command);
    Layout();
}

/// Reports whether the current document contains a full-screen element.
bool BrowserForm::HasFullScreenElement() const {
    return fullScreenElement;
}

/// Requests that the document leave element full-screen mode.
void BrowserForm::ExitFullScreenElement() {
    if (webView && fullScreenElement) {
        Check(webView->ExecuteScript(L"if(document.fullscreenElement){document.exitFullscreen();}", nullptr),
            T(TXT_EXIT_ELEMENT_FULL_SCREEN));
    }
}

/// Notifies the frame when the document's full-screen state changes.
void BrowserForm::UpdateFullScreenElement() {
    BOOL contains = FALSE;
    if (webView && FAILED(webView->get_ContainsFullScreenElement(&contains))) {
        OutputDebugStringW(PRODUCT_NAME L": reading the fullscreen element state failed.\n");
        return;
    }
    bool next = contains != FALSE;
    if (fullScreenElement != next) {
        fullScreenElement = next;
        HWND root = GetAncestor(window, GA_ROOT);
        if (root != window) {
            SendMessageW(root, BrowserFullScreenChangedMessage, reinterpret_cast<WPARAM>(window), next);
        }
    }
}

/// Moves the navigation controls in a single batch without changing focus or stacking order.
static void PositionControls(std::span<const ControlPlacement> controls) {
    constexpr UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_DEFERERASE;
    HDWP batch = BeginDeferWindowPos(static_cast<int>(controls.size()));
    for (const ControlPlacement& item : controls) {
        if (!batch) {
            break;
        }
        batch = DeferWindowPos(batch, item.control, nullptr, item.x, item.y, item.width, item.height,
            flags | item.flags);
    }
    if (!batch || !EndDeferWindowPos(batch)) {
        for (const ControlPlacement& item : controls) {
            SetWindowPos(item.control, nullptr, item.x, item.y, item.width, item.height, flags | item.flags);
        }
    }
}

/// Positions the navigation controls and WebView within the browser page.
void BrowserForm::Layout() {
    RECT client = {};
    GetClientRect(window, &client);
    RECT statusRectangle = {};
    if (status && GetParent(status) == window) {
        SendMessageW(status, WM_SIZE, 0, 0);
        bool standard = &container == &GetBrowserProfile().standard;
        LayoutStatusIndicators(status, true, standard ? L"" : container.name);
        RefreshPageStatus();
        GetWindowRect(status, &statusRectangle);
    }
    if (address) {
        LayoutNavigation(client);
    }
    if (controller) {
        RECT bounds = client;
        bounds.top = fullScreen ? 0 : navigationHeight;
        bounds.bottom = std::max(bounds.top, client.bottom - statusRectangle.bottom + statusRectangle.top);
        Check(controller->put_Bounds(bounds), T(TXT_RESIZE_THE_WEB_VIEW));
        if (nativeCover) {
            CoverNativeDocument();
        }
    }
    InvalidateRect(window, nullptr, FALSE);
    RedrawNavigation();
}

/// Positions the navigation buttons, address bar and search box within the available client width.
void BrowserForm::LayoutNavigation(const RECT& client) {
    SIZE toolbarSize = {};
    bool showButtons = GetBrowserSettings().showNavigationButtons && !fullScreen;
    if (showButtons) {
        SendMessageW(toolbar, TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&toolbarSize));
    }
    UpdateComboBoxMetrics(addressCombo);
    UpdateComboBoxMetrics(searchCombo);
    int inset = MulDiv(3, dpi, USER_DEFAULT_SCREEN_DPI);
    int editLeft = inset;
    if (showButtons) {
        editLeft += toolbarSize.cx + inset;
    }
    int available = std::max(0L, client.right - editLeft - 2 * inset);
    int searchWidth = std::min(MulDiv(240, dpi, USER_DEFAULT_SCREEN_DPI), available / 3);
    int editWidth = available - searchWidth;
    RECT comboBounds = ControlRect(addressCombo, window);
    int inputHeight = comboBounds.bottom - comboBounds.top;
    int rowHeight = std::max(inputHeight, static_cast<int>(toolbarSize.cy));
    navigationHeight = rowHeight + 2 * inset;
    int toolbarTop = inset + (rowHeight - toolbarSize.cy) / 2;
    int inputTop = inset + (rowHeight - inputHeight) / 2;
    UINT visibility = showButtons ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;
    const ControlPlacement navigation[] = {
        { toolbar, inset, toolbarTop, toolbarSize.cx, toolbarSize.cy, visibility },
        { addressCombo, editLeft, inputTop, editWidth, inputHeight },
        { searchCombo, editLeft + editWidth + inset, inputTop, searchWidth, inputHeight }
    };
    PositionControls(navigation);
    UpdateEditMetrics(address, addressCombo);
    UpdateEditMetrics(search, searchCombo);
    AlignControlBaseline(searchCombo, addressCombo);
}

/// Repaints the navigation strip and its child controls after a layout change.
void BrowserForm::RedrawNavigation() const {
    if (fullScreen || !navigationHeight) {
        return;
    }
    RECT navigation = {};
    GetClientRect(window, &navigation);
    navigation.bottom = navigationHeight;
    RedrawWindow(window, &navigation, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_NOCHILDREN);
    constexpr UINT flags = RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN;
    RedrawWindow(toolbar, nullptr, nullptr, flags);
    RedrawWindow(addressCombo, nullptr, nullptr, flags);
    RedrawWindow(searchCombo, nullptr, nullptr, flags);
}

/// Checks whether holding down a shortcut may repeat the command.
static bool CanRepeatCommand(UINT command) {
    return command != ID_NAV_UP
        && command != ID_VIEW_FULLSCREEN
        && command != ID_VIEW_SOURCE
        && command != ID_VIEW_MUTE
        && command != ID_BOOKMARK_ADD_ALL
        && command != ID_BOOKMARK_MANAGE
        && command != ID_HISTORY_SHOW_ALL
        && command != ID_CLEAR_DATA
        && command != ID_TOOLS_DEVTOOLS;
}

/// Keeps native combo layout updates from replacing editable text with a matching history entry.
LRESULT CALLBACK BrowserForm::ComboProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    BrowserForm* browser = reinterpret_cast<BrowserForm*>(reference);
    bool mouseFocus = message == WM_COMMAND && HIWORD(wParam) == EN_SETFOCUS && GetKeyState(VK_LBUTTON) < 0;
    if (message == WM_SIZE || message == WM_SETFONT || mouseFocus) {
        bool updating = browser->updatingComboLayout;
        browser->updatingComboLayout = true;
        LRESULT result = DefSubclassProc(handle, message, wParam, lParam);
        browser->updatingComboLayout = updating;
        if (message == WM_SIZE && SendMessageW(handle, CB_GETCOUNT, 0, 0) == 0) {
            SendMessageW(handle, CB_SETDROPPEDWIDTH, LOWORD(lParam), 0);
        }
        return result;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(handle, ComboProc, subclass);
    }
    return DefSubclassProc(handle, message, wParam, lParam);
}

/// Handles keyboard input and editing state in the address and search fields.
LRESULT CALLBACK BrowserForm::InputProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference) {
    BrowserForm* browser = reinterpret_cast<BrowserForm*>(reference);
    if (browser->updatingComboLayout && (message == WM_SETTEXT || message == EM_SETSEL)) {
        return TRUE;
    }
    if (message == WM_SETTEXT) {
        if (handle == browser->address) {
            browser->addressCanRedo = false;
        } else {
            browser->searchCanRedo = false;
        }
    }
    if (message == WM_SETFOCUS) {
        const BrowserContainer& profile = browser->container;
        if (handle == browser->address) {
            browser->addressSuggestions.SetHistory(profile.addressHistory);
            browser->addressFocused = true;
            SendMessageW(handle, EM_SETMODIFY, TRUE, 0);
        } else {
            browser->searchSuggestions.SetHistory(profile.searchHistory);
        }
    }
    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
        bool control = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
        bool shift = GetKeyState(VK_SHIFT) < 0;
        bool complete = message == WM_KEYDOWN
            && wParam == VK_RETURN
            && handle == browser->address
            && (control || shift);
        const HistoryAutoComplete& suggestions = handle == browser->address
            ? browser->addressSuggestions
            : browser->searchSuggestions;
        if (message == WM_KEYDOWN && !complete && suggestions.HandleKey(handle, wParam, lParam)) {
            return 0;
        }
        HWND combo = handle == browser->address ? browser->addressCombo : browser->searchCombo;
        if (wParam == VK_ESCAPE && SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0)) {
            SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
            return 0;
        }
        if (handle == browser->address && wParam == VK_ESCAPE) {
            SendMessageW(handle, EM_SETMODIFY, FALSE, 0);
            browser->addressEdited = false;
            browser->keepAddress = false;
            browser->downloadAddress.clear();
            browser->UpdateSource(true, true);
            SendMessageW(handle, EM_SETSEL, 0, -1);
            return 0;
        }
        if (handle == browser->address && wParam != VK_RETURN) {
            SendMessageW(handle, EM_SETMODIFY, TRUE, 0);
        }
        if (control && (wParam == L'Z' || wParam == L'Y')) {
            browser->UndoInput(handle, wParam == L'Y');
            return 0;
        }
        UINT command = browser->GetKeyCommand(static_cast<UINT>(wParam));
        if (wParam == VK_RETURN) {
            bool dropped = SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0) != 0;
            if (dropped && SendMessageW(combo, CB_GETCURSEL, 0, 0) != CB_ERR) {
                browser->QueueHistorySelection(combo);
                SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
                return 0;
            }
            if (dropped) {
                SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
            }
            if (complete) {
                std::wstring input = GetControlText(handle);
                std::wstring completed = CompleteAddressDomain(input, control, shift);
                if (!completed.empty()) {
                    SetWindowTextW(combo, completed.c_str());
                }
            }
            if (handle == browser->address) {
                command = ID_NAV_GO;
            } else {
                command = ID_NAV_SEARCH;
            }
        }
        if (!command
                && (wParam == VK_UP || wParam == VK_DOWN)
                && !SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0)) {
            SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
            return 0;
        }
        if (wParam == VK_TAB && GetKeyState(VK_CONTROL) >= 0) {
            if (handle == browser->address && !shift) {
                browser->FocusInput(browser->search);
            } else if (handle == browser->search && shift) {
                browser->FocusInput(browser->address);
            } else if (browser->controller) {
                COREWEBVIEW2_MOVE_FOCUS_REASON reason;
                if (shift) {
                    reason = COREWEBVIEW2_MOVE_FOCUS_REASON_PREVIOUS;
                } else {
                    reason = COREWEBVIEW2_MOVE_FOCUS_REASON_NEXT;
                }
                browser->Check(browser->controller->MoveFocus(reason), T(TXT_MOVE_FOCUS_TO_THE_WEB_VIEW));
            }
            return 0;
        }
        if (command) {
            if (HIWORD(lParam) & KF_REPEAT && !CanRepeatCommand(command)) {
                return 0;
            }
            PostMessageW(browser->window, WM_COMMAND, command, 0);
            return 0;
        }
    }
    if (message == WM_CHAR
        && (wParam == VK_RETURN
            || wParam == L'\n'
            || wParam == VK_TAB
            || wParam == VK_ESCAPE
            || wParam == (L'F' & 0x1F)
            || wParam == (L'Y' & 0x1F)
            || wParam == (L'Z' & 0x1F))) {
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(handle, InputProc, subclass);
    }
    return DefSubclassProc(handle, message, wParam, lParam);
}

/// Keeps the browser page alive while the native image drag runs.
void BrowserForm::StartImageDrag() {
    ComPtr<BrowserForm> lifetime(this);
    imageDrag.Start();
}

/// Paints the exposed background of the navigation strip and page area.
void BrowserForm::PaintBackground() const {
    PAINTSTRUCT paint = {};
    BeginPaint(window, &paint);
    RECT navigation = {};
    GetClientRect(window, &navigation);
    RECT viewport = navigation;
    navigation.bottom = fullScreen ? 0 : navigationHeight;
    viewport.top = navigation.bottom;
    FillRect(paint.hdc, &navigation, GetSysColorBrush(COLOR_BTNFACE));
    SetDCBrushColor(paint.hdc, PageBackground());
    FillRect(paint.hdc, &viewport, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    EndPaint(window, &paint);
}

/// Fills the temporary cover with the page background while the native document is loading.
bool BrowserForm::DrawNativeCover(const DRAWITEMSTRUCT* item) const {
    if (!nativeCover || item->hwndItem != nativeCover) {
        return false;
    }
    SetDCBrushColor(item->hDC, PageBackground());
    FillRect(item->hDC, &item->rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    return true;
}

/// Forwards native protocol progress to the connection status display for the current navigation.
void BrowserForm::UpdateGopherProgress() const {
    GopherProgress update = {};
    if (loading && policy && connectionStatus && policy->NextGopherProgress(update)) {
        connectionStatus->SetProgress(update.text, update.detail);
    }
}

/// Dispatches native messages to the browser page and its controls.
LRESULT BrowserForm::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (HandleStatusContextMenu(status, message, wParam, lParam)) {
        return TRUE;
    }
    switch (message) {
        case BROWSER_HISTORY_SELECTION:
            CommitHistorySelection(reinterpret_cast<HWND>(wParam), lParam != 0);
            return 0;
        case WM_CREATE:
            if (!status && !CreateControls()) {
                return -1;
            }
            if (GetAncestor(window, GA_ROOT) == window && !ReplaceWindowMenu(window, CreateBrowserMenu())) {
                return -1;
            }
            return 0;
        case WM_COMMAND:
            if (lParam
                && (reinterpret_cast<HWND>(lParam) == addressCombo
                    || reinterpret_cast<HWND>(lParam) == searchCombo)) {
                HWND combo = reinterpret_cast<HWND>(lParam);
                const HistoryAutoComplete& suggestions = combo == addressCombo
                    ? addressSuggestions
                    : searchSuggestions;
                if (HIWORD(wParam) == CBN_SETFOCUS) {
                    bool dropped = SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0) != 0;
                    suggestions.Enable(GetBrowserSettings().autoComplete && !dropped);
                    if (combo == addressCombo) {
                        addressFocused = true;
                        SendMessageW(address, EM_SETMODIFY, TRUE, 0);
                    }
                } else if (HIWORD(wParam) == CBN_KILLFOCUS && combo == addressCombo) {
                    addressFocused = false;
                    if (HasLoadedPage()) {
                        UpdateSource();
                    }
                } else if (HIWORD(wParam) == CBN_EDITCHANGE) {
                    if (combo == addressCombo) {
                        addressEdited = true;
                    }
                    bool& canRedo = combo == addressCombo ? addressCanRedo : searchCanRedo;
                    canRedo = false;
                } else if (HIWORD(wParam) == CBN_SELENDOK) {
                    QueueHistorySelection(combo);
                } else if (HIWORD(wParam) == CBN_DROPDOWN) {
                    suggestions.Enable(false);
                    BrowserContainer& profile = container;
                    const std::vector<std::wstring>& history = combo == addressCombo
                        ? profile.addressHistory
                        : profile.searchHistory;
                    PopulateBrowserHistory(combo, history);
                    if (!history.empty()) {
                        UpdateComboBoxDropDownSize(combo);
                    }
                } else if (HIWORD(wParam) == CBN_CLOSEUP) {
                    suggestions.Enable(GetBrowserSettings().autoComplete);
                }
                return 0;
            }
            Execute(LOWORD(wParam));
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (UINT command = GetKeyCommand(static_cast<UINT>(wParam))) {
                if (HIWORD(lParam) & KF_REPEAT && !CanRepeatCommand(command)) {
                    return 0;
                }
                Execute(command);
                return 0;
            }
            break;
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(lParam)->hwndFrom == toolbar
                    && reinterpret_cast<NMHDR*>(lParam)->code == NM_CUSTOMDRAW) {
                const NMCUSTOMDRAW* draw = reinterpret_cast<const NMCUSTOMDRAW*>(lParam);
                if (draw->dwDrawStage == CDDS_PREPAINT) {
                    RECT bounds = {};
                    GetClientRect(toolbar, &bounds);
                    FillRect(draw->hdc, &bounds, GetSysColorBrush(COLOR_BTNFACE));
                }
                return CDRF_DODEFAULT;
            }
            if (reinterpret_cast<NMHDR*>(lParam)->code == TBN_GETINFOTIPW) {
                NMTBGETINFOTIPW* tooltip = reinterpret_cast<NMTBGETINFOTIPW*>(lParam);
                wcsncpy_s(tooltip->pszText, tooltip->cchTextMax,
                    NavigationTooltip(tooltip->iItem), _TRUNCATE);
            }
            return 0;
        case SessionCookiesRestoreFailedMessage:
            ReportError(T(TXT_RESTORE_THE_SIGN_IN_SESSION), static_cast<HRESULT>(lParam));
            return 0;
        case WorkOfflineChangedMessage:
            if (policy) {
                policy->UpdateOfflineMode();
            }
            return 0;
        case BrowserVersionChangedMessage:
            if (policy) {
                policy->UpdateUserAgent();
            }
            return 0;
        case ContentFiltersChangedMessage:
            if (!loading) {
                SetStatus(T(TXT_UPDATING_FILTER_LISTS));
            }
            ApplySettings();
            return 0;
        case DownloadResponseMessage:
            if (FAILED(static_cast<HRESULT>(wParam))) {
                if (downloadAddress == reinterpret_cast<LPCWSTR>(lParam)) {
                    downloadAddress.clear();
                    if (HasLoadedPage()) {
                        keepAddress = false;
                        UpdateSource(true, true);
                    }
                    UpdateNavigation();
                }
                return 0;
            }
            return RecordDownload(reinterpret_cast<LPCWSTR>(lParam));
        case WEB_IMAGE_SAVE_READY:
        case PAGE_SCREENSHOT_READY:
        case PageImageReadyMessage:
        case DownloadPromptMessage:
            RequestSaveDialog(message);
            return 0;
        case ImageDragStartMessage:
            StartImageDrag();
            return 0;
        case WebDialogMessage:
            ShowNextWebDialog();
            return 0;
        case WEB_IMAGE_COPY_READY:
            if (contextMenu) {
                contextMenu->CopyImage();
            }
            return 0;
        case WEB_CONTEXT_MENU_SHOW:
            if (contextMenu) {
                contextMenu->Show();
            }
            return 0;
        case WEB_CONTEXT_MENU_READY:
            if (FAILED(static_cast<HRESULT>(lParam))) {
                FailInitialization(T(TXT_CONFIGURE_THE_CONTEXT_MENU), static_cast<HRESULT>(lParam));
            } else {
                if (!pendingProfileClears.empty()) {
                    Check(BrowserFrame::ClearProfileData(pendingProfileClears, *this), T(TXT_CLEAR_DATA));
                    pendingProfileClears.clear();
                }
                if (navigationQueued || popupRequest) {
                    StartProtection();
                } else {
                    SetStatus(L"");
                    NotifyNavigationFinished();
                }
                FinishInitialization(S_OK);
            }
            return 0;
        case PolicyReadyMessage:
            if (!policy
                    || policy->IsBusy()
                    || wParam != policy->GetRevision()
                    || wParam == handledPolicyRevision) {
                return 0;
            }
            handledPolicyRevision = wParam;
            if (FAILED(static_cast<HRESULT>(lParam))) {
                policyInitialized = false;
                activeNavigation = 0;
                RememberLoadedTab();
                Check(webView->Stop(), T(TXT_STOP_AFTER_A_FILTERING_ERROR));
                FailNavigation(false);
                CompletePopup();
                ReportError(T(TXT_CONFIGURE_NETWORK_PROTECTION), static_cast<HRESULT>(lParam));
                FinishInitialization(static_cast<HRESULT>(lParam));
                return 0;
            }
            if (!policyInitialized) {
                policyInitialized = true;
                connectionStatus->Acknowledge(T(TXT_NETWORK_PROTECTION_IS_BEING_PREPARED), true);
                if (popupRequest) {
                    HRESULT result = popupRequest->put_NewWindow(webView.Get());
                    Check(result, T(TXT_ATTACH_THE_NEW_TAB));
                    CompletePopup();
                    if (SUCCEEDED(result)) {
                        Check(policy->RefreshMainFrame(), T(TXT_ATTACH_THE_NEW_TAB));
                    } else {
                        ResolvePopup(false);
                    }
                } else {
                    NavigateReady();
                }
            } else if (reloadTextMode) {
                reloadTextMode = false;
                SwitchTextMode();
            }
            return 0;
        case BrowserInitializationMessage:
            if (FAILED(static_cast<HRESULT>(lParam))) {
                DestroyWindow(window);
            } else {
                ShowWindow(window, initialShowCommand);
                ResumeWebDialogs();
                if (connectionStatus) {
                    connectionStatus->SetVisible(IsWindowVisible(window) != FALSE);
                }
                UpdateWindow(window);
            }
            return 0;
        case WM_TIMER:
            if (imageDrag.HandleTimeout(wParam)) {
                return 0;
            }
            if (wParam == NativePaintTimer) {
                if (nativePaintPending
                        && IsWindowVisible(window)
                        && !IsIconic(GetAncestor(window, GA_ROOT))) {
                    FinishNativePaint(false);
                }
            } else if (wParam == DownloadHeaderTimer && downloads) {
                downloads->CheckPendingHeaders();
            } else if (wParam == NavigationTimer) {
                KillTimer(window, NavigationTimer);
                if (loading && activeNavigation && webView) {
                    activeNavigation = 0;
                    Check(webView->Stop(), T(TXT_STOP_LOADING_THE_PAGE));
                    FailNavigation(true, T(TXT_THE_REQUEST_TIMED_OUT));
                }
            } else if (wParam == TextPageTimer) {
                if (textPhase == TextPhase::Loading) {
                    CaptureTextPage();
                } else if (textPhase != TextPhase::None) {
                    activeNavigation = 0;
                    Check(webView->Stop(), T(TXT_STOP_LOADING_THE_PAGE));
                    CompleteTextPage(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
                }
            } else if (connectionStatus) {
                connectionStatus->HandleTimer(static_cast<UINT_PTR>(wParam));
            }
            return 0;
        case NativeDocumentMessage:
            if (loading
                    && policy
                    && policy->CurrentGopher().get() == reinterpret_cast<GopherClient*>(wParam)) {
                UpdatePageBackground();
                CoverNativeDocument();
            }
            return 0;
        case GopherContentMessage:
            if (loading && webView && policy) {
                std::shared_ptr<GopherClient> gopher = policy->CurrentGopher();
                if (gopher) {
                    gopher->Deliver(webView.Get(), false);
                    if (gopher->HasDocument() && gopher->PageResult() != E_PENDING) {
                        FinishNavigation(gopher->PageResult(), true, COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN);
                    }
                }
            }
            return 0;
        case GopherProgressMessage:
            UpdateGopherProgress();
            return 0;
        case CONNECTION_LOOKUP_READY:
            if (connectionStatus) {
                connectionStatus->CompleteLookup(static_cast<UINT_PTR>(wParam));
            }
            return 0;
        case WM_SIZE:
            Layout();
            UpdateContentVisibility();
            return 0;
        case WM_MOVE:
            if (controller) {
                Check(controller->NotifyParentWindowPositionChanged(), T(TXT_MOVE_THE_WEB_VIEW));
            }
            return 0;
        case WM_DPICHANGED:
            UpdateMetrics();
            SetWindowPos(window, nullptr, reinterpret_cast<RECT*>(lParam)->left,
                reinterpret_cast<RECT*>(lParam)->top,
                reinterpret_cast<RECT*>(lParam)->right - reinterpret_cast<RECT*>(lParam)->left,
                reinterpret_cast<RECT*>(lParam)->bottom - reinterpret_cast<RECT*>(lParam)->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            UpdateMetrics();
            return 0;
        case WM_SETFOCUS:
            if (address && !fullScreen && (navigationTarget.empty() || IsBlankPage(navigationTarget))) {
                SetFocus(address);
            } else if (controller) {
                Check(controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC),
                    T(TXT_MOVE_FOCUS_TO_THE_PAGE));
            }
            return 0;
        case WM_DRAWITEM:
            if (DrawNativeCover(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam))) {
                return TRUE;
            }
            break;
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT:
            PaintBackground();
            return 0;
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            CloseBrowser();
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

/// Executes a command for the active browser page.
void BrowserForm::Execute(UINT command) {
    HWND root = GetAncestor(window, GA_ROOT);
    if (fullScreen && root != window && (command == ID_NAV_ADDRESS || command == ID_SEARCH_FOCUS)) {
        PostMessageW(root, WM_COMMAND, command, 0);
        return;
    }
    if (root != window
        && (command == ID_FILE_NEW
            || command == ID_FILE_EXIT
            || command == ID_TAB_NEW
            || command == ID_TAB_CLOSE
            || command == ID_TAB_REOPEN
            || command == ID_TAB_NEXT
            || command == ID_TAB_PREVIOUS
            || command == ID_HELP_ABOUT
            || command == ID_HELP_CONTENTS
            || command == ID_TOOLS_PREFERENCES
            || command == ID_BOOKMARK_ADD
            || command == ID_BOOKMARK_ADD_ALL
            || command == ID_BOOKMARK_MANAGE
            || command == ID_HISTORY_SHOW_ALL
            || command == ID_CLEAR_DATA
            || command == ID_BOOKMARK_REMOVE
            || command == ID_TOOLS_NETWORKLOG
            || command == ID_VIEW_FULLSCREEN
            || command == ID_VIEW_EXITFULLSCREEN)) {
        PostMessageW(root, WM_COMMAND, command, 0);
        return;
    }
    switch (command) {
        case ID_FILE_NEW:
            OpenWindow(InitialPage);
            break;
        case ID_FILE_OPEN:
            OpenFile();
            break;
        case SaveFtpTargetCommand:
            if (downloads && !ftpSaveTarget.empty()) {
                Check(downloads->QueueGopher(ftpSaveTarget), T(TXT_SAVE_TARGET_AS));
                ftpSaveTarget.clear();
            }
            break;
        case ID_FILE_SAVEAS:
            SavePage();
            break;
        case ID_FILE_SEND_LINK:
            if (HasLoadedPage()) {
                SendPageLink(root, pageTitle, navigationTarget);
            }
            break;
        case ID_FILE_EXIT:
            PostMessageW(window, WM_CLOSE, 0, 0);
            break;
        case ID_EDIT_UNDO:
        case ID_EDIT_REDO:
        case ID_EDIT_CUT:
        case ID_EDIT_COPY:
        case ID_EDIT_PASTE:
        case ID_EDIT_DELETE:
        case ID_EDIT_SELECTALL:
            ExecuteEdit(command);
            break;
        case ID_EDIT_FIND:
        case ID_EDIT_FIND_NEXT:
        case ID_EDIT_FIND_PREVIOUS:
            if (root != window) {
                SendMessageW(root, WM_COMMAND, command, 0);
            }
            break;
        case ID_VIEW_MUTE:
            SetMuted(!muted);
            break;
        case ID_VIEW_SOURCE:
            if (HasLoadedPage() && CanViewSource(navigationTarget)) {
                ViewSource();
            }
            break;
        case ID_TOOLS_DEVTOOLS:
            if (CanOpenDevTools()) {
                Check(webView->OpenDevToolsWindow(), T(TXT_OPEN_DEVTOOLS));
            }
            break;
        case ID_TOOLS_PAGE_INFO:
            if (HasLoadedPage()) {
                ComPtr<PageInfoForm> info = Microsoft::WRL::Make<PageInfoForm>();
                if (info) {
                    ShowPageInfo(*info.Get());
                }
            }
            break;
        case ID_TOOLS_DOWNLOADS:
            GetDownloadsForm().Show(GetAncestor(window, GA_ROOT), instance);
            break;
        case ID_NAV_ADDRESS:
            FocusInput(address);
            break;
        case ID_SEARCH_FOCUS:
            FocusInput(search);
            break;
        case ID_NAV_SEARCH:
            Search();
            break;
        case ID_NAV_GO:
            NavigateAddress();
            break;
        case ID_NAV_HOME:
            Navigate(GetBrowserSettings().homePage);
            break;
        case ID_NAV_UP:
            if (!parentTarget.empty()) {
                if (GetKeyState(VK_CONTROL) < 0) {
                    Check(BrowserFrame::OpenTab(GetAncestor(window, GA_ROOT), parentTarget,
                        GetKeyState(VK_SHIFT) < 0, &container) ? S_OK : E_FAIL,
                        T(TXT_OPEN_THE_PARENT_ADDRESS_IN_A_NEW_TAB));
                } else {
                    Navigate(parentTarget);
                }
            }
            break;
        case ID_NAV_BACK:
            RequestHistory(-1);
            break;
        case ID_NAV_FORWARD:
            RequestHistory(1);
            break;
        case ID_FILE_PRINT:
            Print();
            break;
        case ID_NAV_HARDRELOAD:
        case ID_NAV_RELOAD:
            if (!downloadAddress.empty()) {
                Navigate(downloadAddress, true, true);
            } else if (HasPageTarget()) {
                formSuggestions.Hide(true);
                ResetTextPage();
                bool native = policy && IsNativeAddress(policy->GetPage());
                if (native || IsWorkingOffline() || policy && !policy->IsReady()) {
                    Navigate(navigationTarget, native);
                } else if (command == ID_NAV_HARDRELOAD) {
                    Check(webView->CallDevToolsProtocolMethod(L"Page.reload", L"{\"ignoreCache\":true}",
                        nullptr), T(TXT_RELOAD_WITHOUT_USING_THE_CACHE));
                } else {
                    Check(webView->Reload(), T(TXT_RELOAD_THE_PAGE));
                }
            }
            break;
        case ID_NAV_STOP:
            CancelAuthentication();
            reloadTextMode = false;
            if (textPhase != TextPhase::None) {
                ResetTextPage();
                activeNavigation = 0;
                FinishNavigation(S_OK, false, COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED);
            }
            if (policy) {
                std::shared_ptr<GopherClient> gopher = policy->CurrentGopher();
                policy->StopGopher();
                if (loading && gopher && gopher->HasDocument()) {
                    FinishNavigation(S_OK, false, COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED);
                }
            }
            if (webView) {
                Check(webView->Stop(), T(TXT_STOP_LOADING_THE_PAGE));
            }
            break;
        case ID_TOOLS_SCREENSHOT:
        case ID_TOOLS_FULL_SCREENSHOT:
        case ID_TOOLS_WINDOW_SCREENSHOT:
            CaptureScreenshot(command);
            break;
        case ID_VIEW_ZOOMIN:
        case ID_VIEW_ZOOMOUT:
        case ID_VIEW_ZOOMRESET:
            if (controller) {
                double zoom = ZoomFactor();
                if (command == ID_VIEW_ZOOMRESET) {
                    zoom = 1.0;
                } else {
                    zoom *= command == ID_VIEW_ZOOMIN ? 1.1 : 1.0 / 1.1;
                }
                SetZoomFactor(zoom);
            }
            break;
    }
}

/// Supplies the original transport for documents rendered from native protocol responses.
void BrowserForm::ShowPageInfo(PageInfoForm& info) const {
    HWND owner = GetAncestor(window, GA_ROOT);
    std::shared_ptr<GopherClient> client;
    if (IsNativeAddress(navigationTarget) && policy) {
        client = policy->CurrentGopher();
    }
    if (client) {
        info.Show(owner, instance, webView.Get(), navigationTarget, GetTitle(), connectionStatus.Get(),
            client->Transport(), client->Endpoint());
    } else {
        info.Show(owner, instance, webView.Get(), navigationTarget, GetTitle(), connectionStatus.Get());
    }
}

/// Routes the page to the native download queue or the WebView save dialog.
void BrowserForm::SavePage() {
    if (!HasLoadedPage() || !downloads) {
        return;
    }
    std::shared_ptr<GopherClient> client = policy->CurrentGopher();
    if (IsGopherAddress(navigationTarget) || client && client->IsFtpFile()) {
        Check(downloads->QueueGopher(navigationTarget), T(TXT_SAVE_THE_PAGE));
    } else {
        Check(downloads->ShowPageSave(this, imageDrag.GetDocument()), T(TXT_SAVE_THE_PAGE));
    }
}

/// Uses the received response for native protocols and Chromium's source view for web pages.
void BrowserForm::ViewSource() {
    ComPtr<BrowserForm> source;
    std::wstring target = ViewSourcePrefix + navigationTarget;
    if (IsNativeAddress(navigationTarget)) {
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        NativePageResponse snapshot;
        if (client) {
            snapshot = client->PageSource();
        } else {
            snapshot = GopherClient::CachedPage(target, container.id);
        }
        if (snapshot.mime.empty()) {
            Check(HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED), T(TXT_MENU_VIEW_SOURCE));
            return;
        }
        source = Microsoft::WRL::Make<BrowserForm>(container);
        if (!source) {
            Check(E_OUTOFMEMORY, T(TXT_MENU_VIEW_SOURCE));
            return;
        }
        source->pendingNativePage = std::move(snapshot);
    }
    HWND root = GetAncestor(window, GA_ROOT);
    if (!BrowserFrame::OpenTab(root, target, true, &container, L"", source.Get())) {
        Check(E_FAIL, T(TXT_MENU_VIEW_SOURCE));
    }
}

/// Starts navigation to an address in the current tab.
void BrowserForm::Navigate(const std::wstring& input, bool reload, bool fromAddress) {
    std::wstring target = BuildNavigationTarget(input);
    if (target.empty()) {
        SetStatus(T(TXT_INVALID_ADDRESS), true);
        return;
    }
    RememberLoadedTab();
    pageHistory.NewNavigation();
    reloadNative = reload && !IsWorkingOffline();
    QueueNavigation(target, -1, fromAddress);
    if (fromAddress && IsWindowVisible(window) && GetActiveWindow() == GetAncestor(window, GA_ROOT)) {
        SetFocus(window);
    }
}

/// Keeps the committed page and both history branches before WebView changes them.
void BrowserForm::RememberLoadedTab() {
    if (!contentReady || loading || navigationQueued || navigationFailed) {
        return;
    }
    downloadAddress.clear();
    lastLoadedTab = GetSessionState();
    previousNavigation = activeNavigation;
    previousNavigationSite = policy->GetSite();
    if (IsBlankPage(lastLoadedTab.address) && lastLoadedTab.history.size() == 1) {
        previousNavigation = 0;
        lastLoadedTab = BrowserTabState{};
    }
}

/// Falls back to the preceding saved page if the selected page is unavailable at startup.
void BrowserForm::RestorePreviousPage() {
    restorePrevious = false;
    for (int index = lastLoadedTab.historyIndex - 1; index >= 0; --index) {
        std::wstring target = BuildNavigationTarget(lastLoadedTab.history[static_cast<size_t>(index)]);
        if (target.empty()
                || target == lastLoadedTab.address
                || IsBlankPage(target)
                || IsInternalBrowserPage(target)) {
            continue;
        }
        lastLoadedTab.historyIndex = index;
        lastLoadedTab.history[static_cast<size_t>(index)] = target;
        lastLoadedTab.address = target;
        lastLoadedTab.title.clear();
        lastLoadedTab.favicon.clear();
        pageHistory.Restore(lastLoadedTab.history, index, target);
        discardHistory = historyPending;
        QueueNavigation(target, -1);
        restoringTab = true;
        return;
    }
}

/// Selects a history entry after preserving the current page.
void BrowserForm::NavigateHistory(int direction) {
    std::wstring target;
    int identifier = -1;
    RememberLoadedTab();
    if (!pageHistory.Select(direction, target, identifier)) {
        return;
    }
    if (IsNativeAddress(target) || IsNativeSource(target)) {
        target = BuildNavigationTarget(target);
        if (target.empty()) {
            pageHistory.NewNavigation();
            return;
        }
        pageHistory.Redirect(target);
        identifier = -1;
    }
    reloadNative = false;
    QueueNavigation(target, identifier);
}

/// Sends a navigation to WebView once filtering is ready for the tab.
void BrowserForm::NavigateReady() {
    if (webView && historyEntry >= 0) {
        std::wstring arguments = L"{\"entryId\":" + std::to_wstring(historyEntry) + L"}";
        HRESULT result = webView->CallDevToolsProtocolMethod(L"Page.navigateToHistoryEntry",
            arguments.c_str(), nullptr);
        Check(result, T(TXT_NAVIGATE_THROUGH_HISTORY));
    } else if (webView) {
        if (IsInternalBrowserPage(initialTarget)) {
            FailNavigation();
            return;
        }
        std::wstring target = GopherClient::RequestAddress(initialTarget);
        HRESULT result = webView->Navigate(target.c_str());
        if (FAILED(result)) {
            std::wstring detail = NavigationResultDescription(result);
            FailNavigation(true, detail.c_str());
        }
        if (SUCCEEDED(result)
                && IsWindowVisible(window)
                && GetActiveWindow() == GetAncestor(window, GA_ROOT)
                && GetFocus() == window) {
            Check(controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC),
                T(TXT_MOVE_FOCUS_TO_THE_PAGE));
        }
    }
}

/// Stores a navigation request for delivery when the browser is ready.
void BrowserForm::QueueNavigation(const std::wstring& target, int entry, bool fromAddress) {
    RevealNativeDocument();
    KillTimer(window, NavigationTimer);
    ResetTextPage();
    CancelAuthentication();
    restoringTab = false;
    restorePrevious = false;
    downloadAddress.clear();
    addressEdited = false;
    keepAddress = fromAddress;
    if (fromAddress) {
        typedAddress = target;
    } else {
        typedAddress.clear();
    }
    pendingNativePage = NativePageResponse{};
    initialTarget = target;
    navigationTarget = target;
    restoredTitle = false;
    std::erase_if(webDialogs, IsNavigationError);
    reloadTextMode = false;
    navigationQueued = !IsBlankPage(target) || policyInitialized;
    historyEntry = entry;
    historyDirection = 0;
    activeNavigation = 0;
    loading = false;
    if (policy) {
        policy->StopGopher();
    }
    SendMessageW(address, EM_SETMODIFY, FALSE, 0);
    if (webView) {
        Check(webView->Stop(), T(TXT_CANCEL_THE_PREVIOUS_NAVIGATION));
    }
    UpdateSource(false, true);
    UpdateCaption();
    UpdateNavigation();
    if (policy && policy->GetRevision()) {
        policy->SetPage(target, true);
        if (!reloadNative && (IsNativeAddress(target) || IsNativeSource(target))) {
            pendingNativePage = GopherClient::CachedPage(target, container.id);
        }
        if (!pendingNativePage.mime.empty() && policyInitialized && policy->IsReady()) {
            NavigateReady();
        } else {
            policyInitialized = false;
            policy->Apply();
        }
    } else if (!initializationStarted) {
        Start();
    } else if (initializationResult == S_OK && !IsBlankPage(target)) {
        StartProtection();
    }
}

/// Resolves and opens the text entered in the address field.
void BrowserForm::NavigateAddress() {
    Navigate(GetControlText(address), false, true);
}

/// Queues the address or search entry chosen from the history dropdown.
void BrowserForm::QueueHistorySelection(HWND combo) {
    LRESULT index = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (index == CB_ERR) {
        return;
    }
    LRESULT length = SendMessageW(combo, CB_GETLBTEXTLEN, index, 0);
    if (length == CB_ERR) {
        return;
    }
    std::wstring& input = combo == addressCombo ? selectedAddressHistory : selectedSearchHistory;
    input.resize(static_cast<size_t>(length) + 1);
    if (SendMessageW(combo, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(input.data())) == CB_ERR) {
        input.clear();
        return;
    }
    input.resize(static_cast<size_t>(length));
    bool forceNavigation = GetKeyState(VK_RETURN) < 0;
    if (!PostMessageW(window, BROWSER_HISTORY_SELECTION, reinterpret_cast<WPARAM>(combo), forceNavigation)) {
        DWORD error = GetLastError();
        input.clear();
        ReportError(T(TXT_CONFIRM_A_HISTORY_ENTRY), HRESULT_FROM_WIN32(error));
    }
}

/// Opens the queued history entry once its selection has been confirmed.
void BrowserForm::CommitHistorySelection(HWND combo, bool forceNavigation) {
    std::wstring& pending = combo == addressCombo ? selectedAddressHistory : selectedSearchHistory;
    std::wstring input = pending;
    pending.clear();
    if (input.empty()) {
        return;
    }
    if (combo == addressCombo) {
        if (forceNavigation || BuildNavigationTarget(input) != navigationTarget) {
            SetWindowTextW(addressCombo, input.c_str());
            NavigateAddress();
        } else if (IsWindowVisible(window) && GetActiveWindow() == GetAncestor(window, GA_ROOT)) {
            SetFocus(window);
        }
    } else {
        SetWindowTextW(searchCombo, input.c_str());
        Search();
    }
}

/// Associates a submitted query with the tab that displays the results.
void BrowserForm::SetConfirmedSearch(const std::wstring& query) {
    confirmedSearch = query;
    if (searchCombo) {
        SetWindowTextW(searchCombo, confirmedSearch.c_str());
    }
}

/// Opens a search for the current text and remembers the query.
void BrowserForm::Search() {
    int length = GetWindowTextLengthW(search);
    std::wstring input(length + 1, L'\0');
    GetWindowTextW(search, input.data(), length + 1);
    input.resize(length);
    std::wstring target = BuildSearchTarget(input, GetBrowserSettings().searchEngine);
    if (!target.empty()) {
        RememberBrowserHistory(container.searchHistory, input);
        searchSuggestions.SetHistory(container.searchHistory);
        PopulateBrowserHistory(searchCombo, container.searchHistory);
        bool opened = BrowserFrame::OpenTab(GetAncestor(window, GA_ROOT), target, true, &container, input);
        if (opened) {
            confirmedSearch = input;
        }
        Check(opened ? S_OK : E_FAIL, T(TXT_SEARCH_IN_A_NEW_TAB));
    }
}

/// Recovers the system caret only for the focused address or search edit.
void BrowserForm::RestoreInputCaret() const {
    HWND edit = GetFocus();
    if (!edit || edit != address && edit != search) {
        return;
    }
    GUITHREADINFO state = { sizeof(state) };
    if (!GetGUIThreadInfo(GetCurrentThreadId(), &state)
            || state.hwndFocus != edit
            || state.flags & (GUI_INMENUMODE | GUI_INMOVESIZE)
            || state.hwndCaret == edit && state.flags & GUI_CARETBLINKING
            || !IsWindowVisible(edit)
            || SendMessageW(GetParent(edit), CB_GETDROPPEDSTATE, 0, 0)) {
        return;
    }
    if (state.hwndCaret == edit) {
        ShowCaret(edit);
        return;
    }
    TEXTMETRICW metrics = {};
    UINT width = 0;
    SystemParametersInfoW(SPI_GETCARETWIDTH, 0, &width, 0);
    if (ReadControlMetrics(edit, &metrics) && CreateCaret(edit, nullptr, width, metrics.tmHeight)) {
        SendMessageW(edit, EM_SCROLLCARET, 0, 0);
        ShowCaret(edit);
    }
}

/// Focuses the specified input and selects its text for editing.
void BrowserForm::FocusInput(HWND input) {
    SetFocus(input);
    if (input == address) {
        addressFocused = true;
        SendMessageW(input, EM_SETMODIFY, TRUE, 0);
    }
    SendMessageW(input, EM_SETSEL, 0, -1);
}

/// Prompts for a local file and opens it in the browser.
void BrowserForm::OpenFile() {
    ComPtr<IFileOpenDialog> dialog;
    HRESULT result = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (SUCCEEDED(result)) {
        const COMDLG_FILTERSPEC types[] = {
            { T(TXT_WEB_PAGES_HTM_HTML), L"*.htm;*.html;*.xhtml;*.mht;*.mhtml" },
            { T(TXT_ALL_FILES), L"*.*" }
        };
        result = dialog->SetFileTypes(ARRAYSIZE(types), types);
    }
    if (SUCCEEDED(result)) {
        result = dialog->Show(GetAncestor(window, GA_ROOT));
    }
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return;
    }
    ComPtr<IShellItem> item;
    if (SUCCEEDED(result)) {
        result = dialog->GetResult(&item);
    }
    PWSTR url = nullptr;
    if (SUCCEEDED(result)) {
        result = item->GetDisplayName(SIGDN_FILESYSPATH, &url);
    }
    if (SUCCEEDED(result)) {
        std::wstring target = BuildFileTarget(url);
        HWND root = GetAncestor(window, GA_ROOT);
        if (target.empty()) {
            result = E_INVALIDARG;
        } else if (root == window) {
            Navigate(target);
        } else if (!BrowserFrame::OpenTab(root, target, true, &container)) {
            result = E_FAIL;
        }
    }
    CoTaskMemFree(url);
    Check(result, T(TXT_OPEN_A_FILE));
}

/// Reports whether the current navigation has reached its final state.
bool BrowserForm::HasFinishedNavigation() const {
    return firstNavigationFinished;
}

/// Returns the browser page's native window handle.
HWND BrowserForm::GetWindow() const {
    return window;
}

/// Returns the address associated with the current browser page.
std::wstring BrowserForm::GetAddress() const {
    return navigationTarget;
}

/// Returns the type of the loaded document when a bookmark is created after navigation.
PageContent BrowserForm::GetPageContent() const {
    return pageContent;
}

/// Returns the feeds advertised by the current document.
const std::vector<PageFeed>& BrowserForm::GetFeeds() const {
    return feeds;
}

/// Returns the host used by the page's active network policy.
std::wstring BrowserForm::GetNetworkPageHost() const {
    if (policy) {
        return policy->GetPageHost();
    }
    return L"";
}

/// Returns the current page title for display by the frame.
std::wstring BrowserForm::GetTitle() const {
    if (nativeBlankBackground) {
        return T(TXT_NEW_TAB_TITLE);
    }
    bool pending = !restoredTitle && (navigationQueued || loading);
    if (pending || navigationFailed || pageTitle.empty()) {
        NativeAddress target;
        if (IsNativeAddress(navigationTarget) && NativeText::ParseAddress(navigationTarget, target)) {
            return NativeText::PageTitle(target);
        }
        if (!contentReady
                || nativeCover
                || navigationFailed
                || pageTitle.empty()
                || IsNativeSource(navigationTarget)) {
            if (navigationTarget.empty() || IsBlankPage(navigationTarget)) {
                return T(TXT_NEW_TAB_TITLE);
            }
            if (IsWebAddress() && navigationTarget.find(L'@') != navigationTarget.npos) {
                return GetNavigationHost(navigationTarget);
            }
            return navigationTarget;
        }
    }
    return pageTitle;
}

/// Updates localized labels, tooltips and status messages.
void BrowserForm::RefreshLanguage() {
    UpdateCaption();
    if (connectionStatus) {
        connectionStatus->RefreshLanguage();
    }
    RefreshPageStatus();
    UpdateNavigation();
}

/// Returns the WebView associated with the tab.
ICoreWebView2* BrowserForm::GetWebView() const {
    return webView.Get();
}

/// Identifies the current document so that search results cannot cross navigations.
UINT64 BrowserForm::GetNavigationId() const {
    return activeNavigation;
}

/// Limits full-tree search to a loaded NNTP group list.
std::shared_ptr<const std::vector<NewsGroup>> BrowserForm::GetNewsGroups() const {
    if (!navigationTarget.starts_with(NntpPrefix)) {
        return nullptr;
    }
    std::shared_ptr<GopherClient> client = policy->CurrentGopher();
    if (!client) {
        return nullptr;
    }
    return client->NewsGroups();
}

/// Returns the style choices for the currently displayed document.
PageStyles* BrowserForm::GetPageStyles() const {
    return pageStyles.Get();
}

/// Returns the tab's connection status once its WebView is initialized.
ConnectionStatus* BrowserForm::GetConnectionStatus() const {
    return connectionStatus.Get();
}

/// Returns the initialized WebView environment for reuse by another tab.
ICoreWebView2Environment* BrowserForm::GetEnvironment() const {
    return environment.Get();
}

/// Checks whether the tab has a WebView and a nonblank navigation target.
bool BrowserForm::HasPageTarget() const {
    return webView && !navigationTarget.empty() && !IsBlankPage(navigationTarget);
}

/// Excludes native protocol documents and their source views from the web developer tools.
bool BrowserForm::CanOpenDevTools() const {
    return HasPageTarget() && !IsNativeAddress(navigationTarget) && !IsNativeSource(navigationTarget);
}

/// Opens the profile on demand when no tab has created a WebView yet.
bool BrowserForm::RequestProfileClear(const std::vector<UINT>& controls, bool temporary) {
    if (webView) {
        return false;
    }
    clearingOnly = temporary;
    pendingProfileClears.insert(pendingProfileClears.end(), controls.begin(), controls.end());
    return Start();
}

/// Captures the current tab and navigation history for session restoration.
BrowserTabState BrowserForm::GetSessionState() const {
    BrowserTabState state;
    if (navigationFailed || (navigationQueued || loading) && !lastLoadedTab.address.empty()) {
        state = lastLoadedTab;
        state.containerId = container.id;
        state.muted = muted;
        return state;
    }
    state.containerId = container.id;
    state.muted = muted;
    if (!downloadAddress.empty()
        && (!GopherClient::IsScpDirectory(downloadAddress)
            || GetDownloadsForm().HasCompleted(downloadAddress, container.id))) {
        state.address = downloadAddress;
        state.download = true;
        pageHistory.Snapshot(state.address, state.history, state.historyIndex);
        return state;
    }
    state.address = navigationTarget.empty() ? InitialPage : navigationTarget;
    state.title = GetTitle();
    pageHistory.Snapshot(state.address, state.history, state.historyIndex);
    if (favicon && pageIconAvailable && state.address != InitialPage) {
        state.favicon = favicon->SaveImage();
    }
    return state;
}

/// Saves committed navigation and search data without retaining the window or WebView.
void BrowserForm::SaveClosedTab(ClosedTab& tab) const {
    tab.state = GetSessionState();
    tab.search = confirmedSearch;
    tab.positions = pageHistory.SavedPositions();
}

/// Loads tab metadata and history from the saved session state.
void BrowserForm::RestoreSessionState(const BrowserTabState& state, const ClosedTab* closed) {
    muted = state.muted;
    restoringTab = !state.history.empty();
    if (closed) {
        pageHistory.Restore(state.history, state.historyIndex, state.address, closed->positions);
        confirmedSearch = closed->search;
    } else {
        pageHistory.Restore(state.history, state.historyIndex, state.address);
    }
    restorePrevious = pageHistory.CanGo(-1);
    if (restoringTab) {
        lastLoadedTab = state;
        pageHistory.Snapshot(state.address, lastLoadedTab.history, lastLoadedTab.historyIndex);
    }
    UpdateNavigation();
    if (state.address == InitialPage || state.address.empty()) {
        return;
    }
    if (!state.title.empty()) {
        pageTitle = state.title;
        restoredTitle = true;
    }
    if (favicon && !state.favicon.empty()) {
        favicon->RestoreImage(state.favicon);
        pageIconAvailable = true;
    }
}

/// Requests the current navigation history after the reset and reports any failure.
HRESULT BrowserForm::HistoryResetCallback::operator()(HRESULT result, LPCWSTR) const {
    if (!page->closing) {
        if (FAILED(result)) {
            BrowserFrame::BrowsingDataChanged();
            page->ReportError(T(TXT_CLEAR_DATA), result);
        }
        page->RequestHistory(0);
    }
    return S_OK;
}

/// Clears the selected category of browsing data for the tab.
void BrowserForm::ClearHistory(UINT control) {
    if (control == IDC_CLEAR_FORM_AUTOFILL) {
        formSuggestions.Hide();
        return;
    }
    if (control == IDC_CLEAR_ADDRESS_HISTORY) {
        selectedAddressHistory.clear();
        typedAddress.clear();
        addressSuggestions.SetHistory(container.addressHistory);
        PopulateBrowserHistory(addressCombo, container.addressHistory);
        return;
    }
    if (control == IDC_CLEAR_SEARCH_HISTORY) {
        selectedSearchHistory.clear();
        searchSuggestions.SetHistory(container.searchHistory);
        SetConfirmedSearch(L"");
        PopulateBrowserHistory(searchCombo, container.searchHistory);
        return;
    }
    if (control != IDC_CLEAR_BROWSING_HISTORY) {
        return;
    }
    historyEntry = -1;
    historyDirection = 0;
    discardHistory = historyPending;
    pageHistory = PageHistory();
    lastLoadedTab = BrowserTabState{};
    restorePrevious = false;
    UpdateNavigation();
    if (webView && firstNavigationFinished) {
        HistoryResetCallback reset;
        reset.page = this;
        ComPtr<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> callback =
            Microsoft::WRL::Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>(reset);
        HRESULT result;
        if (callback) {
            result = webView->CallDevToolsProtocolMethod(L"Page.resetNavigationHistory", L"{}",
                callback.Get());
        } else {
            result = E_OUTOFMEMORY;
        }
        if (FAILED(result)) {
            reset(result, nullptr);
        }
    }
}

/// Marks the document ready and updates favicon and popup eligibility.
void BrowserForm::SetContentReady(bool ready) {
    contentReady = ready;
    PWSTR source = nullptr;
    HRESULT result = ready ? webView->get_Source(&source) : S_FALSE;
    bool hasPage = SUCCEEDED(result) && source && *source && !IsBlankPage(source);
    CoTaskMemFree(source);
    if (hasPage != pageIconAvailable) {
        pageIconAvailable = hasPage;
        if (favicon) {
            favicon->Notify();
        }
    }
    if (hasPage) {
        ResolvePopup(true);
    }
}

/// Shows or hides the WebView according to the tab and initialization state.
void BrowserForm::UpdateContentVisibility() {
    if (!controller || closing) {
        return;
    }
    BOOL desired = IsWindowVisible(window)
        && !IsIconic(GetAncestor(window, GA_ROOT))
        && contentReady
        && !navigationFailed;
    BOOL current = FALSE;
    HRESULT result = controller->get_IsVisible(&current);
    if (SUCCEEDED(result) && current != desired) {
        result = controller->put_IsVisible(desired);
        if (nativeCover && SUCCEEDED(result)) {
            if (desired) {
                CoverNativeDocument();
                if (nativePaintPending) {
                    WaitForNativePaint();
                }
            } else {
                KillTimer(window, NativePaintTimer);
            }
        }
    }
    Check(result, T(TXT_UPDATE_WEB_VIEW_VISIBILITY));
}

/// Changes whether the browser page is visible in the frame.
void BrowserForm::SetVisible(bool visible) {
    if (visible && !toolbar && !CreateControls()) {
        ReportError(T(TXT_CREATE_THE_MAIN_WINDOW), E_FAIL);
        PostMessageW(GetAncestor(window, GA_ROOT), BrowserInitializationMessage,
            reinterpret_cast<WPARAM>(window), E_FAIL);
        return;
    }
    if (!visible) {
        formSuggestions.Hide();
    }
    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    bool shown = (style & WS_VISIBLE) != 0;
    if (visible && !shown && style & WS_CHILD) {
        UINT flags = SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
        if (!SetWindowPos(window, HWND_TOP, 0, 0, 0, 0, flags)) {
            OutputDebugStringW(PRODUCT_NAME L": showing the selected tab window failed.\n");
        }
    } else if (shown != visible) {
        ShowWindow(window, visible ? SW_SHOWNA : SW_HIDE);
    }
    if (connectionStatus) {
        connectionStatus->SetVisible(visible);
    } else if (visible && IsBlankPage(initialTarget)) {
        SetStatus(L"");
    }
    UpdateContentVisibility();
    if (visible) {
        RefreshPageStatus();
        UpdateNavigation();
        RedrawNavigation();
        ResumeWebDialogs();
    }
}

/// Refreshes the status information for the selected browser page.
void BrowserForm::RefreshPageStatus() const {
    if (GetParent(status) == window || GetWindowLongPtrW(window, GWL_STYLE) & WS_VISIBLE) {
        unsigned int features = pageFeatures;
        if (pageStyles && pageStyles->HasAlternatives()) {
            features |= AlternateStyles;
        }
        SetStatusPageFeatures(status, features);
        SetStatusMuted(status, muted);
        SetStatusZoom(status, ZoomFactor());
    }
}

/// Returns the current document's effective zoom.
double BrowserForm::ZoomFactor() const {
    return pageZoom.Factor();
}

/// Applies an updated domain preference without reloading the document.
void BrowserForm::RefreshZoom() {
    if (!controller) {
        return;
    }
    double previous = ZoomFactor();
    Check(pageZoom.Refresh(controller.Get()), T(TXT_CHANGE_ZOOM));
    if (previous != ZoomFactor()) {
        UpdateNativeIconScale();
        RefreshPageStatus();
    }
}

/// Applies and remembers a zoom requested through the menu, keyboard or WebView.
void BrowserForm::SetZoomFactor(double factor) {
    Check(pageZoom.Change(controller.Get(), GetAncestor(window, GA_ROOT), factor), T(TXT_CHANGE_ZOOM));
    UpdateNativeIconScale();
    RefreshPageStatus();
}

/// Keeps native listing icons at 16 physical pixels when the page zoom or display scale changes.
void BrowserForm::UpdateNativeIconScale() {
    if (webView && contentReady && IsNativeAddress(navigationTarget)) {
        Check(webView->ExecuteScript(GopherMenuScale, nullptr), T(TXT_CHANGE_ZOOM));
    }
}

/// Distinguishes WebView zoom resets during navigation from subsequent user changes.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2Controller* sender, IUnknown*) {
    if (!closing && sender == controller.Get()) {
        if (zoomNavigation && zoomNavigation == activeNavigation) {
            zoomNavigation = 0;
            Check(sender->put_ZoomFactor(ZoomFactor()), T(TXT_CHANGE_ZOOM));
            return S_OK;
        }
        double factor = 1.0;
        HRESULT result = sender->get_ZoomFactor(&factor);
        Check(result, T(TXT_CHANGE_ZOOM));
        if (SUCCEEDED(result) && factor != ZoomFactor()) {
            SetZoomFactor(factor);
        }
    }
    return S_OK;
}

/// Opens the requested destination in a new browser frame.
void BrowserForm::OpenWindow(const std::wstring& target) {
    if (!BrowserFrame::CreateNew(instance, target, SW_SHOWNORMAL)) {
        ReportError(T(TXT_CREATE_A_NEW_WINDOW), E_OUTOFMEMORY);
    }
}

/// Selects the background color for the current address and display mode.
COLORREF BrowserForm::PageBackground() const {
    if (IsBlankPage(navigationTarget)) {
        return blankBackground;
    }
    if (nativeBlankBackground
            || IsNativeAddress(navigationTarget)
            || IsNativeSource(navigationTarget)
            || textMode && IsWebAddress()) {
        return GetSysColor(COLOR_BTNFACE);
    }
    return RGB(255, 255, 255);
}

/// Synchronizes the WebView background and the exposed page area with the selected color.
void BrowserForm::UpdatePageBackground() {
    COLORREF color = PageBackground();
    if (!controller) {
        InvalidateViewport();
        return;
    }
    if (color == webViewBackground) {
        return;
    }
    ComPtr<ICoreWebView2Controller2> view;
    HRESULT result = controller.As(&view);
    if (SUCCEEDED(result)) {
        COREWEBVIEW2_COLOR background = { 255, GetRValue(color), GetGValue(color), GetBValue(color) };
        result = view->put_DefaultBackgroundColor(background);
    }
    if (SUCCEEDED(result)) {
        webViewBackground = color;
    } else {
        LogNetworkDiagnostic(L"Could not update WebView background. HRESULT " + std::to_wstring(result));
    }
    InvalidateViewport();
}

/// Keep the controller rendering while its previous surface is covered by the page background.
void BrowserForm::CoverNativeDocument() {
    RECT bounds = {};
    if (!controller || FAILED(controller->get_Bounds(&bounds))) {
        return;
    }
    if (!nativeCover) {
        DWORD style = WS_CHILD | WS_CLIPSIBLINGS | SS_OWNERDRAW | SS_NOTIFY;
        nativeCover = CreateWindowExW(0, WC_STATICW, L"", style, 0, 0, 0, 0, window, nullptr, instance,
            nullptr);
        if (!nativeCover) {
            LogNetworkDiagnostic(L"Could not cover the previous document.");
            return;
        }
        coveredNavigation = activeNavigation;
    }
    SetWindowPos(nativeCover, HWND_TOP, bounds.left, bounds.top, bounds.right - bounds.left,
        bounds.bottom - bounds.top, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    RedrawWindow(nativeCover, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
}

/// Removes the temporary cover and stops the timer guarding the first document paint.
void BrowserForm::RevealNativeDocument() {
    if (nativeCover) {
        KillTimer(window, NativePaintTimer);
        DestroyWindow(nativeCover);
        nativeCover = nullptr;
        nativePaintPending = false;
        coveredNavigation = 0;
    }
}

/// Reveals the native document and updates the load status after the paint check.
void BrowserForm::FinishNativePaint(bool painted) {
    if (!painted) {
        LogNetworkDiagnostic(L"Could not confirm the first native document paint.");
    }
    RevealNativeDocument();
    UpdateNavigationStatus();
}

/// Checks the first paint only for the navigation that owns the current cover.
HRESULT BrowserForm::NativePaintCallback::operator()(HRESULT result, LPCWSTR response) const {
    if (page->closing
            || !page->nativePaintPending
            || navigation != page->coveredNavigation
            || !IsWindowVisible(page->window)
            || IsIconic(GetAncestor(page->window, GA_ROOT))) {
        return S_OK;
    }
    bool painted = SUCCEEDED(result) && response && wcsstr(response, L"\"data\"");
    page->FinishNativePaint(painted);
    return S_OK;
}

/// Waits for the compositor to return one pixel of the new frame without relying on page scripts.
void BrowserForm::WaitForNativePaint() {
    if (!nativeCover || coveredNavigation != activeNavigation) {
        return;
    }
    nativePaintPending = true;
    if (!IsWindowVisible(window) || IsIconic(GetAncestor(window, GA_ROOT))) {
        return;
    }
    NativePaintCallback paint;
    paint.page = this;
    paint.navigation = activeNavigation;
    ComPtr<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> callback =
        Microsoft::WRL::Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>(paint);
    constexpr wchar_t parameters[] = LR"JSON({"clip":{"x":0,"y":0,"width":1,"height":1,"scale":1}})JSON";
    HRESULT result;
    if (callback) {
        result = webView->CallDevToolsProtocolMethod(L"Page.captureScreenshot", parameters, callback.Get());
    } else {
        result = E_OUTOFMEMORY;
    }
    if (FAILED(result) || !SetTimer(window, NativePaintTimer, NativePaintTimeout, nullptr)) {
        FinishNativePaint(false);
    }
}

/// Requests a repaint of the page area below the navigation controls.
void BrowserForm::InvalidateViewport() const {
    RECT viewport = {};
    GetClientRect(window, &viewport);
    viewport.top = fullScreen ? 0 : navigationHeight;
    InvalidateRect(window, &viewport, FALSE);
}

/// Applies the display settings for the current page type once its content is ready.
void BrowserForm::ApplyPageStyle() {
    if (!webView || !contentReady) {
        return;
    }
    std::wstring script;
    if (textDisplayed && IsWebAddress() || IsNativeSource(navigationTarget)) {
        script = L"if (document.body) {";
    } else if (IsNativeAddress(navigationTarget)) {
        script = L"if (['gopher:', 'gophers:', 'native-ftp:', 'ftps:', 'sftp:', 'scp:', 'gemini:', 'nex:', "
            L"'spartan:', 'fsp:', 'tftp:', 'dav:', 'davs:', 'webdav:', 'webdavs:', 'nntp:', 'pop3:', "
            L"'pop3s:', 'imap:', 'imaps:', 'finger:'].includes(location.protocol) && document.body && "
            L"!document.contentType.startsWith('image/') && !document.querySelector('meta[id^=\"gopher-part-"
            L"\"][content^=\"image/\"]')) {";
    } else {
        return;
    }
    script += L"let style = document.querySelector('style#page-presentation');if (!style) {style = "
        L"document.createElement('style');style.id = 'page-presentation';document.head.append(style);}"
        L"style.textContent = '" + GopherClient::PageStyle() + L"';if (document.contentType === 'text/plain' "
        L"&& ['gopher:', 'gophers:', 'gemini:', 'spartan:', 'nex:', 'finger:'].includes(location.protocol)) "
        L"{style.textContent += '" + GopherClient::TextStyle + L"';}}";
    Check(webView->ExecuteScript(script.c_str(), nullptr), T(TXT_PAGE_RENDERING));
}

/// Initializes filtering only when this tab first needs a document or a popup.
void BrowserForm::StartProtection() {
    SetStatus(T(TXT_NETWORK_PROTECTION_IS_BEING_PREPARED), true);
    HRESULT result = policy->Initialize(webView.Get(), environment.Get(), window);
    if (FAILED(result)) {
        FailInitialization(T(TXT_INITIALIZE_NETWORK_PROTECTION), result);
        return;
    }
    policy->SetSite(inheritedSite);
    previousNavigationSite = inheritedSite;
    if (!popupRequest) {
        policy->SetPage(initialTarget, true);
    }
    policy->Apply();
}

/// Applies the current browser settings to this WebView.
void BrowserForm::ApplySettings() {
    const BrowserSettings& settings = GetBrowserSettings();
    if (connectionStatus && (!settings.blockThirdParty || !settings.blockUserNavigation)) {
        connectionStatus->Acknowledge(T(TXT_NAVIGATION_TO_A_DIFFERENT_DOMAIN_WAS_BLOCKED_ALLOW), true);
    }
    formSuggestions.Enable(settings.formAutofill);
    addressSuggestions.Enable(settings.autoComplete);
    searchSuggestions.Enable(settings.autoComplete);
    if (webView && mediaState == MediaState::Ready) {
        ApplyMediaPageStyle();
    }
    Layout();
    if (policy && policy->GetRevision()) {
        policy->Apply();
    }
}

/// Queues a mode change only for the tab that issued the View command.
void BrowserForm::RequestTextModeReload(bool enabled) {
    reloadTextMode = policyInitialized && !navigationQueued && textMode != enabled;
}

/// Checks whether the current navigation targets an HTTP or HTTPS address.
bool BrowserForm::IsWebAddress() const {
    return navigationTarget.starts_with(L"https://") || navigationTarget.starts_with(L"http://");
}

/// Updates the caption and availability of the tab's mute command.
void BrowserForm::UpdateAudioMenu(HMENU menu) const {
    bool enabled = webView && !closing;
    LocalizeAudioMenu(menu, muted);
    EnableMenuItem(menu, ID_VIEW_MUTE, MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
}

/// Applies the user's mute setting to the tab and its status indicator.
void BrowserForm::SetMuted(bool value) {
    if (!webView || closing) {
        return;
    }
    ComPtr<ICoreWebView2_8> audio;
    HRESULT result = webView.As(&audio);
    if (SUCCEEDED(result)) {
        result = audio->put_IsMuted(value);
    }
    if (SUCCEEDED(result)) {
        muted = value;
    } else {
        LogNetworkDiagnostic(L"Could not update WebView audio. HRESULT " + std::to_wstring(result));
    }
    RefreshPageStatus();
}

/// Captures an already displayed HTML page directly instead of loading the original a second time.
void BrowserForm::SwitchTextMode() {
    if (!downloadAddress.empty() || IsFeedContent(pageContent) || IsFeedContent(policy->PreviewContent())) {
        return;
    }
    if (textMode || !contentReady || loading || navigationFailed || !IsWebAddress()) {
        Execute(ID_NAV_RELOAD);
        return;
    }
    winrt::Windows::Data::Json::JsonObject response = connectionStatus->GetDocumentResponse(navigationTarget);
    winrt::hstring mime = response ? response.GetNamedString(L"mimeType", L"") : L"";
    if (mime != L"text/html" && mime != L"application/xhtml+xml"
            || policy->PreviewContent() != PageContent::Unknown) {
        Execute(ID_NAV_RELOAD);
        return;
    }
    HRESULT result = policy->SetPageScript(navigationTarget);
    if (FAILED(result)) {
        Check(result, T(TXT_RELOAD_THE_PAGE));
        return;
    }
    textMode = policy->TextMode();
    if (textMode) {
        formSuggestions.Hide(true);
        CaptureTextPage();
    }
}

/// Starts the timed capture of the rendered page for text mode.
void BrowserForm::CaptureTextPage() {
    loading = true;
    textPhase = TextPhase::Capturing;
    UpdateNavigation();
    KillTimer(window, NavigationTimer);
    if (!SetTimer(window, TextPageTimer, TextPageTimeout, nullptr)) {
        CompleteTextPage(HRESULT_FROM_WIN32(GetLastError()));
        return;
    }
    ComPtr<TextPage> capture = Microsoft::WRL::Make<TextPage>(this);
    HRESULT result;
    if (capture) {
        result = capture->Start();
    } else {
        result = E_OUTOFMEMORY;
    }
    if (FAILED(result)) {
        CompleteTextPage(result);
    }
}

/// Stops the text capture timer and reports whether a response was delivered.
bool BrowserForm::ResetTextPage() {
    if (textPhase == TextPhase::None) {
        return false;
    }
    KillTimer(window, TextPageTimer);
    bool delivered = false;
    if (textPhase == TextPhase::Replacing || textPhase == TextPhase::Rendering) {
        delivered = policy->FinishTextPage();
    }
    textPhase = TextPhase::None;
    return delivered;
}

/// Finishes the conversion once WebView has received the text document.
void BrowserForm::CompleteTextPage(HRESULT result) {
    bool delivered = ResetTextPage();
    if (FAILED(result) || result == S_OK && !delivered) {
        if (SUCCEEDED(result)) {
            result = E_FAIL;
        }
        std::wstring detail = NavigationResultDescription(result);
        FailNavigation(true, detail.c_str());
        return;
    }
    textDisplayed = delivered;
    if (!nativeCover) {
        CoverNativeDocument();
    }
    FinishNavigation(S_OK, true, COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN);
    WaitForNativePaint();
}

/// Returns the address or search edit that currently has keyboard focus.
HWND BrowserForm::GetFocusedInput() const {
    HWND input = GetFocus();
    if (input && (input == address || input == addressCombo)) {
        return address;
    }
    if (input && (input == search || input == searchCombo)) {
        return search;
    }
    return nullptr;
}

/// Undoes the last text change in the focused input.
void BrowserForm::UndoInput(HWND input, bool redo) {
    bool& canRedo = input == address ? addressCanRedo : searchCanRedo;
    if (canRedo == redo && SendMessageW(input, EM_CANUNDO, 0, 0)) {
        SendMessageW(input, EM_UNDO, 0, 0);
        canRedo = !redo;
    }
}

/// Dispatches an editing command to the focused browser input.
void BrowserForm::ExecuteEdit(UINT command) {
    HWND input = GetFocusedInput();
    if (input) {
        switch (command) {
            case ID_EDIT_UNDO:
            case ID_EDIT_REDO:
                UndoInput(input, command == ID_EDIT_REDO);
                return;
            case ID_EDIT_CUT:
                SendMessageW(input, WM_CUT, 0, 0);
                return;
            case ID_EDIT_COPY:
                SendMessageW(input, WM_COPY, 0, 0);
                return;
            case ID_EDIT_PASTE:
                SendMessageW(input, WM_PASTE, 0, 0);
                return;
            case ID_EDIT_DELETE:
                SendMessageW(input, WM_CLEAR, 0, 0);
                return;
            case ID_EDIT_SELECTALL:
                SendMessageW(input, EM_SETSEL, 0, -1);
                return;
        }
    }
    if (!HasLoadedPage()) {
        return;
    }
    UINT key = L'A';
    if (command == ID_EDIT_UNDO) {
        key = L'Z';
    } else if (command == ID_EDIT_REDO) {
        key = L'Y';
    } else if (command == ID_EDIT_CUT) {
        key = L'X';
    } else if (command == ID_EDIT_COPY) {
        key = L'C';
    } else if (command == ID_EDIT_PASTE) {
        key = L'V';
    } else if (command == ID_EDIT_DELETE) {
        key = VK_DELETE;
    }
    UINT modifiers = key == VK_DELETE ? 0 : 2;
    const wchar_t* keyProperties = key == VK_DELETE ? L",\"key\":\"Delete\",\"code\":\"Delete\"" : L"";
    const wchar_t event[] = L"{\"type\":\"%s\",\"modifiers\":%u,\"windowsVirtualKeyCode\":%u%s}";
    wchar_t arguments[256] = {};
    swprintf_s(arguments, event, L"keyDown", modifiers, key, keyProperties);
    Check(webView->CallDevToolsProtocolMethod(L"Input.dispatchKeyEvent", arguments, nullptr),
        T(TXT_EDIT_THE_PAGE));
    swprintf_s(arguments, event, L"keyUp", modifiers, key, keyProperties);
    Check(webView->CallDevToolsProtocolMethod(L"Input.dispatchKeyEvent", arguments, nullptr),
        T(TXT_EDIT_THE_PAGE));
}

/// Enables editing commands that apply to the current field and selection.
void BrowserForm::UpdateEditMenu(HMENU menu) {
    HWND input = GetFocusedInput();
    UINT findState = HasLoadedPage() ? MF_ENABLED : MF_GRAYED;
    EnableMenuItem(menu, ID_EDIT_FIND, MF_BYCOMMAND | findState);
    EnableMenuItem(menu, ID_EDIT_FIND_NEXT, MF_BYCOMMAND | findState);
    EnableMenuItem(menu, ID_EDIT_FIND_PREVIOUS, MF_BYCOMMAND | findState);
    bool canEdit = HasLoadedPage();
    bool canUndo = canEdit;
    bool canRedo = canEdit;
    bool canCut = canEdit;
    bool canCopy = canEdit;
    bool canPaste = canEdit;
    bool canSelect = canEdit;
    if (input) {
        DWORD start = 0;
        DWORD end = 0;
        SendMessageW(input, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
        DWORD length = static_cast<DWORD>(GetWindowTextLengthW(input));
        bool canReverse = SendMessageW(input, EM_CANUNDO, 0, 0) != 0;
        bool redo = input == address ? addressCanRedo : searchCanRedo;
        canUndo = canReverse && !redo;
        canRedo = canReverse && redo;
        canCut = start != end;
        canCopy = canCut;
        canPaste = IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
        canSelect = length && (start != 0 || end != length);
    }
    EnableMenuItem(menu, ID_EDIT_UNDO, MF_BYCOMMAND | (canUndo ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, ID_EDIT_REDO, MF_BYCOMMAND | (canRedo ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, ID_EDIT_CUT, MF_BYCOMMAND | (canCut ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, ID_EDIT_COPY, MF_BYCOMMAND | (canCopy ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, ID_EDIT_PASTE, MF_BYCOMMAND | (canPaste ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, ID_EDIT_DELETE, MF_BYCOMMAND | (canCut ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, ID_EDIT_SELECTALL, MF_BYCOMMAND | (canSelect ? MF_ENABLED : MF_GRAYED));
}

/// Reports whether the browser is displaying a loaded document.
bool BrowserForm::HasLoadedPage() const {
    if (!webView || closing || !contentReady || loading || navigationQueued || navigationFailed) {
        return false;
    }
    PWSTR source = nullptr;
    HRESULT result = webView->get_Source(&source);
    bool loaded = SUCCEEDED(result) && source && *source && !IsBlankPage(source);
    CoTaskMemFree(source);
    return loaded;
}

/// Enables the screenshot commands when the current page can be captured.
void BrowserForm::UpdateScreenshotMenu(HMENU menu) const {
    UINT state = !screenshot && HasLoadedPage() ? MF_ENABLED : MF_GRAYED;
    EnableMenuItem(menu, ID_TOOLS_SCREENSHOT, MF_BYCOMMAND | state);
    EnableMenuItem(menu, ID_TOOLS_FULL_SCREENSHOT, MF_BYCOMMAND | state);
    EnableMenuItem(menu, ID_TOOLS_WINDOW_SCREENSHOT, MF_BYCOMMAND | (screenshot ? MF_GRAYED : MF_ENABLED));
}

/// Captures the entire browser window independently of the current page's loading state.
void BrowserForm::CaptureScreenshot(UINT command) {
    if (screenshot) {
        return;
    }
    if (command == ID_TOOLS_WINDOW_SCREENSHOT) {
        ComPtr<BrowserForm> lifetime(this);
        HRESULT result = SaveWindowScreenshot(GetAncestor(window, GA_ROOT));
        if (!closing && result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            Check(result, T(TXT_SAVE_THE_SCREENSHOT));
        }
        return;
    }
    if (!HasLoadedPage()) {
        return;
    }
    screenshot = Microsoft::WRL::Make<PageScreenshot>();
    HRESULT result;
    if (screenshot) {
        result = screenshot->Start(controller.Get(), window, command == ID_TOOLS_FULL_SCREENSHOT);
    } else {
        result = E_OUTOFMEMORY;
    }
    if (FAILED(result)) {
        screenshot.Reset();
        Check(result, T(TXT_CAPTURE_THE_PAGE));
    }
}

/// Starts saving a screenshot of the current browser page.
void BrowserForm::SaveScreenshot() {
    if (!screenshot || closing) {
        return;
    }
    ComPtr<BrowserForm> keepAlive(this);
    ComPtr<PageScreenshot> capture = screenshot;
    HRESULT result = capture->Save(GetAncestor(window, GA_ROOT));
    screenshot.Reset();
    if (!closing && result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        Check(result, T(TXT_SAVE_THE_SCREENSHOT));
    }
}

/// Opens the selected print dialog for the loaded page.
void BrowserForm::Print() {
    if (!HasLoadedPage()) {
        return;
    }
    ComPtr<ICoreWebView2_16> printing;
    HRESULT result = webView.As(&printing);
    if (SUCCEEDED(result)) {
        COREWEBVIEW2_PRINT_DIALOG_KIND kind;
        if (GetBrowserSettings().useSystemPrintDialog) {
            kind = COREWEBVIEW2_PRINT_DIALOG_KIND_SYSTEM;
        } else {
            kind = COREWEBVIEW2_PRINT_DIALOG_KIND_BROWSER;
        }
        result = printing->ShowPrintUI(kind);
    }
    Check(result, T(TXT_PRINT_THE_WEB_PAGE));
}

/// Handles page navigation from the bookmarks manager without moving focus to the browser.
bool BrowserForm::TranslateNavigationKey(const MSG& message) {
    UINT command = GetKeyCommand(static_cast<UINT>(message.wParam), HIWORD(message.lParam) & KF_ALTDOWN);
    switch (command) {
        case ID_NAV_BACK:
        case ID_NAV_FORWARD:
        case ID_NAV_UP:
        case ID_NAV_HOME:
        case ID_NAV_RELOAD:
        case ID_NAV_HARDRELOAD:
            if (!(HIWORD(message.lParam) & KF_REPEAT) || CanRepeatCommand(command)) {
                Execute(command);
            }
            return true;
    }
    return false;
}

/// Maps a keyboard event to its browser command.
UINT BrowserForm::GetKeyCommand(UINT key, bool menuKeyDown) const {
    bool control = GetKeyState(VK_CONTROL) < 0;
    bool alt = menuKeyDown || GetKeyState(VK_MENU) < 0;
    if (alt && key == VK_UP) {
        return ID_NAV_UP;
    }
    if (control && !alt) {
        switch (key) {
            case 'F':
                return ID_EDIT_FIND;
            case 'L':
                return ID_NAV_ADDRESS;
            case 'K':
            case 'E':
                return ID_SEARCH_FOCUS;
            case 'H':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_HISTORY_SHOW_ALL;
                }
                return 0;
            case 'B':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_BOOKMARK_MANAGE;
                }
                return 0;
            case 'D':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_BOOKMARK_ADD_ALL;
                }
                return ID_BOOKMARK_ADD;
            case 'N':
                return ID_FILE_NEW;
            case 'O':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_BOOKMARK_MANAGE;
                }
                return ID_FILE_OPEN;
            case 'S':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_TOOLS_SCREENSHOT;
                }
                return ID_FILE_SAVEAS;
            case 'R':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_NAV_HARDRELOAD;
                }
                return ID_NAV_RELOAD;
            case 'W':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_FILE_EXIT;
                }
                return ID_TAB_CLOSE;
            case 'T':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_TAB_REOPEN;
                }
                return ID_TAB_NEW;
            case 'M':
                if (GetKeyState(VK_SHIFT) >= 0) {
                    return ID_VIEW_MUTE;
                }
                break;
            case 'U':
                if (GetKeyState(VK_SHIFT) >= 0) {
                    return ID_VIEW_SOURCE;
                }
                break;
            case 'P':
                return ID_FILE_PRINT;
            case 'I':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return 0;
                }
                return ID_TOOLS_PAGE_INFO;
            case 'J':
                return ID_TOOLS_DOWNLOADS;
            case 'G':
                if (GetKeyState(VK_SHIFT) < 0) {
                    return 0;
                }
                return ID_TOOLS_PREFERENCES;
            case VK_DELETE:
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_CLEAR_DATA;
                }
                return 0;
            case VK_F5:
                return ID_NAV_HARDRELOAD;
            case VK_TAB:
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_TAB_PREVIOUS;
                }
                return ID_TAB_NEXT;
            case VK_OEM_PLUS:
            case VK_ADD:
                return ID_VIEW_ZOOMIN;
            case VK_OEM_MINUS:
            case VK_SUBTRACT:
                return ID_VIEW_ZOOMOUT;
            case '0':
            case VK_NUMPAD0:
                return ID_VIEW_ZOOMRESET;
        }
    } else if (alt && !control) {
        switch (key) {
            case VK_F4:
                return ID_FILE_EXIT;
            case VK_LEFT:
                return ID_NAV_BACK;
            case VK_RIGHT:
                return ID_NAV_FORWARD;
            case VK_HOME:
                return ID_NAV_HOME;
            case 'D':
                return ID_NAV_ADDRESS;
        }
    } else if (!control && !alt) {
        switch (key) {
            case VK_F3:
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_EDIT_FIND_PREVIOUS;
                }
                return ID_EDIT_FIND_NEXT;
            case VK_F1:
                return ID_HELP_CONTENTS;
            case VK_F5:
                if (GetKeyState(VK_SHIFT) < 0) {
                    return ID_NAV_HARDRELOAD;
                }
                return ID_NAV_RELOAD;
            case VK_F6:
                return ID_NAV_ADDRESS;
            case VK_F11:
                return ID_VIEW_FULLSCREEN;
            case VK_F12:
                if (GetKeyState(VK_SHIFT) >= 0) {
                    return ID_TOOLS_DEVTOOLS;
                }
                break;
            case VK_ESCAPE:
                if (fullScreenElement) {
                    return 0;
                }
                if (fullScreen) {
                    return ID_VIEW_EXITFULLSCREEN;
                }
                if (loading) {
                    return ID_NAV_STOP;
                }
                return 0;
        }
    }
    return 0;
}

/// Supplies the active tab's state to the shared page context menu.
ContextPage BrowserForm::ContextState(HWND owner) {
    ContextPage state;
    BrowserForm* page = reinterpret_cast<BrowserForm*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    state.back = page->pageHistory.CanGo(-1);
    state.forward = page->pageHistory.CanGo(1);
    state.loading = page->loading;
    state.source = CanViewSource(page->navigationTarget);
    state.newWindow = true;
    state.policy = page->policy.Get();
    state.document = &page->imageDrag.GetDocument();
    state.loaded = page->HasLoadedPage();
    state.reload = !page->downloadAddress.empty() || page->HasPageTarget();
    return state;
}

/// Adds a save command for link targets handled by the native file transfer client.
bool BrowserForm::AddSaveTarget(HWND owner, HMENU menu, const wchar_t* address) {
    if (!IsNativeAddress(address) && !std::wstring_view(address).starts_with(FtpScheme)) {
        return false;
    }
    BrowserForm* page = reinterpret_cast<BrowserForm*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    std::wstring target = BuildNavigationTarget(GopherClient::DisplayAddress(address));
    size_t fragment = target.find(L'#');
    if (fragment != std::wstring::npos) {
        target.erase(fragment);
    }
    if (IsGopherAddress(target)) {
        NativeAddress item;
        if (!NativeText::ParseAddress(target, item) || item.type == '7' && item.query.empty()) {
            return true;
        }
    }
    if (!target.empty()
        && (!target.ends_with(L'/')
            || IsGopherAddress(target)
            || GopherClient::IsScpDirectory(target))) {
        page->ftpSaveTarget = std::move(target);
        bool enabled = page->policy && page->policy->Allows(page->ftpSaveTarget);
        ContextMenu::AddItem(menu, T(TXT_SAVE_TARGET_AS), nullptr, SaveFtpTargetCommand, enabled);
    }
    return true;
}

/// Refreshes navigation button state for the current page and history.
void BrowserForm::UpdateNavigation() {
    HWND root = GetAncestor(window, GA_ROOT);
    if (root && root != window) {
        SendMessageW(root, PageFindChangedMessage, reinterpret_cast<WPARAM>(window), 0);
    }
    bool back = pageHistory.CanGo(-1);
    bool forward = pageHistory.CanGo(1);
    parentTarget = BuildParentTarget(navigationTarget);
    if (!toolbar) {
        return;
    }
    SendMessageW(toolbar, TB_ENABLEBUTTON, ID_NAV_BACK, back);
    SendMessageW(toolbar, TB_ENABLEBUTTON, ID_NAV_FORWARD, forward);
    SendMessageW(toolbar, TB_ENABLEBUTTON, ID_NAV_UP, !parentTarget.empty());
    HMENU menu = IsWindowVisible(window) ? GetMenu(GetAncestor(window, GA_ROOT)) : nullptr;
    if (menu) {
        bool loaded = HasLoadedPage();
        UINT source = loaded && CanViewSource(navigationTarget) ? MF_ENABLED : MF_GRAYED;
        EnableMenuItem(menu, ID_VIEW_SOURCE, MF_BYCOMMAND | source);
        EnableMenuItem(menu, ID_FILE_SAVEAS, MF_BYCOMMAND | (loaded ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, ID_FILE_SEND_LINK, MF_BYCOMMAND | (loaded ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, ID_FILE_PRINT, MF_BYCOMMAND | (loaded ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, ID_NAV_BACK, MF_BYCOMMAND | (back ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, ID_NAV_FORWARD, MF_BYCOMMAND | (forward ? MF_ENABLED : MF_GRAYED));
        UINT reload = !downloadAddress.empty() || HasPageTarget() ? MF_ENABLED : MF_GRAYED;
        EnableMenuItem(menu, ID_NAV_RELOAD, MF_BYCOMMAND | reload);
        EnableMenuItem(menu, ID_NAV_HARDRELOAD, MF_BYCOMMAND | reload);
        EnableMenuItem(menu, ID_NAV_UP, MF_BYCOMMAND | (parentTarget.empty() ? MF_GRAYED : MF_ENABLED));
        EnableMenuItem(menu, ID_NAV_STOP, MF_BYCOMMAND | (loading ? MF_ENABLED : MF_GRAYED));
    }
}

/// Updates the displayed address from the WebView source.
void BrowserForm::UpdateSource(bool readSource, bool forceAddress) {
    PWSTR source = nullptr;
    if (readSource && webView && SUCCEEDED(webView->get_Source(&source))) {
        std::wstring displayed = GopherClient::DisplayAddress(source);
        RestoreSourceAddress(displayed, navigationTarget);
        if (navigationQueued) {
            if (navigationTarget == displayed) {
                navigationQueued = false;
            }
        } else if (!loading && !displayed.empty()) {
            navigationTarget = std::move(displayed);
        }
    }
    CoTaskMemFree(source);
    if (nativeBlankBackground && (navigationQueued || loading || !IsBlankPage(navigationTarget))) {
        nativeBlankBackground = false;
    }
    if (!contentReady || !pageIconAvailable) {
        UpdatePageBackground();
    }
    const std::wstring& current = downloadAddress.empty() ? navigationTarget : downloadAddress;
    if (addressCombo
            && !addressEdited
            && (!keepAddress || navigationQueued || loading)
            && (forceAddress || !addressFocused && current != InitialPage)) {
        const wchar_t* displayed = current == InitialPage ? L"" : current.c_str();
        SetWindowTextW(addressCombo, displayed);
    }
    HWND root = GetAncestor(window, GA_ROOT);
    if (root != window) {
        SendMessageW(root, BrowserAddressChangedMessage, reinterpret_cast<WPARAM>(window), 0);
    }
}

/// Updates the window caption and notifies the frame that the tab title has changed.
void BrowserForm::UpdateCaption() const {
    std::wstring caption = GetTitle() + L" — " PRODUCT_NAME;
    SetWindowTextW(window, caption.c_str());
    HWND root = GetAncestor(window, GA_ROOT);
    if (root != window) {
        SendMessageW(root, BrowserTitleChangedMessage, reinterpret_cast<WPARAM>(window), 0);
    }
}

/// Updates the cached page title and notifies the browser frame.
void BrowserForm::UpdateTitle() {
    if (navigationQueued || loading && previousNavigation || navigationFailed || nativeBlankBackground) {
        return;
    }
    PWSTR title = nullptr;
    HRESULT result = webView->get_DocumentTitle(&title);
    bool empty = !title || !*title || wcscmp(title, L"about:blank") == 0;
    if (SUCCEEDED(result) && !(restoredTitle && empty)) {
        restoredTitle = false;
        std::wstring current = empty ? L"" : title;
        if (!empty
                && (IsNativeAddress(navigationTarget) || IsNativeSource(navigationTarget))
                && GopherClient::DisplayAddress(current) == navigationTarget) {
            current.clear();
        }
        if (visit && current != pageTitle) {
            container.visits.UpdateTitle(visit, navigationTarget, current);
        }
        pageTitle = std::move(current);
        UpdateCaption();
    }
    CoTaskMemFree(title);
}

/// Updates the status message shown for this browser page.
void BrowserForm::SetStatus(const wchar_t* text, bool persistent) {
    if (connectionStatus) {
        connectionStatus->SetMessage(text, persistent);
        return;
    }
    if (GetParent(status) == window || IsWindowVisible(window)) {
        SendMessageW(status, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(text));
    }
}

/// Starts checking the current document for alternate styles and feed links.
void BrowserForm::ReadPageFeatures(UINT64 navigation) {
    ComPtr<PageFeaturesProbe> probe = Microsoft::WRL::Make<PageFeaturesProbe>(this, navigation);
    HRESULT result = probe ? probe->Start(webView.Get()) : E_OUTOFMEMORY;
    if (FAILED(result)) {
        OutputDebugStringW(PRODUCT_NAME L": unable to inspect page styles and feeds.\n");
    }
}

/// Updates the status indicators with the features found on the current document.
void BrowserForm::SetPageFeatures(unsigned int features) {
    if (!(features & SyndicationFeed)) {
        feeds.clear();
    }
    if (pageFeatures != features) {
        pageFeatures = features;
        RefreshPageStatus();
    }
}

/// Reports a failed browser operation using its localized action name.
void BrowserForm::Check(HRESULT result, const wchar_t* operation) {
    if (FAILED(result)) {
        ReportError(operation, result);
    }
}

/// Records a navigation error and updates the browser state.
void BrowserForm::FailNavigation(bool report, const wchar_t* detail) {
    reloadTextMode = false;
    ResetTextPage();
    loading = false;
    navigationQueued = false;
    std::wstring message = T(TXT_THE_SITE_AT) + navigationTarget + T(TXT_COULD_NOT_BE_OPENED);
    navigationFailed = !previousNavigation || !contentReady || !policyInitialized;
    if (navigationFailed) {
        PageStyles::Reset(pageStyles);
        SetPageFeatures(0);
        SetContentReady(false);
    } else {
        RestoreCurrentPage();
    }
    WebDialogRequest request;
    request.error = message;
    if (detail && *detail) {
        request.error += L"\n\n";
        request.error += detail;
        message += L" ";
        message += detail;
    }
    if (connectionStatus) {
        connectionStatus->End(message.c_str(), true);
    } else {
        SetStatus(message.c_str(), true);
    }
    UpdateContentVisibility();
    RevealNativeDocument();
    InvalidateRect(window, nullptr, TRUE);
    UpdateSource(false);
    UpdateCaption();
    typedAddress.clear();
    UpdateNavigation();
    std::erase_if(webDialogs, IsNavigationError);
    if (report) {
        request.navigationStatus = std::move(message);
        DiagnoseWebDialog(L"Queue navigation error", QueueWebDialog(request));
    }
    NotifyNavigationFinished();
    ResolvePopup(false);
}

/// Notifies the frame that navigation has reached its final state.
void BrowserForm::NotifyNavigationFinished() {
    KillTimer(window, NavigationTimer);
    if (firstNavigationFinished) {
        return;
    }
    firstNavigationFinished = true;
    PostMessageW(GetAncestor(window, GA_ROOT), BROWSER_NAVIGATION_FINISHED,
        reinterpret_cast<WPARAM>(window), 0);
}

/// Handles a WebView initialization failure.
void BrowserForm::FailInitialization(const wchar_t* operation, HRESULT result) {
    ReportError(operation, result);
    if (clearingOnly) {
        PostMessageW(window, WM_CLOSE, 0, 0);
        return;
    }
    CompletePopup();
    FinishInitialization(result);
}

/// Marks the WebView ready and processes pending navigation.
void BrowserForm::FinishInitialization(HRESULT result) {
    if (initializationResult != E_PENDING) {
        return;
    }
    initializationResult = result;
    if (window) {
        HWND root = GetAncestor(window, GA_ROOT);
        if (SUCCEEDED(result)) {
            SendMessageW(root, BrowserInitializationMessage, reinterpret_cast<WPARAM>(window), result);
        } else {
            PostMessageW(root, BrowserInitializationMessage, reinterpret_cast<WPARAM>(window), result);
        }
    }
}

/// Displays or records an error from a browser operation.
void BrowserForm::ReportError(const wchar_t* operation, HRESULT result) {
    wchar_t code[32] = {};
    swprintf_s(code, L"\n\nHRESULT: 0x%08X", static_cast<unsigned int>(result));
    std::wstring message = std::wstring(operation) + T(TXT_FAILED) + code;
    PWSTR detail = nullptr;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    FormatMessageW(flags, nullptr, result, 0, reinterpret_cast<PWSTR>(&detail), 0, nullptr);
    if (detail) {
        message += L"\n";
        message += detail;
        LocalFree(detail);
    }
    OutputDebugStringW(message.c_str());
    SetStatus(message.c_str(), true);
    if (closing) {
        return;
    }
    HWND owner = GetAncestor(window, GA_ROOT);
    if (!window || initializationResult == E_PENDING && !IsWindowVisible(owner)) {
        MessageBoxW(owner, message.c_str(), PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    WebDialogRequest request;
    request.error = std::move(message);
    DiagnoseWebDialog(L"Queue browser error", QueueWebDialog(request));
}

/// Completes the WebView deferral associated with the pending popup.
void BrowserForm::CompletePopup() {
    if (popupRequest) {
        Check(popupRequest->put_Handled(TRUE), T(TXT_ACCEPT_A_NEW_WINDOW_REQUEST));
        Check(popupDeferral->Complete(), T(TXT_COMPLETE_THE_NEW_WINDOW_REQUEST));
        popupRequest.Reset();
        popupDeferral.Reset();
    }
}

/// Lets the frame keep or discard a pending popup after its outcome is known.
void BrowserForm::ResolvePopup(bool show) {
    if (pendingPopup && !closing) {
        pendingPopup = false;
        popupOpener.Reset();
        PostMessageW(GetAncestor(window, GA_ROOT), BrowserPopupResolvedMessage,
            reinterpret_cast<WPARAM>(window), show);
    }
}

/// Reports whether the page has an icon ready for the tab strip.
bool BrowserForm::HasPageIcon() const {
    return pageIconAvailable;
}

/// Reports whether the tab may display the loaded-page fallback icon.
bool BrowserForm::CanUseDefaultPageIcon() const {
    return connectionStatus && connectionStatus->CanUseDefaultFavicon();
}

/// Stores an icon received after navigation completed.
void BrowserForm::UpdateHistoryIcon() const {
    container.visits.UpdateIcon(visit, navigationTarget, favicon.Get());
}

/// Returns the page favicon bitmap for drawing in the frame.
HBITMAP BrowserForm::GetFaviconBitmap(int size) const {
    return favicon ? favicon->GetBitmap(size) : nullptr;
}

/// Registers native dialog handlers for the WebView.
HRESULT BrowserForm::InitializeWebDialogs() {
    ComPtr<ICoreWebView2Settings> settings;
    HRESULT result = webView->get_Settings(&settings);
    if (SUCCEEDED(result)) {
        result = settings->put_AreDefaultScriptDialogsEnabled(FALSE);
    }
    if (SUCCEEDED(result)) {
        result = webView->add_ScriptDialogOpening(this, &scriptDialogToken);
    }
    if (SUCCEEDED(result)) {
        result = webView->add_PermissionRequested(this, &permissionDialogToken);
    }
    ComPtr<ICoreWebView2_10> authentication;
    if (SUCCEEDED(result)) {
        result = webView.As(&authentication);
    }
    if (SUCCEEDED(result)) {
        result = authentication->add_BasicAuthenticationRequested(this, &authenticationDialogToken);
    }
    if (FAILED(result)) {
        CloseWebDialogs();
    }
    return result;
}

/// Queues a browser dialog for the tab that raised it.
HRESULT BrowserForm::QueueWebDialog(const WebDialogRequest& request) {
    if (closing
        || !window
        || request.deferral
            && !scriptDialogToken.value
            && !permissionDialogToken.value
            && !authenticationDialogToken.value) {
        if (request.deferral) {
            return request.deferral->Complete();
        }
        return S_FALSE;
    }
    webDialogs.push_back(request);
    if (webDialogs.size() == 1 && !showingWebDialog && !PostMessageW(window, WebDialogMessage, 0, 0)) {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        webDialogs.pop_back();
        if (request.deferral) {
            DiagnoseWebDialog(L"Complete undelivered web dialog", request.deferral->Complete());
        }
        return result;
    }
    return S_OK;
}

/// Defers a script alert, confirmation or prompt for native display.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2ScriptDialogOpeningEventArgs* arguments) {
    if (textPhase != TextPhase::None) {
        COREWEBVIEW2_SCRIPT_DIALOG_KIND kind = COREWEBVIEW2_SCRIPT_DIALOG_KIND_ALERT;
        arguments->get_Kind(&kind);
        if (kind == COREWEBVIEW2_SCRIPT_DIALOG_KIND_BEFOREUNLOAD) {
            return arguments->Accept();
        }
        return S_OK;
    }
    WebDialogRequest request;
    request.script = arguments;
    HRESULT result = arguments->GetDeferral(&request.deferral);
    if (SUCCEEDED(result)) {
        result = QueueWebDialog(request);
    }
    DiagnoseWebDialog(L"Queue native script dialog", result);
    return result;
}

/// Defers a site permission request for native display.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2PermissionRequestedEventArgs* arguments) {
    HRESULT result = arguments->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
    if (textPhase != TextPhase::None) {
        return result;
    }
    WebDialogRequest request;
    request.permission = arguments;
    if (SUCCEEDED(result)) {
        result = arguments->GetDeferral(&request.deferral);
    }
    if (SUCCEEDED(result)) {
        result = QueueWebDialog(request);
    }
    DiagnoseWebDialog(L"Queue native permission dialog", result);
    return result;
}

/// Defers a WebView authentication challenge until the originating tab can show its login dialog.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2BasicAuthenticationRequestedEventArgs* arguments) {
    HRESULT result = arguments->put_Cancel(TRUE);
    if (FAILED(result) || closing || navigationFailed || navigationQueued) {
        return result;
    }
    WebDialogRequest request;
    request.authentication = arguments;
    request.navigation = activeNavigation;
    result = arguments->GetDeferral(&request.deferral);
    if (SUCCEEDED(result)) {
        ResolvePopup(true);
        result = QueueWebDialog(request);
        if (result == S_OK && loading) {
            authenticationNavigation = activeNavigation;
            KillTimer(window, NavigationTimer);
        }
    }
    DiagnoseWebDialog(L"Queue authentication dialog", result);
    return result;
}

/// Builds the HTTP or HTTPS login prompt's server address without embedded credentials.
static HRESULT AuthenticationServer(ICoreWebView2BasicAuthenticationRequestedEventArgs* arguments,
        std::wstring& server) {
    PWSTR address = nullptr;
    HRESULT result = arguments->get_Uri(&address);
    ComPtr<IUri> uri;
    if (SUCCEEDED(result) && !address) {
        return E_UNEXPECTED;
    }
    if (SUCCEEDED(result)) {
        result = CreateUri(address, Uri_CREATE_CANONICALIZE, 0, &uri);
    }
    CoTaskMemFree(address);
    DWORD scheme = URL_SCHEME_UNKNOWN;
    if (SUCCEEDED(result)) {
        result = uri->GetScheme(&scheme);
    }
    if (FAILED(result)) {
        return result;
    }
    if (scheme != URL_SCHEME_HTTP && scheme != URL_SCHEME_HTTPS) {
        return E_INVALIDARG;
    }
    BSTR authority = nullptr;
    result = uri->GetAuthority(&authority);
    if (SUCCEEDED(result) && authority) {
        std::wstring_view host(authority);
        size_t user = host.rfind(L'@');
        if (user != host.npos) {
            host.remove_prefix(user + 1);
        }
        if (!host.empty()) {
            server = scheme == URL_SCHEME_HTTPS ? L"https://" : L"http://";
            server += host;
        }
    }
    SysFreeString(authority);
    if (SUCCEEDED(result) && server.empty()) {
        return E_INVALIDARG;
    }
    return result;
}

/// Prompts for credentials and applies them only if the original navigation is still current.
HRESULT BrowserForm::ShowAuthenticationDialog(const WebDialogRequest& request) {
    if (request.navigation != activeNavigation || navigationQueued || navigationFailed) {
        return S_FALSE;
    }
    std::wstring server;
    HRESULT result = AuthenticationServer(request.authentication.Get(), server);
    FtpCredentials input;
    if (server == loginServer) {
        input.userName = loginUser;
    }
    FtpLoginForm form;
    bool accepted = SUCCEEDED(result) && form.Show(GetAncestor(window, GA_ROOT), server, input);
    if (closing || request.navigation != activeNavigation || navigationQueued || navigationFailed) {
        return S_FALSE;
    }
    if (loading && !SetTimer(window, NavigationTimer, NetworkTimeout, nullptr)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!accepted) {
        loginServer.clear();
        loginUser.clear();
        return result;
    }
    ComPtr<ICoreWebView2BasicAuthenticationResponse> response;
    result = request.authentication->get_Response(&response);
    if (SUCCEEDED(result)) {
        result = response->put_UserName(input.userName.c_str());
    }
    std::vector<wchar_t> password;
    if (SUCCEEDED(result)) {
        result = input.ReadPassword(password);
    }
    if (SUCCEEDED(result)) {
        result = response->put_Password(password.data());
        SecureZeroMemory(password.data(), password.size() * sizeof(wchar_t));
    }
    if (SUCCEEDED(result)) {
        loginServer = server;
        loginUser = input.userName;
        result = request.authentication->put_Cancel(FALSE);
    }
    return result;
}

/// Clears the login state and completes outstanding authentication deferrals for the previous navigation.
void BrowserForm::CancelAuthentication() {
    authenticationNavigation = 0;
    loginServer.clear();
    loginUser.clear();
    std::vector<WebDialogRequest>::iterator request = webDialogs.begin();
    while (request != webDialogs.end()) {
        if (request->authentication) {
            ComPtr<ICoreWebView2Deferral> deferral = request->deferral;
            request = webDialogs.erase(request);
            DiagnoseWebDialog(L"Cancel pending authentication", deferral->Complete());
        } else {
            ++request;
        }
    }
}

/// Presents a web script dialog and returns the selected result.
HRESULT BrowserForm::ShowScriptDialog(ICoreWebView2ScriptDialogOpeningEventArgs* arguments) const {
    COREWEBVIEW2_SCRIPT_DIALOG_KIND kind = COREWEBVIEW2_SCRIPT_DIALOG_KIND_ALERT;
    PWSTR uri = nullptr;
    PWSTR text = nullptr;
    PWSTR input = nullptr;
    HRESULT result = arguments->get_Kind(&kind);
    if (SUCCEEDED(result)) {
        result = arguments->get_Uri(&uri);
    }
    if (SUCCEEDED(result)) {
        result = arguments->get_Message(&text);
    }
    if (SUCCEEDED(result) && kind == COREWEBVIEW2_SCRIPT_DIALOG_KIND_PROMPT) {
        result = arguments->get_DefaultText(&input);
    }
    if (SUCCEEDED(result)) {
        std::wstring title = std::wstring(PRODUCT_NAME) + L" — " + GetNavigationHost(uri ? uri : L"");
        if (kind == COREWEBVIEW2_SCRIPT_DIALOG_KIND_PROMPT) {
            std::wstring value = input ? input : L"";
            ScriptPromptForm form;
            if (form.Show(GetAncestor(window, GA_ROOT), title, text ? text : L"", value)) {
                result = arguments->put_ResultText(value.c_str());
                if (SUCCEEDED(result)) {
                    result = arguments->Accept();
                }
            }
        } else {
            UINT style = MB_OK | MB_ICONINFORMATION;
            if (kind != COREWEBVIEW2_SCRIPT_DIALOG_KIND_ALERT) {
                style = MB_OKCANCEL | MB_ICONQUESTION;
            }
            const wchar_t* message = text ? text : L"";
            if (kind == COREWEBVIEW2_SCRIPT_DIALOG_KIND_BEFOREUNLOAD) {
                message = T(TXT_LEAVE_PAGE_CONFIRMATION);
            }
            if (MessageBoxW(GetAncestor(window, GA_ROOT), message, title.c_str(), style) == IDOK) {
                result = arguments->Accept();
            }
        }
    }
    CoTaskMemFree(input);
    CoTaskMemFree(text);
    CoTaskMemFree(uri);
    return result;
}

/// Selects the localized name describing the requested permission.
const wchar_t* BrowserForm::PermissionName(COREWEBVIEW2_PERMISSION_KIND kind) {
    switch (kind) {
        case COREWEBVIEW2_PERMISSION_KIND_MICROPHONE:
            return T(TXT_MICROPHONE);
        case COREWEBVIEW2_PERMISSION_KIND_CAMERA:
            return T(TXT_CAMERA);
        case COREWEBVIEW2_PERMISSION_KIND_GEOLOCATION:
            return T(TXT_LOCATION_POLOHA);
        case COREWEBVIEW2_PERMISSION_KIND_NOTIFICATIONS:
            return T(TXT_NOTIFICATIONS);
        case COREWEBVIEW2_PERMISSION_KIND_OTHER_SENSORS:
            return T(TXT_SENSORS);
        case COREWEBVIEW2_PERMISSION_KIND_CLIPBOARD_READ:
            return T(TXT_READ_THE_CLIPBOARD);
        case COREWEBVIEW2_PERMISSION_KIND_MULTIPLE_AUTOMATIC_DOWNLOADS:
            return T(TXT_DOWNLOAD_MULTIPLE_FILES_AUTOMATICALLY);
        case COREWEBVIEW2_PERMISSION_KIND_FILE_READ_WRITE:
            return T(TXT_READ_AND_WRITE_FILES);
        case COREWEBVIEW2_PERMISSION_KIND_AUTOPLAY:
            return T(TXT_AUTOPLAY);
        case COREWEBVIEW2_PERMISSION_KIND_LOCAL_FONTS:
            return T(TXT_LOCAL_FONTS);
        case COREWEBVIEW2_PERMISSION_KIND_MIDI_SYSTEM_EXCLUSIVE_MESSAGES:
            return T(TXT_MIDI_SYSEX);
        case COREWEBVIEW2_PERMISSION_KIND_WINDOW_MANAGEMENT:
            return T(TXT_WINDOW_MANAGEMENT);
        default:
            return nullptr;
    }
}

/// Presents the site's permission request and applies the user's choice.
HRESULT BrowserForm::ShowPermissionDialog(ICoreWebView2PermissionRequestedEventArgs* arguments) const {
    COREWEBVIEW2_PERMISSION_KIND kind = COREWEBVIEW2_PERMISSION_KIND_UNKNOWN_PERMISSION;
    PWSTR uri = nullptr;
    HRESULT result = arguments->get_PermissionKind(&kind);
    if (SUCCEEDED(result)) {
        result = arguments->get_Uri(&uri);
    }
    const wchar_t* name = PermissionName(kind);
    if (SUCCEEDED(result) && name) {
        std::wstring title = std::wstring(PRODUCT_NAME) + L" — " + GetNavigationHost(uri ? uri : L"");
        std::wstring message = T(TXT_ALLOW_PERMISSION);
        message += L"\n\n";
        message += name;
        if (MessageBoxW(GetAncestor(window, GA_ROOT), message.c_str(), title.c_str(),
                MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
            result = arguments->put_State(COREWEBVIEW2_PERMISSION_STATE_ALLOW);
        }
    }
    CoTaskMemFree(uri);
    return result;
}

/// Identifies dialog requests that belong to a failed navigation.
bool BrowserForm::IsNavigationError(const WebDialogRequest& request) {
    return !request.navigationStatus.empty();
}

/// Shows the pending error and acknowledges its status message.
void BrowserForm::ShowTabError(const WebDialogRequest& request) {
    bool navigation = IsNavigationError(request);
    MessageBoxW(GetAncestor(window, GA_ROOT), request.error.c_str(), PRODUCT_NAME, MB_OK | MB_ICONERROR);
    if (connectionStatus) {
        const std::wstring& message = navigation ? request.navigationStatus : request.error;
        connectionStatus->Acknowledge(message.c_str());
    }
    if (navigation && restorePrevious && navigationFailed && !closing && webView && policyInitialized) {
        RestorePreviousPage();
    }
}

/// Resumes queued WebView dialogs once the tab can display them.
void BrowserForm::ResumeWebDialogs() {
    if (showingWebDialog || closing) {
        return;
    }
    if (!webDialogs.empty()) {
        if (!PostMessageW(window, WebDialogMessage, 0, 0)) {
            DiagnoseWebDialog(L"Schedule next native web dialog", HRESULT_FROM_WIN32(GetLastError()));
            CloseWebDialogs();
        }
        return;
    }
    if (policy) {
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        if (client) {
            client->ResumeLogin();
        }
    }
}

/// Checks the tab selection and whether its window can display a dialog.
bool BrowserForm::CanShowWebDialog() const {
    return !closing && CanShowTabDialog(window);
}

/// Keeps one notification per save operation while the originating tab is in the background.
void BrowserForm::RequestSaveDialog(UINT message) {
    if (closing || !downloads) {
        return;
    }
    if (message == DownloadPromptMessage && !downloads->HasPendingPrompt()) {
        if (pendingPopup && downloads->CanClosePopup()) {
            ResolvePopup(false);
        }
        return;
    }
    BrowserForm* tab = popupOpener ? popupOpener.Get() : this;
    if (tab->closing) {
        ResolvePopup(false);
        return;
    }
    if (tab->CanShowWebDialog() && !tab->showingWebDialog && tab->webDialogs.empty()) {
        ShowSaveDialog(message, false);
        return;
    }
    if (message == DownloadPromptMessage) {
        downloads->DeferPrompts();
    }
    BrowserForm* popup = popupOpener ? this : nullptr;
    for (const WebDialogRequest& pending : tab->webDialogs) {
        if (pending.saveMessage == message && pending.popup.Get() == popup) {
            return;
        }
    }
    WebDialogRequest request;
    request.saveMessage = message;
    request.popup = popup;
    DiagnoseWebDialog(L"Queue save dialog", tab->QueueWebDialog(request));
}

/// Processes the completed save operation on the selected tab.
void BrowserForm::ShowSaveDialog(UINT message, bool deferred) {
    ComPtr<BrowserForm> lifetime(this);
    ComPtr<ConnectionStatus> currentStatus;
    if (popupOpener) {
        currentStatus = popupOpener->connectionStatus;
    } else {
        currentStatus = connectionStatus;
    }
    if (message == PAGE_SCREENSHOT_READY) {
        SaveScreenshot();
    } else if (message == WEB_IMAGE_SAVE_READY && contextMenu) {
        ComPtr<ContextMenu> menu = contextMenu;
        menu->PromptImage(currentStatus.Get(), deferred ? downloads.Get() : nullptr);
    } else if (message == PageImageReadyMessage && downloads) {
        downloads->PromptImage(deferred, currentStatus.Get());
    } else if (message == DownloadPromptMessage && downloads) {
        if (downloads->Prompt(pendingPopup, currentStatus.Get())) {
            ResolvePopup(false);
        }
    }
}

/// Displays the next queued native web dialog.
void BrowserForm::ShowNextWebDialog() {
    if (showingWebDialog || webDialogs.empty() || !CanShowWebDialog()) {
        return;
    }
    ComPtr<BrowserForm> lifetime(this);
    showingWebDialog = true;
    WebDialogRequest request = std::move(webDialogs.front());
    webDialogs.erase(webDialogs.begin());
    if (request.deferral) {
        HRESULT result;
        if (request.authentication) {
            result = ShowAuthenticationDialog(request);
        } else if (request.script) {
            result = ShowScriptDialog(request.script.Get());
        } else {
            result = ShowPermissionDialog(request.permission.Get());
        }
        DiagnoseWebDialog(L"Show native web dialog", result);
        DiagnoseWebDialog(L"Complete native web dialog", request.deferral->Complete());
    } else if (request.popup) {
        if (request.popup->pendingPopup && !request.popup->closing) {
            request.popup->ShowSaveDialog(request.saveMessage, true);
        }
    } else if (request.saveMessage) {
        ShowSaveDialog(request.saveMessage, true);
    } else {
        ShowTabError(request);
    }
    showingWebDialog = false;
    ResumeWebDialogs();
}

/// Releases pending web dialogs and removes registered event handlers.
void BrowserForm::CloseWebDialogs() {
    if (webView && authenticationDialogToken.value) {
        ComPtr<ICoreWebView2_10> authentication;
        HRESULT result = webView.As(&authentication);
        if (SUCCEEDED(result)) {
            result = authentication->remove_BasicAuthenticationRequested(authenticationDialogToken);
        }
        DiagnoseWebDialog(L"Remove authentication handler", result);
        authenticationDialogToken = {};
    }
    if (webView && scriptDialogToken.value) {
        HRESULT result = webView->remove_ScriptDialogOpening(scriptDialogToken);
        DiagnoseWebDialog(L"Remove script dialog handler", result);
        scriptDialogToken = {};
    }
    if (webView && permissionDialogToken.value) {
        HRESULT result = webView->remove_PermissionRequested(permissionDialogToken);
        DiagnoseWebDialog(L"Remove permission handler", result);
        permissionDialogToken = {};
    }
    for (const WebDialogRequest& request : webDialogs) {
        if (request.popup) {
            request.popup->ResolvePopup(false);
        } else if (request.deferral) {
            DiagnoseWebDialog(L"Cancel pending native web dialog", request.deferral->Complete());
        }
    }
    webDialogs.clear();
}

/// Reports an error from the browser dialog operation.
void BrowserForm::DiagnoseWebDialog(const wchar_t* operation, HRESULT result) {
    if (FAILED(result)) {
        wchar_t message[256] = {};
        swprintf_s(message, L"%s: 0x%08X", operation, static_cast<unsigned int>(result));
        LogNetworkDiagnostic(message);
    }
}

/// Detaches WebView handlers and releases the browser controller.
void BrowserForm::CloseBrowser() {
    PageInfoForm::Disconnect(webView.Get());
    PageStyles::Reset(pageStyles);
    closing = true;
    RevealNativeDocument();
    KillTimer(window, NavigationTimer);
    ResetTextPage();
    formSuggestions.Close();
    imageDrag.Close();
    if (screenshot) {
        screenshot->Close();
        screenshot.Reset();
    }
    if (favicon) {
        favicon->Close();
        favicon.Reset();
    }
    if (connectionStatus) {
        connectionStatus->Close();
        connectionStatus.Reset();
    }
    CloseWebDialogs();
    if (downloads) {
        downloads->Close();
        downloads.Reset();
    }
    if (policy) {
        policy->Close();
        policy.Reset();
    }
    CompletePopup();
    if (contextMenu) {
        contextMenu->Close();
        contextMenu.Reset();
    }
    if (controller) {
        Check(controller->Close(), T(TXT_SHUT_DOWN_WEBVIEW2));
    }
    webView.Reset();
    controller.Reset();
    environment.Reset();
}

/// Starts controller creation after the WebView environment becomes available.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(HRESULT result, ICoreWebView2Environment* created) {
    if (closing) {
        return S_OK;
    }
    if (FAILED(result)) {
        FailInitialization(L"Inicializace WebView2 Runtime", result);
        return S_OK;
    }
    if (!created || GetBrowserProfile().ForEnvironment(created) != &container) {
        FailInitialization(T(TXT_START_WEBVIEW2), E_ACCESSDENIED);
        return S_OK;
    }
    environment = created;
    result = environment->CreateCoreWebView2Controller(window, this);
    if (FAILED(result)) {
        FailInitialization(T(TXT_CREATE_WEBVIEW2), result);
    }
    return S_OK;
}

/// Initializes the browser page after its WebView controller is created.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(HRESULT result, ICoreWebView2Controller* created) {
    if (closing) {
        if (created) {
            created->Close();
        }
        return S_OK;
    }
    if (FAILED(result)) {
        FailInitialization(T(TXT_INITIALIZE_THE_WEB_VIEW), result);
        return S_OK;
    }
    controller = created;
    UpdateContentVisibility();
    UpdatePageBackground();
    result = controller->get_CoreWebView2(&webView);
    if (FAILED(result)) {
        FailInitialization(T(TXT_ATTACH_THE_WEB_VIEW), result);
        return S_OK;
    }
    if (clearingOnly) {
        result = BrowserFrame::ClearProfileData(pendingProfileClears, *this, true);
        if (result != S_OK) {
            Check(result, T(TXT_CLEAR_DATA));
            PostMessageW(window, WM_CLOSE, 0, 0);
        }
        return S_OK;
    }
    ComPtr<ICoreWebView2Settings> behavior;
    result = webView->get_Settings(&behavior);
    if (SUCCEEDED(result)) {
        result = behavior->put_IsBuiltInErrorPageEnabled(FALSE);
    }
    ComPtr<ICoreWebView2Settings4> formSettings;
    if (SUCCEEDED(result)) {
        result = behavior.As(&formSettings);
    }
    if (SUCCEEDED(result)) {
        result = formSettings->put_AreBrowserAcceleratorKeysEnabled(FALSE);
    }
    if (SUCCEEDED(result)) {
        result = formSettings->put_IsPasswordAutosaveEnabled(FALSE);
    }
    if (FAILED(result)) {
        FailInitialization(T(TXT_DISABLE_BROWSER_ERROR_PAGES), result);
        return S_OK;
    }
    SetMuted(muted);
    result = InitializeWebDialogs();
    if (FAILED(result)) {
        FailInitialization(T(TXT_NATIVE_DIALOG_SETTINGS), result);
        return S_OK;
    }
    policy = Microsoft::WRL::Make<RequestPolicy>(container);
    downloads = Microsoft::WRL::Make<DownloadManager>();
    if (!policy || !downloads) {
        FailInitialization(T(TXT_CREATE_NETWORK_PROTECTION), E_OUTOFMEMORY);
        return S_OK;
    }
    result = downloads->Initialize(webView.Get(), window, policy.Get());
    if (FAILED(result)) {
        FailInitialization(T(TXT_INITIALIZE_DOWNLOADS), result);
        return S_OK;
    }
    connectionStatus = Microsoft::WRL::Make<ConnectionStatus>();
    if (!connectionStatus) {
        FailInitialization(T(TXT_CREATE_THE_STATUS_BAR), E_OUTOFMEMORY);
        return S_OK;
    }
    Check(connectionStatus->Initialize(webView.Get(), status, window), T(TXT_ATTACH_THE_STATUS_BAR));
    connectionStatus->SetVisible(IsWindowVisible(window) && !IsIconic(GetAncestor(window, GA_ROOT)));
    if (favicon) {
        Check(favicon->Initialize(webView.Get(), window), T(TXT_TRACK_THE_SITE_ICON));
    }
    EventRegistrationToken token = {};
    Check(controller->add_ZoomFactorChanged(this, &token), T(TXT_CHANGE_ZOOM));
    ComPtr<ICoreWebView2_18> externalNavigation;
    result = webView.As(&externalNavigation);
    if (SUCCEEDED(result)) {
        result = externalNavigation->add_LaunchingExternalUriScheme(this, &token);
    }
    if (SUCCEEDED(result)) {
        result = webView->add_NavigationStarting(this, &token);
    }
    if (SUCCEEDED(result)) {
        result = webView->add_ContentLoading(this, &token);
    }
    if (SUCCEEDED(result)) {
        result = externalNavigation->add_DOMContentLoaded(this, &token);
    }
    if (SUCCEEDED(result)) {
        result = webView->add_NavigationCompleted(this, &token);
    }
    if (FAILED(result)) {
        FailInitialization(T(TXT_TRACK_SECURE_CONTENT_LOADING), result);
        return S_OK;
    }
    Check(webView->add_SourceChanged(this, &token), T(TXT_TRACK_THE_PAGE_ADDRESS));
    Check(webView->add_HistoryChanged(this, &token), T(TXT_TRACK_PAGE_HISTORY));
    Check(webView->add_DocumentTitleChanged(this, &token), T(TXT_TRACK_THE_PAGE_TITLE));
    Check(webView->add_WebMessageReceived(this, &token), T(TXT_CONNECT_VIDEO_CONTROLS));
    imageDrag.Initialize(webView.Get(), window);
    Check(webView->add_ContainsFullScreenElementChanged(this, &token), T(TXT_TRACK_FULL_SCREEN_MODE));
    Check(webView->add_NewWindowRequested(this, &token), T(TXT_TRACK_NEW_WINDOW_REQUESTS));
    Check(webView->add_ProcessFailed(this, &token), T(TXT_MONITOR_BROWSER_PROCESSES));
    Check(controller->add_AcceleratorKeyPressed(this, &token), T(TXT_REGISTER_KEYBOARD_SHORTCUTS));
    Layout();
    UpdateNavigation();
    contextMenu = Microsoft::WRL::Make<ContextMenu>();
    if (contextMenu) {
        formSuggestions.Initialize(window, controller.Get(), webView.Get(), contextMenu.Get(),
            GetBrowserSettings().formAutofill);
        result = contextMenu->Initialize(webView.Get(), controller.Get(), window, ContextState,
            BrowserFrame::OpenContextTarget, AddSaveTarget);
    } else {
        result = E_OUTOFMEMORY;
    }
    if (FAILED(result)) {
        FailInitialization(T(TXT_CONFIGURE_THE_CONTEXT_MENU), result);
    }
    return S_OK;
}

/// Restores the current document and its network permissions after an uncommitted navigation.
void BrowserForm::RestoreCurrentPage(const wchar_t* message) {
    RevealNativeDocument();
    navigationQueued = false;
    loading = false;
    activeNavigation = previousNavigation;
    if (activeNavigation) {
        if (!typedAddress.empty() && downloadAddress.empty()) {
            keepAddress = false;
        }
        navigationTarget = lastLoadedTab.address;
        pageHistory.NewNavigation();
        Check(policy->SetPageScript(navigationTarget), T(TXT_CONFIGURE_NETWORK_PROTECTION));
        textMode = policy->TextMode();
        imageDrag.Navigate(navigationTarget);
        connectionStatus->CompletePage();
    }
    UpdateSource(true, activeNavigation != 0);
    UpdateCaption();
    previousNavigation = 0;
    typedAddress.clear();
    if (nativeBlankBackground) {
        SetContentReady(false);
        UpdateContentVisibility();
        InvalidateViewport();
    }
    bool siteChanged = policy->GetSite() != previousNavigationSite;
    policy->SetSite(previousNavigationSite);
    policy->SetPage(navigationTarget);
    if (siteChanged) {
        policy->Apply();
    }
    PostMessageW(GetAncestor(window, GA_ROOT), NETWORK_EXCEPTION_SITE_CHANGED,
        reinterpret_cast<WPARAM>(window), 0);
    connectionStatus->End(message);
    UpdateNavigation();
    NotifyNavigationFinished();
}

/// Queues a native download and restores the page that was visible before the request.
void BrowserForm::QueueGopherDownload(const std::wstring& target, bool initiated) {
    bool entered = !typedAddress.empty();
    bool directory = GopherClient::IsScpDirectory(target);
    if (!directory) {
        RecordDownload(target);
    }
    HRESULT result = downloads->QueueGopher(target, entered, initiated);
    if (directory && SUCCEEDED(result) && (entered || restoringTab)) {
        downloadAddress = target;
    }
    RestoreCurrentPage();
    if (result != S_OK) {
        Check(result, T(TXT_DOWNLOADING_FILE));
        ResolvePopup(false);
    }
}

/// Validates and prepares an incoming navigation before content begins loading.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2NavigationStartingEventArgs* arguments) {
    PWSTR uri = nullptr;
    HRESULT result = arguments->get_Uri(&uri);
    if (FAILED(result) || !uri) {
        arguments->put_Cancel(TRUE);
        CoTaskMemFree(uri);
        if (FAILED(result)) {
            return result;
        }
        return E_UNEXPECTED;
    }
    bool externalFtp = _wcsnicmp(uri, L"ftp:", 4) == 0;
    std::wstring requested = GopherClient::DisplayAddress(uri);
    CoTaskMemFree(uri);
    RestoreSourceAddress(requested, navigationTarget);
    if (!policy || !policy->IsReady() || !navigationQueued && IsNativeSource(requested)) {
        arguments->put_Cancel(TRUE);
        ResolvePopup(false);
        return S_OK;
    }
    BOOL initiated = FALSE;
    result = arguments->get_IsUserInitiated(&initiated);
    if (!navigationQueued && (IsNativeAddress(navigationTarget) || IsNativeSource(navigationTarget))) {
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        if (FAILED(result)
                || !initiated
                || client && !client->AllowsFormTarget(requested)
                || !NativeText::IsSafeLink(NativeText::Utf8(requested), false)) {
            arguments->put_Cancel(TRUE);
            ResolvePopup(false);
            return S_OK;
        }
    }
    if (textPhase == TextPhase::Replacing && requested == navigationTarget) {
        result = policy->DisablePageScript();
        if (SUCCEEDED(result)) {
            result = arguments->get_NavigationId(&activeNavigation);
        }
        if (FAILED(result)) {
            arguments->put_Cancel(TRUE);
            CompleteTextPage(result);
            return S_OK;
        }
        textPhase = TextPhase::Rendering;
        CoverNativeDocument();
        return S_OK;
    }
    std::wstring target = BuildNavigationTarget(requested);
    if (!navigationQueued) {
        RememberLoadedTab();
    }
    if (IsInternalBrowserPage(requested)) {
        arguments->put_Cancel(TRUE);
        navigationTarget = target;
        FailNavigation();
        return S_OK;
    }
    if (navigationQueued && target != navigationTarget) {
        arguments->put_Cancel(TRUE);
        return S_OK;
    }
    BOOL redirected = FALSE;
    UINT64 navigation = 0;
    arguments->get_IsRedirected(&redirected);
    arguments->get_NavigationId(&navigation);
    if (!policy->AllowsNavigation(requested, initiated != FALSE, redirected != FALSE, navigation)) {
        arguments->put_Cancel(TRUE);
        RecordBlockedRequest(navigationTarget, requested, L"Navigace");
        SetStatus(T(TXT_NAVIGATION_TO_A_DIFFERENT_DOMAIN_WAS_BLOCKED_ALLOW), true);
        ResolvePopup(false);
        return S_OK;
    }
    if (NativeText::UsesNativeScheme(requested)) {
        if (target.empty() || !navigationQueued && !initiated) {
            arguments->put_Cancel(TRUE);
            ResolvePopup(false);
            return S_OK;
        }
        if (GopherClient::IsScpDirectory(target)) {
            arguments->put_Cancel(TRUE);
            downloads->SetRestoredAddress(restoringTab ? target : L"");
            restorePrevious = false;
            QueueGopherDownload(target, initiated != FALSE);
            restoringTab = false;
            return S_OK;
        }
        if (externalFtp || !navigationQueued && target.starts_with(FingerPrefix) && target != requested) {
            arguments->put_Cancel(TRUE);
            Navigate(target);
            return S_OK;
        }
    }
    RevealNativeDocument();
    KillTimer(window, NavigationTimer);
    ResetTextPage();
    result = policy->SetPageScript(requested);
    if (FAILED(result)) {
        arguments->put_Cancel(TRUE);
        navigationTarget = requested;
        std::wstring detail = NavigationResultDescription(result);
        FailNavigation(true, detail.c_str());
        return S_OK;
    }
    bool direct = navigationQueued;
    reloadTextMode = false;
    navigationQueued = false;
    navigationFailed = false;
    std::erase_if(webDialogs, IsNavigationError);
    contentErrorPage = false;
    if (!redirected) {
        if (!direct) {
            addressEdited = false;
            keepAddress = false;
            typedAddress.clear();
            downloadAddress.clear();
        }
        requestedAddress = direct ? navigationTarget : requested;
    }
    navigationTarget = requested;
    mediaState = MediaState::None;
    textMode = policy->TextMode();
    if (!reloadNative
            && pendingNativePage.mime.empty()
            && (IsNativeAddress(requested) || IsNativeSource(requested))) {
        pendingNativePage = GopherClient::CachedPage(requested, container.id);
    }
    reloadNative = false;
    if (textMode && IsWebAddress()) {
        textPhase = TextPhase::Loading;
    }
    historyEntry = -1;
    formSuggestions.Hide();
    imageDrag.Navigate(navigationTarget);
    restoredDocument = !pendingNativePage.mime.empty();
    policy->SetPage(navigationTarget, direct, redirected != FALSE, std::move(pendingNativePage));
    pendingNativePage = NativePageResponse{};
    if (!redirected) {
        downloads->SetRestoredAddress(restoringTab ? navigationTarget : L"");
        restoringTab = false;
    }
    PostMessageW(GetAncestor(window, GA_ROOT), NETWORK_EXCEPTION_SITE_CHANGED,
        reinterpret_cast<WPARAM>(window), 0);
    loading = true;
    if (redirected || direct && target != requested) {
        pageHistory.Redirect(requested);
    }
    activeNavigation = navigation;
    if (!IsNativeAddress(requested)
            && !IsNativeSource(requested)
            && !SetTimer(window, NavigationTimer, NetworkTimeout, nullptr)) {
        std::wstring detail = NavigationResultDescription(HRESULT_FROM_WIN32(GetLastError()));
        arguments->put_Cancel(TRUE);
        activeNavigation = 0;
        FailNavigation(true, detail.c_str());
        return S_OK;
    }
    if (connectionStatus) {
        bool directConnection = container.Connection().proxyMode == ProxyMode::Direct;
        connectionStatus->Begin(requested, restoredDocument, textMode, directConnection);
    }
    UpdateSource(false, redirected != FALSE);
    UpdateCaption();
    UpdateNavigation();
    return S_OK;
}

/// Updates the browser state when the new document begins loading.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2ContentLoadingEventArgs* arguments) {
    UINT64 navigation = 0;
    HRESULT result = arguments->get_NavigationId(&navigation);
    if (FAILED(result) || navigation != activeNavigation || navigationFailed) {
        return result;
    }
    previousNavigation = 0;
    visit = 0;
    if (!restoredTitle) {
        pageTitle.clear();
        UpdateCaption();
    }
    pageContent = PageContent::Unknown;
    PageInfoForm::Disconnect(webView.Get());
    imageDrag.Reset();
    ApplyImagePageStyle(webView.Get());
    UpdatePageBackground();
    textDisplayed = false;
    zoomNavigation = navigation;
    Check(pageZoom.Navigate(controller.Get(), navigationTarget), T(TXT_CHANGE_ZOOM));
    RefreshPageStatus();
    BOOL errorPage = TRUE;
    result = arguments->get_IsErrorPage(&errorPage);
    contentErrorPage = errorPage != FALSE;
    if (textPhase == TextPhase::Loading && policy->PreviewContent() != PageContent::Unknown) {
        ResetTextPage();
    }
    PageStyles::Reset(pageStyles);
    SetPageFeatures(0);
    if (FAILED(result)) {
        std::wstring detail = NavigationResultDescription(result);
        FailNavigation(true, detail.c_str());
    } else if (!errorPage && textPhase == TextPhase::Rendering && nativeCover) {
        CoverNativeDocument();
    } else if (errorPage || textPhase != TextPhase::None) {
        SetContentReady(false);
        UpdateContentVisibility();
        InvalidateViewport();
        if (!errorPage && textPhase == TextPhase::Loading) {
            KillTimer(window, NavigationTimer);
            if (!SetTimer(window, TextPageTimer, TextPageTimeout, nullptr)) {
                CompleteTextPage(HRESULT_FROM_WIN32(GetLastError()));
            }
        }
    } else {
        if (IsNativeAddress(navigationTarget) || IsNativeSource(navigationTarget)) {
            CoverNativeDocument();
        }
        SetContentReady(true);
        UpdateContentVisibility();
    }
    return S_OK;
}

/// Handles DOM readiness for the current navigation and its pending zoom and paint updates.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2DOMContentLoadedEventArgs* arguments) {
    UINT64 id = 0;
    HRESULT result = arguments->get_NavigationId(&id);
    if (SUCCEEDED(result) && id == zoomNavigation) {
        zoomNavigation = 0;
    }
    if (FAILED(result) || id != activeNavigation || contentErrorPage || navigationFailed) {
        return result;
    }
    ApplyMediaPageStyle();
    if (textPhase == TextPhase::None) {
        UpdateNativeIconScale();
        if (nativeCover) {
            ApplyPageStyle();
            WaitForNativePaint();
        }
    }
    return result;
}

/// Applies the navigation result and updates the address, history and status.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2NavigationCompletedEventArgs* arguments) {
    UINT64 navigation = 0;
    arguments->get_NavigationId(&navigation);
    if (navigation != activeNavigation) {
        return S_OK;
    }
    zoomNavigation = 0;
    BOOL success = FALSE;
    arguments->get_IsSuccess(&success);
    int httpStatus = 0;
    ComPtr<ICoreWebView2NavigationCompletedEventArgs2> response;
    HRESULT result = arguments->QueryInterface(IID_PPV_ARGS(&response));
    if (SUCCEEDED(result)) {
        result = response->get_HttpStatusCode(&httpStatus);
    }
    Check(result, T(TXT_READ_THE_NAVIGATION_HTTP_STATUS));
    if (!httpStatus && IsWebAddress() && policy) {
        httpStatus = policy->HttpStatus();
    }
    if (!httpStatus && IsWebAddress() && connectionStatus) {
        winrt::Windows::Data::Json::JsonObject document =
            connectionStatus->GetDocumentResponse(navigationTarget);
        if (document) {
            httpStatus = static_cast<int>(document.GetNamedNumber(L"status", 0));
        }
    }
    bool pageLoaded = !contentErrorPage && (success || httpStatus >= 400 && httpStatus <= 599);
    COREWEBVIEW2_WEB_ERROR_STATUS error = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
    if (!pageLoaded) {
        arguments->get_WebErrorStatus(&error);
        if (navigation == authenticationNavigation
            && (error == COREWEBVIEW2_WEB_ERROR_STATUS_VALID_AUTHENTICATION_CREDENTIALS_REQUIRED
                || error == COREWEBVIEW2_WEB_ERROR_STATUS_VALID_PROXY_AUTHENTICATION_REQUIRED)) {
            return S_OK;
        }
    }
    bool hasContent = httpStatus != 204 && httpStatus != 205 && httpStatus != 304;
    bool successful = !httpStatus || httpStatus >= 200 && httpStatus < 300;
    if (textPhase != TextPhase::None) {
        if (pageLoaded && hasContent && successful) {
            if (textPhase == TextPhase::Loading) {
                CaptureTextPage();
            } else if (textPhase == TextPhase::Rendering) {
                CompleteTextPage(S_OK);
            }
            return S_OK;
        }
        if (textPhase == TextPhase::Replacing && error == COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED) {
            return S_OK;
        }
        ResetTextPage();
    }
    if (error == COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_ABORTED
            && hasContent
            && !navigationFailed
            && !contentErrorPage) {
        if (mediaState == MediaState::Checking) {
            mediaState = MediaState::Interrupted;
            return S_OK;
        }
        pageLoaded = mediaState == MediaState::Ready;
    }
    if (!hasContent
            && !navigationFailed
            && !contentErrorPage
            && IsWebAddress()
            && policy
            && !policy->GetNavigationError(error)) {
        if (successful) {
            RememberAddress(navigationTarget);
            typedAddress.clear();
            container.visits.Record(navigationTarget, L"", nullptr);
        }
        RestoreCurrentPage(ConnectionStatus::HttpStatusMessage(httpStatus).c_str());
        ResolvePopup(false);
        return S_OK;
    }
    if (contentErrorPage && !navigationFailed && httpStatus >= 400 && httpStatus <= 599 && IsWebAddress()) {
        FailNavigation(true, ConnectionStatus::HttpStatusMessage(httpStatus).c_str());
        return S_OK;
    }
    if (pageLoaded && !successful) {
        connectionStatus->End(ConnectionStatus::HttpStatusMessage(httpStatus).c_str());
    }
    return CompleteNavigation(pageLoaded, error, hasContent && successful);
}

/// Completes the main request after the document type is known.
HRESULT BrowserForm::CompleteNavigation(bool pageLoaded, COREWEBVIEW2_WEB_ERROR_STATUS error,
        bool recordVisit) {
    if (!pageLoaded || navigationFailed) {
        RevealNativeDocument();
    } else if (nativeCover && !nativePaintPending) {
        ApplyPageStyle();
        WaitForNativePaint();
    }
    HRESULT gopherResult = S_OK;
    if (policy) {
        std::shared_ptr<GopherClient> gopher = policy->CurrentGopher();
        if (gopher && gopher->PageResult() == E_PENDING) {
            if (pageLoaded && !navigationFailed) {
                gopher->Deliver(webView.Get(), true);
                if (gopher->PageResult() == E_PENDING) {
                    return S_OK;
                }
            } else {
                policy->StopGopher();
                gopher.reset();
            }
        }
        if (gopher) {
            gopherResult = gopher->PageResult();
        }
    }
    FinishNavigation(gopherResult, pageLoaded, error, recordVisit);
    return S_OK;
}

/// Reads only the completed main document, never a linked feed, subframe or embedded image.
PageContent BrowserForm::ReadPageContent() const {
    if (IsNativeAddress(navigationTarget)) {
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        if (client) {
            return client->GetPageContent();
        }
        return PageContent::Unknown;
    }
    if (!IsWebAddress() || navigationTarget.starts_with(ViewSourcePrefix)) {
        return PageContent::Unknown;
    }
    PageContent preview = policy->PreviewContent();
    if (preview != PageContent::Unknown) {
        return preview;
    }
    winrt::Windows::Data::Json::JsonObject response = connectionStatus->GetDocumentResponse(navigationTarget);
    if (!response) {
        return PageContent::Unknown;
    }
    double statusCode = response.GetNamedNumber(L"status", 0);
    winrt::hstring mime = response.GetNamedString(L"mimeType", L"");
    if (statusCode < 200 || statusCode >= 300 || statusCode == 204 || statusCode == 205 || mime.empty()) {
        return PageContent::Unknown;
    }
    return PageContentFromMime(mime);
}

/// Completes the tab's navigation and updates its source, history and controls.
void BrowserForm::FinishNavigation(HRESULT gopherResult, bool pageLoaded, COREWEBVIEW2_WEB_ERROR_STATUS error,
        bool recordVisit) {
    NotifyNavigationFinished();
    loginServer.clear();
    loginUser.clear();
    loading = false;
    if (navigationFailed) {
        UpdateSource(false);
        UpdateNavigation();
        return;
    }
    bool mediaLoaded = pageLoaded && mediaState == MediaState::Ready;
    if (policy && !mediaLoaded && policy->GetNavigationError(error)) {
        if (error == COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN && connectionStatus) {
            error = connectionStatus->CertificateError();
        }
        FailNavigation(true, WebErrorDescription(error));
        return;
    }
    if (gopherResult == S_FALSE && IsNativeSource(navigationTarget)) {
        gopherResult = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }
    if (gopherResult == S_FALSE) {
        restorePrevious = false;
        QueueGopherDownload(navigationTarget);
        return;
    }
    if (FAILED(gopherResult)) {
        int statusCode = policy->HttpStatus();
        std::wstring detail;
        if (statusCode >= 400) {
            detail = ConnectionStatus::HttpStatusMessage(statusCode);
        }
        if (gopherResult == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            restorePrevious = false;
            nativeBlankBackground = true;
            RestoreCurrentPage(detail.empty() ? T(TXT_LOADING_STOPPED) : detail.c_str());
            ResolvePopup(false);
            return;
        }
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        if (client && detail.empty()) {
            detail = client->ServerStatus();
        }
        policy->StopGopher();
        if (detail.empty() && gopherResult == HRESULT_FROM_WIN32(ERROR_HANDLE_EOF)) {
            detail = T(TXT_THE_SERVER_CLOSED_THE_CONNECTION);
        }
        if (detail.empty()) {
            detail = NavigationResultDescription(gopherResult);
        }
        FailNavigation(true, detail.c_str());
        return;
    }
    if (pageLoaded) {
        std::shared_ptr<GopherClient> client;
        if (!restoredDocument && IsNativeAddress(navigationTarget)) {
            client = policy->CurrentGopher();
            if (client && !client->ServerStatus().empty()) {
                recordVisit = false;
            }
        }
        if (recordVisit) {
            keepAddress = false;
        }
        downloadAddress.clear();
        restorePrevious = false;
        BrowserFrame::BrowsingDataChanged();
        downloads->SetRestoredAddress(L"");
        restoredTitle = false;
        SetContentReady(true);
        if (client && recordVisit) {
            client->CachePage(navigationTarget);
        }
        if (!IsNativeAddress(navigationTarget)) {
            ApplyPageStyle();
        }
        UpdateContentVisibility();
        if (pageIconAvailable) {
            connectionStatus->CompletePage();
        }
        pageHistory.RestoreScroll(webView.Get(), navigationTarget);
        if (recordVisit || client) {
            UpdateNavigationStatus();
        }
        ReadPageFeatures(activeNavigation);
        if (!textDisplayed && !textMode && !IsNativeAddress(navigationTarget)) {
            PageStyles::Inspect(pageStyles, webView.Get(), GetAncestor(window, GA_ROOT));
        }
    } else if (error == COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED
            || error == COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_ABORTED) {
        restorePrevious = false;
        RevealNativeDocument();
        UpdateContentVisibility();
        connectionStatus->End(T(TXT_LOADING_STOPPED));
    } else {
        FailNavigation(true, WebErrorDescription(error));
        return;
    }
    UpdateSource(pageLoaded || previousNavigation != 0);
    UpdateTitle();
    if (pageLoaded && recordVisit) {
        pageContent = ReadPageContent();
        if (typedAddress.empty()) {
            HWND root = GetAncestor(window, GA_ROOT);
            BrowserFrame::UpdateBookmarkContent(root, navigationTarget, pageContent);
            if (requestedAddress != navigationTarget) {
                BrowserFrame::UpdateBookmarkContent(root, requestedAddress, pageContent);
            }
        } else {
            RememberAddress(navigationTarget);
        }
        visit = container.visits.Record(navigationTarget, pageTitle, favicon.Get());
    }
    if (pageLoaded) {
        typedAddress.clear();
    }
    UpdateNavigation();
    RequestHistory(0);
}

/// Stores the final address of a typed navigation and refreshes the address suggestions.
void BrowserForm::RememberAddress(const std::wstring& target) {
    if (typedAddress.empty() || IsBlankPage(target)) {
        return;
    }
    BrowserContainer& profile = container;
    RememberBrowserHistory(profile.addressHistory, target, typedAddress);
    addressSuggestions.SetHistory(profile.addressHistory);
    if (!addressFocused) {
        PopulateBrowserHistory(addressCombo, profile.addressHistory);
    }
}

/// Records a download response and decides whether its address should replace the displayed page address.
bool BrowserForm::RecordDownload(const std::wstring& target) {
    if (connectionStatus && (target.starts_with(L"https://") || target.starts_with(L"http://"))) {
        winrt::Windows::Data::Json::JsonObject response = connectionStatus->GetDocumentResponse(target);
        if (response) {
            double statusCode = response.GetNamedNumber(L"status", 0);
            if (statusCode && (statusCode < 200 || statusCode >= 300)) {
                return false;
            }
        }
    }
    container.visits.Record(target, L"", nullptr);
    if (target != navigationTarget && (!policy || target != policy->GetPage())) {
        return false;
    }
    if (connectionStatus) {
        connectionStatus->SetMessage(L"");
    }
    bool entered = !typedAddress.empty();
    if (entered) {
        RememberAddress(target);
        keepAddress = typedAddress == target;
        typedAddress.clear();
    } else if (previousNavigation || contentReady) {
        return false;
    }
    downloadAddress = target;
    UpdateSource(false);
    return entered;
}

/// Keeps the loading status visible until the document is ready and the cover has been removed.
void BrowserForm::UpdateNavigationStatus() {
    if (loading || navigationQueued || navigationFailed || !contentReady || !connectionStatus) {
        return;
    }
    if (nativeCover) {
        if (!restoredDocument) {
            connectionStatus->SetProgress(TXT_NAVIGATION_LOADING);
        }
        return;
    }
    if (IsNativeAddress(navigationTarget)) {
        std::shared_ptr<GopherClient> client = policy->CurrentGopher();
        if (client && !client->ServerStatus().empty()) {
            connectionStatus->End(client->ServerStatus().c_str());
            return;
        }
    }
    connectionStatus->End(T(TXT_NAVIGATION_COMPLETE));
}

/// Handles requests to launch an external scheme and updates popup state.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2LaunchingExternalUriSchemeEventArgs* arguments) {
    HRESULT result = arguments->put_Cancel(TRUE);
    if (closing || textPhase != TextPhase::None) {
        return result;
    }
    PWSTR requested = nullptr;
    if (SUCCEEDED(result)) {
        result = arguments->get_Uri(&requested);
    }
    if (FAILED(result) || !requested) {
        CoTaskMemFree(requested);
        return FAILED(result) ? result : E_UNEXPECTED;
    }
    if (textDisplayed || IsNativeAddress(navigationTarget) || IsNativeSource(navigationTarget)) {
        BOOL initiated = FALSE;
        result = arguments->get_IsUserInitiated(&initiated);
        std::wstring_view link(requested);
        if (FAILED(result)
                || !initiated
                || link.size() > NativeText::MaximumAddressLength
                || !link.starts_with(L"mailto:") && !NativeText::UsesNativeScheme(link)) {
            CoTaskMemFree(requested);
            return S_OK;
        }
    }
    if (NativeText::UsesNativeScheme(requested) && !IsGopherAddress(requested)) {
        BOOL initiated = FALSE;
        arguments->get_IsUserInitiated(&initiated);
        std::wstring target = BuildNavigationTarget(requested);
        CoTaskMemFree(requested);
        if (initiated
                && !target.empty()
                && policy
                && policy->IsReady()
                && policy->AllowsLink(target, true)
                && !navigationQueued) {
            Navigate(target);
        } else {
            ResolvePopup(false);
        }
        return S_OK;
    }
    if (NativeText::UsesNativeScheme(requested)
            || std::wstring_view(requested).starts_with(FtpScheme)
            || IsNativeSource(GopherClient::DisplayAddress(requested))) {
        CoTaskMemFree(requested);
        FailNavigation();
        return S_OK;
    }
    RestoreCurrentPage();
    ResolvePopup(false);
    if (SUCCEEDED(result)) {
        SHELLEXECUTEINFOW action = {};
        action.cbSize = sizeof(action);
        action.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
        action.hwnd = GetAncestor(window, GA_ROOT);
        action.lpVerb = L"open";
        action.lpFile = requested;
        action.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&action)) {
            result = HRESULT_FROM_WIN32(GetLastError());
        }
    }
    CoTaskMemFree(requested);
    if (FAILED(result)) {
        wchar_t diagnostic[96] = {};
        swprintf_s(diagnostic, L"External URI system handler failed: HRESULT 0x%08X",
            static_cast<unsigned int>(result));
        LogNetworkDiagnostic(diagnostic);
    }
    return S_OK;
}

/// Synchronizes the address field when the WebView source changes.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*, ICoreWebView2SourceChangedEventArgs* args) {
    std::wstring previous = navigationTarget;
    UpdateSource();
    BOOL document = TRUE;
    if (visit
            && previous != navigationTarget
            && SUCCEEDED(args->get_IsNewDocument(&document))
            && !document) {
        visit = container.visits.Record(navigationTarget, pageTitle, favicon.Get());
    }
    UpdateNavigation();
    return S_OK;
}

/// Updates browser chrome after a WebView state notification.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*, IUnknown*) {
    if (closing) {
        return S_OK;
    }
    UpdateTitle();
    UpdateNavigation();
    UpdateFullScreenElement();
    if (!loading && !navigationQueued) {
        RequestHistory(0);
    }
    return S_OK;
}

/// Handles a page request to open a new window or tab.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2NewWindowRequestedEventArgs* arguments) {
    HRESULT result = arguments->put_Handled(TRUE);
    if (textPhase != TextPhase::None) {
        return result;
    }
    if (FAILED(result)) {
        ReportError(T(TXT_ACCEPT_A_NEW_TAB_REQUEST), result);
        return S_OK;
    }
    PWSTR requested = nullptr;
    result = arguments->get_Uri(&requested);
    std::wstring destination = GopherClient::DisplayAddress(SUCCEEDED(result) && requested ? requested : L"");
    CoTaskMemFree(requested);
    BOOL initiated = FALSE;
    result = arguments->get_IsUserInitiated(&initiated);
    if (textDisplayed || IsNativeAddress(navigationTarget) || IsNativeSource(navigationTarget)) {
        if (FAILED(result) || !initiated) {
            return S_OK;
        }
        if (destination.starts_with(L"file:///")) {
            if (BrowserFrame::OpenTab(GetAncestor(window, GA_ROOT), destination, true, &container)) {
                return S_OK;
            }
            return E_FAIL;
        }
        if (!NativeText::IsSafeLink(NativeText::Utf8(destination), false)) {
            return S_OK;
        }
    }
    if (IsNativeAddress(destination) || IsNativeSource(destination)) {
        std::wstring target = BuildNavigationTarget(destination);
        if (!initiated
                || target.empty()
                || !policy
                || !policy->AllowsLink(target, true)
                || IsNativeSource(target)) {
            return S_OK;
        }
        if (GopherClient::IsScpDirectory(target)) {
            Check(downloads->QueueGopher(target, false, true), T(TXT_DOWNLOADING_FILE));
            return S_OK;
        }
        bool background = GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MBUTTON) < 0;
        bool activate = !background || GetKeyState(VK_SHIFT) < 0;
        if (BrowserFrame::OpenTab(GetAncestor(window, GA_ROOT), target, activate, &container)) {
            return S_OK;
        }
        return E_FAIL;
    }
    if (!GetNavigationHost(destination).empty()
            && (!policy || !policy->AllowsLink(destination, initiated != FALSE))) {
        RecordBlockedRequest(navigationTarget, destination, L"Navigace");
        SetStatus(T(TXT_NAVIGATION_TO_A_DIFFERENT_DOMAIN_WAS_BLOCKED_ALLOW), true);
        return S_OK;
    }
    ComPtr<BrowserForm> browser = Microsoft::WRL::Make<BrowserForm>(container);
    if (!browser) {
        ReportError(T(TXT_CREATE_A_POP_UP_WINDOW), E_OUTOFMEMORY);
        return S_OK;
    }
    result = arguments->GetDeferral(&browser->popupDeferral);
    if (FAILED(result)) {
        ReportError(T(TXT_DEFER_THE_NEW_WINDOW_REQUEST), result);
        return S_OK;
    }
    browser->popupRequest = arguments;
    browser->pendingPopup = !destination.empty() && !IsBlankPage(destination);
    if (browser->pendingPopup) {
        browser->popupOpener = this;
    }
    std::wstring host = CanonicalDomain(destination);
    if (host.empty() && _wcsnicmp(destination.c_str(), L"file:", 5) != 0) {
        browser->inheritedSite = policy ? policy->GetSite() : L"";
    } else {
        browser->inheritedSite = RegistrableDomain(host);
    }
    bool background = GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MBUTTON) < 0;
    bool activate = !background || GetKeyState(VK_SHIFT) < 0;
    HWND root = GetAncestor(window, GA_ROOT);
    if (!BrowserFrame::AddPopup(root, browser.Get(), environment.Get(), activate, browser->pendingPopup)) {
        browser->CompletePopup();
    }
    return S_OK;
}

/// Routes WebView keyboard shortcuts to the browser frame.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2Controller*,
        ICoreWebView2AcceleratorKeyPressedEventArgs* arguments) {
    COREWEBVIEW2_KEY_EVENT_KIND kind = COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN;
    arguments->get_KeyEventKind(&kind);
    UINT key = 0;
    arguments->get_VirtualKey(&key);
    if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_UP || kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_UP) {
        if (key == VK_CONTROL || key == 'W') {
            ResumeWebDialogs();
        }
        return S_OK;
    }
    if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN || kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) {
        COREWEBVIEW2_PHYSICAL_KEY_STATUS physical = {};
        arguments->get_PhysicalKeyStatus(&physical);
        bool arrow = key == VK_LEFT || key == VK_RIGHT || key == VK_UP;
        bool alt = physical.IsMenuKeyDown || arrow && kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN;
        UINT command = GetKeyCommand(key, alt);
        if (command) {
            arguments->put_Handled(TRUE);
            if (!physical.WasKeyDown || CanRepeatCommand(command)) {
                HWND target;
                if (command == ID_TAB_CLOSE) {
                    target = GetAncestor(window, GA_ROOT);
                } else {
                    target = window;
                }
                PostMessageW(target, WM_COMMAND, command, 0);
            }
        }
    }
    return S_OK;
}

/// Reports WebView process failures and cleans up interrupted initialization.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2*,
        ICoreWebView2ProcessFailedEventArgs* arguments) {
    COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
    arguments->get_ProcessFailedKind(&kind);
    std::wstring diagnostic = L"WebView2 process event: " + std::to_wstring(static_cast<int>(kind));
    LogNetworkDiagnostic(diagnostic);
    OutputDebugStringW(diagnostic.c_str());
    if (kind != COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED
            && kind != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED
            && kind != COREWEBVIEW2_PROCESS_FAILED_KIND_FRAME_RENDER_PROCESS_EXITED) {
        return S_OK;
    }
    RememberLoadedTab();
    previousNavigation = 0;
    FailNavigation(true, T(TXT_A_BROWSER_ENGINE_PROCESS_FAILED));
    if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED) {
        formSuggestions.Close();
        Check(controller->Close(), T(TXT_CLOSE_THE_FAILED_WEBVIEW2_INSTANCE));
        webView.Reset();
        controller.Reset();
        environment.Reset();
    }
    UpdateFullScreenElement();
    loading = false;
    UpdateNavigation();
    return S_OK;
}

/// Requests navigation to another entry in the tab's history.
void BrowserForm::RequestHistory(int direction) {
    if (direction != 0
        && (!webView
            || !policyInitialized
            || !firstNavigationFinished
            || !historyPending && !loading && pageHistory.CanGo(direction))) {
        NavigateHistory(direction);
        return;
    }
    if (!webView || !policyInitialized || !firstNavigationFinished) {
        return;
    }
    historyDirection += direction;
    historyDirty = true;
    if (!historyPending) {
        historyPending = true;
        historyDirty = false;
        HRESULT result = webView->CallDevToolsProtocolMethod(L"Page.getNavigationHistory", L"{}", this);
        if (FAILED(result)) {
            historyPending = false;
            historyDirection = 0;
            Check(result, T(TXT_LOAD_HISTORY));
        }
    }
}

/// Handles the DevTools result for the pending browser operation.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(HRESULT result, LPCWSTR json) {
    int direction = historyDirection;
    bool refresh = historyDirty;
    historyDirection = 0;
    historyPending = false;
    historyDirty = false;
    if (closing || !webView) {
        return S_OK;
    }
    if (discardHistory) {
        discardHistory = false;
        RequestHistory(direction);
        return S_OK;
    }
    if (FAILED(result)) {
        Check(result, T(TXT_LOAD_HISTORY));
        return S_OK;
    }
    try {
        using namespace winrt::Windows::Data::Json;
        JsonObject history = JsonObject::Parse(json);
        JsonArray entries = history.GetNamedArray(L"entries");
        int index = static_cast<int>(history.GetNamedNumber(L"currentIndex"));
        std::vector<PageHistoryEntry> items;
        for (const IJsonValue& value : entries) {
            JsonObject entry = value.GetObject();
            PageHistoryEntry item;
            item.identifier = static_cast<int>(entry.GetNamedNumber(L"id"));
            item.address = GopherClient::DisplayAddress(std::wstring(entry.GetNamedString(L"url")));
            RestoreSourceAddress(item.address, entry.GetNamedString(L"userTypedURL", L""));
            items.push_back(item);
        }
        pageHistory.Update(items, index);
        UpdateNavigation();
        if (direction != 0) {
            NavigateHistory(direction);
        }
    } catch (const winrt::hresult_error& error) {
        Check(error.code(), T(TXT_PROCESS_HISTORY));
    }
    if (refresh) {
        RequestHistory(0);
    }
    return S_OK;
}

/// Routes messages from the active document to the relevant browser feature.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(ICoreWebView2* sender,
        ICoreWebView2WebMessageReceivedEventArgs* arguments) {
    PWSTR message = nullptr;
    PWSTR source = nullptr;
    HRESULT result = arguments->TryGetWebMessageAsString(&message);
    if (SUCCEEDED(result)) {
        result = arguments->get_Source(&source);
    }
    if (SUCCEEDED(result) && message && source && wcsncmp(message, L"scroll:", 7) == 0) {
        pageHistory.RecordScroll(GopherClient::DisplayAddress(source), message);
        CoTaskMemFree(source);
        CoTaskMemFree(message);
        return S_OK;
    }
    if (SUCCEEDED(result) && message && policy && policy->IsBackspaceMessage(message, source)) {
        CoTaskMemFree(source);
        CoTaskMemFree(message);
        if (IsWindowVisible(window)) {
            RequestHistory(-1);
        }
        return S_OK;
    }
    if (SUCCEEDED(result)
            && message
            && (formSuggestions.HandleMessage(message, source) || imageDrag.HandleMessage(message, source))) {
        CoTaskMemFree(source);
        CoTaskMemFree(message);
        return S_OK;
    }
    if (SUCCEEDED(result)
            && message
            && wcsncmp(message, L"enhancer:", 9) == 0
            && source
            && !textMode
            && !textDisplayed
            && navigationTarget == source
            && navigationTarget.starts_with(L"https://www.youtube.com/")) {
        try {
            using namespace winrt::Windows::Data::Json;
            JsonObject request = JsonObject::Parse(message + 9);
            winrt::hstring command = request.GetNamedString(L"message");
            if (command == L"webscape-script") {
                winrt::hstring code = request.GetNamedString(L"code");
                result = sender->ExecuteScript(code.c_str(), nullptr);
            } else if (command == L"webscape-open") {
                std::wstring target(request.GetNamedString(L"url"));
                if (BrowserFrame::OpenTab(GetAncestor(window, GA_ROOT), target, true, &container)) {
                    result = S_OK;
                } else {
                    result = E_FAIL;
                }
            }
        } catch (const winrt::hresult_error& failure) {
            result = failure.code();
        }
    }
    CoTaskMemFree(source);
    CoTaskMemFree(message);
    if (FAILED(result)) {
        LogNetworkDiagnostic(T(TXT_ENHANCER_COMMAND_FAILED) + std::to_wstring(result));
    }
    return S_OK;
}

/// Handles the result from the WebView Save As operation.
HRESULT STDMETHODCALLTYPE BrowserForm::Invoke(HRESULT result, COREWEBVIEW2_SAVE_AS_UI_RESULT saved) {
    if (saved == COREWEBVIEW2_SAVE_AS_UI_RESULT_CANCELLED
            || result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return S_OK;
    }
    if (SUCCEEDED(result) && saved != COREWEBVIEW2_SAVE_AS_UI_RESULT_SUCCESS) {
        result = E_FAIL;
    }
    Check(result, T(TXT_SAVE_THE_PAGE));
    return S_OK;
}
