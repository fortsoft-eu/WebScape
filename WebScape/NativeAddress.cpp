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

#include <winsock2.h>
#include <ws2tcpip.h>
#include "NativeAddress.h"
#include <algorithm>
#include <charconv>
#include <stdexcept>

using namespace NativeText;

static constexpr char Hex[] = "0123456789ABCDEF";

/// Encodes Windows text as UTF-8 for use on the wire.
std::string NativeText::Utf8(std::wstring_view text) {
    if (text.empty() || text.size() > INT_MAX) {
        return {};
    }
    int length = static_cast<int>(text.size());
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), size, nullptr, nullptr);
    return result;
}

/// Recognizes the little-endian and big-endian byte order marks for UTF-16.
bool NativeText::HasUtf16Bom(std::string_view bytes) {
    if (bytes.size() < 2) {
        return false;
    }
    return bytes[0] == '\xFF' && bytes[1] == '\xFE' || bytes[0] == '\xFE' && bytes[1] == '\xFF';
}

/// Decodes UTF-8 text with a Windows-1252 fallback for legacy servers.
std::wstring NativeText::DecodeText(std::string_view text) {
    if (text.empty() || text.size() > INT_MAX) {
        return {};
    }
    int length = static_cast<int>(text.size());
    UINT page = CP_UTF8;
    int size = MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, text.data(), length, nullptr, 0);
    if (!size) {
        page = 1252;
        size = MultiByteToWideChar(page, 0, text.data(), length, nullptr, 0);
    }
    std::wstring result(size, L'\0');
    MultiByteToWideChar(page, 0, text.data(), length, result.data(), size);
    return result;
}

/// Percent-encodes selector bytes while retaining path separators.
std::string NativeText::EncodeSelector(std::string_view bytes) {
    std::string result;
    for (unsigned char byte : bytes) {
        if (byte >= 'a' && byte <= 'z'
                || byte >= 'A' && byte <= 'Z'
                || byte >= '0' && byte <= '9'
                || byte == '-'
                || byte == '_'
                || byte == '.'
                || byte == '~'
                || byte == '/') {
            result += byte;
        } else {
            result += '%';
            result += Hex[byte >> 4];
            result += Hex[byte & 15];
        }
    }
    return result;
}

/// Decodes percent escapes and optionally treats plus signs as form spaces.
bool NativeText::DecodeSelector(std::string_view text, std::string& value, bool form) {
    for (size_t index = 0; index < text.size(); ++index) {
        unsigned char byte = text[index];
        if (byte == '%') {
            if (index + 2 >= text.size()) {
                return false;
            }
            const char* digits = text.data() + index + 1;
            std::from_chars_result parsed = std::from_chars(digits, digits + 2, byte, 16);
            if (parsed.ec != std::errc() || parsed.ptr != digits + 2) {
                return false;
            }
            index += 2;
        } else if (form && byte == '+') {
            byte = ' ';
        }
        if (byte < ' ' && byte != '\t' || byte == 0x7F) {
            return false;
        }
        value += byte;
    }
    return true;
}

/// Parses the decimal port and validates its range.
bool NativeText::ParsePort(std::wstring_view text, unsigned short& port) {
    if (text.empty() || text.size() > 5) {
        return false;
    }
    unsigned int number = 0;
    for (wchar_t ch : text) {
        if (ch < L'0' || ch > L'9') {
            return false;
        }
        number = number * 10 + ch - L'0';
    }
    if (!number || number > 65535) {
        return false;
    }
    port = static_cast<unsigned short>(number);
    return true;
}

