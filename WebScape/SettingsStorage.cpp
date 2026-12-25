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

#include "SettingsStorage.h"
#include "WebScape.h"
#include "BrowserPresets.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <wincrypt.h>
#include <wrl.h>
#include <cwchar>
#include <limits>
#include "Localization.h"
#include "BrowserProfile.h"
#include "NetworkRules.h"
#include <algorithm>
#include <cwctype>
#include <commctrl.h>
#include <vector>
#include "PersistWindowState.h"

#pragma comment(lib, "XmlLite.lib")
#pragma comment(lib, "Crypt32.lib")

using Microsoft::WRL::ComPtr;

struct WindowPlacementBinding {
    PersistWindowState* placement;
    HWND window;
    const char* identity;
};

constexpr DWORD AllowThirdPartyFlag = 0x01;
constexpr DWORD DisableJavaScriptFlag = 0x02;
constexpr DWORD DisableCookiesFlag = 0x04;
constexpr DWORD DisableFetchMetadataFlag = 0x08;
constexpr DWORD ShowWebViewHeadersFlag = 0x10;
constexpr DWORD DisableContentBlockingFlag = 0x20;
constexpr DWORD DisableEnhancerFlag = 0x40;
constexpr DWORD DisableShortsFlag = 0x80;
constexpr DWORD DisableSearchLinkFixFlag = 0x100;
constexpr DWORD DisableCustomFiltersFlag = 0x200;
constexpr DWORD UseGenericCosmeticFlag = 0x400;
constexpr DWORD CloseTabsOnDoubleClickFlag = 0x800;
constexpr DWORD HideNavigationButtonsFlag = 0x1000;
constexpr DWORD BoldActiveTabFlag = 0x2000;
constexpr DWORD SystemPrintDialogFlag = 0x4000;
constexpr DWORD DisableGpcFlag = 0x8000;
constexpr DWORD DisableDntFlag = 0x10000;
constexpr DWORD DisableTabRestoreFlag = 0x20000;
constexpr DWORD DisableFormAutofillFlag = 0x40000;
constexpr DWORD DisableAutoCompleteFlag = 0x80000;
constexpr DWORD ProgressiveGopherFlag = 0x100000;
constexpr DWORD TextOnlyFlag = 0x200000;
constexpr DWORD WrapTextFlag = 0x400000;

static const wchar_t SettingsKey[] = L"Software\\" PRODUCT_PATH;
static constexpr const wchar_t* PreviousOptionNames[] = {
    L"BlockThirdParty",
    L"CloseTabsOnDoubleClick",
    L"ShowNavigationButtons",
    L"JavaScript",
    L"Cookies",
    L"SendFetchMetadata",
    L"HideWebViewHeaders",
    L"BlockContent",
    L"EnhancerEnabled",
    L"ShortsEnabled",
    L"SearchLinkFixEnabled",
    L"CustomFiltersEnabled",
    L"SendReferer",
    L"SimpleEditFrame"
};

static SettingsStorage Storage;
static std::vector<WindowPlacementBinding> Bindings;
static BrowserSettings Settings;
static bool Loaded = false;
static bool MigrateOptions = false;

/// Reports an error from the settings storage.
static void DiagnoseSettings(DWORD error) {
    wchar_t message[128] = {};
    swprintf_s(message, PRODUCT_NAME L": settings storage operation failed: %lu\n", error);
    OutputDebugStringW(message);
}

/// Returns the application's settings storage instance.
SettingsStorage& GetSettingsStorage() {
    return Storage;
}

/// Returns the last settings storage error.
DWORD SettingsStorage::Error() const {
    return error;
}

/// Resolves the location of the XML preferences file.
std::wstring SettingsStorage::XmlPath() {
    if (!path.empty()) {
        return path;
    }
    PWSTR roaming = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming);
    if (FAILED(result)) {
        error = static_cast<DWORD>(result);
        DiagnoseSettings(error);
        return {};
    }
    path = std::wstring(roaming) + L"\\" PRODUCT_PATH L"\\settings.xml";
    CoTaskMemFree(roaming);
    return path;
}

/// Loads the selected settings backend and its stored preferences.
bool SettingsStorage::Initialize() {
    if (initialized) {
        return valid;
    }
    initialized = true;
    std::wstring file = XmlPath();
    if (file.empty()) {
        valid = false;
        return false;
    }
    DWORD attributes = GetFileAttributesW(file.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES) {
        xml = true;
        valid = LoadXml();
        return valid;
    }
    DWORD failure = GetLastError();
    if (failure != ERROR_FILE_NOT_FOUND && failure != ERROR_PATH_NOT_FOUND) {
        error = failure;
        valid = false;
        DiagnoseSettings(error);
        return false;
    }
    return true;
}

/// Reports whether the application currently stores settings in XML.
bool SettingsStorage::UsesXml() {
    Initialize();
    return xml;
}

/// Reads the value and type associated with a setting name.
LSTATUS SettingsStorage::Read(const wchar_t* name, DWORD type, void* data, DWORD* size) {
    if (!Initialize()) {
        return error;
    }
    if (!xml) {
        DWORD actualType = 0;
        LSTATUS result = RegGetValueW(HKEY_CURRENT_USER, SettingsKey, name, RRF_RT_ANY,
            &actualType, data, size);
        if (result == ERROR_SUCCESS && actualType != type) {
            return ERROR_UNSUPPORTED_TYPE;
        }
        return result;
    }
    for (const SettingValue& value : values) {
        if (value.name != name) {
            continue;
        }
        if (value.type != type) {
            return ERROR_UNSUPPORTED_TYPE;
        }
        DWORD required = static_cast<DWORD>(value.data.size());
        DWORD capacity = *size;
        *size = required;
        if (!data) {
            return ERROR_SUCCESS;
        }
        if (capacity < required) {
            return ERROR_MORE_DATA;
        }
        if (required) {
            memcpy(data, value.data.data(), required);
        }
        return ERROR_SUCCESS;
    }
    return ERROR_FILE_NOT_FOUND;
}

