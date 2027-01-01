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

#include "NetworkRules.h"
#include "resource.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include "BrowserPresets.h"
#include "GopherClient.h"
#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <set>
#include <shlwapi.h>
#include <urlmon.h>
#include <wrl.h>

const wchar_t InitialPage[] = L"about:blank";
const wchar_t ViewSourcePrefix[] = L"view-source:";
static const char HexDigits[] = "0123456789ABCDEF";

static std::map<std::wstring, bool> SuffixRules;
static std::set<std::wstring> SuffixExceptions;
static bool SuffixRulesLoaded = false;

/// Checks whether the host is a numeric IP address.
static bool IsAddress(const std::wstring& host) {
    IN6_ADDR address = {};
    return InetPtonW(AF_INET, host.c_str(), &address) == 1
        || InetPtonW(AF_INET6, host.c_str(), &address) == 1;
}

/// Converts the host to its ASCII domain representation.
static std::wstring AsciiDomain(const std::wstring& input) {
    std::wstring domain = input;
    bool international = false;
    for (wchar_t character : domain) {
        if (character >= 128) {
            international = true;
            break;
        }
    }
    if (international) {
        DWORD flags = IDN_ALLOW_UNASSIGNED | IDN_USE_STD3_ASCII_RULES;
        int length = IdnToAscii(flags, input.c_str(), -1, nullptr, 0);
        if (length == 0) {
            return {};
        }
        domain.assign(length, L'\0');
        if (IdnToAscii(flags, input.c_str(), -1, domain.data(), length) == 0) {
            return {};
        }
        domain.pop_back();
    }
    std::transform(domain.begin(), domain.end(), domain.begin(), towlower);
    return domain;
}

/// Loads the bundled public suffix rules used for domain matching.
bool LoadPublicSuffixRules() {
    if (SuffixRulesLoaded) {
        return true;
    }
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HRSRC information = FindResourceW(instance, MAKEINTRESOURCEW(IDR_PUBLIC_SUFFIX), RT_RCDATA);
    HGLOBAL loaded = LoadResource(instance, information);
    const char* bytes = static_cast<const char*>(LockResource(loaded));
    int length = static_cast<int>(SizeofResource(instance, information));
    if (!bytes || length == 0) {
        return false;
    }
    int characters = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, nullptr, 0);
    if (characters == 0) {
        return false;
    }
    std::wstring text(characters, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, text.data(), characters);
    bool privateSection = false;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find(L'\n', start);
        std::wstring rule = text.substr(start, end - start);
        if (!rule.empty() && rule.back() == L'\r') {
            rule.pop_back();
        }
        if (rule == L"// ===BEGIN PRIVATE DOMAINS===") {
            privateSection = true;
        } else if (!rule.empty() && rule.front() != L'/') {
            bool exception = rule.front() == L'!';
            if (exception) {
                rule.erase(0, 1);
            }
            bool wildcard = rule.starts_with(L"*.");
            if (wildcard) {
                rule.erase(0, 2);
            }
            rule = AsciiDomain(rule);
            if (rule.empty()) {
                return false;
            }
            if (exception) {
                SuffixExceptions.insert(rule);
            } else {
                SuffixRules.emplace(wildcard ? L"*." + rule : rule, privateSection);
            }
        }
        if (end == std::wstring::npos) {
            break;
        }
        start = end + 1;
    }
    SuffixRulesLoaded = !SuffixRules.empty();
    return SuffixRulesLoaded;
}

/// Finds the registrable domain according to the public suffix list.
std::wstring RegistrableDomain(const std::wstring& host) {
    if (host.empty() || IsAddress(host)) {
        return host;
    }
    if (!LoadPublicSuffixRules()) {
        return {};
    }
    if (host.find(L'.') == std::wstring::npos) {
        if (SuffixRules.contains(host)) {
            return {};
        }
        return host;
    }
    size_t publicStart = host.rfind(L'.') + 1;
    size_t position = 0;
    while (position < host.size()) {
        std::wstring candidate = host.substr(position);
        size_t next = host.find(L'.', position);
        if (SuffixExceptions.contains(candidate)) {
            publicStart = next + 1;
            break;
        }
        if (SuffixRules.contains(candidate)) {
            publicStart = std::min(publicStart, position);
        }
        if (next == std::wstring::npos) {
            break;
        }
        if (SuffixRules.contains(L"*." + host.substr(next + 1))) {
            publicStart = std::min(publicStart, position);
        }
        position = next + 1;
    }
    if (publicStart == 0) {
        return {};
    }
    size_t preceding = host.rfind(L'.', publicStart - 2);
    if (preceding == std::wstring::npos) {
        return host;
    }
    return host.substr(preceding + 1);
}

