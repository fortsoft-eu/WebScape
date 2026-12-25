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

#pragma once

#include "PersistWindowState.h"
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>

inline constexpr UINT NETWORK_EXCEPTION_SITE_CHANGED = WM_APP + 75;
inline constexpr UINT NETWORK_EXCEPTIONS_CHANGED = WM_APP + 76;

class ExceptionsForm {

public:
    void Show(HWND browser, HINSTANCE instance, const std::wstring& domain);
    void Close() const;
    bool Translate(MSG& message) const;
    HWND GetWindow() const;
    void SetSite(const std::wstring& domain);
    void Refresh();
    void RefreshLanguage();

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    INT_PTR HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    INT_PTR HandleNotification(LPARAM data);
    void RefreshButtonCaptions() const;
    bool Initialize();
    void Layout() const;
    void SelectPage() const;
    void UpdateActions() const;
    void UpdateTitle();
    void RefreshBlocked();
    void DisplayBlocked(LVITEMW& item) const;
    void Apply(bool allow);
    void EditSelectedDomain() const;
    void ApplyEditedDomain(int row, const wchar_t* text);

    HWND window = nullptr;
    HWND browserWindow = nullptr;
    HWND tabs = nullptr;
    HWND blocked = nullptr;
    HWND allowed = nullptr;
    HWND status = nullptr;
    PersistWindowState placement;
    size_t readRequests = 0;
    std::wstring site;
    std::vector<size_t> visibleRequests;
};
