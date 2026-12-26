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
#include <wrl.h>
#include <WebView2.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <set>
#include <string>
#include <vector>

inline constexpr UINT PageStylesChangedMessage = WM_APP + 108;
inline constexpr UINT PageZoomChangedMessage = WM_APP + 109;

class PageZoom {

public:
    static void Load(const winrt::Windows::Data::Xml::Dom::XmlElement& root);
    static void Write(const winrt::Windows::Data::Xml::Dom::XmlDocument& document,
        const winrt::Windows::Data::Xml::Dom::XmlElement& root);
    double Factor() const;
    HRESULT Navigate(ICoreWebView2Controller* controller, const std::wstring& address);
    HRESULT Refresh(ICoreWebView2Controller* controller);
    HRESULT Change(ICoreWebView2Controller* controller, HWND owner, double value);

private:
    std::wstring host;
    double factor = 1.0;
};

class PageStyles final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    static void Load(const winrt::Windows::Data::Xml::Dom::XmlElement& root);
    static void Write(const winrt::Windows::Data::Xml::Dom::XmlDocument& document,
        const winrt::Windows::Data::Xml::Dom::XmlElement& root);
    static void Inspect(Microsoft::WRL::ComPtr<PageStyles>& current, ICoreWebView2* view, HWND owner);
    static void Reset(Microsoft::WRL::ComPtr<PageStyles>& current);
    static bool AppendMenuTo(HMENU view);
    static void UpdateMenu(HMENU view, PageStyles* styles);
    static bool IsCommand(UINT command);
    bool HasAlternatives() const;
    void Choose(UINT command);
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    HRESULT Evaluate(const std::wstring& script);
    void Read(const winrt::Windows::Data::Json::JsonObject& data, bool restoreSelection);
    void Apply(UINT command, bool remember);
    bool Remember() const;
    void FillMenu(HMENU menu) const;

    HWND owner = nullptr;
    Microsoft::WRL::ComPtr<ICoreWebView2> browser;
    std::wstring host;
    std::wstring documentId;
    std::vector<std::wstring> titles;
    std::set<std::wstring> choices;
    UINT selected = 0;
    UINT revision = 0;
    bool rememberSelection = false;
    bool ready = false;
};
