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

#include "ContentPolicy.h"
#include "BrowserPresets.h"
#include "WebScape.h"
#include "Localization.h"
#include "PackedResource.h"
#include "SessionCookies.h"
#include "SettingsStorage.h"
#include "BrowserFrame.h"
#include "BrowserProfile.h"
#include "NetworkRules.h"
#include "NetworkLog.h"
#include "DownloadsForm.h"
#include "resource.h"
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <wincrypt.h>
#include <atomic>
#include <memory>
#include <new>
#include <span>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

using Microsoft::WRL::ComPtr;

struct PolicyPreparation {
    std::wstring folder;
    HRESULT result = E_PENDING;
    std::atomic<bool> complete = false;
};

static constexpr UINT_PTR POLICY_PREPARATION_TIMER = 1;
static constexpr wchar_t FilterListHeader[] = L"X-" PRODUCT_NAME L"-Filter-List";
static constexpr wchar_t DownloadHeader[] = L"X-" PRODUCT_NAME L"-Download";
static constexpr UINT FILTER_RESOURCES[] = { IDR_BLOCKER_DATA, IDR_PUBLIC_SUFFIX };
static constexpr UINT POLICY_RESOURCES[] = {
    IDR_BLOCKER_DATA,
    IDR_PUBLIC_SUFFIX,
    IDR_COOKIE_MANIFEST,
    IDR_COOKIE_PAGE,
    IDR_COOKIE_SCRIPT
};

static constexpr const wchar_t* POLICY_REQUIRED_FILES[] = {
    L"manifest.json",
    L"policy.html",
    L"policy.js",
    L"engine.js",
    L"FilterCache.js",
    L"FilterBuild.bin",
    L"public_suffix_list.dat",
    L"ubo\\js\\static-net-filtering.js"
};

static std::atomic_bool workingOffline = false;
static std::shared_ptr<PolicyPreparation> Preparation;
using PolicyMap = std::map<std::wstring, ComPtr<ContentPolicy>>;
static PolicyMap Policies;

/// Compares the installed blocker file with the bundled data.
static bool BlockerFileMatches(const std::wstring& path, const BYTE* data, DWORD size) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER length = {};
    bool matches = GetFileSizeEx(file, &length) && length.QuadPart == size;
    if (matches) {
        std::vector<BYTE> current(size);
        DWORD read = 0;
        matches = ReadFile(file, current.data(), size, &read, nullptr)
            && read == size
            && memcmp(current.data(), data, size) == 0;
    }
    CloseHandle(file);
    return matches;
}

/// Writes a bundled blocker file to its validated destination.
static HRESULT ExtractBlockerFile(const std::wstring& folder, const BYTE* name, DWORD length,
    const BYTE* data, DWORD size) {
    int characters = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        reinterpret_cast<const char*>(name), static_cast<int>(length), nullptr, 0);
    if (characters <= 0) {
        return E_INVALIDARG;
    }
    std::wstring relative(characters, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, reinterpret_cast<const char*>(name),
        static_cast<int>(length), relative.data(), characters);
    if (relative.front() == L'/'
            || relative.find(L"..") != std::wstring::npos
            || relative.find_first_of(L":\\") != std::wstring::npos
            || relative.find(L'\0') != std::wstring::npos) {
        return E_INVALIDARG;
    }
    std::replace(relative.begin(), relative.end(), L'/', L'\\');
    std::wstring path = folder + L"\\" + relative;
    if (BlockerFileMatches(path, data, size)) {
        return S_OK;
    }
    std::wstring directory = path.substr(0, path.find_last_of(L"/\\"));
    int created = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS) {
        return HRESULT_FROM_WIN32(created);
    }
    std::wstring temporary = path + L".tmp";
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD written = 0;
    HRESULT result = S_OK;
    if (!WriteFile(file, data, size, &written, nullptr) || written != size || !FlushFileBuffers(file)) {
        result = HRESULT_FROM_WIN32(GetLastError());
        if (SUCCEEDED(result)) {
            result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        }
    }
    CloseHandle(file);
    if (SUCCEEDED(result) && !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    if (FAILED(result)) {
        DeleteFileW(temporary.c_str());
    }
    return result;
}

/// Extracts and validates the files from the bundled blocker archive.
static HRESULT ExtractBlockerArchive(const std::wstring& folder, const BYTE* data, DWORD size) {
    if (size < sizeof(DWORD)) {
        return E_INVALIDARG;
    }
    DWORD count = 0;
    memcpy(&count, data, sizeof(count));
    size_t offset = sizeof(count);
    for (DWORD index = 0; index < count; ++index) {
        if (size - offset < 2 * sizeof(DWORD)) {
            return E_INVALIDARG;
        }
        DWORD nameLength = 0;
        DWORD dataLength = 0;
        memcpy(&nameLength, data + offset, sizeof(nameLength));
        memcpy(&dataLength, data + offset + sizeof(DWORD), sizeof(dataLength));
        offset += 2 * sizeof(DWORD);
        if (!nameLength || nameLength > size - offset || dataLength > size - offset - nameLength) {
            return E_INVALIDARG;
        }
        HRESULT result = ExtractBlockerFile(folder, data + offset, nameLength,
            data + offset + nameLength, dataLength);
        if (FAILED(result)) {
            return result;
        }
        offset += nameLength + dataLength;
    }
    if (offset == size) {
        return S_OK;
    }
    return E_INVALIDARG;
}