/// Stages or writes a settings value in the active backend.
LSTATUS SettingsStorage::Write(const wchar_t* name, DWORD type, const void* data, DWORD size) {
    if (!Initialize()) {
        return error;
    }
    if (!xml) {
        HKEY key = nullptr;
        LSTATUS result = RegCreateKeyExW(HKEY_CURRENT_USER, SettingsKey, 0, nullptr, 0, KEY_SET_VALUE,
            nullptr, &key, nullptr);
        if (result == ERROR_SUCCESS) {
            result = RegSetValueExW(key, name, 0, type, static_cast<const BYTE*>(data), size);
            RegCloseKey(key);
        }
        return result;
    }
    SettingValue setting;
    setting.name = name;
    setting.type = type;
    if (size) {
        const BYTE* bytes = static_cast<const BYTE*>(data);
        setting.data.assign(bytes, bytes + size);
    }
    for (SettingValue& value : values) {
        if (value.name == name) {
            value = setting;
            return ERROR_SUCCESS;
        }
    }
    values.push_back(setting);
    return ERROR_SUCCESS;
}

/// Removes a named value from the active settings backend.
LSTATUS SettingsStorage::Remove(const wchar_t* name) {
    if (!Initialize()) {
        return error;
    }
    if (!xml) {
        HKEY key = nullptr;
        LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, SettingsKey, 0, KEY_SET_VALUE, &key);
        if (result == ERROR_SUCCESS) {
            result = RegDeleteValueW(key, name);
            RegCloseKey(key);
        }
        return result;
    }
    for (size_t index = 0; index < values.size(); ++index) {
        if (values[index].name == name) {
            values.erase(values.begin() + index);
            return ERROR_SUCCESS;
        }
    }
    return ERROR_FILE_NOT_FOUND;
}

/// Persists pending changes in the active settings backend.
bool SettingsStorage::Commit() {
    return Initialize() && (!xml || SaveXml());
}

/// Checks whether the settings text can be written directly in XML.
static bool IsXmlSettingText(const std::wstring& text) {
    for (size_t index = 0; index < text.size(); ++index) {
        wchar_t value = text[index];
        if (value == L'\r'
                || value < 0x20 && value != L'\t' && value != L'\n'
                || value >= 0xDC00 && value <= 0xDFFF
                || value >= 0xFFFE) {
            return false;
        }
        if (value >= 0xD800 && value <= 0xDBFF) {
            if (++index == text.size() || text[index] < 0xDC00 || text[index] > 0xDFFF) {
                return false;
            }
        }
    }
    return true;
}

/// Converts a settings value to its XML text representation.
static std::wstring EncodeSetting(const SettingValue& value, const wchar_t** encoding) {
    if (value.type == REG_DWORD && value.data.size() == sizeof(DWORD)) {
        DWORD number = 0;
        memcpy(&number, value.data.data(), sizeof(number));
        *encoding = L"decimal";
        return std::to_wstring(number);
    }
    if (value.type == REG_SZ
            && value.data.size() >= sizeof(wchar_t)
            && value.data.size() % sizeof(wchar_t) == 0) {
        std::wstring text(value.data.size() / sizeof(wchar_t), L'\0');
        memcpy(text.data(), value.data.data(), value.data.size());
        if (text.back() == L'\0' && text.find(L'\0') == text.size() - 1) {
            text.pop_back();
            if (IsXmlSettingText(text)) {
                *encoding = L"text";
                return text;
            }
        }
    }
    *encoding = L"base64";
    if (value.data.empty()) {
        return {};
    }
    DWORD length = 0;
    CryptBinaryToStringW(value.data.data(), static_cast<DWORD>(value.data.size()),
        CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &length);
    std::wstring text(length, L'\0');
    BOOL encoded = CryptBinaryToStringW(value.data.data(), static_cast<DWORD>(value.data.size()),
        CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, text.data(), &length);
    if (!encoded) {
        return {};
    }
    text.resize(length);
    return text;
}

/// Parses an unsigned number stored in the XML settings.
static bool ParseSettingNumber(const std::wstring& text, DWORD* value) {
    if (text.empty() || text.find_first_not_of(L"0123456789") != std::wstring::npos) {
        return false;
    }
    wchar_t* end = nullptr;
    unsigned long long parsed = _wcstoui64(text.c_str(), &end, 10);
    if (*end || parsed > std::numeric_limits<DWORD>::max()) {
        return false;
    }
    *value = static_cast<DWORD>(parsed);
    return true;
}

/// Decodes an XML settings value to its original registry type and bytes.
static bool DecodeSetting(const std::wstring& text, const std::wstring& encoding, SettingValue* value) {
    if (encoding == L"decimal") {
        DWORD number = 0;
        if (value->type != REG_DWORD || !ParseSettingNumber(text, &number)) {
            return false;
        }
        value->data.resize(sizeof(number));
        memcpy(value->data.data(), &number, sizeof(number));
        return true;
    }
    if (encoding == L"text") {
        if (value->type != REG_SZ) {
            return false;
        }
        size_t bytes = (text.size() + 1) * sizeof(wchar_t);
        value->data.resize(bytes);
        memcpy(value->data.data(), text.c_str(), bytes);
        return true;
    }
    if (encoding != L"base64") {
        return false;
    }
    if (text.empty()) {
        value->data.clear();
        return true;
    }
    DWORD size = 0;
    BOOL sizeKnown = CryptStringToBinaryW(text.c_str(), static_cast<DWORD>(text.size()), CRYPT_STRING_BASE64,
        nullptr, &size, nullptr, nullptr);
    if (!sizeKnown) {
        return false;
    }
    value->data.resize(size);
    return CryptStringToBinaryW(text.c_str(), static_cast<DWORD>(text.size()), CRYPT_STRING_BASE64,
        value->data.data(), &size, nullptr, nullptr) != FALSE;
}