/// Returns the next parent with at least two labels. IP addresses have no parent.
std::wstring ParentDomain(const std::wstring& host) {
    size_t dot = host.find(L'.');
    if (dot == std::wstring::npos || host.find(L'.', dot + 1) == std::wstring::npos || IsAddress(host)) {
        return {};
    }
    return host.substr(dot + 1);
}

/// Normalizes an address or domain for use in filtering rules.
std::wstring CanonicalDomain(const std::wstring& input) {
    std::wstring target = BuildNavigationTarget(input);
    if (target.empty()) {
        return {};
    }
    std::wstring host = GetNavigationHost(target);
    if (host.find_first_of(L"*\"\r\n") != std::wstring::npos) {
        return {};
    }
    while (!host.empty() && host.back() == L'.') {
        host.pop_back();
    }
    return AsciiDomain(host);
}

/// Removes whitespace around an address or search query.
static std::wstring Trim(const std::wstring& value) {
    size_t first = value.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
        return {};
    }
    return value.substr(first, value.find_last_not_of(L" \t\r\n") - first + 1);
}

/// Accepts a wildcard only as a target alongside named members of a domain group.
std::wstring CanonicalGroupDomain(const std::wstring& input) {
    std::wstring value = Trim(input);
    if (value == L"*") {
        return value;
    }
    std::wstring domain = CanonicalDomain(value);
    if (RegistrableDomain(domain).empty()) {
        return {};
    }
    return domain;
}

/// Requires a concrete source for a group that allows all destinations.
bool HasGroupSource(const DomainGroup& group) {
    for (const std::wstring& domain : group.domains) {
        if (domain != L"*") {
            return true;
        }
    }
    return false;
}

/// Preserves explicit wildcards and allows privately managed suffixes as exception targets.
std::wstring CanonicalNetworkException(const std::wstring& input) {
    std::wstring value = Trim(input);
    if (value == L"*") {
        return value;
    }
    bool wildcard = value.starts_with(L"*.");
    if (wildcard) {
        value.erase(0, 2);
    } else if (value.starts_with(L'.')) {
        value.erase(0, 1);
    }
    std::wstring domain = CanonicalDomain(value);
    if (domain.empty()
            || domain.front() == L'.'
            || domain.find(L"..") != std::wstring::npos
            || wildcard && IsAddress(domain)) {
        return {};
    }
    if (RegistrableDomain(domain).empty()) {
        std::map<std::wstring, bool>::const_iterator suffix = SuffixRules.find(domain);
        if (suffix == SuffixRules.end() || !suffix->second) {
            return {};
        }
    }
    if (wildcard) {
        return L"*." + domain;
    }
    return domain;
}

/// Uses the nearest explicit decision for each target, including wildcard targets.
std::set<std::wstring> AllowedNetworkExceptions(const NetworkExceptionRules& rules,
        const std::wstring& host) {
    if (rules.empty()) {
        return {};
    }
    NetworkTargets resolved;
    for (std::wstring domain = host; !domain.empty(); domain = ParentDomain(domain)) {
        NetworkExceptionRules::const_iterator site = rules.find(domain);
        if (site != rules.end()) {
            resolved.insert(site->second.begin(), site->second.end());
        }
    }
    std::set<std::wstring> allowed;
    for (const NetworkTargets::value_type& target : resolved) {
        if (target.second) {
            allowed.insert(target.first);
        }
    }
    return allowed;
}

