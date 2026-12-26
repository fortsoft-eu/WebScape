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

#include "MimeMessage.h"
#include "NativeAddress.h"
#include <windows.h>
#include <wincrypt.h>
#include <mlang.h>
#include <wrl.h>
#include "DownloadFormat.h"
#include <algorithm>
#include <charconv>
#include <cctype>

using namespace NativeText;

/// Trims whitespace and line endings from a message field.
static std::string_view TrimField(std::string_view value) {
    size_t start = value.find_first_not_of(" \t\r\n");
    if (start == value.npos) {
        return {};
    }
    return value.substr(start, value.find_last_not_of(" \t\r\n") - start + 1);
}

/// Compares MIME tokens without regard to case.
static bool Equals(std::string_view text, std::string_view expected) {
    return text.size() == expected.size() && !_strnicmp(text.data(), expected.data(), text.size());
}

/// Reads a named header and joins its folded continuation lines.
std::string MimeMessage::Field(std::string_view headers, std::string_view name) {
    std::string result;
    bool found = false;
    while (!headers.empty()) {
        size_t end = headers.find('\n');
        std::string_view line = headers.substr(0, end);
        headers.remove_prefix(end == headers.npos ? headers.size() : end + 1);
        if (line.empty() || line == "\r") {
            break;
        }
        if (line.front() == ' ' || line.front() == '\t') {
            if (found) {
                result += ' ';
                result += TrimField(line);
            }
            continue;
        }
        if (found) {
            break;
        }
        if (line.size() > name.size()
                && line[name.size()] == ':'
                && Equals(line.substr(0, name.size()), name)) {
            found = true;
            result = TrimField(line.substr(name.size() + 1));
        }
    }
    return result;
}

/// Converts message bytes from the declared character set to UTF-8.
static std::string ConvertText(std::string_view bytes, std::string_view charset) {
    if (bytes.empty()) {
        return {};
    }
    if (charset.empty() || Equals(charset, "utf-8") || Equals(charset, "us-ascii")) {
        return Utf8(DecodeText(bytes));
    }
    Microsoft::WRL::ComPtr<IMultiLanguage2> languages;
    HRESULT result = CoCreateInstance(CLSID_CMultiLanguage, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&languages));
    MIMECSETINFO info = {};
    if (SUCCEEDED(result)) {
        std::wstring name = DecodeText(charset);
        BSTR label = SysAllocString(name.c_str());
        if (label) {
            result = languages->GetCharsetInfo(label, &info);
            SysFreeString(label);
        }
    }
    if (FAILED(result) || !info.uiInternetEncoding) {
        return Utf8(DecodeText(bytes));
    }
    int length = static_cast<int>(bytes.size());
    UINT page = info.uiInternetEncoding;
    int count = MultiByteToWideChar(page, 0, bytes.data(), length, nullptr, 0);
    if (!count) {
        return Utf8(DecodeText(bytes));
    }
    std::wstring text(count, L'\0');
    MultiByteToWideChar(page, 0, bytes.data(), length, text.data(), count);
    return Utf8(text);
}

/// Decodes a MIME part according to its transfer encoding.
static std::string DecodeBytes(std::string_view input, std::string_view encoding, bool word) {
    if (input.empty()) {
        return {};
    }
    if (Equals(encoding, "base64") || word && Equals(encoding, "B")) {
        DWORD size = static_cast<DWORD>(input.size());
        std::string bytes(size, '\0');
        BYTE* output = reinterpret_cast<BYTE*>(bytes.data());
        BOOL ok = CryptStringToBinaryA(input.data(), size, CRYPT_STRING_BASE64, output, &size, nullptr,
            nullptr);
        if (!ok) {
            return {};
        }
        bytes.resize(size);
        return bytes;
    }
    if (!Equals(encoding, "quoted-printable") && !(word && Equals(encoding, "Q"))) {
        return std::string(input);
    }
    std::string bytes;
    while (!input.empty()) {
        char ch = input.front();
        input.remove_prefix(1);
        if (ch == '=' && input.starts_with("\r\n")) {
            input.remove_prefix(2);
            continue;
        }
        if (ch == '=' && input.size() >= 2) {
            unsigned char byte = 0;
            const char* end = input.data() + 2;
            std::from_chars_result parsed = std::from_chars(input.data(), end, byte, 16);
            if (parsed.ec == std::errc() && parsed.ptr == end) {
                bytes += static_cast<char>(byte);
                input.remove_prefix(2);
                continue;
            }
        }
        bytes += word && ch == '_' ? ' ' : ch;
    }
    return bytes;
}

