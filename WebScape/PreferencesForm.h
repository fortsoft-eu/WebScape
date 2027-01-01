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

#include "SettingsStorage.h"
#include "PersistWindowState.h"
#include <windows.h>
#include <commctrl.h>
#include <map>

inline constexpr UINT PreferencesAppliedMessage = WM_APP + 82;

class ClearDataForm {

public:
    bool Show(HWND owner, DWORD& selection, std::vector<int>& controls, bool hasProfile);

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static void Layout(HWND window);
    void Initialize(HWND window) const;
    void ReadSelection(HWND window);

    DWORD checked = 0;
    bool profileAvailable = false;
    std::vector<int> selected;
};

struct BrowserContainer;

class ContainerForm {

public:
    BrowserContainer* Show(HWND owner, HINSTANCE instance);

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    std::wstring Name(HWND window) const;
    void UpdateName(HWND window) const;
    bool Accept(HWND window);
    BrowserContainer* created = nullptr;
};

class PreferencesForm {

public:
    ~PreferencesForm();
    HWND Show(HWND owner, HINSTANCE instance, BrowserContainer& scope, bool proxyPage);
    BrowserContainer& Target() const;
    void RefreshContainers() const;
    bool Close(bool confirm = true);
    HWND Owner() const;
    bool Translate(MSG& message);
    void RefreshLanguage();
    void RefreshSearchEngine();
    void RefreshBrowserOptions(const std::wstring& host, ExtensionState ExtensionRule::* option,
        ExtensionState state);
    void UpdateHistoryButtons() const;
    void BrowsingDataChanged() const;
    void ReportClearError(UINT control, HRESULT result);

private:
    enum Page {
        GeneralPage,
        ProxyPage,
        ExtensionPage,
        GroupsPage,
        HistoryPage,
        PageCount
    };

    struct ControlLayout {
        HWND control;
        RECT units;
    };

    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static INT_PTR CALLBACK PageProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    bool Initialize(HINSTANCE instance);
    bool CreateTabs();
    HWND CreatePage(int index);
    bool InitializePage(int index);
    void CapturePageLayout(HWND page);
    bool InitializeGeneralPage() const;
    void RefreshWindowLanguage() const;
    void RefreshGeneralLanguage() const;
    void RefreshHistoryLanguage() const;
    void Layout();
    void LayoutPage(int index) const;
    void LayoutGeneralPage() const;
    void LayoutHistoryPage(LONG gap) const;
    void EnableHistoryButton(int id, bool enabled) const;
    bool RestorePage();
    void SavePage();
    bool SelectPage(int selected);
    bool SelectContainer(BrowserContainer& scope);
    void SwapProxies();
    void UpdateSystemFont();
    BrowserSettings ReadControls() const;
    void ReadGeneralPage(BrowserSettings& updated) const;
    bool UsesXml() const;
    bool HasChanges() const;
    void UpdateActions();
    bool Save();
    bool HandleCommand(WPARAM command);
    void CheckBrowserRegistration();
    DWORD RefreshBrowserRegistration() const;
    void ReleaseBrowserRegistration();
    void StartBrowserRegistration();
    void FinishBrowserRegistration();
    void ReportBrowserRegistrationError(DWORD error) const;

    bool InitializeExtensionsPage();
    void PopulateExtensionRules();
    void LayoutExtensionsPage() const;
    void RefreshExtensionsLanguage();
    bool HandleExtensionCommand(WPARAM command);
    void HandleExtensionNotification(const NMHDR& notification);
    bool TranslateExtensionMessage(const MSG& message);
    bool ValidateFilterUrl(const std::wstring& address) const;
    void RefreshExtensionDefaults();
    void SelectExtensionRule(int index);
    void UpdateExtensionRow(int index);
    void SaveExtensionDomain();
    void EditExtensionDomain();
    void CancelExtensionDomainEdit();
    void RemoveExtensionRule();
    bool HasPersonalList() const;
    void UpdatePersonalList();

    bool InitializeGroupsPage();
    void LayoutGroupsPage() const;
    void RefreshGroupsLanguage() const;
    bool HandleGroupCommand(WPARAM command);
    bool ValidateGroups();
    void RefreshGroups(int index);
    void SelectGroup(int index);
    void UpdateGroupActions() const;
    void EditGroup(bool rename);
    void RemoveGroup();
    void AddGroupDomain();
    void RemoveGroupDomain();

    HWND window = nullptr;
    HWND browserWindow = nullptr;
    HWND tabs = nullptr;
    HWND pages[PageCount] = {};
    HWND groupNames = nullptr;
    HWND groupDomains = nullptr;
    HFONT font = nullptr;
    HANDLE registrationProcess = nullptr;
    HANDLE registrationWait = nullptr;
    BrowserContainer* container = nullptr;
    std::map<BrowserContainer*, ProxySettings> proxies;
    BrowserSettings settings;
    BrowserSettings original;
    UINT_PTR registrationCheck = 0;
    DWORD savedPage = 0;
    int selectedGroup = -1;
    int selectedPage = -1;
    int selectedExtension = -1;
    int editingExtension = 0;
    bool originalXml = false;
    bool initialized = false;
    bool registrationPending = false;
    bool retryDownloadClear = false;
    PersistWindowState placement;
    RECT display = {};
    std::vector<ControlLayout> controls;
};