/// Checks server-supplied link targets before they become HTML attributes.
bool NativeText::IsSafeLink(std::string_view link, bool relative) {
    if (link.empty() || link.size() > MaximumAddressLength || link.front() == ' ') {
        return false;
    }
    for (unsigned char ch : link) {
        if (ch < ' ' || ch == 0x7F || ch == '\\') {
            return false;
        }
    }
    size_t end = link.find_first_of(":/?#");
    if (end == link.npos || link[end] != ':') {
        return relative && !link.starts_with("//");
    }
    std::wstring address = DecodeText(link);
    NativeAddress target;
    if (FindService(address)) {
        return ParseAddress(address, target);
    }
    if (_wcsnicmp(address.c_str(), L"http://", 7) && _wcsnicmp(address.c_str(), L"https://", 8)) {
        return false;
    }
    std::wstring_view server(address);
    server.remove_prefix(end + 3);
    return ParseServer(server.substr(0, server.find_first_of(L"/?#")), target);
}

/// Extracts the host and optional port from a native protocol authority.
bool NativeText::ParseServer(std::wstring_view authority, NativeAddress& target) {
    if (authority.empty()
            || authority.size() > 261
            || authority.find(L'\0') != authority.npos
            || authority.find_first_of(L"@/\\?#% \t\r\n") != authority.npos) {
        return false;
    }
    bool ipv6 = authority.front() == L'[';
    size_t end = ipv6 ? authority.find(L']') : authority.find(L':');
    if (ipv6) {
        if (end == std::wstring_view::npos) {
            return false;
        }
        target.host = authority.substr(1, end - 1);
        IN6_ADDR address = {};
        if (InetPtonW(AF_INET6, target.host.c_str(), &address) != 1) {
            return false;
        }
        ++end;
    } else {
        std::wstring_view name = authority.substr(0, end);
        if (name.empty() || name.size() > 255) {
            return false;
        }
        wchar_t host[256] = {};
        int size = IdnToAscii(IDN_USE_STD3_ASCII_RULES, name.data(), static_cast<int>(name.size()),
            host, ARRAYSIZE(host));
        if (!size) {
            return false;
        }
        target.host.assign(host, size);
    }
    std::transform(target.host.begin(), target.host.end(), target.host.begin(), towlower);
    if (end == std::wstring_view::npos || end == authority.size()) {
        target.automaticFtps = target.protocol == NativeProtocol::Ftps;
        return true;
    }
    return authority[end] == L':' && ParsePort(authority.substr(end + 1), target.port);
}

/// Interprets FTP path components and the optional transfer type.
static bool ParseFtpPath(std::string_view path, NativeAddress& target) {
    bool directory = false;
    bool file = false;
    if (path.size() >= 7) {
        const char* type = path.data() + path.size() - 7;
        directory = _strnicmp(type, ";type=d", 7) == 0;
        bool ascii = _strnicmp(type, ";type=a", 7) == 0;
        file = ascii || _strnicmp(type, ";type=i", 7) == 0;
        target.netAscii = ascii && target.protocol != NativeProtocol::Sftp;
        if (file || directory) {
            path.remove_suffix(7);
        }
    }
    if (!DecodeSelector(path, target.selector)
            || target.selector.find_first_of("\\\t") != target.selector.npos) {
        return false;
    }
    if (target.selector.empty() || target.selector.ends_with('/')) {
        return !file;
    }
    if (directory) {
        target.selector += '/';
    } else {
        target.type = file ? '9' : '?';
    }
    return true;
}

/// Validates one absolute SCP path before passing it to the remote shell.
static bool ParseScpPath(std::string_view path, NativeAddress& target) {
    if (path.find('?') != path.npos || !DecodeSelector(path, target.selector)) {
        return false;
    }
    std::string_view name(target.selector);
    if (name.empty()
            || name.starts_with('/')
            || name.find("//") != name.npos
            || name.find_first_of("\\*?[]{}|&;<>$`\"'%^!") != name.npos) {
        return false;
    }
    for (unsigned char ch : name) {
        if (ch < ' ' || ch == 0x7F) {
            return false;
        }
    }
    while (!name.empty()) {
        size_t slash = name.find('/');
        std::string_view part = name.substr(0, slash);
        if (part == "." || part == "..") {
            return false;
        }
        if (slash == name.npos) {
            break;
        }
        name.remove_prefix(slash + 1);
    }
    target.type = target.selector.ends_with('/') ? '1' : '9';
    return true;
}

