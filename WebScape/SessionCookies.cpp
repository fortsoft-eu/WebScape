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

#include "SessionCookies.h"
#include "WebScape.h"
#include "NetworkLog.h"
#include <shlobj.h>
#include <wincrypt.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <vector>

#pragma comment(lib, "Crypt32.lib")

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;
using CookieTextGetter = HRESULT(STDMETHODCALLTYPE ICoreWebView2Cookie::*)(LPWSTR*);

static ComPtr<SessionCookies> SharedSession;

/// Reads a string property of a WebView cookie into an owned value.
static HRESULT CookieText(ICoreWebView2Cookie* cookie, CookieTextGetter getter, std::wstring& value) {
    PWSTR text = nullptr;
    HRESULT result = (cookie->*getter)(&text);
    if (SUCCEEDED(result)) {
        value = text ? text : L"";
    }
    CoTaskMemFree(text);
    return result;
}

/// Serializes the supported properties of a session cookie.
static HRESULT SerializeCookie(ICoreWebView2Cookie* cookie, JsonObject& record) {
    std::wstring name;
    std::wstring value;
    std::wstring domain;
    std::wstring path;
    BOOL secure = FALSE;
    BOOL httpOnly = FALSE;
    COREWEBVIEW2_COOKIE_SAME_SITE_KIND sameSite = COREWEBVIEW2_COOKIE_SAME_SITE_KIND_NONE;
    HRESULT result = CookieText(cookie, &ICoreWebView2Cookie::get_Name, name);
    if (SUCCEEDED(result)) {
        result = CookieText(cookie, &ICoreWebView2Cookie::get_Value, value);
    }
    if (SUCCEEDED(result)) {
        result = CookieText(cookie, &ICoreWebView2Cookie::get_Domain, domain);
    }
    if (SUCCEEDED(result)) {
        result = CookieText(cookie, &ICoreWebView2Cookie::get_Path, path);
    }
    if (SUCCEEDED(result)) {
        result = cookie->get_IsSecure(&secure);
    }
    if (SUCCEEDED(result)) {
        result = cookie->get_IsHttpOnly(&httpOnly);
    }
    if (SUCCEEDED(result)) {
        result = cookie->get_SameSite(&sameSite);
    }
    if (SUCCEEDED(result)) {
        record.SetNamedValue(L"name", JsonValue::CreateStringValue(name));
        record.SetNamedValue(L"value", JsonValue::CreateStringValue(value));
        record.SetNamedValue(L"domain", JsonValue::CreateStringValue(domain));
        record.SetNamedValue(L"path", JsonValue::CreateStringValue(path));
        record.SetNamedValue(L"secure", JsonValue::CreateBooleanValue(secure != FALSE));
        record.SetNamedValue(L"httpOnly", JsonValue::CreateBooleanValue(httpOnly != FALSE));
        record.SetNamedValue(L"sameSite", JsonValue::CreateNumberValue(sameSite));
    }
    return result;
}

/// Initializes the WebView cookie manager and restores the saved session.
HRESULT SessionCookies::Initialize(ICoreWebView2* browser) {
    if (manager) {
        return S_OK;
    }
    ComPtr<ICoreWebView2_2> extended;
    HRESULT result = browser->QueryInterface(IID_PPV_ARGS(&extended));
    if (SUCCEEDED(result)) {
        result = extended->get_CookieManager(&manager);
    }
    PWSTR localData = nullptr;
    if (SUCCEEDED(result)) {
        result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localData);
    }
    if (SUCCEEDED(result)) {
        std::wstring directory = std::wstring(localData) + L"\\" PRODUCT_PATH;
        int created = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
        if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS) {
            result = HRESULT_FROM_WIN32(created);
        } else {
            path = directory + L"\\SessionCookies.dat";
            result = Restore();
        }
    }
    CoTaskMemFree(localData);
    return result;
}