/// Reads the requested XML attribute.
static bool ReadXmlAttribute(IXmlReader* reader, const wchar_t* name, std::wstring* value) {
    if (reader->MoveToAttributeByName(name, nullptr) != S_OK) {
        return false;
    }
    const wchar_t* text = nullptr;
    UINT length = 0;
    HRESULT result = reader->GetValue(&text, &length);
    if (SUCCEEDED(result) && text != nullptr) {
        value->assign(text, length);
    }
    reader->MoveToElement();
    return SUCCEEDED(result) && text != nullptr;
}

/// Loads the local XML representation of the preferences.
bool SettingsStorage::LoadXml() {
    ComPtr<IStream> stream;
    HRESULT result = SHCreateStreamOnFileEx(path.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
        FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream);
    STATSTG information = {};
    if (SUCCEEDED(result)) {
        result = stream->Stat(&information, STATFLAG_NONAME);
    }
    if (SUCCEEDED(result) && information.cbSize.QuadPart > 32 * 1024 * 1024) {
        result = HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    ComPtr<IXmlReader> reader;
    if (SUCCEEDED(result)) {
        result = CreateXmlReader(__uuidof(IXmlReader),
            reinterpret_cast<void**>(reader.GetAddressOf()), nullptr);
    }
    if (SUCCEEDED(result)) {
        result = reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit);
    }
    if (SUCCEEDED(result)) {
        result = reader->SetInput(stream.Get());
    }
    std::vector<SettingValue> loaded;
    SettingValue value;
    std::wstring text;
    std::wstring encoding;
    bool root = false;
    bool closed = false;
    bool inValue = false;
    XmlNodeType type = XmlNodeType_None;
    while (SUCCEEDED(result)) {
        result = reader->Read(&type);
        if (result != S_OK) {
            break;
        }
        UINT depth = 0;
        reader->GetDepth(&depth);
        if (type == XmlNodeType_Element) {
            const wchar_t* name = nullptr;
            reader->GetLocalName(&name, nullptr);
            if (depth == 0 && !root && wcscmp(name, PRODUCT_NAME L"Settings") == 0) {
                root = true;
                closed = reader->IsEmptyElement() != FALSE;
            } else if (depth == 1 && root && !inValue && wcscmp(name, L"Value") == 0) {
                std::wstring number;
                value = SettingValue();
                text.clear();
                inValue = ReadXmlAttribute(reader.Get(), L"name", &value.name)
                    && ReadXmlAttribute(reader.Get(), L"type", &number)
                    && ParseSettingNumber(number, &value.type)
                    && ReadXmlAttribute(reader.Get(), L"encoding", &encoding);
                if (!inValue || value.name.empty()) {
                    wchar_t detail[256] = {};
                    swprintf_s(detail, PRODUCT_NAME L": XML attributes: name=%ls, type=%ls, encoding=%ls.\n",
                        value.name.c_str(), number.c_str(), encoding.c_str());
                    OutputDebugStringW(detail);
                    result = E_INVALIDARG;
                } else if (reader->IsEmptyElement()) {
                    if (!DecodeSetting(text, encoding, &value)) {
                        result = E_INVALIDARG;
                    } else {
                        loaded.push_back(value);
                    }
                    inValue = false;
                }
            } else {
                result = E_INVALIDARG;
            }
        } else if (type == XmlNodeType_EndElement && depth == 1 && root && !inValue) {
            closed = true;
        } else if (type == XmlNodeType_EndElement && depth == 2 && inValue) {
            if (!DecodeSetting(text, encoding, &value)) {
                result = E_INVALIDARG;
            } else {
                loaded.push_back(value);
            }
            inValue = false;
        } else if (inValue
            && (type == XmlNodeType_Text
                || type == XmlNodeType_CDATA
                || type == XmlNodeType_Whitespace)) {
            const wchar_t* fragment = nullptr;
            UINT length = 0;
            result = reader->GetValue(&fragment, &length);
            if (SUCCEEDED(result)) {
                text.append(fragment, length);
            }
        }
    }
    if (FAILED(result) || !root || !closed || inValue) {
        wchar_t message[256] = {};
        swprintf_s(message, PRODUCT_NAME L": invalid settings XML, HRESULT %08lX, node %d, value %ls.\n",
            result, type, value.name.c_str());
        OutputDebugStringW(message);
        error = ERROR_INVALID_DATA;
        DiagnoseSettings(error);
        return false;
    }
    values.swap(loaded);
    return true;
}