/// Records local changes without copying inherited targets into the child domain.
void ChangeNetworkExceptions(NetworkExceptionRules& rules, const std::wstring& source,
        const std::set<std::wstring>& add, const std::set<std::wstring>& remove) {
    std::set<std::wstring> inherited = AllowedNetworkExceptions(rules, ParentDomain(source));
    NetworkTargets& local = rules[source];
    for (const std::wstring& target : remove) {
        if (inherited.contains(target)) {
            local[target] = false;
        } else {
            local.erase(target);
        }
    }
    for (const std::wstring& target : add) {
        if (inherited.contains(target)) {
            local.erase(target);
        } else {
            local[target] = true;
        }
    }
    if (local.empty()) {
        rules.erase(source);
    }
}

/// Checks whether the exception applies to the host.
bool NetworkExceptionMatches(const std::wstring& host, const std::set<std::wstring>& exceptions) {
    if (host.empty()) {
        return false;
    }
    if (exceptions.contains(L"*") || exceptions.contains(host)) {
        return true;
    }
    for (std::set<std::wstring>::const_iterator rule = exceptions.lower_bound(L"*.");
            rule != exceptions.end() && rule->starts_with(L"*.");
            ++rule) {
        std::wstring_view pattern = *rule;
        if (host == pattern.substr(2) || host.ends_with(pattern.substr(1))) {
            return true;
        }
    }
    return false;
}

/// Checks whether the host belongs to the allowed domain.
bool DomainMatches(const std::wstring& host, const std::wstring& allowed) {
    if (host == allowed) {
        return !host.empty();
    }
    if (allowed.empty() || IsAddress(allowed) || RegistrableDomain(allowed).empty()) {
        return false;
    }
    return host.size() > allowed.size() && host.ends_with(L"." + allowed);
}

/// Evaluates whether a request host is permitted for the current site.
bool IsRequestDomainAllowed(const std::wstring& host, const std::wstring& site,
    const std::vector<std::wstring>& allowed, bool strict) {
    if (!strict) {
        return true;
    }
    if (DomainMatches(host, site)) {
        return true;
    }
    for (const std::wstring& domain : allowed) {
        if (domain == L"*" && !host.empty() || DomainMatches(host, domain)) {
            return true;
        }
    }
    return false;
}

/// Returns the additional domains allowed by groups containing the site.
std::vector<std::wstring> AllowedDomainsForSite(const std::wstring& site,
    const std::vector<DomainGroup>& groups) {
    std::vector<std::wstring> allowed;
    for (const DomainGroup& group : groups) {
        bool member = false;
        for (const std::wstring& domain : group.domains) {
            if (DomainMatches(site, domain) || DomainMatches(domain, site)) {
                member = true;
                break;
            }
        }
        if (member) {
            allowed.insert(allowed.end(), group.domains.begin(), group.domains.end());
        }
    }
    return allowed;
}

/// Determines whether an address refers to the blank browser page.
bool IsBlankPage(const std::wstring& uri) {
    return _wcsnicmp(uri.c_str(), L"about:blank", 11) == 0
        && (uri.size() == 11 || uri[11] == L'#' || uri[11] == L'?');
}

/// Identifies internal browser pages that do not represent web content.
bool IsInternalBrowserPage(const std::wstring& uri) {
    if (IsBlankPage(uri)) {
        return false;
    }
    if (uri.starts_with(ViewSourcePrefix)) {
        return !CanViewSource(uri.substr(ARRAYSIZE(ViewSourcePrefix) - 1));
    }
    const wchar_t* schemes[] = {
        L"about",
        L"edge",
        L"edge-error",
        L"edge-extension",
        L"chrome",
        L"chrome-error",
        L"chrome-extension",
        L"chrome-native",
        L"chrome-search",
        L"chrome-untrusted",
        L"devtools",
        L"view-source"
    };
    std::wstring scheme = uri.substr(0, uri.find(L':'));
    for (const wchar_t* internal : schemes) {
        if (_wcsicmp(scheme.c_str(), internal) == 0) {
            return true;
        }
    }
    return false;
}

/// Compares the beginning of a string with a literal prefix.
static bool StartsWith(const std::wstring& value, const wchar_t* prefix) {
    return value.compare(0, wcslen(prefix), prefix) == 0;
}

