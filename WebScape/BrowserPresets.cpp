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

#include "BrowserPresets.h"
#include "BrowserDialogs.h"
#include "resource.h"
#include <commctrl.h>
#include <shlwapi.h>
#include <algorithm>
#include <set>
#include <string_view>
#include <utility>
#include <vector>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.Collections.h>

using namespace winrt::Windows::Data::Xml::Dom;

static constexpr UINT FirstSearchEngineCommand = 42000;
static UINT DefaultSearchEngine = 0;
static std::vector<SearchEngine> SearchEngines;

/// Sets the native selection style while the input edits are created.
LRESULT CALLBACK ComboEditCreationProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HCBT_CREATEWND) {
        HWND handle = reinterpret_cast<HWND>(wParam);
        wchar_t className[16] = {};
        GetClassNameW(handle, className, ARRAYSIZE(className));
        CBT_CREATEWNDW* creation = reinterpret_cast<CBT_CREATEWNDW*>(lParam);
        if (!(creation->lpcs->style & ES_MULTILINE)
                && CompareStringOrdinal(className, -1, WC_EDITW, -1, TRUE) == CSTR_EQUAL) {
            creation->lpcs->style &= ~ES_NOHIDESEL;
            LONG_PTR style = GetWindowLongPtrW(handle, GWL_STYLE);
            SetWindowLongPtrW(handle, GWL_STYLE, style & ~ES_NOHIDESEL);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

/// Reads only printable HTTP header values from browser settings.
std::wstring ReadBrowserHeader(std::wstring value) {
    for (wchar_t character : value) {
        if (character < L' ' || character > L'~') {
            return {};
        }
    }
    return value;
}

/// Returns the native edit used to display the value of an editable combo box.
HWND BrowserHeaderEdit(HWND combo) {
    COMBOBOXINFO info = { sizeof(info) };
    if (GetComboBoxInfo(combo, &info)) {
        return info.hwndItem;
    }
    return combo;
}

/// Restores a saved header and offers editable presets.
void PopulateBrowserHeader(HWND combo, std::span<const wchar_t* const> presets, const std::wstring& value) {
    for (const wchar_t* preset : presets) {
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(preset));
    }
    SetWindowTextW(combo, value.c_str());
    HWND edit = BrowserHeaderEdit(combo);
    SendMessageW(edit, EM_SETSEL, 0, 0);
    SendMessageW(edit, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(L"WebView2"));
}

/// Installs selection gestures and the edit menu on the HTTP header controls.
bool InstallBrowserHeaderSelection(HWND parent) {
    for (int id : { IDC_USER_AGENT, IDC_ACCEPT_LANGUAGE, IDC_ACCEPT }) {
        HWND edit = BrowserHeaderEdit(GetDlgItem(parent, id));
        if (!edit || !InstallBrowserEditHandler(edit)) {
            return false;
        }
    }
    return true;
}

/// Aligns the header label with its edit and sizes the combo box dropdown.
void LayoutBrowserHeader(HWND parent, int control, int label) {
    HWND combo = GetDlgItem(parent, control);
    HWND edit = BrowserHeaderEdit(combo);
    UpdateComboBoxMetrics(combo);
    UpdateEditMetrics(edit, combo);
    AlignSettingsControl(GetDlgItem(parent, label), edit);
    UpdateComboBoxDropDownSize(combo);
}

/// Identifies the input with an invalid HTTP header value.
void ShowBrowserHeaderError(HWND owner, HWND combo, const wchar_t* caption) {
    wchar_t error[256] = {};
    DWORD length = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
        ERROR_INVALID_DATA, 0, error, ARRAYSIZE(error), nullptr);
    if (length) {
        MessageBoxW(owner, error, caption, MB_OK | MB_ICONWARNING);
    } else {
        MessageBeep(MB_ICONWARNING);
    }
    SetFocus(combo);
}

/// Returns the release information URL for a browser preset that tracks the latest version.
const wchar_t* BrowserVersionUrl(const std::wstring& selection) {
    if (selection == LatestFirefox) {
        return L"https://product-details.mozilla.org/1.0/firefox_versions.json";
    }
    if (selection == LatestChrome) {
        return L"https://versionhistory.googleapis.com/v1/chrome/platforms/win64/channels/stable/versions/"
            L"all/releases?filter=endtime=none&order_by=version%20desc&page_size=1";
    }
    if (selection == LatestEdge) {
        return L"https://edgeupdates.microsoft.com/api/products";
    }
    if (selection == LatestSafari) {
        return L"https://support.apple.com/en-us/100100";
    }
    return L"";
}

/// Builds the User-Agent value for the selected preset and the available release version.
std::wstring ResolveBrowserUserAgent(const std::wstring& selection, const std::wstring& version) {
    if (selection == LatestSafari) {
        std::wstring release = version.empty() ? L"27.3.1" : version;
        return L"Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) "
            L"Version/" + release + L" Safari/605.1.15";
    }
    std::wstring major = version.substr(0, version.find(L'.'));
    if (selection == LatestFirefox) {
        if (major.empty()) {
            major = L"162";
        }
        return L"Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:" + major + L".0) Gecko/20100101 Firefox/"
            + major + L".0";
    }
    if (selection == LatestChrome || selection == LatestEdge) {
        if (major.empty()) {
            major = selection == LatestEdge ? L"159" : L"160";
        }
        std::wstring agent = L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like "
            L"Gecko) Chrome/" + major + L".0.0.0 Safari/537.36";
        if (selection == LatestEdge) {
            agent += L" Edg/" + major + L".0.0.0";
        }
        return agent;
    }
    return selection;
}