/// Installs the blocker files from the executable resource.
static HRESULT CopyBlockerFiles(const std::wstring& destination) {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HRSRC information = FindResourceW(instance, MAKEINTRESOURCEW(IDR_BLOCKER_DATA), RT_RCDATA);
    if (!information) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HGLOBAL loaded = LoadResource(instance, information);
    if (!loaded) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    const BYTE* packed = static_cast<const BYTE*>(LockResource(loaded));
    DWORD packedSize = SizeofResource(instance, information);
    if (!packed || !packedSize) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    BYTE* bytes = nullptr;
    DWORD size = 0;
    if (!UnpackLibraryBytes(packed, packedSize, &bytes, &size)) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    HRESULT result = ExtractBlockerArchive(destination, bytes, size);
    HeapFree(GetProcessHeap(), 0, bytes);
    return result;
}

/// Copies a bundled policy resource into the prepared extension directory.
static HRESULT WritePolicyResource(const std::wstring& folder, const wchar_t* name, UINT identifier) {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HRSRC information = FindResourceW(instance, MAKEINTRESOURCEW(identifier), RT_RCDATA);
    if (!information) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    HGLOBAL loaded = LoadResource(instance, information);
    if (!loaded) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    const void* data = LockResource(loaded);
    DWORD bytes = SizeofResource(instance, information);
    if (!data || bytes == 0) {
        return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
    }
    std::wstring path = folder + L"\\" + name;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD written = 0;
    HRESULT result = S_OK;
    if (!WriteFile(file, data, bytes, &written, nullptr) || written != bytes) {
        result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }
    CloseHandle(file);
    return result;
}

/// Calculates a fingerprint of the resources used by the content policy.
static HRESULT PolicyFingerprint(std::span<const UINT> resources, std::array<BYTE, 32>& fingerprint) {
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    BOOL success = CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT);
    if (success) {
        success = CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash);
    }
    HINSTANCE instance = GetModuleHandleW(nullptr);
    for (UINT identifier : resources) {
        if (!success) {
            break;
        }
        HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(identifier), RT_RCDATA);
        HGLOBAL loaded = resource ? LoadResource(instance, resource) : nullptr;
        const BYTE* data = loaded ? static_cast<const BYTE*>(LockResource(loaded)) : nullptr;
        DWORD size = resource ? SizeofResource(instance, resource) : 0;
        if (!data || !size) {
            SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
            success = FALSE;
        } else {
            success = CryptHashData(hash, data, size, 0);
        }
    }
    DWORD size = static_cast<DWORD>(fingerprint.size());
    if (success) {
        success = CryptGetHashParam(hash, HP_HASHVAL, fingerprint.data(), &size, 0);
    }
    HRESULT result = success ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    if (hash) {
        CryptDestroyHash(hash);
    }
    if (provider) {
        CryptReleaseContext(provider, 0);
    }
    return result;
}

/// Checks whether the prepared files match the current resource fingerprint.
static bool PreparedPolicyMatches(const std::wstring& folder, const std::array<BYTE, 32>& fingerprint) {
    std::wstring path = folder + L"\\Preparation.bin";
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    std::array<BYTE, 32> saved = {};
    DWORD read = 0;
    bool matches = GetFileSize(file, nullptr) == saved.size()
        && ReadFile(file, saved.data(), static_cast<DWORD>(saved.size()), &read, nullptr)
        && read == saved.size()
        && saved == fingerprint;
    CloseHandle(file);
    if (!matches) {
        return false;
    }
    for (const wchar_t* name : POLICY_REQUIRED_FILES) {
        path = folder + L"\\" + name;
        DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || attributes & FILE_ATTRIBUTE_DIRECTORY) {
            return false;
        }
    }
    return true;
}

/// Saves the fingerprint after preparing the content policy files.
static HRESULT SavePolicyFingerprint(const std::wstring& path, const std::array<BYTE, 32>& fingerprint) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    DWORD written = 0;
    DWORD size = static_cast<DWORD>(fingerprint.size());
    HRESULT result;
    if (WriteFile(file, fingerprint.data(), size, &written, nullptr) && written == size) {
        result = S_OK;
    } else {
        result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }
    CloseHandle(file);
    return result;
}