/// Parses a TFTP filename and its optional transfer mode.
static bool ParseTftpPath(const std::string& value, NativeAddress& target) {
    std::string_view path(value);
    size_t mode = path.rfind(';');
    if (mode != std::string_view::npos) {
        const char* option = value.c_str() + mode;
        if (_stricmp(option, ";mode=netascii") == 0) {
            target.netAscii = true;
        } else if (_stricmp(option, ";mode=octet") != 0) {
            return false;
        }
        path = path.substr(0, mode);
    }
    target.type = '9';
    return path.find('?') == std::string_view::npos
        && DecodeSelector(path, target.selector)
        && !target.selector.empty()
        && !target.selector.ends_with('/');
}

/// Escapes text for inclusion in a generated HTML document.
std::string NativeText::Escape(std::string_view input) {
    std::string result;
    for (char ch : input) {
        if (result.size() > 2 * MaximumPageSize - 8) {
            throw std::length_error("Escaped text exceeds the native document limit.");
        }
        if (ch == '&') {
            result += "&amp;";
        } else if (ch == '<') {
            result += "&lt;";
        } else if (ch == '>') {
            result += "&gt;";
        } else if (ch == '"') {
            result += "&quot;";
        } else if (ch == '\'') {
            result += "&#39;";
        } else if (!ch) {
            result += "&#xFFFD;";
        } else {
            result += ch;
        }
    }
    return result;
}

/// Returns the registered address prefix for a native service.
const wchar_t* NativeText::AddressPrefix(const NativeAddress& target) {
    return NativeServices[static_cast<size_t>(target.protocol)].prefix;
}

/// Finds the native service for a public address without parsing the resource path.
const NativeService* NativeText::FindService(std::wstring_view address) {
    for (const NativeService& service : NativeServices) {
        size_t length = wcslen(service.prefix);
        if (address.size() >= length && !_wcsnicmp(address.data(), service.prefix, length)) {
            return &service;
        }
    }
    return nullptr;
}

/// Identifies services that use Gopher selectors and menu entries.
bool NativeText::IsGopher(NativeProtocol protocol) {
    return protocol == NativeProtocol::Gopher || protocol == NativeProtocol::Gophers;
}

/// Identifies file services that use the FTP icons for pages and bookmarks.
bool NativeText::IsFileService(NativeProtocol protocol) {
    return protocol == NativeProtocol::Ftp
        || protocol == NativeProtocol::Ftps
        || protocol == NativeProtocol::Sftp
        || protocol == NativeProtocol::Scp
        || protocol == NativeProtocol::Tftp
        || protocol == NativeProtocol::Fsp
        || IsWebDav(protocol);
}

/// Recognizes the supported WebDAV scheme variants.
bool NativeText::IsWebDav(NativeProtocol protocol) {
    return protocol == NativeProtocol::WebDav
        || protocol == NativeProtocol::WebDavs
        || protocol == NativeProtocol::Dav
        || protocol == NativeProtocol::Davs;
}

/// Identifies IMAP connections using STARTTLS or implicit TLS.
bool NativeText::IsImap(NativeProtocol protocol) {
    return protocol == NativeProtocol::Imap || protocol == NativeProtocol::Imaps;
}

/// Identifies the protocols used to read mailboxes.
bool NativeText::IsMailbox(NativeProtocol protocol) {
    return protocol == NativeProtocol::Pop3 || protocol == NativeProtocol::Pop3s || IsImap(protocol);
}

/// Checks whether the protocol uses the Gemini, Nex, Spartan and Finger client.
bool NativeText::IsCapsule(NativeProtocol protocol) {
    return protocol == NativeProtocol::Gemini
        || protocol == NativeProtocol::Nex
        || protocol == NativeProtocol::Spartan
        || protocol == NativeProtocol::Finger;
}