/// Writes the current settings to the XML backend.
bool SettingsStorage::SaveXml() {
    std::wstring directory = path.substr(0, path.find_last_of(L"\\"));
    int created = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS) {
        error = created;
        DiagnoseSettings(error);
        return false;
    }
    std::wstring temporary = path + L".tmp";
    ComPtr<IStream> stream;
    DWORD mode = STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE;
    HRESULT result = SHCreateStreamOnFileEx(temporary.c_str(), mode,
        FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &stream);
    ComPtr<IXmlWriter> writer;
    if (SUCCEEDED(result)) {
        result = CreateXmlWriter(__uuidof(IXmlWriter),
            reinterpret_cast<void**>(writer.GetAddressOf()), nullptr);
    }
    if (SUCCEEDED(result)) {
        result = writer->SetOutput(stream.Get());
    }
    if (SUCCEEDED(result)) {
        result = writer->SetProperty(XmlWriterProperty_Indent, TRUE);
    }
    if (SUCCEEDED(result)) {
        result = writer->SetProperty(XmlWriterProperty_ByteOrderMark, TRUE);
    }
    if (SUCCEEDED(result)) {
        result = writer->WriteStartDocument(XmlStandalone_Omit);
    }
    if (SUCCEEDED(result)) {
        result = writer->WriteStartElement(nullptr, PRODUCT_NAME L"Settings", nullptr);
    }
    for (const SettingValue& value : values) {
        if (FAILED(result)) {
            break;
        }
        const wchar_t* encoding = nullptr;
        std::wstring text = EncodeSetting(value, &encoding);
        std::wstring type = std::to_wstring(value.type);
        result = writer->WriteStartElement(nullptr, L"Value", nullptr);
        if (SUCCEEDED(result)) {
            result = writer->WriteAttributeString(nullptr, L"name", nullptr, value.name.c_str());
        }
        if (SUCCEEDED(result)) {
            result = writer->WriteAttributeString(nullptr, L"type", nullptr, type.c_str());
        }
        if (SUCCEEDED(result)) {
            result = writer->WriteAttributeString(nullptr, L"encoding", nullptr, encoding);
        }
        if (SUCCEEDED(result)) {
            result = writer->WriteString(text.c_str());
        }
        if (SUCCEEDED(result)) {
            result = writer->WriteEndElement();
        }
    }
    if (SUCCEEDED(result)) {
        result = writer->WriteEndDocument();
    }
    if (SUCCEEDED(result)) {
        result = writer->Flush();
    }
    if (SUCCEEDED(result)) {
        result = stream->Commit(STGC_DEFAULT);
    }
    writer.Reset();
    stream.Reset();
    if (SUCCEEDED(result)
        && !MoveFileExW(temporary.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    if (FAILED(result)) {
        error = static_cast<DWORD>(result);
        DeleteFileW(temporary.c_str());
        DiagnoseSettings(error);
        return false;
    }
    return true;
}

/// Loads the preferences from the Windows registry.
bool SettingsStorage::LoadRegistry() {
    HKEY key = nullptr;
    LSTATUS result = RegOpenKeyExW(HKEY_CURRENT_USER, SettingsKey, 0, KEY_QUERY_VALUE, &key);
    if (result == ERROR_FILE_NOT_FOUND) {
        values.clear();
        return true;
    }
    if (result != ERROR_SUCCESS) {
        error = result;
        return false;
    }
    std::vector<SettingValue> loaded;
    std::vector<wchar_t> name(16384);
    DWORD index = 0;
    while (true) {
        DWORD length = static_cast<DWORD>(name.size());
        DWORD size = 0;
        DWORD type = 0;
        result = RegEnumValueW(key, index, name.data(), &length, nullptr, &type, nullptr, &size);
        if (result == ERROR_NO_MORE_ITEMS) {
            result = ERROR_SUCCESS;
            break;
        }
        if (result != ERROR_SUCCESS) {
            break;
        }
        SettingValue value;
        value.name.assign(name.data(), length);
        value.type = type;
        value.data.resize(size);
        length = static_cast<DWORD>(name.size());
        result = RegEnumValueW(key, index, name.data(), &length, nullptr, &type, value.data.data(), &size);
        if (result != ERROR_SUCCESS) {
            break;
        }
        loaded.push_back(value);
        ++index;
    }
    RegCloseKey(key);
    if (result != ERROR_SUCCESS) {
        error = result;
        return false;
    }
    values.swap(loaded);
    return true;
}

/// Writes the preferences to the Windows registry.
bool SettingsStorage::SaveRegistry() {
    HKEY key = nullptr;
    LSTATUS result = RegCreateKeyExW(HKEY_CURRENT_USER, SettingsKey, 0, nullptr, 0, KEY_SET_VALUE,
        nullptr, &key, nullptr);
    if (result != ERROR_SUCCESS) {
        error = result;
        return false;
    }
    for (const SettingValue& value : values) {
        result = RegSetValueExW(key, value.name.c_str(), 0, value.type, value.data.data(),
            static_cast<DWORD>(value.data.size()));
        if (result != ERROR_SUCCESS) {
            break;
        }
    }
    RegCloseKey(key);
    if (result != ERROR_SUCCESS) {
        error = result;
        return false;
    }
    return true;
}

/// Removes empty directories left by switching away from XML settings.
void SettingsStorage::RemoveXmlBranch() {
    std::wstring directory = path.substr(0, path.find_last_of(L"\\"));
    RemoveDirectoryW(directory.c_str());
    size_t separator = directory.find_last_of(L"\\");
    if (separator != std::wstring::npos) {
        directory.resize(separator);
        RemoveDirectoryW(directory.c_str());
    }
}

/// Transfers settings to the selected backend and activates it.
bool SettingsStorage::SwitchBackend(bool useXml) {
    if (!Initialize()) {
        return false;
    }
    if (xml == useXml) {
        return true;
    }
    if (useXml) {
        if (!LoadRegistry() || !SaveXml()) {
            return false;
        }
        xml = true;
        LSTATUS result = RegDeleteTreeW(HKEY_CURRENT_USER, SettingsKey);
        if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) {
            error = result;
            DiagnoseSettings(error);
            return false;
        }
    } else {
        if (!SaveRegistry()) {
            return false;
        }
        if (!DeleteFileW(path.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) {
            error = GetLastError();
            DiagnoseSettings(error);
            return false;
        }
        xml = false;
        RemoveXmlBranch();
        values.clear();
    }
    return true;
}

/// Returns the default filter-list addresses.
std::wstring DefaultFilterLists() {
    return
        L"https://ublockorigin.github.io/uAssets/filters/filters.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/privacy.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/unbreak.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/badware.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/quick-fixes.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easyprivacy.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/2_without_easylist.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/11.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/privacy-removeparam.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/lan-block.txt\n"
        L"https://malware-filter.gitlab.io/urlhaus-filter/urlhaus-filter-vivaldi-online.txt\n"
        L"https://malware-filter.gitlab.io/phishing-filter/phishing-filter.txt\n"
        L"https://pgl.yoyo.org/adservers/serverlist.php?hostformat=hosts&showintro=1&mimetype=plaintext\n"
        L"https://someonewhocares.org/hosts/hosts\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist-cookies.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/annoyances-cookies.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/18.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist-social.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/4.txt\n"
        L"https://secure.fanboy.co.nz/fanboy-antifacebook.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist-chat.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist-newsletters.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist-notifications.txt\n"
        L"https://ublockorigin.github.io/uAssets/thirdparties/easylist-annoyances.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/20.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/21.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/19.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/22.txt\n"
        L"https://ublockorigin.github.io/uAssets/filters/annoyances.txt\n"
        L"https://raw.githubusercontent.com/tomasko126/easylistczechandslovak/master/filters.txt\n"
        L"https://easylist.to/easylistgermany/easylistgermany.txt\n"
        L"https://easylist-downloads.adblockplus.org/easylistitaly.txt\n"
        L"https://raw.githubusercontent.com/MajkiIT/polish-ads-filter/master/polish-adblock-filters/"
        L"adblock.txt\n"
        L"https://raw.githubusercontent.com/olegwukr/polish-privacy-filters/master/anti-adblock.txt\n"
        L"https://filters.adtidy.org/extension/ublock/filters/3.txt\n";
}

/// Reads a stored string from the active settings storage.
static std::wstring ReadText(const wchar_t* name) {
    DWORD bytes = 0;
    LONG result = GetSettingsStorage().Read(name, REG_SZ, nullptr, &bytes);
    if (result == ERROR_FILE_NOT_FOUND) {
        return {};
    }
    if (result != ERROR_SUCCESS) {
        OutputDebugStringW(PRODUCT_NAME L": reading a browser text setting failed.\n");
        return {};
    }
    std::wstring text(bytes / sizeof(wchar_t), L'\0');
    result = GetSettingsStorage().Read(name, REG_SZ, text.data(), &bytes);
    if (result != ERROR_SUCCESS) {
        OutputDebugStringW(PRODUCT_NAME L": loading a browser text setting failed.\n");
        return {};
    }
    text.resize(wcslen(text.c_str()));
    return text;
}

/// Writes a numeric value to the active settings storage.
static LONG WriteNumber(const wchar_t* name, DWORD value) {
    return GetSettingsStorage().Write(name, REG_DWORD, &value, sizeof(value));
}

/// Reads a stored numeric setting or supplies its default value.
static DWORD ReadNumber(const wchar_t* name, DWORD fallback) {
    DWORD value = fallback;
    DWORD bytes = sizeof(value);
    LONG result = GetSettingsStorage().Read(name, REG_DWORD, &value, &bytes);
    if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) {
        OutputDebugStringW(PRODUCT_NAME L": reading a browser numeric setting failed.\n");
    }
    return value;
}