/// Prepares the local extension directory and refreshes files when necessary.
static HRESULT PreparePolicyFolder(std::wstring& folder) {
    PWSTR localData = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localData);
    if (FAILED(result)) {
        return result;
    }
    folder = std::wstring(localData) + L"\\" PRODUCT_PATH L"\\CookiePolicy";
    CoTaskMemFree(localData);
    int created = SHCreateDirectoryExW(nullptr, folder.c_str(), nullptr);
    if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS) {
        return HRESULT_FROM_WIN32(created);
    }
    std::array<BYTE, 32> fingerprint = {};
    result = PolicyFingerprint(POLICY_RESOURCES, fingerprint);
    if (FAILED(result)) {
        return result;
    }
    if (PreparedPolicyMatches(folder, fingerprint)) {
        OutputDebugStringW(PRODUCT_NAME L": reusing extracted network protection.\n");
        return S_OK;
    }
    std::wstring marker = folder + L"\\Preparation.bin";
    if (!DeleteFileW(marker.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    result = CopyBlockerFiles(folder);
    if (SUCCEEDED(result)) {
        result = WritePolicyResource(folder, L"public_suffix_list.dat", IDR_PUBLIC_SUFFIX);
    }
    if (SUCCEEDED(result)) {
        result = WritePolicyResource(folder, L"manifest.json", IDR_COOKIE_MANIFEST);
    }
    if (SUCCEEDED(result)) {
        result = WritePolicyResource(folder, L"policy.html", IDR_COOKIE_PAGE);
    }
    if (SUCCEEDED(result)) {
        result = WritePolicyResource(folder, L"policy.js", IDR_COOKIE_SCRIPT);
    }
    std::array<BYTE, 32> build = {};
    if (SUCCEEDED(result)) {
        result = PolicyFingerprint(FILTER_RESOURCES, build);
    }
    if (SUCCEEDED(result)) {
        result = SavePolicyFingerprint(folder + L"\\FilterBuild.bin", build);
    }
    if (SUCCEEDED(result)) {
        result = SavePolicyFingerprint(marker, fingerprint);
    }
    return result;
}

/// Performs content policy preparation on the worker thread.
static DWORD WINAPI PreparePolicyFiles(void* parameter) {
    std::unique_ptr<std::shared_ptr<PolicyPreparation>> context(
        static_cast<std::shared_ptr<PolicyPreparation>*>(parameter));
    PolicyPreparation& preparation = **context;
    try {
        preparation.result = PreparePolicyFolder(preparation.folder);
    } catch (const std::bad_alloc&) {
        preparation.result = E_OUTOFMEMORY;
    }
    preparation.complete.store(true, std::memory_order_release);
    return 0;
}

/// Schedules preparation of the content policy files.
HRESULT StartContentPolicyPreparation() {
    if (Preparation) {
        return S_OK;
    }
    std::shared_ptr<PolicyPreparation>* context = nullptr;
    try {
        Preparation = std::make_shared<PolicyPreparation>();
        context = new std::shared_ptr<PolicyPreparation>(Preparation);
    } catch (const std::bad_alloc&) {
        Preparation.reset();
        return E_OUTOFMEMORY;
    }
    if (!QueueUserWorkItem(PreparePolicyFiles, context, WT_EXECUTEDEFAULT)) {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        delete context;
        Preparation.reset();
        return result;
    }
    return S_OK;
}

/// Handles preparation notifications on the browser owner window.
LRESULT CALLBACK ContentPolicy::OwnerProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR reference) {
    ContentPolicy* policy = reinterpret_cast<ContentPolicy*>(reference);
    if (message == WM_TIMER && wParam == POLICY_PREPARATION_TIMER) {
        HRESULT result = policy->InstallPreparedExtension();
        if (FAILED(result)) {
            policy->Complete(result);
        }
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, OwnerProc, subclass);
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

/// Installs the prepared content extension in the WebView environment.
HRESULT ContentPolicy::InstallPreparedExtension() {
    if (!extensionInstaller || !Preparation->complete.load(std::memory_order_acquire)) {
        return S_FALSE;
    }
    KillTimer(owner, POLICY_PREPARATION_TIMER);
    HRESULT result = Preparation->result;
    if (SUCCEEDED(result)) {
        result = extensionInstaller->AddBrowserExtension(Preparation->folder.c_str(), this);
    }
    extensionInstaller.Reset();
    return result;
}

/// Initializes the content policy and starts preparing its WebView extension.
HRESULT ContentPolicy::Initialize(ICoreWebView2*, ICoreWebView2Environment* context, HWND) {
    preparationStarted = GetTickCount64();
    owner = CreateWindowExW(WS_EX_NOACTIVATE, WC_STATICW, L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!owner) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!SetWindowSubclass(owner, OwnerProc, 0, reinterpret_cast<DWORD_PTR>(this))) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    environment = context;
    HRESULT result = StartContentPolicyPreparation();
    if (SUCCEEDED(result)) {
        result = environment->CreateCoreWebView2Controller(owner, this);
    }
    failure = result;
    return result;
}

/// Records the result of installing the prepared browser extension.
HRESULT STDMETHODCALLTYPE ContentPolicy::Invoke(HRESULT result, ICoreWebView2BrowserExtension* extension) {
    if (!owner) {
        return S_OK;
    }
    PWSTR identifier = nullptr;
    if (SUCCEEDED(result)) {
        result = extension->get_Id(&identifier);
    }
    if (SUCCEEDED(result)) {
        policyUrl = L"chrome-extension://" + std::wstring(identifier) + L"/policy.html";
        Navigate();
    }
    CoTaskMemFree(identifier);
    if (FAILED(result)) {
        Complete(result);
    }
    return S_OK;
}

