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

#include "BrowserProfile.h"
#include "WebScape.h"
#include "Localization.h"
#include "NetworkLog.h"
#include "NetworkRules.h"
#include "PageStyles.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl.h>
#include <algorithm>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Xml.Dom.h>

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;
using namespace winrt::Windows::Data::Xml::Dom;

static constexpr DWORD MutedTabFlag = 0x01;
static constexpr DWORD DownloadTabFlag = 0x02;
static BrowserProfile Profile;
static bool ProfileLoaded = false;

/// Returns the current browser profile, loading it on first use.
BrowserProfile& GetBrowserProfile() {
    if (!ProfileLoaded) {
        ProfileLoaded = true;
        Profile.Load();
    }
    return Profile;
}

/// Updates the most recent entries and saves the browser profile.
bool RememberBrowserHistory(std::vector<std::wstring>& history, const std::wstring& text,
        const std::wstring& replaced) {
    bool removed = !replaced.empty() && replaced != text && std::erase(history, replaced) != 0;
    if (!removed && !history.empty() && history.front() == text) {
        return false;
    }
    std::vector<std::wstring>::iterator found = std::find(history.begin(), history.end(), text);
    bool added = found == history.end();
    if (!added) {
        history.erase(found);
    }
    history.insert(history.begin(), text);
    if (history.size() > BrowserHistoryLimit) {
        history.resize(BrowserHistoryLimit);
    }
    if (!GetBrowserProfile().Save()) {
        LogNetworkDiagnostic(T(TXT_THE_ADDRESS_OR_SEARCH_HISTORY_COULD_NOT_BE));
    }
    return added;
}

/// Returns the last profile operation's error code.
HRESULT BrowserProfile::Error() const {
    return error;
}

/// Stores and reports a browser profile error.
bool BrowserProfile::Diagnose(const wchar_t* operation, HRESULT result) {
    error = result;
    wchar_t message[256] = {};
    swprintf_s(message, PRODUCT_NAME L": %ls: 0x%08X\n", operation, static_cast<unsigned int>(result));
    OutputDebugStringW(message);
    return false;
}

/// Resolves the browser profile XML path within the roaming user profile.
std::wstring BrowserProfile::Path() {
    if (path.empty()) {
        PWSTR roaming = nullptr;
        HRESULT result = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming);
        if (FAILED(result)) {
            Diagnose(L"Find the roaming browser configuration", result);
            return {};
        }
        path = std::wstring(roaming) + L"\\" PRODUCT_PATH L"\\profile.xml";
        CoTaskMemFree(roaming);
    }
    return path;
}

/// Removes leading and trailing whitespace from a profile text value.
static std::wstring TrimProfileText(const std::wstring& text) {
    size_t first = text.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
        return {};
    }
    size_t last = text.find_last_not_of(L" \t\r\n");
    return text.substr(first, last - first + 1);
}

/// Reads the stored state of an extension rule.
static ExtensionState ParseExtensionState(const XmlElement& element, const wchar_t* name) {
    std::wstring text(element.GetAttribute(name));
    if (text.empty() || text == L"inherit") {
        return ExtensionState::Inherit;
    }
    if (text == L"on") {
        return ExtensionState::Enabled;
    }
    if (text == L"off") {
        return ExtensionState::Disabled;
    }
    winrt::throw_hresult(E_INVALIDARG);
}

/// Converts an extension rule state to its XML representation.
static const wchar_t* FormatExtensionState(ExtensionState value) {
    if (value == ExtensionState::Enabled) {
        return L"on";
    }
    if (value == ExtensionState::Disabled) {
        return L"off";
    }
    return L"inherit";
}

/// Reads the saved entries for a browser input history.
static std::vector<std::wstring> ReadBrowserHistory(const XmlElement& root, const wchar_t* selector,
    bool addresses) {
    std::vector<std::wstring> history;
    for (const IXmlNode& node : root.SelectNodes(selector)) {
        std::wstring text(node.InnerText());
        if (!text.empty()
                && history.size() < BrowserHistoryLimit
                && (!addresses || !IsInternalBrowserPage(text))) {
            history.push_back(text);
        }
    }
    return history;
}

