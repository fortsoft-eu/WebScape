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

#include "SessionCookies.h"
#include "BrowserProfile.h"
#include <map>
#include "WebScape.h"
#include "NetworkLog.h"
#include <shlobj.h>
#include <wincrypt.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <vector>

#pragma comment(lib, "Crypt32.lib")

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Xml::Dom;
using CookieTextGetter = HRESULT(STDMETHODCALLTYPE ICoreWebView2Cookie::*)(LPWSTR*);

using CookieSessions = std::map<std::wstring, ComPtr<SessionCookies>>;
static CookieSessions sessions;
static size_t pendingSaves = 0;
static HRESULT saveResult = S_OK;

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
static HRESULT SerializeCookie(ICoreWebView2Cookie* cookie, XmlElement& record) {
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
        record.SetAttribute(L"name", name);
        record.SetAttribute(L"value", value);
        record.SetAttribute(L"domain", domain);
        record.SetAttribute(L"path", path);
        record.SetAttribute(L"secure", secure ? L"1" : L"0");
        record.SetAttribute(L"httpOnly", httpOnly ? L"1" : L"0");
        record.SetAttribute(L"sameSite", std::to_wstring(sameSite));
    }
    return result;
}

/// Initializes the WebView cookie manager and restores the saved session.
HRESULT SessionCookies::Initialize(ICoreWebView2* browser, const std::wstring& directory, bool restore) {
    if (manager) {
        return S_OK;
    }
    ComPtr<ICoreWebView2_2> extended;
    HRESULT result = browser->QueryInterface(IID_PPV_ARGS(&extended));
    if (SUCCEEDED(result)) {
        result = extended->get_CookieManager(&manager);
    }
    if (SUCCEEDED(result)) {
        int created = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
        if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS) {
            result = HRESULT_FROM_WIN32(created);
        } else {
            path = directory + L"\\Cookies.xml";
            if (restore) {
                result = Restore();
            }
        }
    }
    return result;
}

