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

#pragma once

#include "NetworkRules.h"
#include "HistoryForm.h"
#include <winrt/Windows.Data.Xml.Dom.h>
#include <cstdint>
#include "SettingsStorage.h"
#include <windows.h>
#include <list>
#include <optional>
#include <map>
#include <set>
#include <vector>
#include <winrt/Windows.Data.Json.h>

struct ICoreWebView2Environment;

inline constexpr UINT BrowserHistoryLimit = 30;

struct BrowserSession {
    int selected = 0;
    std::vector<BrowserTabState> tabs;
    std::vector<ClosedTab> closedTabs;
};

struct BrowserContainer {
    std::wstring id;
    std::wstring name;
    std::wstring directory;
    ProxySettings proxy;
    std::optional<ProxySettings> runningProxy;
    BrowsingHistory visits;
    std::vector<std::wstring> addressHistory;
    std::vector<std::wstring> searchHistory;
    std::vector<std::wstring> findHistory;

    const ProxySettings& Connection();
};

class BrowserProfile {

public:
    bool Load();
    bool Save();
    std::wstring Path();
    HRESULT Error() const;
    bool UpdateNetworkExceptions(const std::wstring& source, const std::set<std::wstring>& add,
        const std::set<std::wstring>& remove);

    bool restoreTabs = true;
    std::wstring enhancerPreferences;
    std::vector<DomainGroup> domainGroups;
    NetworkExceptionRules networkExceptions;
    std::vector<ExtensionRule> extensionRules = {
        ExtensionRule{ L"eportal.cssz.cz", ExtensionState::Disabled },
        ExtensionRule{ L"www.scribd.com", ExtensionState::Disabled }
    };
    std::wstring containerRoot;
    std::list<BrowserContainer> containers;
    BrowserContainer& standard = containers.emplace_back();
    std::vector<BrowserSession> windows;
    BrowserContainer* ForEnvironment(ICoreWebView2Environment* environment);
    BrowserContainer* FindContainer(const std::wstring& id);
    BrowserContainer* AddContainer(const std::wstring& name, const ProxySettings& proxy);

private:
    bool Diagnose(const wchar_t* operation, HRESULT result);

    bool valid = true;
    HRESULT error = S_OK;
    std::wstring path;
};

BrowserProfile& GetBrowserProfile();
bool RememberBrowserHistory(std::vector<std::wstring>& history, const std::wstring& text,
    const std::wstring& replaced = {});

std::wstring WriteExtensionPreferences(const winrt::Windows::Data::Json::JsonObject& preferences);
winrt::Windows::Data::Json::JsonObject ReadExtensionPreferences(const std::wstring& xml);

HRESULT LoadXmlFile(const std::wstring& path, winrt::Windows::Data::Xml::Dom::XmlDocument& document,
    uint32_t maximumDepth = 8);
HRESULT SaveXmlFile(const std::wstring& path, const winrt::Windows::Data::Xml::Dom::XmlDocument& document);
