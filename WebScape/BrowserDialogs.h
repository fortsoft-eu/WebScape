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
#include <vector>

struct PrintJob;
class BrowserForm;
class PrintSettings;

void ShowBrowserEditMenu(HWND input, LPARAM position, bool* canRedo = nullptr);
bool InstallBrowserEditMenu(HWND input, bool* canRedo = nullptr);
bool InstallBrowserEditHandler(HWND input, bool* canRedo = nullptr);
void CenterBrowserDialog(HWND window);
void SendPageLink(HWND owner, const std::wstring& title, const std::wstring& address);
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

class PageFind final {

    using CaptureFlags = Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>;

    class Capture final
            : public Microsoft::WRL::RuntimeClass<CaptureFlags, ICoreWebView2ExecuteScriptCompletedHandler> {

    public:
        PageFind* search = nullptr;
        HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;
    };

    FindForm& form;
    BrowserForm* tab = nullptr;
    HWND owner = nullptr;
    HWND target = nullptr;
    UINT64 navigation = 0;
    UINT command = 0;
    bool updating = false;
    bool hasQuery = false;
    std::wstring text;
    std::vector<DWORD> groupStarts;
    DWORD groupFirst = 0;
    DWORD groupLast = 0;
    std::wstring groupTarget;
    Microsoft::WRL::ComPtr<ICoreWebView2> webView;
    Microsoft::WRL::ComPtr<Capture> pending;

public:
    explicit PageFind(FindForm& dialog);
    ~PageFind();
    void SetEdit(HWND edit);
    void SetPage(HWND parent, BrowserForm* page, UINT action);
    bool Active() const;
    bool Translate(MSG& message);
    bool AttachForm();

private:
    void Start(UINT action);
    HRESULT Complete(HRESULT result, LPCWSTR json);
    static LRESULT CALLBACK TargetProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    static LRESULT CALLBACK FormProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR reference);
    void PrepareGroups();
    void SelectGroup();
    void SelectMatch();
    void ReportFailure(HRESULT result) const;
};