/// Decodes encoded header words and handles whitespace between adjacent words.
std::string MimeMessage::DecodeWords(std::string_view text) {
    std::string decoded;
    bool previous = false;
    while (!text.empty()) {
        size_t pos = text.find("=?");
        if (pos == text.npos) {
            decoded += Utf8(DecodeText(text));
            break;
        }
        std::string_view prefix = text.substr(0, pos);
        text.remove_prefix(pos + 2);
        size_t charset = text.find('?');
        if (charset == text.npos || charset + 3 > text.size() || text[charset + 2] != '?') {
            decoded += std::string(prefix) + "=?";
            previous = false;
            continue;
        }
        size_t end = text.find("?=", charset + 3);
        if (end == text.npos) {
            decoded += std::string(prefix) + "=?" + std::string(text);
            break;
        }
        if (!previous || !TrimField(prefix).empty()) {
            decoded += Utf8(DecodeText(prefix));
        }
        std::string_view data = text.substr(charset + 3, end - charset - 3);
        std::string bytes = DecodeBytes(data, text.substr(charset + 1, 1), true);
        decoded += ConvertText(bytes, text.substr(0, charset));
        text.remove_prefix(end + 2);
        previous = true;
    }
    return decoded;
}

/// Reads a MIME parameter, including quoted and character-set-qualified values.
static std::string Parameter(std::string_view field, std::string_view key) {
    size_t start = field.find(';');
    while (start != field.npos) {
        field = TrimField(field.substr(start + 1));
        size_t equals = field.find('=');
        if (equals == field.npos) {
            break;
        }
        std::string_view name = TrimField(field.substr(0, equals));
        field = TrimField(field.substr(equals + 1));
        std::string_view value;
        if (field.starts_with('"')) {
            field.remove_prefix(1);
            size_t end = field.find('"');
            if (end == field.npos) {
                break;
            }
            value = field.substr(0, end);
            field.remove_prefix(end + 1);
        } else {
            value = TrimField(field.substr(0, field.find(';')));
        }
        if (Equals(name, key)) {
            return std::string(value);
        }
        if (name.ends_with('*') && Equals(name.substr(0, name.size() - 1), key)) {
            size_t quote = value.find("''");
            std::string bytes;
            if (quote != value.npos && DecodeSelector(value.substr(quote + 2), bytes)) {
                return ConvertText(bytes, value.substr(0, quote));
            }
        }
        start = field.find(';');
    }
    return {};
}

/// Decodes UTF-16 parts by their byte order mark and otherwise uses the declared character set.
std::string MimeMessage::DecodeTextPart(std::string_view bytes, std::string_view type) {
    if (HasUtf16Bom(bytes)) {
        size_t lowOffset = bytes.front() == '\xFE' ? 1 : 0;
        size_t highOffset = 1 - lowOffset;
        std::wstring text;
        text.reserve(bytes.size() / 2);
        for (size_t position = 2; position + 1 < bytes.size(); position += 2) {
            unsigned char low = bytes[position + lowOffset];
            unsigned char high = bytes[position + highOffset];
            text += static_cast<wchar_t>(high << 8 | low);
        }
        return Utf8(text);
    }
    return ConvertText(bytes, Parameter(type, "charset"));
}

/// Builds a listing label from the decoded subject, sender and date.
std::string MimeMessage::Summary(std::string_view headers) {
    std::string subject = DecodeWords(Field(headers, "Subject"));
    std::string author = DecodeWords(Field(headers, "From"));
    std::string date = Field(headers, "Date");
    if (subject.empty()) {
        subject = "—";
    }
    return subject + "  ·  " + author + "  ·  " + date;
}

/// Splits a multipart body at its boundary and processes the enclosed parts.
void MimeMessage::Multipart(std::string_view body, const std::string& boundary, size_t depth) {
    if (boundary.empty() || boundary.size() > 200 || boundary.find_first_of("\r\n") != boundary.npos) {
        invalid = true;
        return;
    }
    std::string separator = "--" + boundary;
    size_t start = body.npos;
    size_t offset = 0;
    while (!invalid && offset < body.size()) {
        size_t end = body.find('\n', offset);
        std::string_view line = TrimField(body.substr(offset, end - offset));
        size_t next = end == body.npos ? body.size() : end + 1;
        if (line.starts_with(separator)) {
            std::string_view suffix = line.substr(separator.size());
            if (suffix.empty() || suffix == "--") {
                if (start != body.npos && offset > start) {
                    std::string_view child = body.substr(start, offset - start);
                    if (child.ends_with("\r\n")) {
                        child.remove_suffix(2);
                    }
                    ReadPart(child, depth + 1);
                }
                if (!suffix.empty()) {
                    invalid = invalid || start == body.npos;
                    return;
                }
                start = next;
            }
        }
        offset = next;
    }
    invalid = true;
}

