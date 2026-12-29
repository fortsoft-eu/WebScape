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

#include APPLICATION_HEADER
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <span>
#include <string>

struct SearchEngine {
    std::wstring id;
    std::wstring name;
    std::wstring url;
};

inline constexpr wchar_t LatestChrome[] = L"Latest Chrome";
inline constexpr wchar_t LatestFirefox[] = L"Latest Firefox";
inline constexpr wchar_t LatestEdge[] = L"Latest Edge";
inline constexpr wchar_t LatestSafari[] = L"Latest Safari";

inline constexpr const wchar_t* BrowserUserAgents[] = {
    L"",
    LatestChrome,
    LatestFirefox,
    LatestEdge,
    LatestSafari,
    L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 "
        L"Safari/537.36 Edg/159.0.0.0",
    L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 "
        L"Safari/537.36",
    L"Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:162.0) Gecko/20100101 Firefox/162.0",
    PRODUCT_NAME L"/1.0"
};

inline constexpr const wchar_t* BrowserAcceptLanguages[] = {
    L"",
    L"en-US, en-GB;q=0.9, cs-CZ;q=0.7, sk-SK;q=0.5",
    L"en-US, en-GB;q=0.9, sk-SK;q=0.7, cs-CZ;q=0.5",
    L"cs-CZ, cs, sk-SK;q=0.8, sk;q=0.7, en-US;q=0.6",
    L"cs-CZ, sk-SK;q=0.9, en-US;q=0.7, en-GB;q=0.5",
    L"cs-CZ, en;q=0.8, en-GB;q=0.6",
    L"cs-CZ, en;q=0.9, en-US;q=0.7, en-GB;q=0.5",
    L"cs-CZ, en-US;q=0.8, en-GB;q=0.6",
    L"cs-CZ, en-US;q=0.9, en-GB;q=0.7, en;q=0.5",
    L"sk-SK, sk, cs-CZ;q=0.8, cs;q=0.7, en-US;q=0.6",
    L"sk-SK, cs-CZ;q=0.9, en-US;q=0.7, en-GB;q=0.5",
    L"sk-SK, en;q=0.8, en-GB;q=0.6",
    L"sk-SK, en-US;q=0.8, en-GB;q=0.6",
    L"sk-SK, en-US;q=0.9, en-GB;q=0.7, en;q=0.5",
    L"en-US, de-DE;q=0.8",
    L"de-DE, en-US;q=0.8"
};

inline constexpr const wchar_t* BrowserAcceptEncodings[] = {
    L"gzip, deflate",
    L"gzip, deflate, br",
    L"gzip, deflate, br, zstd"
};

inline constexpr const wchar_t* BrowserAcceptValues[] = {
    L"",
    L"text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8",
    L"text/html,application/xhtml+xml,application/xml;q=0.9,image/avif,image/webp,image/png,image/svg+xml,"
        L"*/*;q=0.8",
    L"text/html,application/xhtml+xml,application/xml;q=0.9,image/avif,image/webp,image/apng,*/*;q=0.8,"
        L"application/signed-exchange;v=b3;q=0.7",
    L"text/html,*/*;q=0.8",
    L"*/*"
};

LRESULT CALLBACK ComboEditCreationProc(int code, WPARAM wParam, LPARAM lParam);
bool InstallBrowserHeaderSelection(HWND parent);
void LayoutBrowserHeader(HWND parent, int control, int label);

/// Reads only printable HTTP header values from browser settings.
std::wstring ReadBrowserHeader(std::wstring value);

/// Returns the native edit used to display the value of an editable combo box.
HWND BrowserHeaderEdit(HWND combo);

/// Restores a saved header and offers editable presets.
void PopulateBrowserHeader(HWND combo, std::span<const wchar_t* const> presets, const std::wstring& value);

/// Identifies the input with an invalid HTTP header value.
void ShowBrowserHeaderError(HWND owner, HWND combo, const wchar_t* caption);

const wchar_t* BrowserVersionUrl(const std::wstring& selection);
std::wstring ResolveBrowserUserAgent(const std::wstring& selection, const std::wstring& version);

/// Applies a user agent and restores the original string when the override is cleared.
HRESULT SetBrowserUserAgent(ICoreWebView2Settings* settings, const std::wstring& value,
    std::wstring& original);

std::span<const SearchEngine> GetSearchEngines();
UINT SearchEngineIndex(const std::wstring& selection);
bool AppendSearchEngineMenu(HMENU navigation, const wchar_t* caption);
bool UpdateSearchEngineMenu(HMENU popup, const std::wstring& selection);
const wchar_t* SearchEngineCommand(UINT command);
const wchar_t* SearchEngineUrl(const std::wstring& selection);