/// Retrieves the absolute form of a parsed URI.
static std::wstring GetAbsoluteUri(IUri* uri) {
    BSTR text = nullptr;
    if (FAILED(uri->GetAbsoluteUri(&text))) {
        return {};
    }
    std::wstring result(text, SysStringLen(text));
    SysFreeString(text);
    return result;
}

/// Distinguishes explicit URI schemes from addresses with a port.
bool HasNavigationScheme(const std::wstring& value) {
    size_t colon = value.find(L':');
    if (colon == std::wstring::npos || colon == 0) {
        return false;
    }
    for (size_t index = 0; index < colon; ++index) {
        wchar_t character = value[index];
        bool letter = character >= L'a' && character <= L'z' || character >= L'A' && character <= L'Z';
        bool suffix = index > 0
            && (character >= L'0' && character <= L'9'
                || character == L'+'
                || character == L'-'
                || character == L'.');
        if (!letter && !suffix) {
            return false;
        }
    }
    size_t end = value.find_first_of(L"/\\?#", colon + 1);
    std::wstring port = value.substr(colon + 1, end - colon - 1);
    bool host = value.substr(0, colon).find(L'.') != std::wstring::npos
        || value.substr(0, colon) == L"localhost";
    return !host || port.empty() || port.find_first_not_of(L"0123456789") != std::wstring::npos;
}

/// Checks whether the filename has a supported HTML extension.
bool IsHtmlFile(const std::wstring& path) {
    size_t extension = path.find_last_of(L'.');
    if (extension == std::wstring::npos) {
        return false;
    }
    const wchar_t* suffix = path.c_str() + extension;
    return _wcsicmp(suffix, L".htm") == 0
        || _wcsicmp(suffix, L".html") == 0
        || _wcsicmp(suffix, L".xhtml") == 0
        || _wcsicmp(suffix, L".mht") == 0
        || _wcsicmp(suffix, L".mhtml") == 0;
}

/// Converts an absolute or relative local path to a file URI.
std::wstring BuildFileTarget(const std::wstring& path) {
    DWORD size = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (!size) {
        return {};
    }
    std::vector<wchar_t> absolute(size);
    DWORD length = GetFullPathNameW(path.c_str(), size, absolute.data(), nullptr);
    if (!length || length >= size) {
        return {};
    }
    int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, absolute.data(),
        static_cast<int>(length), nullptr, 0, nullptr, nullptr);
    if (!bytes) {
        return {};
    }
    std::string utf8(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, absolute.data(), static_cast<int>(length),
        utf8.data(), bytes, nullptr, nullptr);
    std::wstring target = absolute[0] == L'\\' ? L"file:" : L"file:///";
    for (unsigned char character : utf8) {
        if (character == '\\') {
            target += L'/';
        } else if (character >= 'a' && character <= 'z'
                || character >= 'A' && character <= 'Z'
                || character >= '0' && character <= '9'
                || character == '-'
                || character == '_'
                || character == '.'
                || character == '~'
                || character == '/'
                || character == ':') {
            target += character;
        } else {
            target += L'%';
            target += HexDigits[character >> 4];
            target += HexDigits[character & 0xF];
        }
    }
    return target;
}

/// Resolves an address or local path passed to the application.
std::wstring BuildExternalTarget(const std::wstring& value) {
    if (PathIsURLW(value.c_str())) {
        return value;
    }
    bool absolute = value.size() >= 3 && value[1] == L':' && (value[2] == L'\\' || value[2] == L'/');
    if (absolute
            || value.starts_with(L"\\\\")
            || IsHtmlFile(value)
            || GetFileAttributesW(value.c_str()) != INVALID_FILE_ATTRIBUTES) {
        return BuildFileTarget(value);
    }
    return value;
}