/// Checks whether the address starts with a supported native scheme.
bool NativeText::UsesNativeScheme(std::wstring_view address) {
    size_t end = address.find(L':');
    if (end == address.npos) {
        return false;
    }
    for (const NativeService& service : NativeServices) {
        if (end + 3 == wcslen(service.prefix) && !_wcsnicmp(address.data(), service.prefix, end + 1)) {
            return true;
        }
    }
    return false;
}

/// Percent-encodes bytes that cannot be used directly in a resource address.
static std::string EncodeResource(std::string_view resource) {
    std::string result;
    for (unsigned char ch : resource) {
        if (ch <= ' ' || ch >= 127 || ch == '"' || ch == '<' || ch == '>' || ch == '\x60') {
            result += '%';
            result += Hex[ch >> 4];
            result += Hex[ch & 15];
        } else {
            result += ch;
        }
    }
    return result;
}

/// Separates the resource path from its query and applies the protocol's decoding rules.
static bool ParseResource(std::string_view resource, NativeAddress& target) {
    size_t separator = resource.find('?');
    if (separator != resource.npos) {
        if (target.protocol == NativeProtocol::Fsp || target.protocol == NativeProtocol::Spartan) {
            return false;
        }
        target.query = EncodeResource(resource.substr(separator + 1));
        std::string decoded;
        if (!DecodeSelector(target.query, decoded) || decoded.find('\t') != std::string::npos) {
            return false;
        }
        resource = resource.substr(0, separator);
    }
    if (!resource.empty() && !resource.starts_with('/')) {
        return false;
    }
    if (!resource.empty()) {
        resource.remove_prefix(1);
    }
    if (!DecodeSelector(resource, target.selector)
            || target.selector.find_first_of("\\\t") != target.selector.npos) {
        return false;
    }
    target.path = EncodeResource(resource);
    return true;
}

/// Parses the Finger server, user and optional detailed query.
static bool ParseFingerAddress(std::wstring_view address, NativeAddress& target) {
    if (address.find(L'?') != address.npos) {
        return false;
    }
    size_t slash = address.find(L'/');
    std::wstring_view server = address.substr(0, slash);
    std::wstring_view request;
    if (slash != address.npos) {
        request = address.substr(slash + 1);
    }
    size_t at = server.find(L'@');
    if (at != server.npos) {
        if (!at || !request.empty()) {
            return false;
        }
        request = server.substr(0, at);
        server.remove_prefix(at + 1);
    }
    if (!ParseServer(server, target)) {
        return false;
    }
    std::string encoded = Utf8(request);
    std::string decoded;
    if (!DecodeSelector(encoded, decoded)) {
        return false;
    }
    std::string_view user(decoded);
    bool verbose = false;
    if (at == server.npos) {
        if (user.starts_with("w/") || user.starts_with("W/")) {
            user.remove_prefix(2);
            verbose = true;
        } else if (user == "/W" || user == "/w" || user.starts_with("/W ") || user.starts_with("/w ")) {
            user.remove_prefix(2);
            while (user.starts_with(' ')) {
                user.remove_prefix(1);
            }
            verbose = true;
        }
    }
    if (user == "." || user == ".." || user.find_first_of("/\\@:") != user.npos) {
        return false;
    }
    for (unsigned char ch : user) {
        if (ch <= ' ' || ch == 0x7F) {
            return false;
        }
    }
    target.type = '0';
    if (verbose) {
        target.selector = "/W";
        if (!user.empty()) {
            target.selector += ' ';
        }
    }
    target.selector += user;
    target.path = EncodeSelector(target.selector);
    if (verbose) {
        target.path.replace(0, 1, "%2F");
    }
    return true;
}

