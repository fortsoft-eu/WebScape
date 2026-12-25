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

#include "InputHistory.h"
#include <commctrl.h>
#include <shlguid.h>
#include <shlwapi.h>
#include <wincrypt.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <new>

using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Make;
using namespace winrt::Windows::Data::Json;

static constexpr DWORD MaximumFileSize = 4 * 1024 * 1024;
static constexpr UINT MaximumEntries = 512;
static constexpr UINT MaximumFieldEntries = 20;

/// Locates the profile's form history file and excludes private browsing sessions.
HRESULT FormHistory::FileName(ICoreWebView2Profile* profile, std::wstring& name) {
    BOOL privateMode = FALSE;
    HRESULT result = profile->get_IsInPrivateModeEnabled(&privateMode);
    if (FAILED(result) || privateMode) {
        return result;
    }
    PWSTR directory = nullptr;
    result = profile->get_ProfilePath(&directory);
    if (SUCCEEDED(result) && directory && *directory) {
        name = std::wstring(directory) + L"\\FormHistory.dat";
    }
    CoTaskMemFree(directory);
    return result;
}

/// Connects form suggestions to the profile used by this WebView.
HRESULT FormHistory::Open(ICoreWebView2* browser) {
    ComPtr<ICoreWebView2_13> view;
    HRESULT result = browser->QueryInterface(IID_PPV_ARGS(&view));
    ComPtr<ICoreWebView2Profile> profile;
    if (SUCCEEDED(result)) {
        result = view->get_Profile(&profile);
    }
    if (SUCCEEDED(result)) {
        result = FileName(profile.Get(), path);
    }
    return result;
}

/// Releases the current history file path.
void FormHistory::Close() {
    path.clear();
}

/// Removes the history file and treats an already absent file as cleared.
static HRESULT RemoveHistoryFile(const std::wstring& file) {
    if (DeleteFileW(file.c_str())) {
        return S_OK;
    }
    DWORD error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
        return S_OK;
    }
    return HRESULT_FROM_WIN32(error);
}

/// Clears the stored form suggestions for the selected profile.
HRESULT FormHistory::Clear(ICoreWebView2Profile* profile) {
    std::wstring name;
    HRESULT result = FileName(profile, name);
    if (FAILED(result) || name.empty()) {
        return result;
    }
    HRESULT removed = RemoveHistoryFile(name);
    HRESULT temporary = RemoveHistoryFile(name + L".tmp");
    if (FAILED(removed)) {
        return removed;
    }
    return temporary;
}

/// Reads and unprotects the saved form entries for the current profile.
JsonArray FormHistory::Load() const {
    if (path.empty()) {
        return JsonArray();
    }
    winrt::file_handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND) {
            return JsonArray();
        }
        throw winrt::hresult_error(HRESULT_FROM_WIN32(error));
    }
    LARGE_INTEGER size = {};
    winrt::check_bool(GetFileSizeEx(file.get(), &size));
    if (size.QuadPart <= 0 || size.QuadPart > MaximumFileSize) {
        winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
    }
    std::vector<BYTE> bytes(size.LowPart);
    DWORD read = 0;
    winrt::check_bool(ReadFile(file.get(), bytes.data(), size.LowPart, &read, nullptr));
    DATA_BLOB encrypted = { read, bytes.data() };
    DATA_BLOB plain = {};
    winrt::check_bool(CryptUnprotectData(&encrypted, nullptr, nullptr, nullptr, nullptr,
        CRYPTPROTECT_UI_FORBIDDEN, &plain));
    std::string json(reinterpret_cast<char*>(plain.pbData), plain.cbData);
    SecureZeroMemory(plain.pbData, plain.cbData);
    LocalFree(plain.pbData);
    return JsonArray::Parse(winrt::to_hstring(json));
}