/// Restores the navigation history associated with a saved tab.
static void ReadTabHistory(const XmlElement& element, BrowserTabState& state) {
    IXmlNode history = element.SelectSingleNode(L"./History");
    if (!history) {
        state.history.push_back(state.address);
        return;
    }
    std::wstring position(history.as<XmlElement>().GetAttribute(L"selected"));
    if (position.empty() || position.find_first_not_of(L"0123456789") != std::wstring::npos) {
        winrt::throw_hresult(E_INVALIDARG);
    }
    unsigned long selected = wcstoul(position.c_str(), nullptr, 10);
    unsigned long count = 0;
    for (const IXmlNode& entry : history.SelectNodes(L"./Entry")) {
        std::wstring address(entry.InnerText());
        if (address.empty()) {
            winrt::throw_hresult(E_INVALIDARG);
        }
        if (!IsInternalBrowserPage(address)) {
            if (count <= selected) {
                state.historyIndex = static_cast<int>(state.history.size());
            }
            state.history.push_back(address);
        }
        ++count;
    }
    if (selected >= count
            || state.history.empty()
            || state.history[static_cast<size_t>(state.historyIndex)] != state.address) {
        winrt::throw_hresult(E_INVALIDARG);
    }
}

/// Loads the profile settings, histories and browser sessions from XML.
bool BrowserProfile::Load() {
    std::wstring file = Path();
    if (file.empty()) {
        valid = false;
        return false;
    }
    visits.SetDirectory(file.substr(0, file.find_last_of(L'\\')));
    DWORD attributes = GetFileAttributesW(file.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD failure = GetLastError();
        if (failure == ERROR_FILE_NOT_FOUND || failure == ERROR_PATH_NOT_FOUND) {
            return true;
        }
        valid = false;
        return Diagnose(L"Read browser profile XML", HRESULT_FROM_WIN32(failure));
    }
    try {
        XmlDocument document;
        HRESULT result = LoadXmlFile(file, document);
        winrt::check_hresult(result);
        XmlElement root = document.DocumentElement();
        if (!root || root.NodeName() != PRODUCT_NAME L"Profile") {
            winrt::throw_hresult(E_INVALIDARG);
        }
        std::wstring version(root.GetAttribute(L"version"));
        if (version != L"1" && version != L"2") {
            winrt::throw_hresult(E_INVALIDARG);
        }
        std::vector<DomainGroup> groups;
        for (const IXmlNode& node : root.SelectNodes(L"./DomainGroups/Group")) {
            XmlElement element = node.as<XmlElement>();
            DomainGroup group;
            group.name = TrimProfileText(std::wstring(element.GetAttribute(L"name")));
            if (group.name.empty()) {
                winrt::throw_hresult(E_INVALIDARG);
            }
            for (const IXmlNode& member : node.SelectNodes(L"./Domain")) {
                std::wstring text = TrimProfileText(std::wstring(member.InnerText()));
                std::wstring domain = CanonicalDomain(text);
                if (domain.empty() || RegistrableDomain(domain).empty()) {
                    winrt::throw_hresult(E_INVALIDARG);
                }
                group.domains.push_back(domain);
            }
            if (group.domains.empty()) {
                winrt::throw_hresult(E_INVALIDARG);
            }
            groups.push_back(group);
        }
        NetworkExceptionRules exceptions;
        for (const IXmlNode& node : root.SelectNodes(L"./NetworkExceptions/Site")) {
            XmlElement element = node.as<XmlElement>();
            std::wstring source = CanonicalDomain(std::wstring(element.GetAttribute(L"domain")));
            if (RegistrableDomain(source).empty()) {
                winrt::throw_hresult(E_INVALIDARG);
            }
            for (const IXmlNode& member : node.SelectNodes(L"./Allow | ./Exclude")) {
                std::wstring target = CanonicalNetworkException(std::wstring(member.InnerText()));
                if (target.empty()) {
                    winrt::throw_hresult(E_INVALIDARG);
                }
                exceptions[source][target] = member.NodeName() == L"Allow";
            }
        }
        std::vector<ExtensionRule> rules;
        for (const IXmlNode& node : root.SelectNodes(L"./Extensions/Site")) {
            XmlElement element = node.as<XmlElement>();
            ExtensionRule rule;
            rule.domain = CanonicalDomain(std::wstring(element.GetAttribute(L"domain")));
            if (rule.domain.empty()) {
                winrt::throw_hresult(E_INVALIDARG);
            }
            rule.ublock = ParseExtensionState(element, L"ublock");
            rule.personal = ParseExtensionState(element, L"personal");
            rule.enhancer = ParseExtensionState(element, L"enhancer");
            rule.shorts = ParseExtensionState(element, L"shorts");
            rule.searchLinkFix = ParseExtensionState(element, L"searchLinkFix");
            rule.javaScript = ParseExtensionState(element, L"javaScript");
            rule.cookies = ParseExtensionState(element, L"cookies");
            rule.textOnly = ParseExtensionState(element, L"textOnly");
            rules.push_back(rule);
        }
        std::vector<BrowserSession> loadedWindows;
        IXmlNode session = root.SelectSingleNode(L"./Session");
        if (session) {
            for (const IXmlNode& node : session.SelectNodes(L"./Window")) {
                BrowserSession window;
                std::wstring selected(node.as<XmlElement>().GetAttribute(L"selected"));
                if (selected.empty() || selected.find_first_not_of(L"0123456789") != std::wstring::npos) {
                    winrt::throw_hresult(E_INVALIDARG);
                }
                unsigned long index = wcstoul(selected.c_str(), nullptr, 10);
                unsigned long count = 0;
                for (const IXmlNode& tab : node.SelectNodes(L"./Tab")) {
                    XmlElement element = tab.as<XmlElement>();
                    BrowserTabState state;
                    if (version == L"1") {
                        state.address = tab.InnerText();
                    } else {
                        state.address = element.GetAttribute(L"address");
                    }
                    state.title = element.GetAttribute(L"title");
                    state.favicon = element.GetAttribute(L"favicon");
                    std::wstring options(element.GetAttribute(L"options"));
                    if (options.find_first_not_of(L"0123456789") != std::wstring::npos) {
                        winrt::throw_hresult(E_INVALIDARG);
                    }
                    DWORD flags = wcstoul(options.c_str(), nullptr, 10);
                    state.muted = (flags & MutedTabFlag) != 0;
                    state.download = (flags & DownloadTabFlag) != 0;
                    if (state.address.empty()) {
                        state.address = L"about:blank";
                    }
                    if (!IsInternalBrowserPage(state.address)) {
                        ReadTabHistory(element, state);
                        if (count <= index) {
                            window.selected = static_cast<int>(window.tabs.size());
                        }
                        window.tabs.push_back(state);
                    }
                    ++count;
                }
                window.closedTabs = ReadClosedTabs(node.as<XmlElement>());
                if (count && index >= count) {
                    winrt::throw_hresult(E_INVALIDARG);
                }
                if (!window.tabs.empty() || !window.closedTabs.empty()) {
                    loadedWindows.push_back(std::move(window));
                }
            }
        }
        IXmlNode enhancer = root.SelectSingleNode(L"./Enhancer");
        enhancerPreferences = enhancer ? std::wstring(enhancer.GetXml()) : std::wstring();
        domainGroups.swap(groups);
        networkExceptions.swap(exceptions);
        if (root.SelectSingleNode(L"./Extensions")) {
            extensionRules.swap(rules);
        }
        windows.swap(loadedWindows);
        addressHistory = ReadBrowserHistory(root, L"./History/Addresses/Address", true);
        searchHistory = ReadBrowserHistory(root, L"./History/Searches/Search", false);
        findHistory = ReadBrowserHistory(root, L"./History/FindQueries/Query", false);
        PageStyles::Load(root);
        PageZoom::Load(root);
        valid = true;
        error = S_OK;
        return true;
    } catch (const winrt::hresult_error& failure) {
        valid = false;
        return Diagnose(L"Parse browser profile XML", failure.code());
    }
}