/// Connects the controller used by the content policy.
HRESULT STDMETHODCALLTYPE ContentPolicy::Invoke(HRESULT result, ICoreWebView2Controller* created) {
    if (!owner) {
        if (created) {
            created->Close();
        }
        return S_OK;
    }
    if (SUCCEEDED(result)) {
        controller = created;
        result = controller->put_IsVisible(FALSE);
    }
    if (SUCCEEDED(result)) {
        RECT bounds = RECT{ 0, 0, 1, 1 };
        result = controller->put_Bounds(bounds);
    }
    if (SUCCEEDED(result)) {
        result = controller->get_CoreWebView2(&browser);
    }
    if (SUCCEEDED(result)) {
        HRESULT restored = InitializeSessionCookies(browser.Get(), container->directory);
        if (FAILED(restored)) {
            for (HWND client : clients) {
                PostMessageW(client, SessionCookiesRestoreFailedMessage, 0, static_cast<LPARAM>(restored));
            }
        }
    }
    if (SUCCEEDED(result)) {
        result = browser->add_WebMessageReceived(this, &messageToken);
    }
    if (SUCCEEDED(result)) {
        result = browser->add_NavigationCompleted(this, &navigationToken);
    }
    if (SUCCEEDED(result)) {
        result = browser->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    }
    if (SUCCEEDED(result)) {
        result = browser->add_WebResourceRequested(this, &resourceToken);
    }
    ComPtr<ICoreWebView2_13> extended;
    ComPtr<ICoreWebView2Profile> profile;
    if (SUCCEEDED(result)) {
        result = browser.As(&extended);
    }
    if (SUCCEEDED(result)) {
        result = extended->get_Profile(&profile);
    }
    if (SUCCEEDED(result)) {
        result = profile.As(&extensionInstaller);
    }
    if (SUCCEEDED(result)) {
        if (Preparation->complete.load(std::memory_order_acquire)) {
            result = InstallPreparedExtension();
        } else if (!SetTimer(owner, POLICY_PREPARATION_TIMER, 50, nullptr)) {
            result = HRESULT_FROM_WIN32(GetLastError());
        }
    }
    if (FAILED(result)) {
        Complete(result);
    }
    return S_OK;
}

/// Applies the settings that control extension behavior.
void ContentPolicy::Apply(ICoreWebView2CallDevToolsProtocolMethodCompletedHandler* callback) {
    ComPtr<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> completion(callback);
    pending.push_back(completion);
    ++revision;
    if (FAILED(failure) && (!browser || !pageReady)) {
        Complete(failure);
    } else {
        failure = S_OK;
        Navigate();
    }
}

/// Opens the policy page in its auxiliary WebView.
void ContentPolicy::Navigate() {
    if (!browser || policyUrl.empty() || pending.empty() || applying) {
        return;
    }
    applying = true;
    appliedRevision = revision;
    if (pageReady) {
        Configure();
        return;
    }
    ++generation;
    navigationUrl = policyUrl + L"?generation=" + std::to_wstring(generation);
    HRESULT result = browser->Navigate(navigationUrl.c_str());
    if (FAILED(result)) {
        Complete(result);
    }
}

