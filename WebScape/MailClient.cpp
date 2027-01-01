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

#include "MailClient.h"
#include "FtpClient.h"
#include "MimeMessage.h"
#include "DownloadFormat.h"
#include APPLICATION_HEADER
#include <wincrypt.h>
#include <algorithm>
#include <charconv>
#include <sstream>

using namespace NativeText;

struct NewsRange {
    unsigned int count = 0;
    unsigned int first = 0;
    unsigned int high = 0;
    unsigned int low = 0;
    unsigned int last = 0;
};

struct NewsArticle {
    std::string id;
    std::string references;
    std::string link;
    std::string subject;
    std::string author;
    std::string date;
    size_t indent = 0;
    size_t subjectWidth = 0;
    size_t authorWidth = 0;
    size_t yearOffset = 0;
    NewsArticle* parent = nullptr;
    std::vector<NewsArticle*> replies;
};

struct NewsListing {
    size_t subjectWidth = 0;
    size_t authorWidth = 0;
    size_t yearOffset = 0;
    std::vector<const NewsArticle*> rows;
};

static constexpr size_t MaximumMessage = 32 * 1024 * 1024;
static constexpr size_t MaximumList = 16 * 1024 * 1024;
static constexpr size_t MaximumHeaders = 256 * 1024;
static constexpr size_t NewsIndent = 2;
static constexpr size_t NewsSubjectLimit = 110;
static constexpr HRESULT InvalidReply = HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
static constexpr HRESULT LoginRequired = HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);

/// Builds the root URL used by mailbox and newsgroup links.
static std::string MailBase(const NativeAddress& target) {
    return Utf8(AddressPrefix(target)) + Utf8(Authority(target)) + "/";
}

/// Builds the base address and initializes the mailbox or news request.
MailClient::MailClient(GopherClient& transfer, const NativeAddress& target, const SOCKET& connection)
        : transfer(transfer),
        target(target),
        channel(connection, transfer.canceled),
        pop(target.protocol == NativeProtocol::Pop3 || target.protocol == NativeProtocol::Pop3s) {
    base = MailBase(target);
}

/// Parses a complete numeric field and rejects invalid or out-of-range values.
static bool ParseNumber(std::string_view text, unsigned int& number) {
    if (text.empty()) {
        return false;
    }
    const char* end = text.data() + text.size();
    std::from_chars_result parsed = std::from_chars(text.data(), end, number);
    return parsed.ec == std::errc() && parsed.ptr == end;
}

/// Consumes a field up to the specified delimiter and advances the input view.
static std::string_view NextField(std::string_view& text, char delimiter) {
    size_t end = text.find(delimiter);
    std::string_view value = text.substr(0, end);
    text.remove_prefix(end == text.npos ? text.size() : end + 1);
    return value;
}

/// Reads the next response line and strips its line terminator.
static bool NextLine(std::string_view& data, std::string_view& line) {
    if (data.empty()) {
        return false;
    }
    line = NextField(data, '\n');
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return true;
}

/// Parses the query that selects the next page of older messages.
static bool SelectPage(std::string_view query, unsigned int low, unsigned int& high) {
    if (query.empty()) {
        return true;
    }
    if (!query.starts_with("before=")) {
        return false;
    }
    unsigned int before = 0;
    if (!ParseNumber(query.substr(7), before) || before <= low) {
        return false;
    }
    high = std::min(high, before - 1);
    return true;
}

/// Encodes a mailbox identifier as a stable hexadecimal path segment.
static std::string MessagePath(std::string_view id) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string path = "u-";
    for (unsigned char ch : id) {
        path += digits[ch >> 4];
        path += digits[ch & 15];
    }
    return path;
}

/// Sends a validated command and interprets the POP3 or NNTP status line.
HRESULT MailClient::Command(std::string_view command) {
    if (!command.empty()) {
        if (command.find_first_of("\r\n") != command.npos || command.find('\0') != command.npos) {
            return E_INVALIDARG;
        }
        std::string request(command);
        request += "\r\n";
        HRESULT result = channel.Send(request);
        if (FAILED(result)) {
            return result;
        }
    }
    HRESULT result = channel.ReadLine(response, 4096);
    if (FAILED(result)) {
        return result;
    }
    if (pop) {
        if (!response.starts_with("+OK") && !response.starts_with("-ERR")) {
            return InvalidReply;
        }
        code = response.starts_with("+OK") ? 200 : 500;
    } else {
        if (response.size() < 3 || !ParseNumber(std::string_view(response).substr(0, 3), code)) {
            return InvalidReply;
        }
        if (code == 480 && command != "CAPABILITIES") {
            return LoginRequired;
        }
    }
    return S_OK;
}