/// Applies a user agent and restores the original string when the override is cleared.
HRESULT SetBrowserUserAgent(ICoreWebView2Settings* settings, const std::wstring& value,
        std::wstring& original) {
    if (value.empty() && original.empty()) {
        return S_OK;
    }
    Microsoft::WRL::ComPtr<ICoreWebView2Settings2> identity;
    HRESULT result = settings->QueryInterface(IID_PPV_ARGS(&identity));
    if (SUCCEEDED(result) && original.empty()) {
        PWSTR current = nullptr;
        result = identity->get_UserAgent(&current);
        if (SUCCEEDED(result) && current) {
            original = current;
        }
        CoTaskMemFree(current);
    }
    if (SUCCEEDED(result)) {
        const std::wstring& agent = value.empty() ? original : value;
        result = identity->put_UserAgent(agent.c_str());
        if (SUCCEEDED(result) && value.empty()) {
            original.clear();
        }
    }
    return result;
}

/// Orders search engines by their display names using the same collation as bookmarks.
static bool CompareSearchEngines(const SearchEngine& first, const SearchEngine& second) {
    return StrCmpLogicalW(first.name.c_str(), second.name.c_str()) < 0;
}

/// Finds the saved engine identifier or uses the first entry from the XML file.
UINT SearchEngineIndex(const std::wstring& selection) {
    for (UINT index = 0; index < SearchEngines.size(); ++index) {
        if (selection == SearchEngines[index].id) {
            return index;
        }
    }
    return DefaultSearchEngine;
}

/// Loads and validates the embedded search engine list on first use.
static bool LoadSearchEngines() {
    if (!SearchEngines.empty()) {
        return true;
    }
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(IDR_SEARCH_ENGINES), RT_RCDATA);
    if (!resource) {
        return false;
    }
    HGLOBAL loaded = LoadResource(instance, resource);
    if (!loaded) {
        return false;
    }
    const char* bytes = static_cast<const char*>(LockResource(loaded));
    DWORD length = SizeofResource(instance, resource);
    if (!bytes || !length) {
        return false;
    }
    try {
        std::string_view xml(bytes, length);
        if (xml.starts_with("\xEF\xBB\xBF")) {
            xml.remove_prefix(3);
        }
        winrt::hstring text = winrt::to_hstring(xml);
        XmlLoadSettings settings;
        settings.ProhibitDtd(true);
        settings.ResolveExternals(false);
        XmlDocument document;
        document.LoadXml(text, settings);
        std::vector<SearchEngine> engines;
        std::set<std::wstring> identifiers;
        for (const IXmlNode& node : document.SelectNodes(L"/SearchEngines/SearchEngine")) {
            XmlElement element = node.as<XmlElement>();
            SearchEngine engine;
            engine.id = element.GetAttribute(L"id").c_str();
            engine.name = element.GetAttribute(L"name").c_str();
            engine.url = element.GetAttribute(L"url").c_str();
            if (engine.id.empty()
                    || engine.name.empty()
                    || engine.url.empty()
                    || !identifiers.insert(engine.id).second) {
                winrt::throw_hresult(E_INVALIDARG);
            }
            engines.push_back(std::move(engine));
        }
        if (engines.empty()) {
            winrt::throw_hresult(E_INVALIDARG);
        }
        const std::wstring preferred = engines.front().id;
        std::sort(engines.begin(), engines.end(), CompareSearchEngines);
        SearchEngines = std::move(engines);
        DefaultSearchEngine = SearchEngineIndex(preferred);
        return true;
    } catch (const winrt::hresult_error& error) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": loading SearchEngines.xml failed: 0x%08X\n",
            static_cast<unsigned int>(error.code()));
        OutputDebugStringW(message);
        return false;
    }
}

/// Returns the same alphabetically sorted engines for the menu and preferences.
std::span<const SearchEngine> GetSearchEngines() {
    if (!LoadSearchEngines()) {
        return {};
    }
    return SearchEngines;
}

/// Builds the search engine submenu in alphabetical order.
bool AppendSearchEngineMenu(HMENU navigation, const wchar_t* caption) {
    if (!LoadSearchEngines()) {
        return false;
    }
    HMENU popup = CreatePopupMenu();
    if (!popup) {
        return false;
    }
    for (UINT index = 0; index < SearchEngines.size(); ++index) {
        const wchar_t* name = SearchEngines[index].name.c_str();
        if (!AppendMenuW(popup, MF_STRING, FirstSearchEngineCommand + index, name)) {
            DestroyMenu(popup);
            return false;
        }
    }
    if (!AppendMenuW(navigation, MF_POPUP, reinterpret_cast<UINT_PTR>(popup), caption)) {
        DestroyMenu(popup);
        return false;
    }
    return true;
}

/// Marks the active search engine as the single choice in the submenu.
bool UpdateSearchEngineMenu(HMENU popup, const std::wstring& selection) {
    if (GetMenuItemID(popup, 0) != FirstSearchEngineCommand) {
        return false;
    }
    UINT selected = SearchEngineIndex(selection);
    UINT last = static_cast<UINT>(SearchEngines.size()) - 1;
    CheckMenuRadioItem(popup, 0, last, selected, MF_BYPOSITION);
    return true;
}

/// Maps a menu command to its search engine identifier.
const wchar_t* SearchEngineCommand(UINT command) {
    if (command < FirstSearchEngineCommand
            || command - FirstSearchEngineCommand >= SearchEngines.size()) {
        return nullptr;
    }
    return SearchEngines[command - FirstSearchEngineCommand].id.c_str();
}

/// Returns the search URL prefix for the saved engine selection.
const wchar_t* SearchEngineUrl(const std::wstring& selection) {
    if (!LoadSearchEngines()) {
        return nullptr;
    }
    return SearchEngines[SearchEngineIndex(selection)].url.c_str();
}