/// Restores individual browser settings from their saved option bits.
static void ApplyBrowserOptions(BrowserSettings& settings, DWORD flags) {
    settings.blockThirdParty = (flags & AllowThirdPartyFlag) == 0;
    settings.javaScript = (flags & DisableJavaScriptFlag) == 0;
    settings.cookies = (flags & DisableCookiesFlag) == 0;
    settings.sendFetchMetadata = (flags & DisableFetchMetadataFlag) == 0;
    settings.hideWebViewHeaders = (flags & ShowWebViewHeadersFlag) == 0;
    settings.blockContent = (flags & DisableContentBlockingFlag) == 0;
    settings.enhancerEnabled = (flags & DisableEnhancerFlag) == 0;
    settings.shortsEnabled = (flags & DisableShortsFlag) == 0;
    settings.searchLinkFixEnabled = (flags & DisableSearchLinkFixFlag) == 0;
    settings.customFiltersEnabled = (flags & DisableCustomFiltersFlag) == 0;
    settings.ignoreGenericCosmetic = (flags & UseGenericCosmeticFlag) == 0;
    settings.closeTabsOnDoubleClick = (flags & CloseTabsOnDoubleClickFlag) != 0;
    settings.showNavigationButtons = (flags & HideNavigationButtonsFlag) == 0;
    settings.boldActiveTab = (flags & BoldActiveTabFlag) != 0;
    settings.useSystemPrintDialog = (flags & SystemPrintDialogFlag) != 0;
    settings.progressiveGopher = (flags & ProgressiveGopherFlag) != 0;
    settings.textOnly = (flags & TextOnlyFlag) != 0;
    settings.wrapText = (flags & WrapTextFlag) != 0;
    settings.sendGpc = (flags & DisableGpcFlag) == 0;
    settings.sendDnt = (flags & DisableDntFlag) == 0;
    settings.formAutofill = (flags & DisableFormAutofillFlag) == 0;
    settings.autoComplete = (flags & DisableAutoCompleteFlag) == 0;
    settings.restoreTabs = (flags & DisableTabRestoreFlag) == 0;
}