/// Reads a bounded multiline response and removes the protocol's dot escaping.
HRESULT MailClient::Block(std::string& data, size_t limit) {
    data.clear();
    std::string line;
    while (!transfer.canceled) {
        HRESULT result = channel.ReadLine(line, 1024 * 1024);
        if (FAILED(result)) {
            return result;
        }
        if (line == ".") {
            return S_OK;
        }
        if (data.size() + line.size() + 2 > limit) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        if (line.starts_with("..")) {
            line.erase(0, 1);
        }
        data += line;
        data += "\r\n";
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Reads the server capabilities relevant to authentication and message retrieval.
HRESULT MailClient::Capabilities() {
    HRESULT result = Command(pop ? "CAPA" : "CAPABILITIES");
    if (FAILED(result) || code != (pop ? 200U : 101U)) {
        return result;
    }
    std::string lines;
    result = Block(lines, MaximumHeaders);
    if (FAILED(result)) {
        return result;
    }
    std::string_view data(lines);
    std::string_view line;
    while (NextLine(data, line)) {
        std::string name(NextField(line, ' '));
        if (!_stricmp(name.c_str(), pop ? "STLS" : "STARTTLS")) {
            upgrade = true;
        }
        if (pop && !_stricmp(name.c_str(), "EXPIRE")) {
            unsigned int days = 0;
            if (ParseNumber(NextField(line, ' '), days) && !days) {
                expires = true;
            }
        }
    }
    return S_OK;
}

/// Sends the protocol-specific password command using temporary credential storage.
HRESULT MailClient::Password() {
    std::string_view prefix = pop ? "PASS " : "AUTHINFO PASS ";
    std::vector<char> password;
    password.reserve(transfer.ftpLogin->protectedPassword.size() + prefix.size() + 2);
    HRESULT result = transfer.ftpLogin->ReadPassword(password);
    if (FAILED(result)) {
        return result;
    }
    size_t size = strlen(password.data());
    password.resize(size + prefix.size() + 2);
    memmove(password.data() + prefix.size(), password.data(), size);
    memcpy(password.data(), prefix.data(), prefix.size());
    memcpy(password.data() + size + prefix.size(), "\r\n", 2);
    std::string_view bytes(password.data(), password.size());
    result = channel.Send(bytes);
    SecureZeroMemory(password.data(), password.size());
    if (FAILED(result)) {
        return result;
    }
    return Command({});
}

/// Negotiates the connection and authenticates when the mail or news server requires it.
HRESULT MailClient::Login() {
    bool tls = target.protocol == NativeProtocol::Pop3s || !pop && target.port == 563;
    if (tls) {
        HRESULT result = channel.Secure(target.host);
        if (FAILED(result)) {
            return result;
        }
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    HRESULT result = Command({});
    if (FAILED(result)) {
        return result;
    }
    if (code != 200 && (pop || code != 201)) {
        if (pop) {
            transfer.serverStatus = tls ? L"POP3S " : L"POP3 ";
            transfer.serverStatus += DecodeText(response);
        } else if (code == 400) {
            transfer.serverStatus = L"NNTP 400 — ";
            transfer.serverStatus += T(TXT_THE_SERVER_IS_UNAVAILABLE);
        }
        return E_ACCESSDENIED;
    }
    result = Capabilities();
    if (FAILED(result)) {
        return result;
    }
    if (!tls && upgrade) {
        result = Command(pop ? "STLS" : "STARTTLS");
        if (FAILED(result)) {
            return result;
        }
        if (code != (pop ? 200U : 382U)) {
            return SEC_E_SECURITY_QOS_FAILED;
        }
        result = channel.Secure(target.host);
        if (FAILED(result)) {
            return result;
        }
        tls = true;
    }
    transfer.mailTls = tls;
    if (tls && transfer.ftpSession) {
        transfer.ftpSession->requiresTls = true;
    }
    if (!transfer.ftpLogin) {
        if (pop) {
            return LoginRequired;
        }
        return S_OK;
    }
    if (!tls && transfer.ftpSession->requiresTls.load()) {
        return SEC_E_SECURITY_QOS_FAILED;
    }
    std::string user = winrt::to_string(transfer.ftpLogin->userName);
    result = Command((pop ? "USER " : "AUTHINFO USER ") + user);
    if (FAILED(result)) {
        return result;
    }
    if (code == (pop ? 200U : 381U)) {
        result = Password();
        if (FAILED(result)) {
            return result;
        }
    }
    if (code != (pop ? 200U : 281U)) {
        return LoginRequired;
    }
    transfer.RememberFtpLogin();
    if (pop) {
        return Capabilities();
    }
    return S_OK;
}

/// Opens a message link with its icon class and escaped destination.
static std::string MessageLink(const std::string& address, int icon) {
    return "<a class=i" + std::to_string(icon) + " href=\"" + Escape(address) + "\">";
}

/// Appends an escaped message link and its summary to the listing.
HRESULT MailClient::AddMessage(std::string& page, const std::string& path, const std::string& summary) const {
    size_t start = page.size();
    page += MessageLink(base + path, DocumentIconIndex);
    page += Escape(summary) + "</a>\n";
    if (page.size() > MaximumList) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    return transfer.PublishRows(target, std::string_view(page).substr(start));
}

/// Adds a link to older entries when available and completes the listing.
HRESULT MailClient::FinishList(std::string& page, unsigned int first, unsigned int low) {
    if (first > low) {
        page += "\n<a href=\"?before=" + std::to_string(first) + "\">";
        page += std::to_string(first - 1) + " … →</a>";
    }
    return transfer.FinishRows(target, page, pop);
}

/// Builds a page of POP3 message summaries using the available unique identifiers.
HRESULT MailClient::PopList(const std::map<unsigned int, std::string>& identifiers) {
    HRESULT result = Command("STAT");
    if (FAILED(result)) {
        return result;
    }
    unsigned int last = 0;
    std::istringstream status(response);
    std::string ok;
    if (code != 200 || !(status >> ok >> last) || !SelectPage(target.query, 1, last)) {
        return InvalidReply;
    }
    std::string page = transfer.PageHeader(target) + transfer.menuStyle + "<pre id=gopher-menu>";
    unsigned int first = last > PageSize ? last - PageSize + 1 : 1;
    for (unsigned int index = last; index >= first; --index) {
        std::string number = std::to_string(index);
        std::map<unsigned int, std::string>::const_iterator id = identifiers.find(index);
        std::string path = id == identifiers.end() ? number : id->second;
        result = Command("TOP " + number + " 0");
        if (FAILED(result)) {
            return result;
        }
        std::string summary = number;
        if (code == 200) {
            std::string headers;
            result = Block(headers, MaximumHeaders);
            if (FAILED(result)) {
                return result;
            }
            summary = MimeMessage::Summary(headers);
        }
        result = AddMessage(page, path, summary);
        if (FAILED(result)) {
            return result;
        }
    }
    return FinishList(page, first, 1);
}

/// Resolves a mailbox request to a message listing, a single message or an attachment.
HRESULT MailClient::Pop(HANDLE file) {
    if (expires) {
        if (file) {
            return E_ACCESSDENIED;
        }
        transfer.body = transfer.PageHeader(target) + "<p>" + Escape(Utf8(T(TXT_POP3_EXPIRE))) + "</p>";
        return S_OK;
    }
    std::map<unsigned int, std::string> identifiers;
    HRESULT result = Command("UIDL");
    if (FAILED(result)) {
        return result;
    }
    if (code == 200) {
        std::string lines;
        result = Block(lines, MaximumList);
        if (FAILED(result)) {
            return result;
        }
        std::string_view data(lines);
        std::string_view line;
        while (NextLine(data, line)) {
            unsigned int index = 0;
            if (!ParseNumber(NextField(line, ' '), index)
                    || !index
                    || line.empty()
                    || line.size() > 70
                    || identifiers.size() >= MaximumListingEntries
                    || identifiers.contains(index)) {
                return InvalidReply;
            }
            identifiers.emplace(index, MessagePath(line));
        }
    }
    if (target.selector.empty()) {
        if (file) {
            return E_INVALIDARG;
        }
        return PopList(identifiers);
    }
    unsigned int index = 0;
    if (target.selector.starts_with("u-")) {
        for (const std::pair<const unsigned int, std::string>& entry : identifiers) {
            if (entry.second == target.selector) {
                index = entry.first;
                break;
            }
        }
    } else if (!ParseNumber(target.selector, index)) {
        return E_INVALIDARG;
    }
    if (!index) {
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    result = Command("RETR " + std::to_string(index));
    if (FAILED(result)) {
        return result;
    }
    if (code != 200) {
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    return ShowMessage(file);
}

/// Compares an IMAP keyword without regard to its capitalization.
static bool ImapEquals(std::string_view text, std::string_view keyword) {
    return text.size() == keyword.size() && !_strnicmp(text.data(), keyword.data(), keyword.size());
}

/// Tests for a protocol keyword or response code at the beginning of a field.
static bool ImapStarts(std::string_view text, std::string_view prefix) {
    return ImapEquals(text.substr(0, prefix.size()), prefix);
}

/// Quotes a validated mailbox name or login for an IMAP command.
static std::string ImapQuote(std::string_view value) {
    std::string quoted = "\"";
    for (char ch : value) {
        if (ch == '\\' || ch == '"') {
            quoted += '\\';
        }
        quoted += ch;
    }
    quoted += '"';
    return quoted;
}

/// Reads exactly the announced number of bytes, including any embedded line breaks.
HRESULT MailClient::ImapLiteral(ImapReply& reply, size_t limit) {
    size_t start = reply.line.rfind('{');
    if (start == std::string::npos) {
        return InvalidReply;
    }
    std::string_view line(reply.line);
    unsigned int length = 0;
    if (!ParseNumber(line.substr(start + 1, line.size() - start - 2), length)) {
        return InvalidReply;
    }
    if (length > limit || length > MaximumMessage) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    HRESULT result = channel.ReadBytes(reply.literal, length);
    if (FAILED(result)) {
        return result;
    }
    std::string tail;
    result = channel.ReadLine(tail);
    if (FAILED(result)) {
        return result;
    }
    reply.line.resize(start);
    reply.line += "{}" + tail;
    return S_OK;
}

/// Collects untagged responses until the server completes this command.
HRESULT MailClient::ImapCommand(std::string_view command, std::vector<char>* password, ImapFolder* listing) {
    if (command.find_first_of("\r\n") != command.npos || command.find('\0') != command.npos) {
        return E_INVALIDARG;
    }
    replies.clear();
    std::string token = "A" + std::to_string(++tag);
    std::string request = token + " ";
    request += command;
    request += "\r\n";
    HRESULT result = channel.Send(request);
    if (FAILED(result)) {
        return result;
    }
    size_t remaining = MaximumMessage + MaximumHeaders;
    while (!transfer.canceled) {
        ImapReply reply;
        result = channel.ReadLine(reply.line);
        if (FAILED(result)) {
            return result;
        }
        std::string_view line(reply.line);
        std::string_view prefix = NextField(line, ' ');
        if (prefix == token) {
            std::string_view status = NextField(line, ' ');
            if (ImapEquals(status, "NO")) {
                return E_ACCESSDENIED;
            }
            if (ImapEquals(status, "OK") && !password) {
                return S_OK;
            }
            return InvalidReply;
        }
        if (prefix == "+" && password) {
            std::string_view bytes(password->data(), password->size());
            result = channel.Send(bytes);
            SecureZeroMemory(password->data(), password->size());
            password = nullptr;
            if (FAILED(result)) {
                return result;
            }
            continue;
        }
        if (prefix != "*" || line.empty() || ImapStarts(line, "BYE")) {
            return InvalidReply;
        }
        if (reply.line.size() + sizeof(ImapReply) > remaining) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        remaining -= reply.line.size() + sizeof(ImapReply);
        bool literal = line.ends_with('}')
            && (ImapStarts(line, "LIST ") || line.front() >= '0' && line.front() <= '9');
        reply.line.erase(0, 2);
        if (literal) {
            result = ImapLiteral(reply, remaining);
            if (FAILED(result)) {
                return result;
            }
            if (reply.literal.size() + reply.line.size() > remaining) {
                return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
            }
            remaining -= reply.literal.size() + reply.line.size();
        }
        if (!listing) {
            replies.push_back(std::move(reply));
        } else {
            if (listing->first) {
                result = ReadSummary(*listing, reply);
            } else {
                result = ReadFolder(*listing, reply);
            }
            if (FAILED(result)) {
                return result;
            }
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Establishes verified TLS before sending a login, with the password supplied as a literal.
HRESULT MailClient::ImapLogin() {
    bool implicit = target.protocol == NativeProtocol::Imaps;
    if (implicit) {
        HRESULT result = channel.Secure(target.host);
        if (FAILED(result)) {
            return result;
        }
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    HRESULT result = channel.ReadLine(response);
    if (FAILED(result)) {
        return result;
    }
    std::string_view greeting(response);
    if (NextField(greeting, ' ') != "*") {
        return InvalidReply;
    }
    std::string_view status = NextField(greeting, ' ');
    if (implicit && ImapEquals(status, "PREAUTH")) {
        return S_OK;
    }
    if (!ImapEquals(status, "OK")) {
        if (ImapEquals(status, "BYE")) {
            transfer.serverStatus = implicit ? L"IMAPS " : L"IMAP ";
            transfer.serverStatus += DecodeText(response);
        }
        return E_ACCESSDENIED;
    }
    if (!implicit) {
        result = ImapCommand("STARTTLS");
        if (FAILED(result)) {
            return result;
        }
        result = channel.Secure(target.host);
        if (FAILED(result)) {
            return result;
        }
    }
    if (!transfer.ftpLogin) {
        return LoginRequired;
    }
    std::string command = "LOGIN " + ImapQuote(Utf8(transfer.ftpLogin->userName)) + " {";
    std::vector<char> password;
    password.reserve(transfer.ftpLogin->protectedPassword.size() + 2);
    result = transfer.ftpLogin->ReadPassword(password);
    if (FAILED(result)) {
        return result;
    }
    size_t size = strlen(password.data());
    command += std::to_string(size) + "}";
    password.resize(size + 2);
    password[size] = '\r';
    password[size + 1] = '\n';
    result = ImapCommand(command, &password);
    SecureZeroMemory(password.data(), password.size());
    if (result == E_ACCESSDENIED) {
        return LoginRequired;
    }
    if (SUCCEEDED(result)) {
        transfer.RememberFtpLogin();
    }
    return result;
}

/// Reads a quoted string, atom or literal from a LIST or FETCH response.
static bool ImapString(std::string_view& text, const std::string& literal, std::string& value) {
    while (text.starts_with(' ')) {
        text.remove_prefix(1);
    }
    value.clear();
    if (text.starts_with("{}")) {
        value = literal;
        text.remove_prefix(2);
        return true;
    }
    if (!text.starts_with('"')) {
        value = NextField(text, ' ');
        return !value.empty();
    }
    text.remove_prefix(1);
    while (!text.empty()) {
        char ch = text.front();
        text.remove_prefix(1);
        if (ch == '"') {
            return true;
        }
        if (ch == '\\') {
            if (text.empty()) {
                return false;
            }
            ch = text.front();
            text.remove_prefix(1);
        }
        value += ch;
    }
    return false;
}

/// Converts an IMAP modified UTF-7 folder label to UTF-8 for display and links.
static std::string ImapLabel(std::string_view name) {
    std::string label;
    while (!name.empty()) {
        if (name.front() != '&') {
            label += name.front();
            name.remove_prefix(1);
            continue;
        }
        size_t end = name.find('-');
        if (end == name.npos) {
            label += name;
            break;
        }
        if (end == 1) {
            label += '&';
            name.remove_prefix(2);
            continue;
        }
        std::string encoded(name.substr(1, end - 1));
        std::replace(encoded.begin(), encoded.end(), ',', '/');
        while (encoded.size() % 4) {
            encoded += '=';
        }
        std::vector<BYTE> bytes(encoded.size());
        DWORD size = static_cast<DWORD>(bytes.size());
        BOOL decoded = CryptStringToBinaryA(encoded.data(), size, CRYPT_STRING_BASE64, bytes.data(), &size,
            nullptr, nullptr);
        if (!decoded || !size || size % 2) {
            label += name.substr(0, end + 1);
        } else {
            std::wstring wide;
            for (DWORD i = 0; i < size; i += 2) {
                wide += static_cast<wchar_t>(bytes[i] << 8 | bytes[i + 1]);
            }
            label += Utf8(wide);
        }
        name.remove_prefix(end + 1);
    }
    return label;
}

/// Keeps slashes inside a single mailbox label distinct from hierarchy separators.
static std::string ImapSegment(std::string_view label) {
    std::string segment = EncodeSelector(label);
    size_t slash = segment.find('/');
    while (slash != segment.npos) {
        segment.replace(slash, 1, "%2F");
        slash = segment.find('/', slash + 3);
    }
    return segment;
}

/// Builds a browser path using the mailbox hierarchy delimiter supplied by the server.
static std::string ImapFolderPath(std::string_view name, char delimiter) {
    std::string path;
    while (!name.empty()) {
        std::string label = ImapLabel(NextField(name, delimiter));
        if (label.empty()
                || label == "."
                || label == ".."
                || label.find_first_of("\r\n\t\\") != label.npos
                || label.find('\0') != label.npos) {
            return {};
        }
        if (!path.empty()) {
            path += '/';
        }
        path += ImapSegment(label);
    }
    return path;
}

/// Separates a folder address from the optional mailbox validity and message UID.
bool MailClient::ImapPath(ImapFolder& folder) const {
    constexpr std::string_view uid = ";UID=";
    constexpr std::string_view validity = ";UIDVALIDITY=";
    std::string_view path(target.path);
    if (path.ends_with('/')) {
        path.remove_suffix(1);
    }
    size_t last = path.rfind('/');
    if (last != path.npos && ImapStarts(path.substr(last + 1), uid)) {
        if (!ParseNumber(path.substr(last + 1 + uid.size()), folder.uid) || !folder.uid) {
            return false;
        }
        path = path.substr(0, last);
    }
    size_t marker = path.rfind(';');
    if (marker != path.npos && ImapStarts(path.substr(marker), validity)) {
        if (!ParseNumber(path.substr(marker + validity.size()), folder.validity) || !folder.validity) {
            return false;
        }
        path = path.substr(0, marker);
    }
    while (!path.empty()) {
        std::string name;
        if (!DecodeSelector(NextField(path, '/'), name) || name.empty() || name == "." || name == "..") {
            return false;
        }
        if (!folder.path.empty()) {
            folder.path += '/';
        }
        folder.path += ImapSegment(name);
    }
    return !folder.path.empty() || !folder.uid && !folder.validity && target.query.empty();
}

/// Publishes each direct child as soon as the server finishes its LIST response line.
HRESULT MailClient::ReadFolder(ImapFolder& folder, const ImapReply& entry) {
    std::string prefix = folder.path;
    if (!prefix.empty()) {
        prefix += '/';
    }
    std::string_view line(entry.line);
    if (!ImapStarts(line, "LIST (")) {
        return S_OK;
    }
    line.remove_prefix(6);
    std::string_view flags = NextField(line, ')');
    bool selectable = true;
    while (!flags.empty()) {
        std::string_view flag = NextField(flags, ' ');
        if (ImapEquals(flag, "\\Noselect") || ImapEquals(flag, "\\NonExistent")) {
            selectable = false;
        }
    }
    std::string separator;
    std::string name;
    if (!ImapString(line, entry.literal, separator)
            || !ImapString(line, entry.literal, name)
            || name.empty()
            || name.find_first_of("\r\n") != name.npos
            || name.find('\0') != name.npos) {
        return S_OK;
    }
    if (name.size() > MaximumAddressLength || folder.children.size() >= MaximumListingEntries) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    char delimiter = separator.size() == 1 ? separator.front() : '\0';
    std::string path = ImapFolderPath(name, delimiter);
    if (path.empty()) {
        return S_OK;
    }
    if (path == folder.path || ImapEquals(path, "INBOX") && ImapEquals(folder.path, "INBOX")) {
        folder.found = true;
        if (selectable) {
            folder.name = std::move(name);
        }
    } else if (path.starts_with(prefix) && !folder.uid) {
        std::string child = path.substr(prefix.size());
        child = child.substr(0, child.find('/'));
        std::string label;
        if (DecodeSelector(child, label) && !folder.children.contains(label)) {
            std::string& row = folder.children[label];
            if (target.query.empty()) {
                row = "<a class=i" + std::to_string(FullFolderIconIndex) + " href=\"";
                row += Escape(base + prefix + child + "/") + "\">" + Escape(label) + "</a>\n";
                if (row.size() > MaximumList - folder.listingSize) {
                    return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
                }
                folder.listingSize += row.size();
                return transfer.PublishRows(target, row);
            }
        }
    }
    return S_OK;
}

/// Resolves the selected mailbox and orders its immediate children, including virtual parents.
HRESULT MailClient::ImapFolders(ImapFolder& folder, std::string& page) {
    folder.found = folder.path.empty();
    HRESULT result = ImapCommand("LIST \"\" \"*\"", nullptr, &folder);
    if (FAILED(result)) {
        return result;
    }
    if (!folder.found && folder.children.empty() || folder.uid && folder.name.empty()) {
        return HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
    }
    for (const std::pair<const std::string, std::string>& child : folder.children) {
        page += child.second;
        if (page.size() > MaximumList) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    return S_OK;
}

/// Opens a mailbox read-only and rejects stale links after the server changes its UID validity.
HRESULT MailClient::Examine(ImapFolder& folder) {
    HRESULT result = ImapCommand("EXAMINE " + ImapQuote(folder.name));
    if (FAILED(result)) {
        return result;
    }
    unsigned int validity = 0;
    bool counted = false;
    for (const ImapReply& entry : replies) {
        std::string_view line(entry.line);
        std::string_view first = NextField(line, ' ');
        if (ImapEquals(line, "EXISTS")) {
            counted = ParseNumber(first, folder.count);
        } else if (ImapEquals(first, "OK") && ImapEquals(NextField(line, ' '), "[UIDVALIDITY")) {
            if (!ParseNumber(NextField(line, ']'), validity)) {
                return InvalidReply;
            }
        }
    }
    if (!counted || !validity) {
        return InvalidReply;
    }
    if (folder.validity && folder.validity != validity) {
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    folder.validity = validity;
    return S_OK;
}

/// Extracts the UID and requested section regardless of their order in the FETCH response.
static bool ImapFetch(std::string_view line, std::string& literal, unsigned int& number, unsigned int& uid) {
    if (!ParseNumber(NextField(line, ' '), number) || !ImapStarts(line, "FETCH (") || !line.ends_with(')')) {
        return false;
    }
    line.remove_prefix(7);
    line.remove_suffix(1);
    bool body = false;
    while (!line.empty()) {
        if (ImapStarts(line, "BODY[")) {
            size_t end = line.find(']');
            if (end == line.npos) {
                return false;
            }
            line.remove_prefix(end + 1);
            while (line.starts_with(' ')) {
                line.remove_prefix(1);
            }
            if (line.starts_with("{}")) {
                line.remove_prefix(2);
            } else if (!line.starts_with('"') || !ImapString(line, {}, literal)) {
                return false;
            }
            body = true;
        } else if (ImapEquals(NextField(line, ' '), "UID") && !ParseNumber(NextField(line, ' '), uid)) {
            return false;
        }
    }
    return body && number && uid;
}

/// Publishes a complete IMAP header only after validating the sequence number and UID.
HRESULT MailClient::ReadSummary(ImapFolder& folder, ImapReply& entry) {
    unsigned int number = 0;
    unsigned int uid = 0;
    if (!ImapFetch(entry.line, entry.literal, number, uid) || number < folder.first || number > folder.last) {
        return S_OK;
    }
    if (!uid || folder.rows.contains(number)) {
        return InvalidReply;
    }
    if (entry.literal.size() > MaximumHeaders) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    std::string path = folder.path + ";UIDVALIDITY=" + std::to_string(folder.validity) + "/;UID=";
    path += std::to_string(uid);
    std::string& row = folder.rows[number];
    HRESULT result = AddMessage(row, path, MimeMessage::Summary(entry.literal));
    if (row.size() > MaximumList - folder.listingSize) {
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
    }
    folder.listingSize += row.size();
    return result;
}

/// Requests one page of message headers without marking any of them as read.
HRESULT MailClient::ImapList(ImapFolder& folder, std::string& page) {
    folder.last = folder.count;
    if (!SelectPage(target.query, 1, folder.last)) {
        return E_INVALIDARG;
    }
    if (!folder.last) {
        return FinishList(page, 0, 0);
    }
    folder.first = folder.last > PageSize ? folder.last - PageSize + 1 : 1;
    std::string range = std::to_string(folder.first) + ":" + std::to_string(folder.last);
    std::string command = "FETCH " + range + " (UID BODY.PEEK[HEADER.FIELDS (SUBJECT FROM DATE)])";
    HRESULT result = ImapCommand(command, nullptr, &folder);
    if (FAILED(result)) {
        return result;
    }
    for (unsigned int index = folder.last; index >= folder.first; --index) {
        std::map<unsigned int, std::string>::const_iterator item = folder.rows.find(index);
        if (item != folder.rows.end()) {
            page += item->second;
        }
        if (page.size() > MaximumList) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    return FinishList(page, folder.first, 1);
}

/// Retrieves a message by persistent UID without setting its Seen flag.
HRESULT MailClient::ImapMessage(const ImapFolder& folder, HANDLE file) {
    HRESULT result = ImapCommand("UID FETCH " + std::to_string(folder.uid) + " (UID BODY.PEEK[])");
    if (FAILED(result)) {
        return result;
    }
    for (ImapReply& entry : replies) {
        unsigned int number = 0;
        unsigned int uid = 0;
        if (ImapFetch(entry.line, entry.literal, number, uid) && uid == folder.uid) {
            return RenderMessage(file, entry.literal);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

/// Routes an IMAP address to the folder tree, a message list or an individual message.
HRESULT MailClient::Imap(HANDLE file) {
    ImapFolder folder;
    if (!ImapPath(folder) || file && !folder.uid) {
        return E_INVALIDARG;
    }
    std::string page;
    if (!folder.uid) {
        page = transfer.PageHeader(target) + transfer.menuStyle + "<pre id=gopher-menu>";
    }
    HRESULT result = ImapFolders(folder, page);
    if (FAILED(result)) {
        return result;
    }
    if (folder.name.empty()) {
        return FinishList(page, 0, 0);
    }
    result = Examine(folder);
    if (FAILED(result)) {
        return result;
    }
    if (folder.uid) {
        return ImapMessage(folder, file);
    }
    return ImapList(folder, page);
}

/// Validates a newsgroup name before using it in an NNTP command.
static bool GroupName(std::string_view value) {
    return !value.empty()
        && value.size() <= 255
        && value.front() != '.'
        && value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.+_-")
            == value.npos;
}

/// Sorts a branch and its descendants before the next sibling, including names with '+' or '-'.
bool NewsGroup::Less(std::string_view left, std::string_view right) {
    for (size_t i = 0; i < left.size() && i < right.size(); ++i) {
        if (left[i] != right[i]) {
            return left[i] == '.' || right[i] != '.' && left[i] < right[i];
        }
    }
    return left.size() < right.size();
}

/// Shares the verified status with other pages and tabs displaying this server.
void NewsGroup::SetAvailable(bool found) const {
    NewsStatus empty;
    if (high) {
        empty = NewsStatus::NoArticles;
    } else {
        empty = NewsStatus::ReportedEmpty;
    }
    std::atomic_ref(status).store(found ? NewsStatus::Full : empty);
}

/// Finds the lowest article number on a page ending at the specified article.
static unsigned int ArticleLow(unsigned int first, unsigned int last) {
    if (last > MailClient::PageSize) {
        return std::max(first, last - MailClient::PageSize + 1);
    }
    return first;
}

/// Combines the NNTP GROUP reply with the requested page range and detects an empty selection.
static HRESULT ArticleRange(const std::string& response, std::string_view query, NewsRange& range) {
    std::istringstream fields(response);
    unsigned int status = 0;
    if (!(fields >> status >> range.count >> range.first >> range.high)) {
        return InvalidReply;
    }
    range.last = range.high;
    if (!SelectPage(query, range.first, range.last)) {
        return InvalidReply;
    }
    range.first = std::max(range.first, 1U);
    if (!range.count || range.first > range.last) {
        return S_FALSE;
    }
    range.low = ArticleLow(range.first, range.last);
    return S_OK;
}

/// Includes generated parents and the repeated path at the start of a page in the row numbers.
static void IndexNewsGroups(std::vector<NewsGroup>& groups) {
    size_t row = 0;
    std::string_view previous;
    for (NewsGroup& group : groups) {
        if (row % MailClient::PageSize == 0) {
            previous = {};
        }
        std::string_view name = group.name;
        for (size_t dot = name.find('.'); dot != name.npos; dot = name.find('.', dot + 1)) {
            if (previous != name.substr(0, dot) && !previous.starts_with(name.substr(0, dot + 1))) {
                ++row;
            }
        }
        group.row = row++;
        previous = name;
    }
}

/// Emits only the part of the parent path and group link that belongs to this page.
static void AppendNewsGroup(std::string& page, const std::string& base, const NewsGroup& group,
        size_t row, size_t limit) {
    std::string_view name = group.name;
    size_t depth = std::ranges::count(name, '.');
    size_t level = 0;
    for (size_t dot = name.find('.'); dot != name.npos; dot = name.find('.', dot + 1)) {
        if (depth - level <= group.row - row && row < limit) {
            page.append(level * NewsIndent, ' ');
            page += "<span class=i" + std::to_string(EmptyFolderIconIndex) + ">";
            page += name.substr(0, dot);
            page += "</span>\n";
            ++row;
        }
        ++level;
    }
    if (group.row >= limit) {
        return;
    }
    page.append(depth * NewsIndent, ' ');
    NewsStatus status = std::atomic_ref(group.status).load();
    int icon = EmptyFolderIconIndex;
    if (status == NewsStatus::Full) {
        icon = FullFolderIconIndex;
    } else if (status == NewsStatus::NoArticles) {
        icon = WhiteFolderIconIndex;
    }
    page += MessageLink(base + EncodeSelector(name) + "/", icon);
    page += Escape(name) + "</a>\n";
}

/// Sends the checks for visible candidates together, keeping each write within 4 KB.
HRESULT MailClient::SendGroupChecks(size_t first, size_t end, std::deque<size_t>& pending) {
    std::string commands;
    for (size_t i = first; i < end; ++i) {
        const NewsGroup& group = transfer.newsGroups->at(i);
        if (std::atomic_ref(group.status).load() != NewsStatus::Unchecked) {
            continue;
        }
        std::string request = "GROUP " + group.name + "\r\nOVER " + std::to_string(group.low) + "-"
            + std::to_string(group.high) + "\r\n";
        if (commands.size() + request.size() > 4096) {
            break;
        }
        commands += request;
        pending.push_back(i);
    }
    if (commands.empty()) {
        return S_OK;
    }
    return channel.Send(commands);
}

/// Checks a pipelined overview against the actual range returned by GROUP.
HRESULT MailClient::CheckGroup(const NewsGroup& group) {
    HRESULT result = Command({});
    if (FAILED(result) && result != LoginRequired) {
        return result;
    }
    NewsRange range;
    bool available = code == 211 && ArticleRange(response, {}, range) == S_OK;
    result = Command({});
    if (FAILED(result) && result != LoginRequired) {
        return result;
    }
    bool found = false;
    if (code == 224) {
        result = ReadOverview(group.name, range);
        if (FAILED(result)) {
            return result;
        }
        found = result == S_OK;
    }
    if (available
        && !found
        && (code == 500 || code == 501 || range.low < group.low || range.last > group.high)) {
        return S_FALSE;
    }
    group.SetAvailable(available && found);
    return S_OK;
}

/// Rechecks changed article ranges and servers that require XOVER or HEAD after draining the batch.
HRESULT MailClient::VerifyGroup(const NewsGroup& group) {
    HRESULT result = Command("GROUP " + group.name);
    if (FAILED(result)) {
        return result;
    }
    NewsRange range;
    bool available = code == 211 && ArticleRange(response, {}, range) == S_OK;
    if (available) {
        result = ReadArticles(group.name, range);
        if (FAILED(result)) {
            return result;
        }
    }
    group.SetAvailable(available && result == S_OK);
    return S_OK;
}

/// Uses text rows for pagination and real link indices for full-list search.
HRESULT MailClient::GroupPage(GopherClient& transfer, const NativeAddress& target, MailClient* mail) {
    const std::vector<NewsGroup>& groups = *transfer.newsGroups;
    std::string_view query = target.query;
    unsigned int number = 1;
    if (!query.empty()
        && (!query.starts_with("page=")
            || !ParseNumber(query.substr(5), number)
            || !number
            || number > 1 && (groups.empty() || number - 1 > groups.back().row / PageSize))) {
        return E_INVALIDARG;
    }
    size_t row = (number - 1) * PageSize;
    size_t limit = row + PageSize;
    size_t first = std::ranges::lower_bound(groups, row, {}, &NewsGroup::row) - groups.begin();
    size_t end = std::ranges::lower_bound(groups, limit, {}, &NewsGroup::row) - groups.begin();
    std::string base = MailBase(target);
    transfer.listingStart = "<style>#gopher-menu{white-space:pre}</style><body><pre id=gopher-menu "
        "data-first=" + std::to_string(first) + ">";
    std::string page = transfer.PageHeader(target) + transfer.menuStyle + transfer.listingStart;
    std::deque<size_t> pending;
    size_t sent = first;
    size_t current = row;
    for (size_t i = first; i < end; ++i) {
        const NewsGroup& group = groups[i];
        if (i >= sent && std::atomic_ref(group.status).load() == NewsStatus::Unchecked) {
            if (!mail) {
                return E_PENDING;
            }
            HRESULT result = mail->SendGroupChecks(i, end, pending);
            if (FAILED(result)) {
                return result;
            }
            sent = pending.empty() ? end : pending.back() + 1;
        }
        if (!pending.empty() && pending.front() == i) {
            HRESULT result = mail->CheckGroup(group);
            pending.pop_front();
            if (FAILED(result)) {
                return result;
            }
            if (result == S_FALSE) {
                while (!pending.empty()) {
                    result = mail->CheckGroup(groups[pending.front()]);
                    pending.pop_front();
                    if (FAILED(result)) {
                        return result;
                    }
                }
            }
        }
        if (std::atomic_ref(group.status).load() == NewsStatus::Unchecked) {
            HRESULT result = mail->VerifyGroup(group);
            if (FAILED(result)) {
                return result;
            }
        }
        size_t start = page.size();
        AppendNewsGroup(page, base, group, current, limit);
        current = group.row + 1;
        HRESULT result = transfer.PublishRows(target, std::string_view(page).substr(start));
        if (FAILED(result)) {
            return result;
        }
    }
    if (end < groups.size()) {
        AppendNewsGroup(page, base, groups[end], current, limit);
    }
    if (number > 1) {
        std::string address = number == 2 ? base : "?page=" + std::to_string(number - 1);
        page += "\n<a href=\"" + Escape(address) + "\">← … " + std::to_string(row) + "</a>";
    }
    if (end < groups.size()) {
        page += number > 1 ? "  " : "\n";
        page += "<a href=\"?page=" + std::to_string(number + 1) + "\">";
        page += std::to_string(limit + 1) + " … →</a>";
    }
    return transfer.FinishRows(target, page, true);
}

/// Reads the server's active list once and orders it before selecting a page.
HRESULT MailClient::Groups() {
    if (transfer.newsGroups) {
        return GroupPage(transfer, target, this);
    }
    HRESULT result = Command("LIST ACTIVE");
    if (FAILED(result)) {
        return result;
    }
    if (code != 215) {
        return E_ACCESSDENIED;
    }
    std::shared_ptr<std::vector<NewsGroup>> groups = std::make_shared<std::vector<NewsGroup>>();
    std::string line;
    size_t remaining = MaximumList;
    size_t rows = 0;
    while (!transfer.canceled) {
        result = channel.ReadLine(line);
        if (FAILED(result)) {
            return result;
        }
        if (line == ".") {
            std::ranges::sort(*groups, NewsGroup::Less, &NewsGroup::name);
            groups->erase(std::ranges::unique(*groups, {}, &NewsGroup::name).begin(), groups->end());
            IndexNewsGroups(*groups);
            transfer.FinishSource();
            transfer.newsGroups = std::move(groups);
            return GroupPage(transfer, target, this);
        }
        if (line.size() + 2 > remaining || ++rows > MaximumListingEntries) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        remaining -= line.size() + 2;
        std::istringstream fields(line);
        NewsGroup group;
        fields >> group.name;
        if (!GroupName(group.name)
                || group.name.ends_with('.')
                || group.name.find("..") != std::string::npos) {
            continue;
        }
        unsigned int high = 0;
        unsigned int low = 0;
        if (fields >> high >> low && high && high >= low) {
            group.low = ArticleLow(std::max(low, 1U), high);
            group.high = high;
            group.status = NewsStatus::Unchecked;
        }
        groups->push_back(std::move(group));
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Links each reply to its closest available ancestor, even when articles arrive out of order.
static void LinkArticles(std::map<unsigned int, NewsArticle>& articles) {
    std::map<std::string_view, NewsArticle*> ids;
    for (std::pair<const unsigned int, NewsArticle>& entry : articles) {
        NewsArticle& article = entry.second;
        if (!article.id.empty()) {
            ids.emplace(article.id, &article);
        }
    }
    for (std::pair<const unsigned int, NewsArticle>& entry : articles) {
        NewsArticle& article = entry.second;
        std::string_view references(article.references);
        while (!references.empty()) {
            size_t end = references.rfind('>');
            if (end == references.npos) {
                break;
            }
            size_t start = references.rfind('<', end);
            if (start == references.npos) {
                break;
            }
            std::string_view id = references.substr(start, end - start + 1);
            references = references.substr(0, start);
            std::map<std::string_view, NewsArticle*>::const_iterator found = ids.find(id);
            if (found == ids.end()) {
                continue;
            }
            NewsArticle* ancestor = found->second;
            while (ancestor && ancestor != &article) {
                ancestor = ancestor->parent;
            }
            if (!ancestor) {
                article.parent = found->second;
                article.parent->replies.push_back(&article);
                break;
            }
        }
    }
}

/// Unquotes a display name when present and decodes encoded words in the From field.
static std::string NewsAuthor(std::string_view from) {
    while (from.starts_with(' ') || from.starts_with('\t')) {
        from.remove_prefix(1);
    }
    std::string_view address = from;
    std::string name;
    if (from.starts_with('"') && ImapString(address, {}, name)) {
        size_t start = address.find_first_not_of(" \t");
        if (start == address.npos || address[start] == '<') {
            name += address;
            from = name;
        }
    }
    return MimeMessage::DecodeWords(from);
}

/// Shortens a long subject with an ellipsis without splitting a UTF-16 surrogate pair.
static void ShortenNewsSubject(std::string& subject) {
    if (subject.size() <= NewsSubjectLimit) {
        return;
    }
    std::wstring title = DecodeText(subject);
    size_t length = 0;
    size_t ellipsisPosition = 0;
    for (size_t count = 0; count < NewsSubjectLimit && length < title.size(); ++count) {
        ellipsisPosition = length;
        if (IS_HIGH_SURROGATE(title[length])
                && length + 1 < title.size()
                && IS_LOW_SURROGATE(title[length + 1])) {
            ++length;
        }
        ++length;
    }
    if (length < title.size()) {
        title.resize(ellipsisPosition);
        while (!title.empty() && (title.back() == L'.' || IsUnicodeWhitespace(title.back()))) {
            title.pop_back();
        }
        title += L'\u2026';
        subject = Utf8(title);
    }
}

/// Estimates the column width of news text, accounting for combining marks and wide characters.
static size_t NewsWidth(std::string_view text) {
    size_t width = 0;
    for (wchar_t ch : DecodeText(text)) {
        WORD type = 0;
        if (ch >= 0x80) {
            GetStringTypeW(CT_CTYPE3, &ch, 1, &type);
        }
        if (type & C3_ALPHA || !(type & C3_NONSPACING)) {
            width += type & (C3_FULLWIDTH | C3_IDEOGRAPH) ? 2 : 1;
        }
    }
    return width;
}

/// Pads single-digit days so dates align with or without a leading weekday.
static void PadNewsDay(std::string& date) {
    std::string_view fields = date;
    std::string_view day = NextField(fields, ' ');
    if (day.ends_with(',')) {
        day = NextField(fields, ' ');
    }
    if (day.size() == 1 && day.front() >= '1' && day.front() <= '9') {
        date.insert(day.data() - date.data(), 1, ' ');
    }
}

/// Measures the space before the first four-digit year to align article dates.
static size_t NewsYearOffset(std::string_view date) {
    std::string_view fields = date;
    while (!fields.empty()) {
        size_t start = date.size() - fields.size();
        std::string_view field = NextField(fields, ' ');
        unsigned int year = 0;
        if (field.size() == 4 && ParseNumber(field, year)) {
            return NewsWidth(date.substr(0, start));
        }
    }
    return std::string::npos;
}

/// Tracks the widest columns and retains the article in display order.
static void AddNewsRow(NewsListing& listing, const NewsArticle& article) {
    listing.subjectWidth = std::max(listing.subjectWidth, article.indent + article.subjectWidth);
    listing.authorWidth = std::max(listing.authorWidth, article.authorWidth);
    if (article.yearOffset != std::string::npos) {
        listing.yearOffset = std::max(listing.yearOffset, article.yearOffset);
    }
    listing.rows.push_back(&article);
}

/// Appends aligned article links starting at the requested row and enforces the listing size limit.
static HRESULT AppendNewsRows(std::string& page, const NewsListing& listing, size_t first) {
    for (size_t index = first; index < listing.rows.size(); ++index) {
        const NewsArticle& article = *listing.rows[index];
        page.append(article.indent, ' ');
        page += article.link;
        page += article.subject;
        page.append(listing.subjectWidth - article.indent - article.subjectWidth, ' ');
        page += "  ·  ";
        page += article.author;
        page.append(listing.authorWidth - article.authorWidth, ' ');
        page += "  ·  ";
        if (article.yearOffset != std::string::npos) {
            page.append(listing.yearOffset - article.yearOffset, ' ');
        }
        page += article.date;
        page += "</a>\n";
        if (page.size() > MaximumList) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    return S_OK;
}

/// Prepares an article for display and replaces earlier rows if the new entry widens a column.
HRESULT MailClient::PublishArticle(NewsListing& listing, NewsArticle& article, const std::string& path) {
    if (article.subject.empty()) {
        article.subject = "—";
    }
    for (std::string* field : { &article.subject, &article.author, &article.date }) {
        for (char& ch : *field) {
            if (ch == '\t' || ch == '\r' || ch == '\n') {
                ch = ' ';
            }
        }
    }
    article.link = MessageLink(base + path, DocumentIconIndex);
    ShortenNewsSubject(article.subject);
    article.subjectWidth = NewsWidth(article.subject);
    article.authorWidth = NewsWidth(article.author);
    PadNewsDay(article.date);
    article.yearOffset = NewsYearOffset(article.date);
    article.subject = Escape(article.subject);
    article.author = Escape(article.author);
    article.date = Escape(article.date);
    if (transfer.documentKey.empty()) {
        return S_OK;
    }
    bool wider = article.subjectWidth > listing.subjectWidth
        || article.authorWidth > listing.authorWidth
        || article.yearOffset != std::string::npos && article.yearOffset > listing.yearOffset;
    bool replace = wider && !listing.rows.empty();
    AddNewsRow(listing, article);
    std::string rows;
    HRESULT result = AppendNewsRows(rows, listing, replace ? 0 : listing.rows.size() - 1);
    if (FAILED(result)) {
        return result;
    }
    return transfer.PublishRows(target, rows, replace);
}

/// Adds an article and its replies in depth-first order with one extra indent per level.
static void AddThread(NewsListing& listing, NewsArticle& article, size_t indent) {
    article.indent = indent;
    AddNewsRow(listing, article);
    for (NewsArticle* reply : article.replies) {
        AddThread(listing, *reply, indent + NewsIndent);
    }
}

/// Checks the same article numbers for a folder icon and for the opened group.
HRESULT MailClient::ReadOverview(const std::string& group, const NewsRange& range,
        std::map<unsigned int, NewsArticle>* articles) {
    NewsListing preview;
    bool found = false;
    size_t remaining = MaximumList;
    std::string line;
    while (true) {
        HRESULT result = channel.ReadLine(line, 1024 * 1024);
        if (FAILED(result)) {
            return result;
        }
        if (line == ".") {
            break;
        }
        if (line.size() + 2 > remaining) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
        remaining -= line.size() + 2;
        std::string_view row(line);
        unsigned int index = 0;
        if (!ParseNumber(NextField(row, '\t'), index) || index < range.low || index > range.last) {
            continue;
        }
        found = true;
        if (!articles) {
            continue;
        }
        if (articles->contains(index)) {
            return InvalidReply;
        }
        NewsArticle& article = (*articles)[index];
        article.subject = MimeMessage::DecodeWords(NextField(row, '\t'));
        article.author = NewsAuthor(NextField(row, '\t'));
        article.date = NextField(row, '\t');
        article.id = NextField(row, '\t');
        article.references = NextField(row, '\t');
        std::string path = group + "/" + std::to_string(index);
        result = PublishArticle(preview, article, path);
        if (FAILED(result)) {
            return result;
        }
    }
    if (found) {
        return S_OK;
    }
    return S_FALSE;
}

/// Uses the legacy overview or individual headers when OVER is unavailable.
HRESULT MailClient::ReadArticles(const std::string& group, const NewsRange& range,
        std::map<unsigned int, NewsArticle>* articles) {
    std::string selection = std::to_string(range.low) + "-" + std::to_string(range.last);
    HRESULT result = Command("OVER " + selection);
    if (SUCCEEDED(result) && code == 500) {
        result = Command("XOVER " + selection);
    }
    if (FAILED(result)) {
        return result;
    }
    if (code == 224) {
        return ReadOverview(group, range, articles);
    }
    if (code == 423 || code == 420) {
        return S_FALSE;
    }
    if (code != 500 && code != 501) {
        return InvalidReply;
    }
    NewsListing preview;
    for (unsigned int index = range.last; index >= range.low; --index) {
        result = Command("HEAD " + std::to_string(index));
        if (FAILED(result)) {
            return result;
        }
        if (code == 221) {
            std::string headers;
            result = Block(headers, MaximumHeaders);
            if (FAILED(result)) {
                return result;
            }
            if (!articles) {
                return S_OK;
            }
            NewsArticle& article = (*articles)[index];
            article.subject = MimeMessage::DecodeWords(MimeMessage::Field(headers, "Subject"));
            article.author = NewsAuthor(MimeMessage::Field(headers, "From"));
            article.date = MimeMessage::Field(headers, "Date");
            article.id = MimeMessage::Field(headers, "Message-ID");
            article.references = MimeMessage::Field(headers, "References");
            if (article.references.empty()) {
                article.references = MimeMessage::Field(headers, "In-Reply-To");
            }
            std::string path = group + "/" + std::to_string(index);
            result = PublishArticle(preview, article, path);
            if (FAILED(result)) {
                return result;
            }
        }
    }
    if (articles && !articles->empty()) {
        return S_OK;
    }
    return S_FALSE;
}

/// Starts the header table shared by newsgroup listings and individual articles.
static void StartNewsHeader(std::string& page) {
    page += "<style>#news-header{border-collapse:collapse;max-width:100%}#news-header th,#news-header td{"
        "padding:0;vertical-align:baseline}#news-header th{text-align:start;white-space:nowrap;padding-"
        "inline-end:2ch}#news-header td{overflow-wrap:anywhere}</style><table id=news-header>";
}

/// Appends a labeled header row with an escaped field value.
static void AppendNewsField(std::string& page, std::string_view name, std::string_view value) {
    page += "<tr><th scope=row>";
    page += name;
    page += ":</th><td>" + Escape(value) + "</td></tr>";
}

/// Shows the group's own description and server estimates above the first and all subsequent pages.
HRESULT MailClient::GroupHeader(const std::string& group, const NewsRange& range) {
    std::string& header = transfer.listingStart;
    header = "<body>";
    StartNewsHeader(header);
    AppendNewsField(header, "Newsgroup", group);
    HRESULT result = Command("LIST NEWSGROUPS " + group);
    if (FAILED(result) && result != LoginRequired) {
        return result;
    }
    if (code == 215) {
        std::string descriptions;
        result = Block(descriptions, MaximumList);
        if (FAILED(result)) {
            return result;
        }
        std::string_view data(descriptions);
        std::string_view line;
        while (NextLine(data, line)) {
            size_t end = line.find_first_of(" \t");
            if (line.substr(0, end) != group) {
                continue;
            }
            size_t start = line.find_first_not_of(" \t", end);
            if (start != line.npos && line.substr(start) != "?") {
                AppendNewsField(header, "Description", MimeMessage::DecodeWords(line.substr(start)));
            }
            break;
        }
    }
    AppendNewsField(header, "Articles (server)", std::to_string(range.count));
    if (range.count && range.first <= range.high) {
        std::string numbers = std::to_string(range.first) + "—" + std::to_string(range.high);
        AppendNewsField(header, "Article numbers", numbers);
    }
    header += "</table><hr><pre id=gopher-menu>";
    return S_OK;
}

/// Reads a range of article summaries for the selected newsgroup.
HRESULT MailClient::Articles(const std::string& group) {
    NewsRange range;
    HRESULT result = ArticleRange(response, target.query, range);
    if (FAILED(result)) {
        return result;
    }
    bool empty = result == S_FALSE;
    result = GroupHeader(group, range);
    if (FAILED(result)) {
        return result;
    }
    std::string page = transfer.PageHeader(target) + transfer.menuStyle + transfer.listingStart;
    std::map<unsigned int, NewsArticle> articles;
    if (!empty) {
        result = ReadArticles(group, range, &articles);
        if (FAILED(result)) {
            return result;
        }
    }
    if (target.query.empty()) {
        transfer.newsStatus = articles.empty() ? NewsStatus::NoArticles : NewsStatus::Full;
    }
    LinkArticles(articles);
    NewsListing listing;
    for (std::map<unsigned int, NewsArticle>::reverse_iterator item = articles.rbegin();
            item != articles.rend();
            ++item) {
        if (!item->second.parent) {
            AddThread(listing, item->second, 0);
        }
    }
    result = AppendNewsRows(page, listing, 0);
    if (FAILED(result)) {
        return result;
    }
    return FinishList(page, range.low, range.first);
}

/// Routes a news address to the group list, an article list or a specific article.
HRESULT MailClient::News(HANDLE file) {
    if (target.selector.empty()) {
        if (file) {
            return E_INVALIDARG;
        }
        return Groups();
    }
    std::string_view path(target.selector);
    std::string group(NextField(path, '/'));
    if (!GroupName(group)) {
        return E_INVALIDARG;
    }
    HRESULT result = Command("GROUP " + group);
    if (FAILED(result)) {
        return result;
    }
    if (code != 211) {
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    if (path.empty() && !file) {
        return Articles(group);
    }
    unsigned int index = 0;
    if (!ParseNumber(path, index) || !index) {
        return E_INVALIDARG;
    }
    result = Command("ARTICLE " + std::to_string(index));
    if (FAILED(result)) {
        return result;
    }
    if (code != 220) {
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    return ShowMessage(file);
}

/// Parses a retrieved message and serves its readable contents or the requested attachment.
HRESULT MailClient::ShowMessage(HANDLE file) {
    std::string raw;
    HRESULT result = Block(raw, MaximumMessage);
    if (FAILED(result)) {
        return result;
    }
    return RenderMessage(file, raw);
}

/// Decodes the selected article headers and omits fields missing from the message.
static void AppendNewsHeader(std::string& page, std::string_view raw) {
    StartNewsHeader(page);
    for (std::string_view name : { "From", "Organization", "Date", "Newsgroups", "Followup-To", "Subject" }) {
        std::string value = MimeMessage::Field(raw, name);
        if (value.empty()) {
            continue;
        }
        if (name == "From") {
            value = NewsAuthor(value);
        } else {
            value = MimeMessage::DecodeWords(value);
        }
        AppendNewsField(page, name, value);
    }
    page += "</table>";
}

/// Uses the same MIME renderer and attachment handling for all mail protocols and news.
HRESULT MailClient::RenderMessage(HANDLE file, const std::string& raw) {
    if (file && target.query.empty()) {
        transfer.readerType = "message/rfc822";
        return transfer.WriteData(file, raw.data(), static_cast<DWORD>(raw.size()));
    }
    MimeMessage message;
    if (!message.Read(raw)) {
        return InvalidReply;
    }
    const std::vector<MessageAttachment>& parts = message.Attachments();
    if (!target.query.empty()) {
        std::string_view query(target.query);
        std::string_view field = NextField(query, '=');
        unsigned int index = 0;
        if (field != "image" && field != "part"
                || !ParseNumber(NextField(query, '&'), index)
                || !index
                || index > parts.size()) {
            return E_INVALIDARG;
        }
        const MessageAttachment& item = parts[index - 1];
        std::string name;
        if (!query.starts_with("name=") || !DecodeSelector(query.substr(5), name) || name != item.name) {
            return E_INVALIDARG;
        }
        if (!file) {
            transfer.sourceBytes.clear();
            transfer.sourceOverflow = false;
            transfer.AppendSource(item.bytes);
        }
        transfer.readerType = item.mediaType;
        HRESULT result = transfer.WriteData(file, item.bytes.data(), static_cast<DWORD>(item.bytes.size()));
        if (file || result != S_OK) {
            return result;
        }
        return transfer.DescribeFtpFile("");
    }
    transfer.sourceBytes.clear();
    transfer.sourceOverflow = false;
    transfer.AppendSource(raw);
    bool icons = IsMailbox(target.protocol) && !parts.empty();
    std::string page = transfer.PageHeader(target);
    if (icons) {
        page += transfer.menuStyle + "<style>#gopher-menu a:not([hidden]){display:block}</style>";
    }
    if (target.protocol == NativeProtocol::Nntp) {
        AppendNewsHeader(page, raw);
    } else {
        page += "<pre><strong>" + Escape(MimeMessage::Summary(raw)) + "</strong></pre>";
    }
    page += "<hr>";
    transfer.convertHtml = message.IsHtml();
    if (transfer.convertHtml) {
        page += "<template id=reader-body>" + Escape(message.Text()) + "</template>";
    } else {
        page += "<pre>" + Escape(message.Text()) + "</pre>";
    }
    if (icons) {
        page += "<pre id=gopher-menu>";
    }
    unsigned int index = 0;
    for (const MessageAttachment& item : parts) {
        bool image = ImageMime(item.bytes) != nullptr;
        std::string link = image ? "?image=" : "?part=";
        link += std::to_string(++index) + "&name=" + EncodeSelector(item.name);
        if (icons) {
            int icon = GopherClient::MenuIcon('9', item.name);
            page += "<a class=i" + std::to_string(icon);
        } else {
            page += " <a";
        }
        page += " href=\"" + Escape(link) + "\"";
        if (image && !item.contentId.empty()) {
            page += " data-content-id=\"" + Escape(item.contentId) + "\"";
        }
        page += ">[" + Escape(item.name) + "]</a>";
        if (page.size() > 2 * MaximumPageSize) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    if (icons) {
        page += "</pre>";
    }
    transfer.body = std::move(page);
    transfer.ftpFile = true;
    return S_OK;
}

/// Opens the server session and dispatches a read-only mail or news request.
HRESULT MailClient::Fetch(HANDLE file) {
    bool imap = IsImap(target.protocol);
    HRESULT result = imap ? ImapLogin() : Login();
    if (FAILED(result)) {
        return result;
    }
    if (!file) {
        channel.CaptureSource(transfer);
    }
    transfer.mime = L"text/html; charset=utf-8";
    transfer.ReportProgress(TXT_DOWNLOADING_PAGE);
    if (imap) {
        result = Imap(file);
    } else if (pop) {
        result = Pop(file);
    } else {
        result = News(file);
    }
    if (SUCCEEDED(result) && !transfer.canceled) {
        channel.Send(imap ? "Z LOGOUT\r\n" : "QUIT\r\n");
    }
    return result;
}