/// Sends the effective filtering rules and preferences to the policy page.
void ContentPolicy::Configure() {
    try {
        using namespace winrt::Windows::Data::Json;
        const BrowserSettings& settings = GetBrowserSettings();
        JsonObject configuration;
        if (!GetBrowserProfile().enhancerPreferences.empty()) {
            configuration.SetNamedValue(L"enhancerPreferences",
                ReadExtensionPreferences(GetBrowserProfile().enhancerPreferences));
        }
        const wchar_t* source = BrowserVersionUrl(settings.userAgent);
        if (versionUrl != source) {
            versionUrl = source;
            browserVersion.clear();
        }
        configuration.SetNamedValue(L"versionUrl", JsonValue::CreateStringValue(versionUrl));
        configuration.SetNamedValue(L"cookies", JsonValue::CreateBooleanValue(settings.cookies));
        JsonObject cookieSites;
        for (const ExtensionRule& rule : settings.extensionRules) {
            if (rule.cookies != ExtensionState::Inherit) {
                bool allow = rule.cookies == ExtensionState::Enabled;
                cookieSites.SetNamedValue(rule.domain, JsonValue::CreateBooleanValue(allow));
            }
        }
        configuration.SetNamedValue(L"cookieSites", cookieSites);
        configuration.SetNamedValue(L"accept", JsonValue::CreateStringValue(settings.accept));
        const wchar_t* encoding = BrowserAcceptEncodings[static_cast<size_t>(settings.acceptEncoding)];
        configuration.SetNamedValue(L"acceptEncoding", JsonValue::CreateStringValue(encoding));
        configuration.SetNamedValue(L"sendFetchMetadata",
            JsonValue::CreateBooleanValue(settings.sendFetchMetadata));
        configuration.SetNamedValue(L"sendGpc", JsonValue::CreateBooleanValue(settings.sendGpc));
        configuration.SetNamedValue(L"sendDnt", JsonValue::CreateBooleanValue(settings.sendDnt));
        configuration.SetNamedValue(L"omitReferer",
            JsonValue::CreateBooleanValue(settings.refererMode == RefererMode::Never));
        configuration.SetNamedValue(L"sameDomainReferer",
            JsonValue::CreateBooleanValue(settings.refererMode == RefererMode::SameDomain));
        configuration.SetNamedValue(L"hideWebViewHeaders",
            JsonValue::CreateBooleanValue(settings.hideWebViewHeaders));
        configuration.SetNamedValue(L"strict", JsonValue::CreateBooleanValue(settings.blockThirdParty));
        JsonArray groups;
        for (const DomainGroup& group : settings.domainGroups) {
            JsonObject entry;
            JsonArray domains;
            JsonArray sites;
            for (const std::wstring& domain : group.domains) {
                domains.Append(JsonValue::CreateStringValue(domain));
                if (domain != L"*") {
                    sites.Append(JsonValue::CreateStringValue(RegistrableDomain(domain)));
                }
            }
            if (!sites.Size()) {
                continue;
            }
            entry.SetNamedValue(L"domains", domains);
            entry.SetNamedValue(L"sites", sites);
            groups.Append(entry);
        }
        configuration.SetNamedValue(L"groups", groups);
        JsonArray exceptions;
        const NetworkExceptionRules& rules = GetBrowserProfile().networkExceptions;
        for (const NetworkExceptionRules::value_type& site : rules) {
            JsonObject entry;
            JsonArray domains;
            for (const std::wstring& domain : AllowedNetworkExceptions(rules, site.first)) {
                domains.Append(JsonValue::CreateStringValue(domain));
            }
            entry.SetNamedValue(L"source", JsonValue::CreateStringValue(site.first));
            entry.SetNamedValue(L"domains", domains);
            exceptions.Append(entry);
        }
        configuration.SetNamedValue(L"networkExceptions", exceptions);
        JsonObject blocker;
        blocker.SetNamedValue(L"networkTimeout", JsonValue::CreateNumberValue(NetworkTimeout));
        blocker.SetNamedValue(L"filterListHeader", JsonValue::CreateStringValue(FilterListHeader));
        blocker.SetNamedValue(L"downloadHeader", JsonValue::CreateStringValue(DownloadHeader));
        blocker.SetNamedValue(L"downloadPdf", JsonValue::CreateBooleanValue(true));
        blocker.SetNamedValue(L"enabled", JsonValue::CreateBooleanValue(settings.blockContent));
        blocker.SetNamedValue(L"ignoreGeneric",
            JsonValue::CreateBooleanValue(settings.ignoreGenericCosmetic));
        blocker.SetNamedValue(L"filters", JsonValue::CreateStringValue(settings.userFilters));
        JsonArray urls;
        size_t start = 0;
        while (start < settings.filterLists.size()) {
            size_t end = settings.filterLists.find(L'\n', start);
            std::wstring url = settings.filterLists.substr(start, end - start);
            if (!url.empty() && url.back() == L'\r') {
                url.pop_back();
            }
            if (!url.empty()) {
                urls.Append(JsonValue::CreateStringValue(url));
            }
            if (end == std::wstring::npos) {
                break;
            }
            start = end + 1;
        }
        blocker.SetNamedValue(L"urls", urls);
        blocker.SetNamedValue(L"personalUrl", JsonValue::CreateStringValue(settings.customFilterUrl));
        JsonObject features;
        features.SetNamedValue(L"ublock", JsonValue::CreateBooleanValue(settings.blockContent));
        features.SetNamedValue(L"personal", JsonValue::CreateBooleanValue(settings.customFiltersEnabled));
        features.SetNamedValue(L"enhancer", JsonValue::CreateBooleanValue(settings.enhancerEnabled));
        features.SetNamedValue(L"shorts", JsonValue::CreateBooleanValue(settings.shortsEnabled));
        features.SetNamedValue(L"searchLinkFix",
            JsonValue::CreateBooleanValue(settings.searchLinkFixEnabled));
        JsonArray sites;
        for (const ExtensionRule& rule : settings.extensionRules) {
            if (rule.ublock == ExtensionState::Inherit
                    && rule.personal == ExtensionState::Inherit
                    && rule.enhancer == ExtensionState::Inherit
                    && rule.shorts == ExtensionState::Inherit
                    && rule.searchLinkFix == ExtensionState::Inherit) {
                continue;
            }
            JsonObject site;
            site.SetNamedValue(L"domain", JsonValue::CreateStringValue(rule.domain));
            site.SetNamedValue(L"ublock", JsonValue::CreateNumberValue(static_cast<int>(rule.ublock)));
            site.SetNamedValue(L"personal", JsonValue::CreateNumberValue(static_cast<int>(rule.personal)));
            site.SetNamedValue(L"enhancer", JsonValue::CreateNumberValue(static_cast<int>(rule.enhancer)));
            site.SetNamedValue(L"shorts", JsonValue::CreateNumberValue(static_cast<int>(rule.shorts)));
            site.SetNamedValue(L"searchLinkFix",
                JsonValue::CreateNumberValue(static_cast<int>(rule.searchLinkFix)));
            sites.Append(site);
        }
        features.SetNamedValue(L"sites", sites);
        blocker.SetNamedValue(L"features", features);
        configuration.SetNamedValue(L"blocker", blocker);
        std::wstring serialized(configuration.Stringify());
        if (!refreshFilters && appliedConfiguration == serialized) {
            Complete(S_OK);
            return;
        }
        appliedConfiguration = std::move(serialized);
        std::wstring script = L"configureContentPolicy(" + appliedConfiguration;
        script += refreshFilters ? L",true);" : L",false);";
        refreshFilters = false;
        HRESULT result = browser->ExecuteScript(script.c_str(), nullptr);
        if (FAILED(result)) {
            Complete(result);
        }
    } catch (const winrt::hresult_error& error) {
        Complete(error.code());
    }
}