/// Saves the changes to the specified domain's network exceptions.
bool BrowserProfile::UpdateNetworkExceptions(const std::wstring& source, const std::set<std::wstring>& add,
    const std::set<std::wstring>& remove) {
    if (source != CanonicalDomain(source) || RegistrableDomain(source).empty()) {
        return Diagnose(L"Validate network exception source", E_INVALIDARG);
    }
    for (const std::wstring& domain : add) {
        if (domain.empty() || domain != CanonicalNetworkException(domain)) {
            return Diagnose(L"Validate network exception target", E_INVALIDARG);
        }
    }
    NetworkExceptionRules previous = networkExceptions;
    ChangeNetworkExceptions(networkExceptions, source, add, remove);
    if (networkExceptions == previous || Save()) {
        return true;
    }
    networkExceptions.swap(previous);
    return false;
}

/// Appends a named child element to the profile document.
static XmlElement AppendProfileElement(const XmlDocument& document, const IXmlNode& parent,
    const wchar_t* name, int depth) {
    std::wstring indent = L"\r\n" + std::wstring(depth * 4, L' ');
    parent.AppendChild(document.CreateTextNode(indent));
    XmlElement element = document.CreateElement(name);
    parent.AppendChild(element);
    return element;
}

/// Adds the indentation needed to close the current XML element.
static void CloseProfileElement(const XmlDocument& document, const IXmlNode& element, int depth) {
    std::wstring indent = L"\r\n" + std::wstring(depth * 4, L' ');
    element.AppendChild(document.CreateTextNode(indent));
}