/// Restores previously saved session cookies into WebView.
HRESULT SessionCookies::Restore() {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND) {
            return S_OK;
        }
        return HRESULT_FROM_WIN32(error);
    }
    LARGE_INTEGER size = {};
    HRESULT result = S_OK;
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 32 * 1024 * 1024) {
        result = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    std::vector<BYTE> encrypted;
    if (SUCCEEDED(result)) {
        encrypted.resize(static_cast<size_t>(size.QuadPart));
        DWORD read = 0;
        if (!ReadFile(file, encrypted.data(), static_cast<DWORD>(encrypted.size()), &read, nullptr)
                || read != encrypted.size()) {
            result = HRESULT_FROM_WIN32(ERROR_READ_FAULT);
        }
    }
    CloseHandle(file);
    DATA_BLOB input = { static_cast<DWORD>(encrypted.size()), encrypted.data() };
    DATA_BLOB output = {};
    if (SUCCEEDED(result)
        && !CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    if (SUCCEEDED(result)) {
        try {
            std::string text(reinterpret_cast<char*>(output.pbData), output.cbData);
            JsonArray cookies = JsonArray::Parse(winrt::to_hstring(text));
            for (UINT index = 0; index < cookies.Size(); ++index) {
                JsonObject record = cookies.GetObjectAt(index);
                ComPtr<ICoreWebView2Cookie> cookie;
                result = manager->CreateCookie(record.GetNamedString(L"name").c_str(),
                    record.GetNamedString(L"value").c_str(), record.GetNamedString(L"domain").c_str(),
                    record.GetNamedString(L"path").c_str(), &cookie);
                if (SUCCEEDED(result)) {
                    result = cookie->put_Expires(-1);
                }
                if (SUCCEEDED(result)) {
                    result = cookie->put_IsSecure(record.GetNamedBoolean(L"secure"));
                }
                if (SUCCEEDED(result)) {
                    result = cookie->put_IsHttpOnly(record.GetNamedBoolean(L"httpOnly"));
                }
                if (SUCCEEDED(result)) {
                    double stored = record.GetNamedNumber(L"sameSite");
                    COREWEBVIEW2_COOKIE_SAME_SITE_KIND sameSite =
                        static_cast<COREWEBVIEW2_COOKIE_SAME_SITE_KIND>(stored);
                    result = cookie->put_SameSite(sameSite);
                }
                if (SUCCEEDED(result)) {
                    result = manager->AddOrUpdateCookie(cookie.Get());
                }
                if (FAILED(result)) {
                    break;
                }
            }
        } catch (const winrt::hresult_error& error) {
            result = error.code();
        }
    }
    if (output.pbData) {
        SecureZeroMemory(output.pbData, output.cbData);
        LocalFree(output.pbData);
    }
    return result;
}

/// Writes the current session cookies to protected local storage.
HRESULT SessionCookies::Save(ICoreWebView2CookieList* cookies) {
    JsonArray records;
    UINT count = 0;
    HRESULT result = cookies->get_Count(&count);
    try {
        for (UINT index = 0; SUCCEEDED(result) && index < count; ++index) {
            ComPtr<ICoreWebView2Cookie> cookie;
            result = cookies->GetValueAtIndex(index, &cookie);
            BOOL session = FALSE;
            if (SUCCEEDED(result)) {
                result = cookie->get_IsSession(&session);
            }
            if (SUCCEEDED(result) && session) {
                JsonObject record;
                result = SerializeCookie(cookie.Get(), record);
                if (SUCCEEDED(result)) {
                    records.Append(record);
                }
            }
        }
        if (FAILED(result)) {
            return result;
        }
        std::string text = winrt::to_string(records.Stringify());
        DATA_BLOB input = { static_cast<DWORD>(text.size()), reinterpret_cast<BYTE*>(text.data()) };
        DATA_BLOB output = {};
        if (!CryptProtectData(&input, PRODUCT_NAME L" session cookies", nullptr, nullptr, nullptr,
                CRYPTPROTECT_UI_FORBIDDEN, &output)) {
            result = HRESULT_FROM_WIN32(GetLastError());
        }
        SecureZeroMemory(text.data(), text.size());
        if (FAILED(result)) {
            return result;
        }
        std::wstring temporary = path + L".tmp";
        HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            result = HRESULT_FROM_WIN32(GetLastError());
        } else {
            DWORD written = 0;
            if (!WriteFile(file, output.pbData, output.cbData, &written, nullptr)
                    || written != output.cbData
                    || !FlushFileBuffers(file)) {
                result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
            }
            CloseHandle(file);
        }
        LocalFree(output.pbData);
        if (SUCCEEDED(result)
            && !MoveFileExW(temporary.c_str(), path.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            result = HRESULT_FROM_WIN32(GetLastError());
        }
        if (FAILED(result)) {
            DeleteFileW(temporary.c_str());
        }
    } catch (const winrt::hresult_error& error) {
        result = error.code();
    }
    return result;
}

/// Deletes the WebView cookies and removes their saved session copy.
HRESULT SessionCookies::Clear() {
    if (!manager || closingOwner) {
        return E_PENDING;
    }
    HRESULT result = manager->DeleteAllCookies();
    if (SUCCEEDED(result) && !path.empty() && !DeleteFileW(path.c_str())) {
        DWORD error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND) {
            return HRESULT_FROM_WIN32(error);
        }
    }
    return result;
}

/// Requests cookie removal through the active shared browser session.
HRESULT ClearBrowserCookies() {
    if (!SharedSession) {
        return E_PENDING;
    }
    return SharedSession->Clear();
}

/// Requests the session cookie list before closing the browser window.
bool SessionCookies::SaveBeforeClose(HWND owner) {
    if (!manager) {
        return true;
    }
    if (closingOwner) {
        return false;
    }
    closingOwner = owner;
    HRESULT result = manager->GetCookies(L"", this);
    if (FAILED(result)) {
        Invoke(result, nullptr);
    }
    return false;
}

/// Saves the returned cookies and notifies the waiting window.
HRESULT STDMETHODCALLTYPE SessionCookies::Invoke(HRESULT result, ICoreWebView2CookieList* cookies) {
    if (SUCCEEDED(result)) {
        result = Save(cookies);
    }
    if (FAILED(result)) {
        std::wstring diagnostic = L"Saving the login session failed: "
            + std::to_wstring(static_cast<unsigned long>(result));
        LogNetworkDiagnostic(diagnostic);
        OutputDebugStringW(diagnostic.c_str());
    }
    HWND owner = closingOwner;
    closingOwner = nullptr;
    if (owner && IsWindow(owner)) {
        PostMessageW(owner, SessionCookiesSavedMessage, 0, static_cast<LPARAM>(result));
    }
    return S_OK;
}

/// Releases the WebView cookie manager and any pending close notification.
void SessionCookies::Close() {
    closingOwner = nullptr;
    manager.Reset();
}

/// Initializes session cookie persistence for the application.
HRESULT InitializeSessionCookies(ICoreWebView2* browser) {
    if (!SharedSession) {
        SharedSession = Microsoft::WRL::Make<SessionCookies>();
    }
    if (SharedSession) {
        return SharedSession->Initialize(browser);
    }
    return E_OUTOFMEMORY;
}

/// Starts saving session cookies before closing the supplied window.
bool SaveSessionCookiesBeforeClose(HWND owner) {
    return !SharedSession || SharedSession->SaveBeforeClose(owner);
}

/// Releases the application's session cookie persistence instance.
void CloseSessionCookies() {
    if (SharedSession) {
        SharedSession->Close();
        SharedSession.Reset();
    }
}