/// Records a request blocked by the content policy.
void ContentPolicy::RecordBlock(const wchar_t* json) {
    try {
        using namespace winrt::Windows::Data::Json;
        JsonArray records;
        if (!JsonArray::TryParse(json, records)) {
            records.Append(JsonObject::Parse(json));
        }
        std::wstring log;
        for (const IJsonValue& value : records) {
            JsonObject record = value.GetObject();
            std::wstring page(record.GetNamedString(L"page", L""));
            std::wstring address(record.GetNamedString(L"url", L""));
            log += FormatBlockedRequest(page, address, L"Chromium");
            if (record.GetNamedBoolean(L"denied", false)) {
                std::wstring topPage(record.GetNamedString(L"topPage", L""));
                StoreBlockedRequest(topPage.empty() ? page : topPage, address, L"Chromium");
            }
        }
        AppendNetworkLog(log);
    } catch (const winrt::hresult_error& error) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": processing a Chromium network log record failed: 0x%08X\n",
            static_cast<unsigned int>(error.code().value));
        OutputDebugStringW(message);
    }
}

/// Resolves the configured User-Agent using the latest available browser version.
std::wstring ContentPolicy::UserAgent() const {
    const std::wstring& selection = GetBrowserSettings().userAgent;
    const wchar_t* source = BrowserVersionUrl(selection);
    if (!*source) {
        return selection;
    }
    if (versionUrl != source) {
        return ResolveBrowserUserAgent(selection, L"");
    }
    return ResolveBrowserUserAgent(selection, browserVersion);
}

/// Accepts a version update only from the release URL for the selected browser.
void ContentPolicy::UpdateBrowserVersion(const std::wstring& message) {
    if (versionUrl.empty() || !message.starts_with(versionUrl + L" ")) {
        return;
    }
    std::wstring version = message.substr(versionUrl.size() + 1);
    if (version.empty()
            || version.size() > 32
            || version.find_first_not_of(L"0123456789.") != std::wstring::npos) {
        return;
    }
    std::wstring previous = UserAgent();
    browserVersion = version;
    if (UserAgent() != previous) {
        for (HWND client : clients) {
            PostMessageW(client, BrowserVersionChangedMessage, 0, 0);
        }
    }
}

/// Handles messages from the extension's policy page.
HRESULT STDMETHODCALLTYPE ContentPolicy::Invoke(ICoreWebView2*,
    ICoreWebView2WebMessageReceivedEventArgs* arguments) {
    PWSTR source = nullptr;
    PWSTR message = nullptr;
    HRESULT result = arguments->get_Source(&source);
    if (SUCCEEDED(result) && source && navigationUrl == source) {
        result = arguments->TryGetWebMessageAsString(&message);
        if (SUCCEEDED(result) && wcscmp(message, L"ready") == 0) {
            pageReady = true;
            appliedConfiguration.clear();
            Configure();
        } else if (SUCCEEDED(result) && wcsncmp(message, L"download:", 9) == 0) {
            GetDownloadsForm().ReceiveTransfer(container->id, message + 9);
        } else if (SUCCEEDED(result) && wcsncmp(message, L"version:", 8) == 0) {
            UpdateBrowserVersion(message + 8);
        } else if (SUCCEEDED(result) && wcsncmp(message, L"blocker:", 8) == 0) {
            try {
                using namespace winrt::Windows::Data::Json;
                JsonObject scripts = JsonObject::Parse(message + 8);
                filtersResponses = scripts.GetNamedBoolean(L"responses", false);
                mainScript = scripts.GetNamedString(L"main", L"");
                isolatedScript = scripts.GetNamedString(L"isolated", L"");
                if (!applying) {
                    for (HWND client : clients) {
                        PostMessageW(client, ContentFiltersChangedMessage, 0, 0);
                    }
                }
                JsonArray errors = scripts.GetNamedArray(L"errors");
                std::wstring diagnostics;
                for (UINT index = 0; index < errors.Size(); ++index) {
                    diagnostics += std::wstring(errors.GetStringAt(index)) + L"\r\n";
                }
                if (!diagnostics.empty() && diagnostics != filterDiagnostics) {
                    LogNetworkDiagnostic(diagnostics);
                    std::wstring summary = PRODUCT_NAME L": uBlock Origin diagnostics: "
                        + std::to_wstring(errors.Size()) + L" entries; see the network log.\n";
                    OutputDebugStringW(summary.c_str());
                }
                filterDiagnostics = diagnostics;
            } catch (const winrt::hresult_error& error) {
                Complete(error.code());
            }
        } else if (SUCCEEDED(result) && wcsncmp(message, L"preferences:", 12) == 0) {
            try {
                using namespace winrt::Windows::Data::Json;
                JsonObject preferences = JsonObject::Parse(message + 12);
                GetBrowserProfile().enhancerPreferences = WriteExtensionPreferences(preferences);
                if (!GetBrowserProfile().Save()) {
                    LogNetworkDiagnostic(T(TXT_THE_ENHANCER_PREFERENCES_COULD_NOT_BE_SAVED_TO));
                }
            } catch (const winrt::hresult_error& failure) {
                LogNetworkDiagnostic(T(TXT_INVALID_ENHANCER_SETTING) + std::to_wstring(failure.code()));
            }
        } else if (SUCCEEDED(result) && wcsncmp(message, L"open:", 5) == 0) {
            if (!clients.empty()) {
                BrowserFrame::OpenTab(GetAncestor(clients.front(), GA_ROOT), message + 5, true, container);
            }
        } else if (SUCCEEDED(result) && wcsncmp(message, L"diagnostic:", 11) == 0) {
            OutputDebugStringW(message + 11);
            LogNetworkDiagnostic(message + 11);
        } else if (SUCCEEDED(result) && wcsncmp(message, L"blocked:", 8) == 0) {
            RecordBlock(message + 8);
        } else if (SUCCEEDED(result) && wcscmp(message, L"ok") == 0) {
            applying = false;
            if (appliedRevision != revision) {
                Navigate();
            } else {
                Complete(S_OK);
            }
        } else {
            if (message) {
                std::wstring detail = L"Policy configuration error: " + std::wstring(message);
                OutputDebugStringW(detail.c_str());
                LogNetworkDiagnostic(detail);
            }
            Complete(FAILED(result) ? result : E_FAIL);
        }
    }
    CoTaskMemFree(source);
    CoTaskMemFree(message);
    return S_OK;
}