/// Writes the browser profile and its saved session state to disk.
bool BrowserProfile::Save() {
    if (!valid || Path().empty()) {
        return false;
    }
    try {
        XmlDocument document;
        XmlElement root = document.CreateElement(PRODUCT_NAME L"Profile");
        root.SetAttribute(L"version", L"2");
        document.AppendChild(root);
        XmlElement groups = AppendProfileElement(document, root, L"DomainGroups", 1);
        for (const DomainGroup& group : domainGroups) {
            XmlElement element = AppendProfileElement(document, groups, L"Group", 2);
            element.SetAttribute(L"name", group.name);
            for (const std::wstring& domain : group.domains) {
                XmlElement member = AppendProfileElement(document, element, L"Domain", 3);
                member.InnerText(domain);
            }
            CloseProfileElement(document, element, 2);
        }
        CloseProfileElement(document, groups, 1);
        XmlElement exceptions = AppendProfileElement(document, root, L"NetworkExceptions", 1);
        for (const NetworkExceptionRules::value_type& site : networkExceptions) {
            XmlElement element = AppendProfileElement(document, exceptions, L"Site", 2);
            element.SetAttribute(L"domain", site.first);
            for (const NetworkTargets::value_type& rule : site.second) {
                const wchar_t* name = rule.second ? L"Allow" : L"Exclude";
                XmlElement target = AppendProfileElement(document, element, name, 3);
                target.InnerText(rule.first);
            }
            CloseProfileElement(document, element, 2);
        }
        CloseProfileElement(document, exceptions, 1);
        PageStyles::Write(document, root);
        PageZoom::Write(document, root);
        XmlElement extensions = AppendProfileElement(document, root, L"Extensions", 1);
        for (const ExtensionRule& rule : extensionRules) {
            XmlElement element = AppendProfileElement(document, extensions, L"Site", 2);
            element.SetAttribute(L"domain", rule.domain);
            element.SetAttribute(L"ublock", FormatExtensionState(rule.ublock));
            element.SetAttribute(L"personal", FormatExtensionState(rule.personal));
            element.SetAttribute(L"enhancer", FormatExtensionState(rule.enhancer));
            element.SetAttribute(L"shorts", FormatExtensionState(rule.shorts));
            element.SetAttribute(L"searchLinkFix", FormatExtensionState(rule.searchLinkFix));
            element.SetAttribute(L"javaScript", FormatExtensionState(rule.javaScript));
            element.SetAttribute(L"cookies", FormatExtensionState(rule.cookies));
            element.SetAttribute(L"textOnly", FormatExtensionState(rule.textOnly));
        }
        CloseProfileElement(document, extensions, 1);
        if (!enhancerPreferences.empty()) {
            XmlDocument preferences;
            preferences.LoadXml(enhancerPreferences);
            root.AppendChild(document.CreateTextNode(L"\r\n    "));
            root.AppendChild(document.ImportNode(preferences.DocumentElement(), true));
        }
        XmlElement history = AppendProfileElement(document, root, L"History", 1);
        XmlElement addresses = AppendProfileElement(document, history, L"Addresses", 2);
        for (const std::wstring& address : addressHistory) {
            XmlElement item = AppendProfileElement(document, addresses, L"Address", 3);
            item.InnerText(address);
        }
        CloseProfileElement(document, addresses, 2);
        XmlElement searches = AppendProfileElement(document, history, L"Searches", 2);
        for (const std::wstring& search : searchHistory) {
            XmlElement item = AppendProfileElement(document, searches, L"Search", 3);
            item.InnerText(search);
        }
        CloseProfileElement(document, searches, 2);
        XmlElement findQueries = AppendProfileElement(document, history, L"FindQueries", 2);
        for (const std::wstring& query : findHistory) {
            XmlElement item = AppendProfileElement(document, findQueries, L"Query", 3);
            item.InnerText(query);
        }
        CloseProfileElement(document, findQueries, 2);
        CloseProfileElement(document, history, 1);
        XmlElement session = AppendProfileElement(document, root, L"Session", 1);
        for (const BrowserSession& window : windows) {
            XmlElement element = AppendProfileElement(document, session, L"Window", 2);
            element.SetAttribute(L"selected", std::to_wstring(window.selected));
            if (restoreTabs) {
                for (const BrowserTabState& state : window.tabs) {
                    XmlElement tab = AppendProfileElement(document, element, L"Tab", 3);
                    tab.SetAttribute(L"title", state.title);
                    tab.SetAttribute(L"favicon", state.favicon);
                    tab.SetAttribute(L"address", state.address);
                    DWORD flags = state.muted ? MutedTabFlag : 0;
                    if (state.download) {
                        flags |= DownloadTabFlag;
                    }
                    if (flags) {
                        tab.SetAttribute(L"options", std::to_wstring(flags));
                    }
                    XmlElement navigationHistory = AppendProfileElement(document, tab, L"History", 4);
                    std::vector<std::wstring> entries = state.history;
                    int selected = state.historyIndex;
                    if (entries.empty()) {
                        entries.push_back(state.address);
                        selected = 0;
                    }
                    navigationHistory.SetAttribute(L"selected", std::to_wstring(selected));
                    for (const std::wstring& address : entries) {
                        XmlElement entry = AppendProfileElement(document, navigationHistory, L"Entry", 5);
                        entry.InnerText(address);
                    }
                    CloseProfileElement(document, navigationHistory, 4);
                    CloseProfileElement(document, tab, 3);
                }
            }
            WriteClosedTabs(document, element, window.closedTabs);
            CloseProfileElement(document, element, 2);
        }
        CloseProfileElement(document, session, 1);
        CloseProfileElement(document, root, 0);
        HRESULT result = SaveXmlFile(path, document);
        if (FAILED(result)) {
            return Diagnose(L"Save browser profile XML", result);
        }
        return true;
    } catch (const winrt::hresult_error& failure) {
        return Diagnose(L"Write browser profile XML", failure.code());
    }
}