/// Serializes and protects form history before writing it to the profile.
void FormHistory::Save(const JsonArray& rows) const {
    std::string json = winrt::to_string(rows.Stringify());
    DATA_BLOB plain = { static_cast<DWORD>(json.size()), reinterpret_cast<BYTE*>(json.data()) };
    DATA_BLOB encrypted = {};
    winrt::check_bool(CryptProtectData(&plain, nullptr, nullptr, nullptr, nullptr,
        CRYPTPROTECT_UI_FORBIDDEN, &encrypted));
    std::wstring temporary = path + L".tmp";
    winrt::file_handle file(CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD written = 0;
    HRESULT result = S_OK;
    if (!file || !WriteFile(file.get(), encrypted.pbData, encrypted.cbData, &written, nullptr)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    } else if (written != encrypted.cbData) {
        result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }
    LocalFree(encrypted.pbData);
    file.close();
    if (SUCCEEDED(result) && !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    if (FAILED(result)) {
        RemoveHistoryFile(temporary);
        winrt::throw_hresult(result);
    }
}

/// Collects saved suggestions matching the requested field.
std::vector<std::wstring> FormHistory::Read(const std::wstring& key) const {
    std::vector<std::wstring> values;
    JsonArray rows = Load();
    for (UINT index = 0; index < rows.Size(); ++index) {
        JsonObject row = rows.GetObjectAt(index);
        if (row.GetNamedString(L"key") == key) {
            values.emplace_back(row.GetNamedString(L"value"));
            if (values.size() == MaximumFieldEntries) {
                break;
            }
        }
    }
    return values;
}

/// Merges submitted field values into the saved history while enforcing the entry limits.
void FormHistory::Remember(const std::wstring& site, const JsonArray& fields) const {
    if (path.empty() || !fields.Size() || fields.Size() > 64) {
        return;
    }
    JsonArray rows = Load();
    for (UINT index = 0; index < fields.Size(); ++index) {
        JsonObject field = fields.GetObjectAt(index);
        std::wstring name(field.GetNamedString(L"name"));
        std::wstring value(field.GetNamedString(L"value"));
        if (name.empty() || name.size() > 256 || value.empty() || value.size() > 256) {
            continue;
        }
        std::wstring key = site + name;
        UINT kept = 0;
        for (UINT item = 0; item < rows.Size();) {
            JsonObject row = rows.GetObjectAt(item);
            if (row.GetNamedString(L"key") != key) {
                ++item;
            } else if (row.GetNamedString(L"value") == value || ++kept >= MaximumFieldEntries) {
                rows.RemoveAt(item);
            } else {
                ++item;
            }
        }
        JsonObject row;
        row.SetNamedValue(L"key", JsonValue::CreateStringValue(key));
        row.SetNamedValue(L"value", JsonValue::CreateStringValue(value));
        rows.InsertAt(0, row);
        if (rows.Size() > MaximumEntries) {
            rows.RemoveAtEnd();
        }
    }
    Save(rows);
}

/// Copies the next suggestions into strings owned by the COM caller.
HRESULT STDMETHODCALLTYPE HistoryAutoComplete::Strings::Next(ULONG count, LPOLESTR* values, ULONG* fetched) {
    if (fetched) {
        *fetched = 0;
    }
    if (!values || !fetched && count != 1) {
        return E_POINTER;
    }
    ULONG copied = 0;
    while (copied < count && position + copied < entries.size()) {
        HRESULT result = SHStrDupW(entries[position + copied].c_str(), &values[copied]);
        if (FAILED(result)) {
            while (copied > 0) {
                CoTaskMemFree(values[--copied]);
                values[copied] = nullptr;
            }
            return result;
        }
        ++copied;
    }
    position += copied;
    if (fetched) {
        *fetched = copied;
    }
    if (copied < count) {
        return S_FALSE;
    }
    return S_OK;
}

/// Advances the suggestion enumerator by at most the number of remaining entries.
HRESULT STDMETHODCALLTYPE HistoryAutoComplete::Strings::Skip(ULONG count) {
    if (count > entries.size() - position) {
        position = entries.size();
        return S_FALSE;
    }
    position += count;
    return S_OK;
}

/// Returns the enumerator to the first suggestion.
HRESULT STDMETHODCALLTYPE HistoryAutoComplete::Strings::Reset() {
    position = 0;
    return S_OK;
}

/// Copies the suggestion list and the current enumeration position.
HRESULT STDMETHODCALLTYPE HistoryAutoComplete::Strings::Clone(IEnumString** result) {
    if (!result) {
        return E_POINTER;
    }
    *result = nullptr;
    ComPtr<Strings> copy = Make<Strings>();
    if (!copy) {
        return E_OUTOFMEMORY;
    }
    try {
        copy->entries = entries;
    } catch (const std::bad_alloc&) {
        return E_OUTOFMEMORY;
    }
    copy->position = position;
    *result = copy.Detach();
    return S_OK;
}

/// Connects Windows AutoComplete to an edit using the local history as its source.
void HistoryAutoComplete::Attach(HWND edit, bool address, bool enabled) {
    source = Make<Strings>();
    if (!source) {
        OutputDebugStringW(L"Could not allocate the AutoComplete history source.\n");
        return;
    }
    HRESULT result = CoCreateInstance(CLSID_AutoComplete, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&completion));
    if (SUCCEEDED(result)) {
        result = completion.As(&dropDown);
    }
    if (SUCCEEDED(result)) {
        DWORD options = ACO_AUTOSUGGEST;
        if (address) {
            options |= ACO_FILTERPREFIXES;
        }
        result = completion->SetOptions(options);
    }
    if (SUCCEEDED(result)) {
        result = completion->Init(edit, source.Get(), nullptr, nullptr);
    }
    if (FAILED(result)) {
        dropDown.Reset();
        completion.Reset();
        source.Reset();
        OutputDebugStringW(L"Could not initialize Windows AutoComplete for a history field.\n");
        return;
    }
    Enable(enabled);
}

/// Enables or disables the Windows suggestion list attached to the edit.
void HistoryAutoComplete::Enable(bool enabled) const {
    if (completion && FAILED(completion->Enable(enabled))) {
        OutputDebugStringW(L"Could not change the AutoComplete state.\n");
    }
}

/// Replaces changed suggestions and resets the completion source.
void HistoryAutoComplete::SetHistory(const std::vector<std::wstring>& history) {
    if (!source || source->entries == history) {
        return;
    }
    source->entries = history;
    source->Reset();
    if (FAILED(dropDown->ResetEnumerator())) {
        OutputDebugStringW(L"Could not refresh the AutoComplete history.\n");
    }
}

/// Lets the visible Windows suggestion list handle its navigation and selection keys.
bool HistoryAutoComplete::HandleKey(HWND edit, WPARAM key, LPARAM data) const {
    if (!dropDown || key != VK_UP && key != VK_DOWN && key != VK_ESCAPE && key != VK_RETURN) {
        return false;
    }
    DWORD flags = 0;
    PWSTR selection = nullptr;
    HRESULT result = dropDown->GetDropDownStatus(&flags, &selection);
    CoTaskMemFree(selection);
    if (FAILED(result) || !(flags & ACDD_VISIBLE)) {
        return false;
    }
    DefSubclassProc(edit, WM_KEYDOWN, key, data);
    return key != VK_RETURN;
}