/// Updates initialization after the policy page finishes navigating.
HRESULT STDMETHODCALLTYPE ContentPolicy::Invoke(ICoreWebView2*,
    ICoreWebView2NavigationCompletedEventArgs* arguments) {
    BOOL success = FALSE;
    arguments->get_IsSuccess(&success);
    if (!success) {
        COREWEBVIEW2_WEB_ERROR_STATUS error = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
        arguments->get_WebErrorStatus(&error);
        if (error != COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED) {
            Complete(E_FAIL);
        }
    }
    return S_OK;
}

/// Signals completion of content policy initialization.
void ContentPolicy::Complete(HRESULT result) {
    if (FAILED(result)) {
        appliedConfiguration.clear();
    } else if (preparationStarted) {
        ULONGLONG elapsed = GetTickCount64() - preparationStarted;
        LogNetworkDiagnostic(L"Content policy ready in " + std::to_wstring(elapsed) + L" ms.");
        preparationStarted = 0;
    }
    failure = result;
    applying = false;
    std::vector<ComPtr<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>> completed;
    completed.swap(pending);
    for (const ComPtr<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>& callback : completed) {
        callback->Invoke(result, nullptr);
    }
}

/// Returns the blocker script for the page's main script world.
const std::wstring& ContentPolicy::MainScript() const {
    return mainScript;
}

/// Returns the blocker script for the isolated script world.
const std::wstring& ContentPolicy::IsolatedScript() const {
    return isolatedScript;
}

/// Submits a request to the blocker in the policy WebView.
HRESULT ContentPolicy::ExecuteFilter(const std::wstring& request,
    ICoreWebView2ExecuteScriptCompletedHandler* callback) {
    if (!browser || !pageReady) {
        return E_PENDING;
    }
    std::wstring script = L"webscapeFilterRequest(" + request + L")";
    return browser->ExecuteScript(script.c_str(), callback);
}

/// Reports whether the active rules require filtering responses.
bool ContentPolicy::FiltersResponses() const {
    return filtersResponses;
}

/// Submits response details to the blocker in the policy WebView.
HRESULT ContentPolicy::ExecuteResponse(const std::wstring& request,
    ICoreWebView2ExecuteScriptCompletedHandler* callback) {
    if (!browser || !pageReady) {
        return E_PENDING;
    }
    std::wstring script = L"webscapeFilterResponse(" + request + L")";
    return browser->ExecuteScript(script.c_str(), callback);
}

/// Sends a transfer command to the initialized policy page.
HRESULT ContentPolicy::PostDownloadMessage(const std::wstring& json, bool start) const {
    if (!browser || !pageReady || start && (applying || FAILED(failure))) {
        return E_PENDING;
    }
    return browser->PostWebMessageAsJson(json.c_str());
}

/// Sends a download command using the current browser profile.
HRESULT PostDownloadMessage(const std::wstring& id, const std::wstring& json, bool start) {
    PolicyMap::const_iterator found = Policies.find(id);
    if (found != Policies.end()) {
        return found->second->PostDownloadMessage(json, start);
    }
    return E_PENDING;
}