/// Classifies a message part while enforcing nesting and part count limits.
void MimeMessage::ReadPart(std::string_view part, size_t depth) {
    if (depth > 16 || ++parts > 1000) {
        invalid = true;
        return;
    }
    size_t split = part.find("\r\n\r\n");
    bool headerless = part.starts_with("\r\n");
    if (headerless) {
        split = 0;
    }
    if (split == part.npos || split > 256 * 1024 || part.substr(0, split).find('\0') != part.npos) {
        invalid = true;
        return;
    }
    std::string_view headers = part.substr(0, split);
    std::string_view body = part.substr(headerless ? 2 : split + 4);
    std::string type = Field(headers, "Content-Type");
    std::string_view format(type);
    format = TrimField(format.substr(0, format.find(';')));
    if (Equals(format.substr(0, 10), "multipart/")) {
        Multipart(body, Parameter(type, "boundary"), depth);
        return;
    }
    std::string disposition = Field(headers, "Content-Disposition");
    std::string name = Parameter(disposition, "filename");
    if (name.empty()) {
        name = Parameter(type, "name");
    }
    std::string encoding = Field(headers, "Content-Transfer-Encoding");
    std::string bytes = DecodeBytes(body, encoding, false);
    if (Equals(encoding, "base64") && bytes.empty() && !TrimField(body).empty()) {
        invalid = true;
        return;
    }
    bool text = format.empty() || Equals(format, "text/plain");
    bool markup = Equals(format, "text/html");
    std::string_view kind(disposition);
    if (!name.empty() || Equals(kind.substr(0, kind.find(';')), "attachment") || !text && !markup) {
        name = DecodeWords(name);
        name.erase(0, name.find_last_of("/\\") + 1);
        if (name.empty() || name == "." || name == "..") {
            name = "part-" + std::to_string(parts);
            const BYTE* data = reinterpret_cast<const BYTE*>(bytes.data());
            std::span<const BYTE> content(data, bytes.size());
            std::wstring mediaType = DecodeText(format);
            name += Utf8(DownloadExtension(mediaType, content));
        }
        std::string id = Field(headers, "Content-ID");
        if (id.starts_with('<') && id.ends_with('>')) {
            id = id.substr(1, id.size() - 2);
        }
        if (id.empty()) {
            id = Field(headers, "Content-Location");
        }
        if (name.size() > 4096
                || name.find('\0') != name.npos
                || id.size() > MaximumAddressLength
                || format.size() > 255) {
            invalid = true;
            return;
        }
        std::string mediaType(format);
        MessageAttachment item{ std::move(name), std::move(bytes), std::move(id), std::move(mediaType) };
        attachments.push_back(std::move(item));
    } else if (text) {
        hasPlain = true;
        plain += DecodeTextPart(bytes, type);
    } else if (plain.empty()) {
        html += DecodeTextPart(bytes, type);
    }
    if (plain.size() + html.size() > MaximumPageSize) {
        invalid = true;
    }
}

/// Extracts embedded image data from HTML for access as separate attachments.
void MimeMessage::ExtractImages() {
    std::string source;
    size_t cursor = 0;
    size_t start = 0;
    while ((start = html.find("data:image/", start)) != html.npos && attachments.size() < 1000) {
        size_t position = start;
        start += 11;
        if (!position || !strchr("\"'=", html[position - 1])) {
            continue;
        }
        size_t end = html.find_first_of("\"'<>", start);
        if (end == html.npos) {
            break;
        }
        std::string_view value(html.data() + start, end - start);
        size_t separator = value.find(";base64,");
        if (separator == value.npos || separator > 64) {
            continue;
        }
        std::string bytes = DecodeBytes(value.substr(separator + 8), "base64", false);
        const wchar_t* mime = ImageMime(bytes);
        if (!mime) {
            continue;
        }
        std::string id = "image-" + std::to_string(attachments.size() + 1);
        std::string name = id + Utf8(ImageExtension(mime));
        std::string mediaType = Utf8(mime);
        MessageAttachment item{ std::move(name), std::move(bytes), id, std::move(mediaType) };
        attachments.push_back(std::move(item));
        source.append(html, cursor, position - cursor);
        source += "cid:" + id;
        cursor = end;
        start = end;
    }
    if (cursor) {
        source.append(html, cursor);
        html.swap(source);
    }
}

/// Parses the message and collects embedded images when HTML is the only text representation.
bool MimeMessage::Read(std::string_view message) {
    if (message.size() > MaximumPageSize) {
        return false;
    }
    ReadPart(message, 0);
    if (!invalid && IsHtml()) {
        ExtractImages();
    }
    return !invalid;
}

/// Reports whether the message must be displayed using its HTML alternative.
bool MimeMessage::IsHtml() const {
    return !hasPlain && !html.empty();
}

/// Returns the plain text body when available, otherwise the HTML body.
const std::string& MimeMessage::Text() const {
    if (IsHtml()) {
        return html;
    }
    return plain;
}

/// Exposes the attachments collected while decoding the message.
const std::vector<MessageAttachment>& MimeMessage::Attachments() const {
    return attachments;
}