/// Completes a single host label without changing the address scheme, port or path.
std::wstring CompleteAddressDomain(const std::wstring& input, bool control, bool shift) {
    const wchar_t* suffix = L".net";
    if (control) {
        suffix = shift ? L".org" : L".com";
    } else if (!shift) {
        return {};
    }
    std::wstring value = Trim(input);
    size_t start = 0;
    if (_wcsnicmp(value.c_str(), L"https://", 8) == 0) {
        start = 8;
    } else if (_wcsnicmp(value.c_str(), L"http://", 7) == 0) {
        start = 7;
    } else if (_wcsnicmp(value.c_str(), L"ftp://", 6) == 0) {
        start = 6;
    } else if (HasNavigationScheme(value)) {
        return {};
    }
    size_t end = value.find_first_of(L"/?#", start);
    std::wstring host = value.substr(start, end - start);
    size_t port = host.find(L':');
    if (port != std::wstring::npos) {
        if (port + 1 == host.size()
                || host.find_first_not_of(L"0123456789", port + 1) != std::wstring::npos) {
            return {};
        }
        host.resize(port);
    }
    std::wstring label = AsciiDomain(host);
    if (label.empty()
            || label == L"localhost"
            || label.size() > 63
            || label.front() == L'-'
            || label.back() == L'-'
            || label.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-") != std::wstring::npos) {
        return {};
    }
    value.insert(start + host.size(), suffix);
    value.insert(start, L"www.");
    return value;
}

/// Recognizes Gopher addresses with or without TLS.
bool IsGopherAddress(std::wstring_view address) {
    const NativeService* service = NativeText::FindService(address);
    return service && NativeText::IsGopher(service->protocol);
}

/// Recognizes public FTP addresses and their internal WebView representation.
bool IsFtpAddress(std::wstring_view address) {
    return address.starts_with(FtpPrefix)
        || address.starts_with(FtpsPrefix)
        || address.starts_with(SftpPrefix);
}

/// Checks an address against the supported native service prefixes.
bool IsNativeAddress(std::wstring_view address) {
    return NativeText::FindService(address) != nullptr;
}

/// Identifies source requests whose underlying address uses a native protocol.
bool IsNativeSource(std::wstring_view address) {
    return address.starts_with(ViewSourcePrefix) && IsNativeAddress(address.substr(wcslen(ViewSourcePrefix)));
}

/// Limits source viewing to documents the browser can open directly.
bool CanViewSource(const std::wstring& address) {
    return address.starts_with(L"https://")
        || address.starts_with(L"http://")
        || address.starts_with(L"file:///")
        || IsNativeAddress(address);
}

/// WebView reports the inner URL of a source view and omits the original fragment.
void RestoreSourceAddress(std::wstring& address, std::wstring_view target) {
    if (!target.starts_with(ViewSourcePrefix)) {
        return;
    }
    std::wstring_view page = target.substr(ARRAYSIZE(ViewSourcePrefix) - 1);
    if (page.substr(0, page.find(L'#')) == address) {
        address = target;
    }
}

/// Prefers HTTP and HTTPS, then the first native service registered for a shared port.
static const wchar_t* PrefixForPort(std::wstring_view text) {
    while (text.starts_with(L'0')) {
        text.remove_prefix(1);
    }
    if (text == L"80") {
        return L"http://";
    }
    if (text == L"443") {
        return L"https://";
    }
    unsigned short port = 0;
    if (NativeText::ParsePort(text, port)) {
        if (port == ImplicitFtpsPort) {
            return FtpsPrefix;
        }
        for (const NativeService& service : NativeServices) {
            if (service.port == port) {
                return service.prefix;
            }
        }
    }
    return nullptr;
}