/// Packs the current browser settings into the option flags used for storage.
static DWORD BrowserOptions(const BrowserSettings& settings) {
    DWORD flags = 0;
    if (!settings.blockThirdParty) {
        flags |= AllowThirdPartyFlag;
    }
    if (!settings.javaScript) {
        flags |= DisableJavaScriptFlag;
    }
    if (!settings.cookies) {
        flags |= DisableCookiesFlag;
    }
    if (!settings.sendFetchMetadata) {
        flags |= DisableFetchMetadataFlag;
    }
    if (!settings.hideWebViewHeaders) {
        flags |= ShowWebViewHeadersFlag;
    }
    if (!settings.blockContent) {
        flags |= DisableContentBlockingFlag;
    }
    if (!settings.enhancerEnabled) {
        flags |= DisableEnhancerFlag;
    }
    if (!settings.shortsEnabled) {
        flags |= DisableShortsFlag;
    }
    if (!settings.searchLinkFixEnabled) {
        flags |= DisableSearchLinkFixFlag;
    }
    if (!settings.customFiltersEnabled) {
        flags |= DisableCustomFiltersFlag;
    }
    if (!settings.ignoreGenericCosmetic) {
        flags |= UseGenericCosmeticFlag;
    }
    if (settings.closeTabsOnDoubleClick) {
        flags |= CloseTabsOnDoubleClickFlag;
    }
    if (!settings.showNavigationButtons) {
        flags |= HideNavigationButtonsFlag;
    }
    if (settings.boldActiveTab) {
        flags |= BoldActiveTabFlag;
    }
    if (settings.useSystemPrintDialog) {
        flags |= SystemPrintDialogFlag;
    }
    if (settings.textOnly) {
        flags |= TextOnlyFlag;
    }
    if (settings.wrapText) {
        flags |= WrapTextFlag;
    }
    if (settings.progressiveGopher) {
        flags |= ProgressiveGopherFlag;
    }
    if (!settings.sendGpc) {
        flags |= DisableGpcFlag;
    }
    if (!settings.sendDnt) {
        flags |= DisableDntFlag;
    }
    if (!settings.formAutofill) {
        flags |= DisableFormAutofillFlag;
    }
    if (!settings.autoComplete) {
        flags |= DisableAutoCompleteFlag;
    }
    if (!settings.restoreTabs) {
        flags |= DisableTabRestoreFlag;
    }
    return flags;
}

/// Reads the stored browser flags and applies them to the current settings.
static void LoadBrowserOptions(BrowserProfile& profile) {
    DWORD flags = 0;
    DWORD size = sizeof(flags);
    LSTATUS result = GetSettingsStorage().Read(L"Options", REG_DWORD, &flags, &size);
    if (result == ERROR_SUCCESS && size == sizeof(flags)) {
        ApplyBrowserOptions(Settings, flags);
        profile.restoreTabs = Settings.restoreTabs;
    } else if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND) {
        Settings.blockThirdParty = ReadNumber(L"BlockThirdParty", 1) != 0;
        Settings.closeTabsOnDoubleClick = ReadNumber(L"CloseTabsOnDoubleClick", 0) != 0;
        Settings.showNavigationButtons = ReadNumber(L"ShowNavigationButtons", 1) != 0;
        Settings.javaScript = ReadNumber(L"JavaScript", 1) != 0;
        Settings.cookies = ReadNumber(L"Cookies", 1) != 0;
        Settings.sendFetchMetadata = ReadNumber(L"SendFetchMetadata", 1) != 0;
        Settings.hideWebViewHeaders = ReadNumber(L"HideWebViewHeaders", 1) != 0;
        Settings.blockContent = ReadNumber(L"BlockContent", 1) != 0;
        Settings.enhancerEnabled = ReadNumber(L"EnhancerEnabled", 1) != 0;
        Settings.shortsEnabled = ReadNumber(L"ShortsEnabled", 1) != 0;
        Settings.searchLinkFixEnabled = ReadNumber(L"SearchLinkFixEnabled", 1) != 0;
        Settings.customFiltersEnabled = ReadNumber(L"CustomFiltersEnabled", 0) != 0;
        Settings.restoreTabs = profile.restoreTabs;
        MigrateOptions = true;
        if (!Settings.restoreTabs) {
            result = WriteNumber(L"Options", BrowserOptions(Settings));
            if (result != ERROR_SUCCESS || !GetSettingsStorage().Commit()) {
                OutputDebugStringW(PRODUCT_NAME L": migrating tab restoration preferences failed.\n");
            }
        }
    } else {
        DiagnoseSettings(result == ERROR_SUCCESS ? ERROR_INVALID_DATA : result);
    }
}

/// Returns the current browser settings, loading them once from storage.
BrowserSettings& GetBrowserSettings() {
    if (!Loaded) {
        Loaded = true;
        DWORD language = ReadNumber(L"InterfaceLanguage", DetectSystemLanguage());
        Settings.language = NormalizeLanguage(static_cast<int>(language));
        Settings.gopherBackgroundColor = ReadNumber(L"GopherBackgroundColor", Settings.gopherBackgroundColor)
            & 0x00FFFFFF;
        DWORD width = ReadNumber(L"WrapWidth", Settings.wrapWidth);
        if (width > 0 && width <= 99999) {
            Settings.wrapWidth = width;
        }
        DWORD encoding = ReadNumber(L"AcceptEncoding", static_cast<DWORD>(AcceptEncoding::Zstd));
        if (encoding <= static_cast<DWORD>(AcceptEncoding::Zstd)) {
            Settings.acceptEncoding = static_cast<AcceptEncoding>(encoding);
        }
        DWORD referer = ReadNumber(L"RefererMode", MAXDWORD);
        if (referer <= static_cast<DWORD>(RefererMode::TargetRoot)) {
            Settings.refererMode = static_cast<RefererMode>(referer);
        } else if (!ReadNumber(L"SendReferer", 1)) {
            Settings.refererMode = RefererMode::Never;
        }
        Settings.filterLists = DefaultFilterLists();
        Settings.customFilterUrl = ReadText(L"CustomFilterUrl");
        Settings.proxyMode = static_cast<ProxyMode>(ReadNumber(L"ProxyMode", 0));
        Settings.proxyProtocol = static_cast<ProxyProtocol>(ReadNumber(L"ProxyProtocol", 0));
        Settings.proxyPort = ReadNumber(L"ProxyPort", 8080);
        Settings.proxyHost = ReadText(L"ProxyHost");
        Settings.proxyUrl = ReadText(L"ProxyUrl");
        Settings.proxyBypass = ReadText(L"ProxyBypass");
        Settings.proxyRules = ReadText(L"ProxyRules");
        Settings.userAgent = ReadBrowserHeader(ReadText(L"UserAgent"));
        Settings.acceptLanguage = ReadBrowserHeader(ReadText(L"AcceptLanguage"));
        Settings.accept = ReadBrowserHeader(ReadText(L"Accept"));
        Settings.searchEngine = ReadText(L"SearchEngine");
        BrowserProfile& profile = GetBrowserProfile();
        LoadBrowserOptions(profile);
        Settings.domainGroups = profile.domainGroups;
        Settings.extensionRules = profile.extensionRules;
    }
    return Settings;
}

