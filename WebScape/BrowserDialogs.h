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

#include "FindForm.h"
#include <windows.h>
#include <commctrl.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>

struct PrintJob;
class PrintSettings;

void CenterBrowserDialog(HWND window);
PrintJob* CapturePrintJob(HWND owner, HWND edit, const wchar_t* title, const RECT& margins);
PrintJob* ChooseReportPrinter(HWND owner, HWND edit, const wchar_t* title, PrintSettings& settings,
    wchar_t* error, int errorCapacity);
bool PrintReportPages(PrintJob* job);

/// Opens the Find form and focuses its editable field.
void ShowInformationFind(FindForm& find, HWND owner);

class ScriptPromptForm {

public:
    bool Show(HWND owner, const std::wstring& caption, const std::wstring& message, std::wstring& value);

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    std::wstring caption;
    std::wstring message;
    std::wstring value;
};

class BookmarkNameForm {

public:
    bool Show(HWND owner, HINSTANCE instance, const wchar_t* caption, std::wstring& name);

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    const wchar_t* caption = nullptr;
    std::wstring value;
};

class PageFind final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ExecuteScriptCompletedHandler> {

private:
    HWND owner = nullptr;
    HWND target = nullptr;
    bool pending = false;
    bool showForm = false;
    bool reverseSearch = false;
    bool updating = false;
    std::wstring text;
    FindForm form;
    Microsoft::WRL::ComPtr<ICoreWebView2> webView;

public:
    ~PageFind();
    void Start(ICoreWebView2* view, HWND owner, bool show, bool reverse);
    void Close();
    bool Translate(MSG& message);
    bool AttachForm();
    void RefreshLanguage();
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    static LRESULT CALLBACK TargetProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    static LRESULT CALLBACK FormProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    void SelectMatch();
    void ReportFailure(HRESULT result) const;
};