/// Matches a supported protocol and parses its server and resource into a native request.
bool NativeText::ParseAddress(const std::wstring& value, NativeAddress& target) {
    if (value.size() > MaximumAddressLength || value.find(L'\0') != value.npos) {
        return false;
    }
    for (wchar_t ch : value) {
        if (ch < L' ' && ch != L'\t' || ch == 0x7F) {
            return false;
        }
    }
    std::wstring_view rest(value);
    const NativeService* match = FindService(rest);
    if (!match) {
        return false;
    }
    target.protocol = match->protocol;
    target.port = match->port;
    rest.remove_prefix(wcslen(match->prefix));
    rest = rest.substr(0, rest.find(L'#'));
    if (target.protocol == NativeProtocol::Finger) {
        return ParseFingerAddress(rest, target);
    }
    size_t slash = rest.find_first_of(L"/?");
    if (!ParseServer(rest.substr(0, slash), target)) {
        return false;
    }
    if (target.protocol >= NativeProtocol::Gemini) {
        std::string resource;
        if (slash != std::wstring_view::npos) {
            resource = Utf8(rest.substr(slash));
        }
        return ParseResource(resource, target);
    }
    if (target.protocol == NativeProtocol::Scp || target.protocol == NativeProtocol::Tftp) {
        if (slash == std::wstring_view::npos || rest[slash] != L'/') {
            return false;
        }
        std::string path = Utf8(rest.substr(slash + 1));
        if (target.protocol == NativeProtocol::Scp) {
            return ParseScpPath(path, target);
        }
        return ParseTftpPath(path, target);
    }
    if (!IsGopher(target.protocol)) {
        if (slash == std::wstring_view::npos) {
            return true;
        }
        if (rest[slash] != L'/') {
            return false;
        }
        return ParseFtpPath(Utf8(rest.substr(slash + 1)), target);
    }
    if (slash == std::wstring_view::npos || slash + 1 == rest.size()) {
        return true;
    }
    if (rest[slash] != L'/') {
        return false;
    }
    std::string path = Utf8(rest.substr(slash + 1));
    size_t query = path.find('?');
    std::string decoded;
    if (!DecodeSelector(std::string_view(path).substr(0, query), decoded) || decoded.empty()) {
        return false;
    }
    target.type = decoded.front();
    if (target.type < '!' || target.type > '~') {
        return false;
    }
    size_t tab = decoded.find('\t');
    target.selector = decoded.substr(1, tab - 1);
    if (tab != std::string::npos) {
        if (target.type != '7' || query != std::string::npos) {
            return false;
        }
        target.query = decoded.substr(tab + 1);
    } else if (query != std::string::npos) {
        std::string_view parameters(path);
        parameters.remove_prefix(query + 1);
        if (target.type == '7' && parameters.starts_with("q=")) {
            parameters.remove_prefix(2);
        }
        if (target.type != '7' || !DecodeSelector(parameters, target.query, true)) {
            return false;
        }
    }
    return target.query.find('\t') == std::string::npos;
}

/// Builds the page title from the host, nondefault port and decoded selector with a separating slash.
std::wstring NativeText::PageTitle(const NativeAddress& target) {
    unsigned short standard = NativeServices[static_cast<size_t>(target.protocol)].port;
    std::wstring title = Authority(target, target.port != standard && !target.automaticFtps);
    if (!target.selector.starts_with('/')) {
        title += L'/';
    }
    title += DecodeText(target.selector);
    return title;
}

/// Formats the server authority with IPv6 brackets and the requested port information.
std::wstring NativeText::Authority(const NativeAddress& target, bool includePort) {
    std::wstring result = target.host;
    if (target.host.find(L':') != std::wstring::npos) {
        result = L"[" + result + L"]";
    }
    if (includePort) {
        result += L":" + std::to_wstring(target.port);
    }
    return result;
}

/// Omits default ports but keeps an explicit FTPS port to prevent automatic port selection.
std::wstring NativeText::Authority(const NativeAddress& target) {
    if (target.protocol == NativeProtocol::Ftps) {
        return Authority(target, !target.automaticFtps);
    }
    unsigned short standard = NativeServices[static_cast<size_t>(target.protocol)].port;
    return Authority(target, target.port != standard);
}