/// Writes a string value to the active settings storage.
static LONG WriteText(const wchar_t* name, const std::wstring& value) {
    return GetSettingsStorage().Write(name, REG_SZ, value.c_str(),
        static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
}

/// Returns the previously selected download folder.
std::wstring ReadDownloadFolder() {
    return ReadText(L"DownloadFolder");
}

/// Saves the selected download folder.
bool SaveDownloadFolder(const std::wstring& folder) {
    LONG result = WriteText(L"DownloadFolder", folder);
    return result == ERROR_SUCCESS && GetSettingsStorage().Commit();
}

/// Returns the previously selected screenshot folder.
std::wstring ReadScreenshotFolder() {
    return ReadText(L"ScreenshotFolder");
}

/// Saves the selected screenshot folder.
bool SaveScreenshotFolder(const std::wstring& folder) {
    LONG result = WriteText(L"ScreenshotFolder", folder);
    return result == ERROR_SUCCESS && GetSettingsStorage().Commit();
}

/// Writes the current browser preferences to the active settings storage.
bool SaveBrowserSettings() {
    const BrowserSettings& settings = GetBrowserSettings();
    LONG errors = WriteNumber(L"InterfaceLanguage", settings.language);
    errors |= WriteNumber(L"Options", BrowserOptions(settings));
    errors |= WriteNumber(L"GopherBackgroundColor", settings.gopherBackgroundColor);
    errors |= WriteNumber(L"WrapWidth", settings.wrapWidth);
    errors |= WriteNumber(L"AcceptEncoding", static_cast<DWORD>(settings.acceptEncoding));
    errors |= WriteNumber(L"RefererMode", static_cast<DWORD>(settings.refererMode));
    errors |= WriteText(L"CustomFilterUrl", settings.customFilterUrl);
    errors |= WriteNumber(L"ProxyMode", static_cast<DWORD>(settings.proxyMode));
    errors |= WriteNumber(L"ProxyProtocol", static_cast<DWORD>(settings.proxyProtocol));
    errors |= WriteNumber(L"ProxyPort", settings.proxyPort);
    errors |= WriteText(L"ProxyHost", settings.proxyHost);
    errors |= WriteText(L"ProxyUrl", settings.proxyUrl);
    errors |= WriteText(L"ProxyBypass", settings.proxyBypass);
    errors |= WriteText(L"ProxyRules", settings.proxyRules);
    errors |= WriteText(L"UserAgent", settings.userAgent);
    errors |= WriteText(L"AcceptLanguage", settings.acceptLanguage);
    errors |= WriteText(L"Accept", settings.accept);
    errors |= WriteText(L"SearchEngine", settings.searchEngine);
    if (MigrateOptions && errors == ERROR_SUCCESS) {
        for (const wchar_t* name : PreviousOptionNames) {
            LSTATUS result = GetSettingsStorage().Remove(name);
            if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) {
                errors |= result;
            }
        }
        MigrateOptions = errors != ERROR_SUCCESS;
    }
    BrowserProfile& profile = GetBrowserProfile();
    profile.restoreTabs = settings.restoreTabs;
    profile.domainGroups = settings.domainGroups;
    profile.extensionRules = settings.extensionRules;
    if (!profile.restoreTabs) {
        profile.windows.clear();
    }
    return errors == ERROR_SUCCESS && GetSettingsStorage().Commit() && profile.Save();
}

/// Returns the settings snapshot used to start browser environments.
const BrowserSettings& StartupBrowserSettings() {
    static const BrowserSettings settings = GetBrowserSettings();
    return settings;
}

/// Returns the proxy arguments used to start browser environments.
const std::wstring& StartupProxyArguments() {
    static const std::wstring arguments = BuildProxyArguments(StartupBrowserSettings());
    return arguments;
}

/// Validates a proposed browser settings snapshot before saving it.
bool ValidateBrowserSettings(const BrowserSettings& settings, std::wstring& error) {
    ProxyValidationError proxyError = ValidateProxySettings(settings);
    if (proxyError == ProxyValidationError::None) {
        return true;
    }
    if (proxyError == ProxyValidationError::InvalidEndpoint) {
        error = T(TXT_ENTER_A_PROXY_SERVER_AND_A_PORT_FROM);
    } else if (proxyError == ProxyValidationError::InvalidPacUrl) {
        error = T(TXT_ENTER_A_VALID_URL_FOR_AUTOMATIC_PROXY_CONFIGURATION);
    } else {
        error = T(TXT_THE_PROXY_SERVER_URL_OR_BYPASS_LIST_CONTAINS);
    }
    return false;
}

/// Builds a settings name for a window placement value.
static std::wstring PlacementName(const char* identity, const wchar_t* suffix) {
    std::wstring name;
    while (*identity) {
        name += static_cast<wchar_t>(*identity);
        ++identity;
    }
    return name + suffix;
}

