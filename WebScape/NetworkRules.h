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

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

inline constexpr unsigned int NetworkTimeout = 4 * 60 * 1000;

extern const wchar_t InitialPage[];
extern const wchar_t ViewSourcePrefix[];

using NetworkTargets = std::map<std::wstring, bool>;
using NetworkExceptionRules = std::map<std::wstring, NetworkTargets>;

struct DomainGroup {
    std::wstring name;
    std::vector<std::wstring> domains;

    /// Compares group names and member domains.
    bool operator==(const DomainGroup& other) const = default;
};

enum class AcceptEncoding {
    GzipDeflate,
    Brotli,
    Zstd
};

enum class RefererMode {
    Normal,
    Never,
    SameDomain,
    TargetRoot
};

enum class ProxyMode {
    System,
    Direct,
    Manual,
    Automatic,
    AutoDetect
};

enum class ProxyProtocol {
    Http,
    Socks4,
    Socks5,
    Https
};

enum class ProxyValidationError {
    None,
    InvalidCharacters,
    InvalidEndpoint,
    InvalidPacUrl,
    InvalidMode
};

struct ProxySettings {
    ProxyMode proxyMode = ProxyMode::System;
    ProxyProtocol proxyProtocol = ProxyProtocol::Http;
    std::wstring proxyHost;
    unsigned int proxyPort = 8080;
    std::wstring proxyUrl;
    std::wstring proxyBypass;
    std::wstring proxyRules;

    /// Compares the proxy settings field by field.
    bool operator==(const ProxySettings& other) const = default;
};

bool LoadPublicSuffixRules();
std::wstring RegistrableDomain(const std::wstring& host);
bool DomainMatches(const std::wstring& host, const std::wstring& allowed);
std::wstring ParentDomain(const std::wstring& host);
std::wstring CanonicalDomain(const std::wstring& input);
std::wstring CanonicalGroupDomain(const std::wstring& input);
bool HasGroupSource(const DomainGroup& group);
std::wstring CanonicalNetworkException(const std::wstring& input);
std::set<std::wstring> AllowedNetworkExceptions(const NetworkExceptionRules& rules, const std::wstring& host);
void ChangeNetworkExceptions(NetworkExceptionRules& rules, const std::wstring& source,
    const std::set<std::wstring>& add, const std::set<std::wstring>& remove);
bool NetworkExceptionMatches(const std::wstring& host, const std::set<std::wstring>& exceptions);
bool IsRequestDomainAllowed(const std::wstring& host, const std::wstring& site,
    const std::vector<std::wstring>& allowed, bool strict);

std::vector<std::wstring> AllowedDomainsForSite(const std::wstring& site,
    const std::vector<DomainGroup>& groups);

bool IsBlankPage(const std::wstring& uri);
bool IsInternalBrowserPage(const std::wstring& uri);
bool HasNavigationScheme(const std::wstring& value);
bool IsHtmlFile(const std::wstring& path);
std::wstring BuildFileTarget(const std::wstring& path);
std::wstring BuildExternalTarget(const std::wstring& value);
std::wstring CompleteAddressDomain(const std::wstring& input, bool control, bool shift);
bool CanViewSource(const std::wstring& address);
void RestoreSourceAddress(std::wstring& address, std::wstring_view target);
bool IsGopherAddress(std::wstring_view address);
bool IsFtpAddress(std::wstring_view address);
bool IsNativeAddress(std::wstring_view address);
bool IsNativeSource(std::wstring_view address);
std::wstring BuildNavigationTarget(const std::wstring& input);
std::wstring BuildHomePageTarget(const std::wstring& input);
std::wstring BuildSearchTarget(const std::wstring& input, const std::wstring& engine);
std::wstring BuildMailTarget(std::wstring title, const std::wstring& address);
std::wstring BuildParentTarget(const std::wstring& address);
std::wstring GetNavigationHost(const std::wstring& address);

std::wstring BuildProxyServer(const ProxySettings& settings);
std::wstring BuildProxyArguments(const ProxySettings& settings);
ProxyValidationError ValidateProxySettings(const ProxySettings& settings);