/// Converts address-bar input to a navigable URI.
std::wstring BuildNavigationTarget(const std::wstring& input) {
    std::wstring value = GopherClient::DisplayAddress(Trim(input));
    if (value.empty()) {
        return {};
    }
    for (wchar_t character : value) {
        if (character < L' ') {
            return {};
        }
    }
    std::wstring lower = value;
    std::transform(lower.begin(), lower.end(), lower.begin(), towlower);
    if (lower.starts_with(ViewSourcePrefix)) {
        size_t start = ARRAYSIZE(ViewSourcePrefix) - 1;
        if (!CanViewSource(lower.substr(start))) {
            return {};
        }
        std::wstring page = BuildNavigationTarget(value.substr(start));
        if (page.empty()) {
            return {};
        }
        return ViewSourcePrefix + page;
    }
    if (lower == L"about:blank") {
        return InitialPage;
    }
    bool scheme = HasNavigationScheme(lower);
    if (!scheme) {
        for (wchar_t character : value) {
            if (iswspace(character)) {
                return {};
            }
        }
        std::wstring_view host = std::wstring_view(lower).substr(0, lower.find_first_of(L"/\\?#"));
        if (host.find(L'@') != host.npos) {
            return {};
        }
        size_t start = host.starts_with(L'[') ? host.find(L']') : 0;
        size_t colon = host.find(L':', start);
        const wchar_t* prefix = nullptr;
        if (colon != host.npos && colon != 0) {
            prefix = PrefixForPort(host.substr(colon + 1));
            if (prefix && prefix != FtpsPrefix) {
                value.erase(colon, host.size() - colon);
            }
        }
        value.insert(0, prefix ? prefix : L"https://");
    }
    if (NativeText::UsesNativeScheme(value)) {
        return GopherClient::Normalize(value);
    }
    if (scheme && !StartsWith(lower, L"https://") && !StartsWith(lower, L"http://")) {
        return value;
    }
    Microsoft::WRL::ComPtr<IUri> uri;
    HRESULT result = CreateUri(value.c_str(), Uri_CREATE_CANONICALIZE, 0, &uri);
    if (FAILED(result)) {
        if (scheme) {
            return value;
        }
        return {};
    }
    DWORD kind = URL_SCHEME_UNKNOWN;
    uri->GetScheme(&kind);
    if (kind == URL_SCHEME_HTTP || kind == URL_SCHEME_HTTPS) {
        DWORD length = 0;
        uri->GetPropertyLength(Uri_PROPERTY_HOST, &length, 0);
        if (length == 0) {
            if (scheme) {
                return value;
            }
            return {};
        }
    }
    return GetAbsoluteUri(uri.Get());
}

/// Resolves the Home command without passing external commands to the browser.
std::wstring BuildHomePageTarget(const std::wstring& input) {
    if (Trim(input).empty()) {
        return InitialPage;
    }
    std::wstring target = BuildNavigationTarget(input);
    if (IsBlankPage(target) || target.starts_with(L"file:///") || !GetNavigationHost(target).empty()) {
        return target;
    }
    return {};
}

/// Encodes one query value as UTF-8 while preserving only unreserved URI characters.
static std::wstring EncodeQueryValue(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
        static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (length == 0) {
        return {};
    }
    std::string utf8(length, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
        utf8.data(), length, nullptr, nullptr);
    std::wstring query;
    for (unsigned char character : utf8) {
        if (character >= 'a' && character <= 'z'
                || character >= 'A' && character <= 'Z'
                || character >= '0' && character <= '9'
                || character == '-'
                || character == '_'
                || character == '.'
                || character == '~') {
            query += character;
        } else {
            query += L'%';
            query += HexDigits[character >> 4];
            query += HexDigits[character & 0xF];
        }
    }
    return query;
}

/// Builds a UTF-8 percent-encoded search address.
std::wstring BuildSearchTarget(const std::wstring& input, const std::wstring& engine) {
    std::wstring query = EncodeQueryValue(Trim(input));
    if (query.empty()) {
        return {};
    }
    const wchar_t* url = SearchEngineUrl(engine);
    if (!url) {
        return {};
    }
    return url + query;
}

/// Builds a mail draft with a single-line subject and the page address as its plain-text body.
std::wstring BuildMailTarget(std::wstring title, const std::wstring& address) {
    std::replace(title.begin(), title.end(), L'\r', L' ');
    std::replace(title.begin(), title.end(), L'\n', L' ');
    return L"mailto:?subject=" + EncodeQueryValue(title) + L"&body=" + EncodeQueryValue(address);
}

