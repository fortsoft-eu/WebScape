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

#include <windows.h>
#include <shldisp.h>
#include <shobjidl.h>
#include <wrl.h>
#include <WebView2.h>
#include <winrt/Windows.Data.Json.h>
#include <string>
#include <vector>

class HistoryAutoComplete {

public:
    void Attach(HWND edit, bool address, bool enabled);
    void Enable(bool enabled) const;
    void SetHistory(const std::vector<std::wstring>& history);
    bool HandleKey(HWND edit, WPARAM key, LPARAM data) const;

private:
    using ComFlags = Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>;

    class Strings final : public Microsoft::WRL::RuntimeClass<ComFlags, IEnumString> {
    public:
        HRESULT STDMETHODCALLTYPE Next(ULONG count, LPOLESTR* values, ULONG* fetched) override;
        HRESULT STDMETHODCALLTYPE Skip(ULONG count) override;
        HRESULT STDMETHODCALLTYPE Reset() override;
        HRESULT STDMETHODCALLTYPE Clone(IEnumString** result) override;

        std::vector<std::wstring> entries;
        size_t position = 0;
    };

    Microsoft::WRL::ComPtr<Strings> source;
    Microsoft::WRL::ComPtr<IAutoComplete2> completion;
    Microsoft::WRL::ComPtr<IAutoCompleteDropDown> dropDown;
};

class FormHistory {

public:
    static HRESULT Clear(ICoreWebView2Profile* profile);
    HRESULT Open(ICoreWebView2* browser);
    void Close();
    std::vector<std::wstring> Read(const std::wstring& key) const;
    void Remember(const std::wstring& site, const winrt::Windows::Data::Json::JsonArray& fields) const;

private:
    static HRESULT FileName(ICoreWebView2Profile* profile, std::wstring& name);
    winrt::Windows::Data::Json::JsonArray Load() const;
    void Save(const winrt::Windows::Data::Json::JsonArray& rows) const;

    std::wstring path;
};
