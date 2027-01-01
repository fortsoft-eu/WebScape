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

#include "NetworkLog.h"
#include "PersistWindowState.h"
#include <windows.h>
#include <string>

class SettingsStorage;

class NetworkLogForm {

public:
    ~NetworkLogForm();
    void Show(HWND owner, HINSTANCE instance, SettingsStorage& preferences);
    void Close() const;
    void RefreshLanguage();
    bool Translate(MSG& message) const;
    HWND GetWindow() const;

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK EditProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    HWND CreateEdit(bool wrap) const;
    bool CreateControls();
    void ToggleWrap();
    void ToggleCopy(DWORD flag) const;
    void UpdateMenu() const;
    void UpdateStatus() const;
    void CopySelection();
    void ClearCopyNotice();
    void SetPaused(bool value);
    void Reload(bool fromStart);
    void TruncateLog();
    void FileCommand(UINT command) const;
    void ShowError(DWORD error) const;
    void Layout() const;
    void UpdateFont();
    void Refresh();
    bool UpdateText(const std::wstring& text, bool append) const;
    void Execute(UINT command);

    HWND window = nullptr;
    HWND edit = nullptr;
    HWND status = nullptr;
    HWND helpTarget = nullptr;
    HFONT font = nullptr;
    HACCEL accelerators = nullptr;
    SettingsStorage* storage = nullptr;
    PersistWindowState placement;
    NetworkLogPosition position;
    NetworkLogPosition cleared;
    bool paused = false;
    bool beginning = false;
    bool wrap = false;
    ULONGLONG copyNoticeExpires = 0;
    UINT clicks = 0;
    DWORD doubleTime = 0;
    POINT doublePoint = {};
};