/// Extracts the host used for network policy and navigation.
std::wstring GetNavigationHost(const std::wstring& address) {
    const wchar_t* page = address.c_str();
    if (address.starts_with(ViewSourcePrefix)) {
        page += ARRAYSIZE(ViewSourcePrefix) - 1;
    }
    if (IsNativeAddress(page)) {
        return GopherClient::Host(page);
    }
    Microsoft::WRL::ComPtr<IUri> uri;
    if (FAILED(CreateUri(page, Uri_CREATE_CANONICALIZE, 0, &uri))) {
        return {};
    }
    DWORD scheme = URL_SCHEME_UNKNOWN;
    uri->GetScheme(&scheme);
    if (scheme != URL_SCHEME_HTTP && scheme != URL_SCHEME_HTTPS) {
        return {};
    }
    BSTR text = nullptr;
    if (FAILED(uri->GetHost(&text))) {
        return {};
    }
    std::wstring host(text, SysStringLen(text));
    SysFreeString(text);
    if (host.size() > 1 && host.front() == L'[' && host.back() == L']') {
        host = host.substr(1, host.size() - 2);
    }
    return host;
}

/// Builds the next higher address in the domain hierarchy.
static std::wstring BuildParentHostTarget(const std::wstring& target) {
    std::wstring host = CanonicalDomain(target);
    size_t separator = host.find(L'.');
    if (separator == std::wstring::npos) {
        return {};
    }
    std::wstring parentHost = host.substr(separator + 1);
    std::wstring base = RegistrableDomain(host);
    if (base.empty() || host == base && parentHost != L"gov.cz") {
        return {};
    }
    if (IsNativeAddress(target)) {
        std::wstring parent = target;
        parent.erase(target.find(L"://") + 3, separator + 1);
        return parent;
    }
    Microsoft::WRL::ComPtr<IUri> uri;
    HRESULT result = CreateUri(target.c_str(), Uri_CREATE_CANONICALIZE, 0, &uri);
    Microsoft::WRL::ComPtr<IUriBuilder> builder;
    if (SUCCEEDED(result)) {
        result = CreateIUriBuilder(uri.Get(), 0, 0, &builder);
    }
    if (SUCCEEDED(result)) {
        result = builder->SetHost(parentHost.c_str());
    }
    Microsoft::WRL::ComPtr<IUri> parent;
    if (SUCCEEDED(result)) {
        result = builder->CreateUri(Uri_CREATE_CANONICALIZE, 0, 0, &parent);
    }
    if (SUCCEEDED(result)) {
        return GetAbsoluteUri(parent.Get());
    }
    return {};
}

/// Removes the fragment, query, path segment or subdomain at the current level.
std::wstring BuildParentTarget(const std::wstring& address) {
    std::wstring target = BuildNavigationTarget(address);
    if (target.starts_with(ViewSourcePrefix)) {
        std::wstring parent = BuildParentTarget(target.substr(ARRAYSIZE(ViewSourcePrefix) - 1));
        if (parent.empty()) {
            return {};
        }
        return ViewSourcePrefix + parent;
    }
    size_t scheme = target.find(L"://");
    if (scheme == std::wstring::npos) {
        return {};
    }
    size_t fragment = target.find(L'#');
    if (fragment != std::wstring::npos) {
        target.erase(fragment);
        return target;
    }
    size_t query = target.find(L'?');
    if (query != std::wstring::npos) {
        target.erase(query);
        return target;
    }
    if (target.starts_with(TftpPrefix) || target.starts_with(ScpPrefix)) {
        return {};
    }
    size_t pathStart = target.find(L'/', scheme + 3);
    if (pathStart == std::wstring::npos || pathStart + 1 == target.size()) {
        return BuildParentHostTarget(target);
    }
    if (IsGopherAddress(target)) {
        size_t search = target.find(L"%09", pathStart);
        if (search != std::wstring::npos) {
            return target.substr(0, search);
        }
        target[pathStart + 1] = L'1';
    }
    if (target.starts_with(L"file://")
            && target.size() == pathStart + 4
            && target[pathStart + 2] == L':'
            && target.back() == L'/') {
        return {};
    }
    if (target.back() == L'/') {
        target.pop_back();
    }
    target.erase(target.rfind(L'/') + 1);
    return target;
}