/// Records a failure while reading or writing window placement.
static void PlacementError(PersistWindowState*, const PersistWindowStateEventArgs& arguments, void*) {
    wchar_t message[128] = {};
    swprintf_s(message, PRODUCT_NAME L": window placement operation failed: %lu\n", arguments.errorCode);
    OutputDebugStringW(message);
}

/// Saves the enabled parts of the window placement through the active settings storage.
static void SavePlacement(PersistWindowState* sender, const PersistWindowStateEventArgs&, void* context) {
    const char* identity = static_cast<const char*>(context);
    const PersistWindowStateData& state = sender->GetState();
    SettingsStorage& storage = GetSettingsStorage();
    LONG result = ERROR_SUCCESS;
    if (!sender->GetDisableSavePosition()) {
        POINT location = POINT{ state.x, state.y };
        result = storage.Write(PlacementName(identity, L"Location").c_str(), REG_BINARY, &location,
            sizeof(location));
    }
    if (!sender->GetDisableSaveSize()) {
        SIZE size = SIZE{ state.width, state.height };
        result |= storage.Write(PlacementName(identity, L"Size").c_str(), REG_BINARY, &size, sizeof(size));
    }
    if (!sender->GetDisableSaveWindowState()) {
        DWORD show = state.maximized || state.minimized && state.restoreMaximized ? 2 : 0;
        result |= storage.Write(PlacementName(identity, L"State").c_str(), REG_DWORD, &show, sizeof(show));
        DWORD restore = state.restoreMaximized ? 2 : 0;
        result |= storage.Write(PlacementName(identity, L"RestoreState").c_str(), REG_DWORD, &restore,
            sizeof(restore));
    }
    if (result != ERROR_SUCCESS || !storage.Commit()) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": saving window placement failed: %ld / %lu\n", result,
            storage.Error());
        OutputDebugStringW(message);
    }
}

/// Configures persistence behavior for the selected settings backend.
static void ConfigurePlacement(PersistWindowState& placement, const char* identity) {
    placement.SetAllowSaveMinimized(false);
    placement.SetErrorHandler(PlacementError);
    if (GetSettingsStorage().UsesXml()) {
        placement.SetSavingOptions(PersistWindowStateSavingOptions::None);
        placement.SetSavedHandler(SavePlacement, const_cast<char*>(identity));
    } else {
        placement.SetSavingOptions(PersistWindowStateSavingOptions::Registry);
        placement.SetSavedHandler(nullptr);
    }
}

/// Loads the saved placement from the settings storage.
static void LoadPlacement(PersistWindowState& placement, const char* identity) {
    SettingsStorage& storage = GetSettingsStorage();
    PersistWindowStateData state = placement.GetState();
    POINT point = {};
    DWORD bytes = sizeof(point);
    LSTATUS result = storage.Read(PlacementName(identity, L"Location").c_str(), REG_BINARY, &point, &bytes);
    if (result == ERROR_SUCCESS && bytes == sizeof(point)) {
        state.x = point.x;
        state.y = point.y;
    }
    SIZE size = {};
    bytes = sizeof(size);
    result = storage.Read(PlacementName(identity, L"Size").c_str(), REG_BINARY, &size, &bytes);
    if (result == ERROR_SUCCESS && bytes == sizeof(size)) {
        state.width = size.cx;
        state.height = size.cy;
    }
    DWORD show = 0;
    DWORD restore = 0;
    bytes = sizeof(show);
    storage.Read(PlacementName(identity, L"State").c_str(), REG_DWORD, &show, &bytes);
    bytes = sizeof(restore);
    storage.Read(PlacementName(identity, L"RestoreState").c_str(), REG_DWORD, &restore, &bytes);
    state.maximized = show == 2 || show == 1 && restore == 2;
    state.restoreMaximized = restore == 2;
    state.minimized = false;
    placement.Load(state);
}

/// Handles window messages received by the placement binding.
static LRESULT CALLBACK PlacementBindingProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclass, DWORD_PTR) {
    if (message == WM_NCDESTROY) {
        for (size_t index = 0; index < Bindings.size(); ++index) {
            if (Bindings[index].window == window) {
                Bindings.erase(Bindings.begin() + index);
                break;
            }
        }
        RemoveWindowSubclass(window, PlacementBindingProc, subclass);
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

/// Binds native window placement to a stable settings name.
bool AttachWindowPlacement(PersistWindowState& placement, HWND window, const char* identity) {
    ConfigurePlacement(placement, identity);
    if (!placement.SetRegistryPath(SettingsKey)) {
        return false;
    }
    if (GetSettingsStorage().UsesXml()) {
        if (placement.IsAttached()) {
            placement.Detach();
        }
        LoadPlacement(placement, identity);
    }
    if (!placement.IsAttached() && !placement.Attach(window, identity)) {
        return false;
    }
    for (const WindowPlacementBinding& binding : Bindings) {
        if (binding.window == window) {
            return true;
        }
    }
    if (!SetWindowSubclass(window, PlacementBindingProc, 0, 0)) {
        return false;
    }
    Bindings.push_back(WindowPlacementBinding{ &placement, window, identity });
    return true;
}

/// Attaches persisted placement to the browser's Find window.
bool ManageFindPlacement(HWND dialog) {
    PersistWindowState* placement = static_cast<PersistWindowState*>(
        GetPropW(dialog, COMPANY_NAME L".PersistWindowState"));
    return placement && AttachWindowPlacement(*placement, dialog, "FindForm");
}

/// Saves current placements and rebinds them after switching settings storage.
bool SwitchSettingsStorage(bool xml) {
    for (const WindowPlacementBinding& binding : Bindings) {
        binding.placement->Save();
    }
    bool success = GetSettingsStorage().SwitchBackend(xml);
    for (const WindowPlacementBinding& binding : Bindings) {
        ConfigurePlacement(*binding.placement, binding.identity);
    }
    return success;
}
