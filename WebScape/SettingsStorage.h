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

#include <windows.h>
#include <string>
#include <vector>
#include "NetworkRules.h"
#include "Localization.h"

inline constexpr DWORD LogCopySelection = 0x01;
inline constexpr DWORD LogCopyDouble = 0x02;
inline constexpr DWORD LogCopyTriple = 0x04;
inline constexpr DWORD LogCopyMask = LogCopySelection | LogCopyDouble | LogCopyTriple;

enum class ExtensionState {
    Inherit = -1,
    Disabled,
    Enabled
};

struct ExtensionRule {
    std::wstring domain;
    ExtensionState ublock = ExtensionState::Inherit;
    ExtensionState personal = ExtensionState::Inherit;
    ExtensionState enhancer = ExtensionState::Inherit;
    ExtensionState shorts = ExtensionState::Inherit;
    ExtensionState searchLinkFix = ExtensionState::Inherit;
    ExtensionState javaScript = ExtensionState::Inherit;
    ExtensionState cookies = ExtensionState::Inherit;
    ExtensionState textOnly = ExtensionState::Inherit;

    /// Compares extension rules for equivalent domains and settings.
    bool operator==(const ExtensionRule& other) const = default;
};

struct BrowserSettings : ProxySettings {
    AppLanguage language = DetectSystemLanguage();
    bool blockThirdParty = true;
    bool blockUserNavigation = false;
    bool restoreTabs = true;
    bool closeTabsOnDoubleClick = false;
    bool boldActiveTab = true;
    bool textOnly = false;
    bool useSystemPrintDialog = false;
    bool formAutofill = true;
    bool autoComplete = true;
    UINT historyMenuLimit = 40;
    DWORD clearDataSelection = 0;
    DWORD logCopy = LogCopyMask;
    bool showNavigationButtons = false;
    bool javaScript = true;
    bool cookies = true;
    bool sendFetchMetadata = true;
    bool sendGpc = true;
    bool sendDnt = true;
    AcceptEncoding acceptEncoding = AcceptEncoding::Zstd;
    RefererMode refererMode = RefererMode::Normal;
    bool hideWebViewHeaders = true;
    bool blockContent = true;
    bool enhancerEnabled = true;
    bool shortsEnabled = true;
    bool searchLinkFixEnabled = true;
    bool customFiltersEnabled = false;
    bool ignoreGenericCosmetic = true;
    std::wstring customFilterUrl;
    std::wstring filterLists;
    std::wstring userFilters;
    std::wstring searchEngine;
    std::wstring homePage = InitialPage;
    std::wstring userAgent;
    std::wstring acceptLanguage;
    std::wstring accept;
    std::vector<DomainGroup> domainGroups;
    std::vector<ExtensionRule> extensionRules;

    bool SiteEnabled(const std::wstring& host, ExtensionState ExtensionRule::* option, bool fallback) const;
    void SetSiteOption(const std::wstring& host, ExtensionState ExtensionRule::* option,
        ExtensionState state);

    /// Compares browser preference snapshots to detect changes.
    bool operator==(const BrowserSettings& other) const = default;
};

struct SettingValue {
    std::wstring name;
    DWORD type = REG_NONE;
    std::vector<BYTE> data;
};

class SettingsStorage {

public:
    bool SetLogCopy(DWORD options);
    bool UsesXml();
    bool SwitchBackend(bool xml);
    LSTATUS Read(const wchar_t* name, DWORD type, void* data, DWORD* size);
    LSTATUS Write(const wchar_t* name, DWORD type, const void* data, DWORD size);
    LSTATUS Remove(const wchar_t* name);
    bool Commit();
    DWORD Error() const;
    std::wstring XmlPath();

private:
    bool Initialize();
    bool LoadXml();
    bool SaveXml();
    bool LoadRegistry();
    bool SaveRegistry();
    void RemoveXmlBranch();

    bool initialized = false;
    bool xml = false;
    bool valid = true;
    DWORD error = ERROR_SUCCESS;
    std::wstring path;
    std::vector<SettingValue> values;
};

SettingsStorage& GetSettingsStorage();
void RestoreFormTab(HWND tabs, const wchar_t* name);
void SaveFormTab(HWND tabs, const wchar_t* name);

BrowserSettings& GetBrowserSettings();
std::wstring DefaultFilterLists();
bool SaveBrowserSettings();
std::wstring ReadDownloadFolder();
bool SaveDownloadFolder(const std::wstring& folder);
std::wstring ReadScreenshotFolder();
bool SaveScreenshotFolder(const std::wstring& folder);
const BrowserSettings& StartupBrowserSettings();
bool ValidateBrowserSettings(const BrowserSettings& settings, std::wstring& error);

bool ManageFindPlacement(HWND dialog);
bool SwitchSettingsStorage(bool xml);

bool ReadPageInfoSplitters(SIZE& ratio, DWORD& bytes);
bool SavePageInfoSplitters(const SIZE& ratio);