/// Checks for characters that are invalid in the selected proxy field.
static bool HasInvalidProxyCharacters(const std::wstring& text, bool allowSpaces) {
    for (wchar_t character : text) {
        if (iswcntrl(character) || character == L'"' || !allowSpaces && iswspace(character)) {
            return true;
        }
    }
    return false;
}

/// Quotes a proxy value for inclusion in the browser's startup arguments.
static std::wstring QuoteProxyValue(const std::wstring& value) {
    return L'"' + value + L'"';
}

/// Converts the manual proxy settings to the server string used by the browser.
static std::wstring BuildProxyServer(const ProxySettings& settings) {
    if (!settings.proxyRules.empty()) {
        return settings.proxyRules;
    }
    std::wstring protocol = L"http://";
    if (settings.proxyProtocol == ProxyProtocol::Socks4) {
        protocol = L"socks4://";
    } else if (settings.proxyProtocol == ProxyProtocol::Socks5) {
        protocol = L"socks5://";
    } else if (settings.proxyProtocol == ProxyProtocol::Https) {
        protocol = L"https://";
    }
    std::wstring host = settings.proxyHost;
    if (host.find(L':') != std::wstring::npos && host.front() != L'[') {
        host = L"[" + host + L"]";
    }
    return protocol + host + L":" + std::to_wstring(settings.proxyPort);
}

/// Creates the WebView startup arguments for the selected proxy mode.
std::wstring BuildProxyArguments(const ProxySettings& settings) {
    if (settings.proxyMode == ProxyMode::Direct) {
        return L"--no-proxy-server";
    }
    if (settings.proxyMode == ProxyMode::AutoDetect) {
        return L"--proxy-auto-detect";
    }
    if (settings.proxyMode == ProxyMode::Automatic) {
        return L"--proxy-pac-url=" + QuoteProxyValue(settings.proxyUrl);
    }
    if (settings.proxyMode != ProxyMode::Manual) {
        return {};
    }
    std::wstring arguments = L"--proxy-server=" + QuoteProxyValue(BuildProxyServer(settings));
    if (!settings.proxyBypass.empty()) {
        arguments += L" --proxy-bypass-list=" + QuoteProxyValue(settings.proxyBypass);
    }
    return arguments;
}

/// Validates the proxy fields required by the selected mode.
ProxyValidationError ValidateProxySettings(const ProxySettings& settings) {
    if (settings.proxyMode < ProxyMode::System
            || settings.proxyMode > ProxyMode::AutoDetect
            || settings.proxyProtocol < ProxyProtocol::Http
            || settings.proxyProtocol > ProxyProtocol::Https) {
        return ProxyValidationError::InvalidMode;
    }
    if (settings.proxyMode == ProxyMode::Automatic) {
        if (HasInvalidProxyCharacters(settings.proxyUrl, false)) {
            return ProxyValidationError::InvalidCharacters;
        }
        bool scheme = _wcsnicmp(settings.proxyUrl.c_str(), L"http://", 7) == 0
            || _wcsnicmp(settings.proxyUrl.c_str(), L"https://", 8) == 0
            || _wcsnicmp(settings.proxyUrl.c_str(), L"file://", 7) == 0;
        if (!scheme || BuildNavigationTarget(settings.proxyUrl).empty()) {
            return ProxyValidationError::InvalidPacUrl;
        }
    }
    if (settings.proxyMode != ProxyMode::Manual) {
        return ProxyValidationError::None;
    }
    if (HasInvalidProxyCharacters(settings.proxyBypass, true)
            || HasInvalidProxyCharacters(settings.proxyRules, true)) {
        return ProxyValidationError::InvalidCharacters;
    }
    if (!settings.proxyRules.empty()) {
        return ProxyValidationError::None;
    }
    if (HasInvalidProxyCharacters(settings.proxyHost, false)
            || settings.proxyHost.find_first_of(L"/\\;=,@?#") != std::wstring::npos) {
        return ProxyValidationError::InvalidCharacters;
    }
    if (settings.proxyHost.empty() || settings.proxyPort == 0 || settings.proxyPort > 65535) {
        return ProxyValidationError::InvalidEndpoint;
    }
    return ProxyValidationError::None;
}