/// Handles requests made by the content policy page.
HRESULT STDMETHODCALLTYPE ContentPolicy::Invoke(ICoreWebView2*,
    ICoreWebView2WebResourceRequestedEventArgs* arguments) {
    ComPtr<ICoreWebView2WebResourceRequest> request;
    HRESULT result = arguments->get_Request(&request);
    PWSTR address = nullptr;
    if (SUCCEEDED(result)) {
        result = request->get_Uri(&address);
    }
    bool offline = IsWorkingOffline();
    bool allowed = SUCCEEDED(result)
        && address
        && (wcsncmp(address, L"chrome-extension://", 19) == 0
            || !offline && !versionUrl.empty() && versionUrl == address);
    ComPtr<ICoreWebView2HttpRequestHeaders> headers;
    PWSTR marker = nullptr;
    if (!offline && !allowed && SUCCEEDED(result)) {
        result = request->get_Headers(&headers);
        if (SUCCEEDED(result)) {
            HRESULT found = headers->GetHeader(FilterListHeader, &marker);
            allowed = SUCCEEDED(found) && marker && wcscmp(marker, L"1") == 0;
            if (allowed) {
                result = headers->RemoveHeader(FilterListHeader);
                allowed = SUCCEEDED(result);
            } else if (address) {
                CoTaskMemFree(marker);
                marker = nullptr;
                found = headers->GetHeader(DownloadHeader, &marker);
                if (SUCCEEDED(found)
                        && marker
                        && GetDownloadsForm().AllowsTransfer(container->id, marker, address)) {
                    result = headers->RemoveHeader(DownloadHeader);
                    const BrowserSettings& settings = GetBrowserSettings();
                    std::wstring agent = UserAgent();
                    if (SUCCEEDED(result) && !agent.empty()) {
                        result = headers->SetHeader(L"User-Agent", agent.c_str());
                    }
                    if (SUCCEEDED(result) && !settings.acceptLanguage.empty()) {
                        result = headers->SetHeader(L"Accept-Language", settings.acceptLanguage.c_str());
                    }
                    allowed = SUCCEEDED(result);
                }
            }
        }
    }
    CoTaskMemFree(marker);
    CoTaskMemFree(address);
    if (!allowed) {
        ComPtr<ICoreWebView2WebResourceResponse> response;
        result = environment->CreateWebResourceResponse(nullptr, 403, L"Blocked by " PRODUCT_NAME,
            L"", &response);
        if (SUCCEEDED(result)) {
            result = arguments->put_Response(response.Get());
        }
    }
    return result;
}

/// Detaches the content policy from the auxiliary browser.
void ContentPolicy::Close() {
    HWND window = owner;
    owner = nullptr;
    Complete(E_ABORT);
    GetDownloadsForm().InterruptTransfers(container->id);
    if (browser) {
        browser->remove_WebMessageReceived(messageToken);
        browser->remove_NavigationCompleted(navigationToken);
        browser->remove_WebResourceRequested(resourceToken);
        browser->RemoveWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    }
    if (controller) {
        controller->Close();
    }
    browser.Reset();
    controller.Reset();
    extensionInstaller.Reset();
    environment.Reset();
    if (window) {
        DestroyWindow(window);
    }
}

/// Obtains a content policy associated with the WebView environment.
ComPtr<ContentPolicy> AcquireContentPolicy(ICoreWebView2* browser, ICoreWebView2Environment* environment,
        HRESULT& result) {
    BrowserContainer* scope = GetBrowserProfile().ForEnvironment(environment);
    if (!scope) {
        result = E_ACCESSDENIED;
        return {};
    }
    result = S_OK;
    PolicyMap::iterator found = Policies.find(scope->id);
    if (found != Policies.end()) {
        return found->second;
    }
    ComPtr<ContentPolicy> policy = Microsoft::WRL::Make<ContentPolicy>();
    if (!policy) {
        result = E_OUTOFMEMORY;
        return {};
    }
    policy->container = scope;
    result = policy->Initialize(browser, environment, nullptr);
    if (FAILED(result)) {
        policy->Close();
        return {};
    }
    Policies.emplace(scope->id, policy);
    return policy;
}

/// Reports whether the current browser session is working offline.
bool IsWorkingOffline() {
    return workingOffline.load();
}

/// Switches every browser profile to the requested network mode without navigating its tabs.
void SetWorkingOffline(bool offline) {
    workingOffline.store(offline);
    for (const PolicyMap::value_type& entry : Policies) {
        entry.second->UpdateOfflineMode();
    }
}

/// Updates all existing tabs in this profile before the next navigation.
void ContentPolicy::UpdateOfflineMode() const {
    for (HWND client : clients) {
        SendMessageW(client, WorkOfflineChangedMessage, 0, 0);
    }
}

/// Registers a browser window for content policy updates.
void ContentPolicy::RegisterClient(HWND client) {
    clients.push_back(client);
}

/// Removes a browser window from the content policy notifications.
void ContentPolicy::UnregisterClient(HWND client) {
    std::erase(clients, client);
}

/// Checks whether the requested address belongs to the bundled extension.
bool ContentPolicy::OwnsResource(const std::wstring& address) const {
    return !policyUrl.empty() && address.starts_with(policyUrl.substr(0, policyUrl.rfind(L'/') + 1));
}

/// Returns the address of the extension's options page.
std::wstring ContentPolicy::OptionsUrl() const {
    size_t slash = policyUrl.rfind(L'/');
    return policyUrl.substr(0, slash + 1) + L"html/options.html";
}

/// Requests a refresh of the current content filter lists.
void ContentPolicy::RequestFilterUpdate() {
    refreshFilters = true;
    for (HWND client : clients) {
        PostMessageW(client, ContentFiltersChangedMessage, 0, 0);
    }
}

/// Forwards a filter update request to the active content policy.
void RequestContentFilterUpdate() {
    for (const PolicyMap::value_type& entry : Policies) {
        entry.second->RequestFilterUpdate();
    }
}

/// Releases the application-managed content policy instance.
void CloseContentPolicy() {
    for (const PolicyMap::value_type& entry : Policies) {
        entry.second->Close();
    }
    Policies.clear();
    Preparation.reset();
}

/// Returns the options address for Enhancer for YouTube.
std::wstring EnhancerOptionsUrl(const std::wstring& id) {
    PolicyMap::const_iterator found = Policies.find(id);
    if (found == Policies.end()) {
        return {};
    }
    return found->second->OptionsUrl();
}
