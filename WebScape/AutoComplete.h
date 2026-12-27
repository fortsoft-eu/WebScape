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

#include "InputHistory.h"

class ContextMenu;

class AutoComplete {

public:
    void Initialize(HWND parent, ICoreWebView2Controller* controller, ICoreWebView2* browser,
        ContextMenu* menu, bool enabled);
    void Close();
    void Enable(bool value);
    void Hide(bool returnFocus = false);
    bool HandleMessage(const wchar_t* message, const wchar_t* source);

private:
    static LRESULT CALLBACK EditProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR data);
    static LRESULT CALLBACK ParentProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR data);
    bool CreateEdit(const winrt::Windows::Data::Json::JsonObject& layout);
    void SetEditFont(const winrt::Windows::Data::Json::JsonObject& layout);
    void AlignText(const winrt::Windows::Data::Json::JsonObject& layout);
    RECT TopInset() const;
    bool ClipEdit(const winrt::Windows::Data::Json::JsonObject& clip) const;
    void KeepPageFocus(bool value) const;
    void UpdateMask(const winrt::Windows::Data::Json::JsonObject& mask) const;
    void HideMaskCaret() const;
    void ShowMaskCaret(int offset, int length) const;
    bool IsCurrent(const wchar_t* source) const;
    void RefreshSuggestions();
    bool PlaceEdit(const winrt::Windows::Data::Json::JsonObject& request);
    bool Show(const winrt::Windows::Data::Json::JsonObject& request);
    void UpdateSelection(const winrt::Windows::Data::Json::JsonObject& request);
    bool InClickArea(POINT point) const;
    bool HandleClick(WPARAM keys, LPARAM position);
    bool UpdateField(const wchar_t* action);
    void SendKey(UINT key, bool shift) const;
    void Finish(UINT key);

    HWND parent = nullptr;
    HWND edit = nullptr;
    HFONT font = nullptr;
    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* browser = nullptr;
    ContextMenu* contextMenu = nullptr;
    LONG topInset = 0;
    POINT clickPoint = {};
    ULONGLONG clickTime = 0;
    int clicks = 0;
    bool pageClick = false;
    bool enabled = false;
    bool editing = false;
    bool password = false;
    bool enterPending = false;
    bool shiftEnter = false;
    std::wstring channel;
    std::wstring address;
    std::wstring name;
    std::wstring ticket;
    HistoryAutoComplete suggestions;
    FormHistory history;
};