/// Writes a JSON extension preference value to the profile XML.
static XmlElement WritePreferenceValue(const XmlDocument& document, const IXmlNode& parent,
    const std::wstring& name, const IJsonValue& value, int depth) {
    parent.AppendChild(document.CreateTextNode(L"\r\n" + std::wstring(depth * 4, L' ')));
    XmlElement element = document.CreateElement(L"Value");
    element.SetAttribute(L"name", name);
    parent.AppendChild(element);
    JsonValueType type = value.ValueType();
    if (type == JsonValueType::Object) {
        element.SetAttribute(L"type", L"object");
        for (const winrt::Windows::Foundation::Collections::IKeyValuePair<winrt::hstring, IJsonValue>& item
                : value.GetObject()) {
            WritePreferenceValue(document, element, std::wstring(item.Key()), item.Value(), depth + 1);
        }
    } else if (type == JsonValueType::Array) {
        element.SetAttribute(L"type", L"array");
        for (const IJsonValue& item : value.GetArray()) {
            WritePreferenceValue(document, element, L"", item, depth + 1);
        }
    } else if (type == JsonValueType::String) {
        element.SetAttribute(L"type", L"string");
        element.InnerText(value.GetString());
    } else if (type == JsonValueType::Boolean) {
        element.SetAttribute(L"type", L"boolean");
        element.InnerText(value.GetBoolean() ? L"true" : L"false");
    } else if (type == JsonValueType::Number) {
        element.SetAttribute(L"type", L"number");
        element.InnerText(value.Stringify());
    } else {
        element.SetAttribute(L"type", L"null");
    }
    if (type == JsonValueType::Object || type == JsonValueType::Array) {
        element.AppendChild(document.CreateTextNode(L"\r\n" + std::wstring(depth * 4, L' ')));
    }
    return element;
}

/// Serializes extension preferences into the browser profile XML.
std::wstring WriteExtensionPreferences(const JsonObject& preferences) {
    XmlDocument document;
    XmlElement root = document.CreateElement(L"Enhancer");
    document.AppendChild(root);
    WritePreferenceValue(document, root, L"preferences", preferences, 2);
    root.AppendChild(document.CreateTextNode(L"\r\n    "));
    return std::wstring(document.GetXml());
}