/// Restores previously saved session cookies into WebView.
HRESULT SessionCookies::Restore() {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES
            && GetLastError() == ERROR_FILE_NOT_FOUND) {
        return S_OK;
    }
    XmlDocument document;
    HRESULT result = LoadXmlFile(path, document);
    if (FAILED(result)) {
        return result;
    }
    std::vector<BYTE> encrypted;
    try {
        XmlElement root = document.DocumentElement();
        if (!root || root.NodeName() != L"Session") {
            return E_INVALIDARG;
        }
        winrt::hstring data = root.InnerText();
        DWORD length = 0;
        if (!CryptStringToBinaryW(data.c_str(), data.size(), CRYPT_STRING_BASE64, nullptr, &length,
                nullptr, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        encrypted.resize(length);
        if (!CryptStringToBinaryW(data.c_str(), data.size(), CRYPT_STRING_BASE64, encrypted.data(), &length,
                nullptr, nullptr)) {
            return HRESULT_FROM_WIN32(GetLastError());
        }
    } catch (const winrt::hresult_error& error) {
        return error.code();
    }
    DATA_BLOB input = { static_cast<DWORD>(encrypted.size()), encrypted.data() };
    DATA_BLOB output = {};
    if (SUCCEEDED(result)
        && !CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    if (SUCCEEDED(result)) {
        try {
            std::string_view text(reinterpret_cast<const char*>(output.pbData), output.cbData);
            XmlLoadSettings options;
            options.ProhibitDtd(true);
            options.ResolveExternals(false);
            options.MaxElementDepth(3);
            XmlDocument cookies;
            cookies.LoadXml(winrt::to_hstring(text), options);
            for (const IXmlNode& node : cookies.SelectNodes(L"/Cookies/Cookie")) {
                XmlElement record = node.as<XmlElement>();
                ComPtr<ICoreWebView2Cookie> cookie;
                result = manager->CreateCookie(record.GetAttribute(L"name").c_str(),
                    record.GetAttribute(L"value").c_str(), record.GetAttribute(L"domain").c_str(),
                    record.GetAttribute(L"path").c_str(), &cookie);
                if (SUCCEEDED(result)) {
                    result = cookie->put_Expires(-1);
                }
                if (SUCCEEDED(result)) {
                    result = cookie->put_IsSecure(record.GetAttribute(L"secure") == L"1");
                }
                if (SUCCEEDED(result)) {
                    result = cookie->put_IsHttpOnly(record.GetAttribute(L"httpOnly") == L"1");
                }
                if (SUCCEEDED(result)) {
                    winrt::hstring stored = record.GetAttribute(L"sameSite");
                    if (stored.size() != 1 || stored[0] < L'0' || stored[0] > L'2') {
                        winrt::throw_hresult(E_INVALIDARG);
                    }
                    COREWEBVIEW2_COOKIE_SAME_SITE_KIND sameSite =
                        static_cast<COREWEBVIEW2_COOKIE_SAME_SITE_KIND>(stored[0] - L'0');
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
HRESULT SessionCookies::Save(ICoreWebView2CookieList* cookies) const {
    UINT count = 0;
    HRESULT result = cookies->get_Count(&count);
    try {
        XmlDocument document;
        XmlElement records = document.CreateElement(L"Cookies");
        document.AppendChild(records);
        for (UINT index = 0; SUCCEEDED(result) && index < count; ++index) {
            ComPtr<ICoreWebView2Cookie> cookie;
            result = cookies->GetValueAtIndex(index, &cookie);
            BOOL session = FALSE;
            if (SUCCEEDED(result)) {
                result = cookie->get_IsSession(&session);
            }
            if (SUCCEEDED(result) && session) {
                XmlElement record = document.CreateElement(L"Cookie");
                result = SerializeCookie(cookie.Get(), record);
                if (SUCCEEDED(result)) {
                    records.AppendChild(record);
                }
            }
        }
        if (FAILED(result)) {
            return result;
        }
        std::string text = winrt::to_string(document.GetXml());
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
        DWORD size = 0;
        DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
        std::wstring encrypted;
        if (CryptBinaryToStringW(output.pbData, output.cbData, flags, nullptr, &size)) {
            encrypted.resize(size);
            if (CryptBinaryToStringW(output.pbData, output.cbData, flags, encrypted.data(), &size)) {
                encrypted.resize(size);
            } else {
                result = HRESULT_FROM_WIN32(GetLastError());
            }
        } else {
            result = HRESULT_FROM_WIN32(GetLastError());
        }
        LocalFree(output.pbData);
        if (SUCCEEDED(result)) {
            XmlDocument saved;
            XmlElement root = saved.CreateElement(L"Session");
            saved.AppendChild(root);
            root.InnerText(encrypted);
            result = SaveXmlFile(path, saved);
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

/// Clears only the cookie manager and login file belonging to the requested container.
HRESULT ClearBrowserCookies(const std::wstring& directory, ICoreWebView2* browser) {
    CookieSessions::const_iterator found = sessions.find(directory);
    if (found != sessions.end() && found->second) {
        return found->second->Clear();
    }
    ComPtr<SessionCookies> temporary = Microsoft::WRL::Make<SessionCookies>();
    if (!temporary) {
        return E_OUTOFMEMORY;
    }
    HRESULT result = temporary->Initialize(browser, directory, false);
    if (FAILED(result)) {
        return result;
    }
    return temporary->Clear();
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
    if (FAILED(result)) {
        saveResult = result;
    }
    if (owner && --pendingSaves == 0 && IsWindow(owner)) {
        PostMessageW(owner, SessionCookiesSavedMessage, 0, static_cast<LPARAM>(saveResult));
    }
    return S_OK;
}

/// Releases the WebView cookie manager and any pending close notification.
void SessionCookies::Close() {
    closingOwner = nullptr;
    manager.Reset();
}

/// Restores session cookies once per WebView user data directory.
HRESULT InitializeSessionCookies(ICoreWebView2* browser, const std::wstring& directory) {
    ComPtr<SessionCookies>& session = sessions[directory];
    if (!session) {
        session = Microsoft::WRL::Make<SessionCookies>();
    }
    if (!session) {
        return E_OUTOFMEMORY;
    }
    return session->Initialize(browser, directory);
}

/// Waits for every cookie manager before allowing the last browser window to close.
bool SaveSessionCookiesBeforeClose(HWND owner) {
    if (pendingSaves) {
        return false;
    }
    saveResult = S_OK;
    pendingSaves = 1;
    for (const CookieSessions::value_type& entry : sessions) {
        ++pendingSaves;
        if (!entry.second || entry.second->SaveBeforeClose(owner)) {
            --pendingSaves;
        }
    }
    if (--pendingSaves) {
        return false;
    }
    if (FAILED(saveResult)) {
        PostMessageW(owner, SessionCookiesSavedMessage, 0, static_cast<LPARAM>(saveResult));
        return false;
    }
    return true;
}

/// Releases every cookie manager after the browser has finished closing.
void CloseSessionCookies() {
    for (const CookieSessions::value_type& entry : sessions) {
        if (entry.second) {
            entry.second->Close();
        }
    }
    sessions.clear();
}