/// Reconstructs a JSON extension preference value from XML.
static IJsonValue ReadPreferenceValue(const XmlElement& element) {
    winrt::hstring type = element.GetAttribute(L"type");
    if (type == L"object") {
        JsonObject object;
        for (const IXmlNode& child : element.SelectNodes(L"./Value")) {
            XmlElement value = child.as<XmlElement>();
            object.SetNamedValue(value.GetAttribute(L"name"), ReadPreferenceValue(value));
        }
        return object;
    }
    if (type == L"array") {
        JsonArray array;
        for (const IXmlNode& child : element.SelectNodes(L"./Value")) {
            array.Append(ReadPreferenceValue(child.as<XmlElement>()));
        }
        return array;
    }
    if (type == L"string") {
        return JsonValue::CreateStringValue(element.InnerText());
    }
    if (type == L"boolean") {
        if (element.InnerText() != L"true" && element.InnerText() != L"false") {
            winrt::throw_hresult(E_INVALIDARG);
        }
        return JsonValue::CreateBooleanValue(element.InnerText() == L"true");
    }
    if (type == L"number") {
        JsonValue value = JsonValue::Parse(element.InnerText());
        if (value.ValueType() != JsonValueType::Number) {
            winrt::throw_hresult(E_INVALIDARG);
        }
        return value;
    }
    if (type == L"null") {
        return JsonValue::Parse(L"null");
    }
    winrt::throw_hresult(E_INVALIDARG);
}

/// Reconstructs the extension preferences object from profile XML.
JsonObject ReadExtensionPreferences(const std::wstring& xml) {
    XmlDocument document;
    document.LoadXml(xml);
    IXmlNode value = document.SelectSingleNode(L"/Enhancer/Value[@name='preferences']");
    if (!value) {
        winrt::throw_hresult(E_INVALIDARG);
    }
    return ReadPreferenceValue(value.as<XmlElement>()).GetObject();
}

/// Reads bounded UTF-8 XML and applies the caller’s maximum element depth.
HRESULT LoadXmlFile(const std::wstring& path, XmlDocument& document, uint32_t maximumDepth) {
    ComPtr<IStream> stream;
    HRESULT result = SHCreateStreamOnFileEx(path.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
        FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream);
    if (FAILED(result)) {
        return result;
    }
    STATSTG information = {};
    result = stream->Stat(&information, STATFLAG_NONAME);
    if (FAILED(result)) {
        return result;
    }
    if (!information.cbSize.QuadPart || information.cbSize.QuadPart > 32 * 1024 * 1024) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
    ULONG size = information.cbSize.LowPart;
    std::vector<char> bytes(size);
    ULONG read = 0;
    result = stream->Read(bytes.data(), size, &read);
    if (FAILED(result) || read != size) {
        return HRESULT_FROM_WIN32(ERROR_READ_FAULT);
    }
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, nullptr, 0);
    if (!length) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    std::wstring text(length, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, text.data(), length);
    XmlLoadSettings settings;
    settings.ProhibitDtd(true);
    settings.ResolveExternals(false);
    settings.MaxElementDepth(maximumDepth);
    if (!text.empty() && text.front() == 0xFEFF) {
        text.erase(0, 1);
    }
    document.LoadXml(text, settings);
    return S_OK;
}

/// Writes the XML document to a temporary file before replacing the previous copy.
HRESULT SaveXmlFile(const std::wstring& path, const XmlDocument& document) {
    std::wstring directory = path.substr(0, path.find_last_of(L"\\"));
    int created = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (created != ERROR_SUCCESS && created != ERROR_ALREADY_EXISTS) {
        return HRESULT_FROM_WIN32(created);
    }
    std::wstring xml = L"<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        + std::wstring(document.GetXml()) + L"\r\n";
    std::string bytes = "\xEF\xBB\xBF" + winrt::to_string(xml);
    std::wstring temporary = path + L".tmp";
    ComPtr<IStream> stream;
    DWORD mode = STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE;
    HRESULT result = SHCreateStreamOnFileEx(temporary.c_str(), mode,
        FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &stream);
    if (SUCCEEDED(result)) {
        ULONG written = 0;
        result = stream->Write(bytes.data(), static_cast<ULONG>(bytes.size()), &written);
        if (SUCCEEDED(result) && written != bytes.size()) {
            result = HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        }
    }
    if (SUCCEEDED(result)) {
        result = stream->Commit(STGC_DEFAULT);
    }
    stream.Reset();
    if (SUCCEEDED(result)
        && !MoveFileExW(temporary.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    if (FAILED(result)) {
        DeleteFileW(temporary.c_str());
    }
    return result;
}
