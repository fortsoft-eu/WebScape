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

#include "CapsuleClient.h"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <vector>

using namespace NativeText;

static constexpr size_t MaximumMarkup = 64 * 1024 * 1024;

/// Attaches the Gemini, Nex, Spartan and Finger client to the current transfer.
CapsuleClient::CapsuleClient(GopherClient& transfer) : transfer(transfer) {}

/// Skips leading spaces and tabs before parsing a link or its label.
static std::string_view TrimLeft(std::string_view text) {
    size_t start = text.find_first_not_of(" \t");
    if (start == text.npos) {
        return {};
    }
    return text.substr(start);
}

/// Separates a link target from its optional label and emits an escaped hyperlink.
static std::string Link(std::string_view text) {
    text = TrimLeft(text);
    size_t end = text.find_first_of(" \t");
    std::string_view url = text.substr(0, end);
    std::string_view label;
    if (end != text.npos) {
        label = TrimLeft(text.substr(end));
    }
    if (label.empty()) {
        label = url;
    }
    if (!IsSafeLink(url, true)) {
        return Escape(label);
    }
    return "<a href=\"" + Escape(url) + "\">" + Escape(label) + "</a>";
}

/// Renders a line of capsule markup while tracking preformatted sections.
static std::string RenderLine(std::string_view line, bool nex, bool& literal) {
    if (!nex && line.starts_with("\x60\x60\x60")) {
        literal = !literal;
        return {};
    }
    if (literal) {
        return Escape(line);
    }
    if (line.starts_with("=> ") || !nex && line.starts_with("=>")) {
        return Link(line.substr(2));
    }
    if (!nex) {
        size_t level = line.find_first_not_of('#');
        if (level && level <= 3 && level < line.size() && line[level] == ' ') {
            std::string tag = "h" + std::to_string(level);
            return "<" + tag + ">" + Escape(line.substr(level + 1)) + "</" + tag + ">";
        }
        if (line.starts_with("* ")) {
            return "• " + Escape(line.substr(2));
        }
        if (line.starts_with("=:")) {
            return Escape(TrimLeft(line.substr(2)));
        }
    }
    return Escape(line);
}

/// Converts a Gemini, Spartan or Nex response into a document for the browser.
HRESULT CapsuleClient::Render(const NativeAddress& target, bool final) {
    std::string_view data(transfer.body);
    if (!final) {
        if (data.ends_with('\r')) {
            data.remove_suffix(1);
        }
        size_t end = data.find_last_of("\r\n");
        if (end == data.npos) {
            if (data.size() > MaximumLineSize) {
                return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
            }
            return S_OK;
        }
        data = data.substr(0, end + 1);
    }
    size_t consumed = data.size();
    bool nex = target.protocol == NativeProtocol::Nex;
    if (page.empty()) {
        if (data.starts_with("\xEF\xBB\xBF")) {
            data.remove_prefix(3);
        }
        page = transfer.PageHeader(target) + "<style>h1,h2,h3{display:inline;font:inherit}</style><pre>";
    }
    size_t start = page.size();
    while (!data.empty()) {
        if (transfer.canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        size_t end = data.find_first_of("\r\n");
        std::string_view line = data.substr(0, end);
        data.remove_prefix(line.size());
        if (!data.empty()) {
            data.remove_prefix(data.starts_with("\r\n") ? 2 : 1);
        }
        if (line.size() > MaximumLineSize || line.find('\0') != line.npos) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        bool before = literal;
        page += RenderLine(line, nex, literal);
        if (before == literal) {
            page += '\n';
        }
        if (page.size() > MaximumMarkup) {
            return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        }
    }
    if (!final) {
        transfer.body.erase(0, consumed);
        return transfer.PublishRows(target, std::string_view(page).substr(start));
    }
    transfer.mime = L"text/html; charset=utf-8";
    transfer.ftpFile = true;
    return transfer.FinishRows(target, page, true);
}

/// Reads the Gemini or Spartan response status and interprets its metadata.
HRESULT CapsuleClient::Header(const NativeAddress& target, FtpChannel& channel, HANDLE file, bool& markup) {
    bool gemini = target.protocol == NativeProtocol::Gemini;
    std::string line;
    HRESULT result = channel.ReadLine(line, 1028, file ? nullptr : &transfer.sourceHeaders);
    if (FAILED(result)) {
        return result;
    }
    size_t digits = gemini ? 2 : 1;
    unsigned int code = 0;
    if (line.size() < digits
            || line.find('\0') != line.npos
            || line.find('\r') != line.npos
            || line.size() > digits && line[digits] != ' ') {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    std::from_chars_result parsed = std::from_chars(line.data(), line.data() + digits, code);
    if (parsed.ec != std::errc() || parsed.ptr != line.data() + digits) {
        return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
    }
    std::string_view meta = TrimLeft(std::string_view(line).substr(digits));
    unsigned int category = gemini ? code / 10 : code;
    if (category != 2) {
        if (file || category < 1 || category > 6) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        transfer.capsuleStatus = gemini ? L"Gemini " : L"Spartan ";
        transfer.capsuleStatus += DecodeText(line);
        transfer.mime = L"text/html; charset=utf-8";
        transfer.body = transfer.PageHeader(target);
        if (category == 3) {
            transfer.body += Link(meta);
        } else {
            transfer.body += "<pre>" + Escape(line) + "</pre>";
            if (gemini && code == 10) {
                transfer.inputForm = true;
                transfer.body += "<form method=get><input name=gemini-input autofocus> <button type=submit>";
                transfer.body += Escape(Utf8(T(TXT_GOPHER_SUBMIT))) + "</button></form>";
            }
        }
        return S_FALSE;
    }
    std::string type(meta.substr(0, meta.find_first_of("; \t")));
    for (char& ch : type) {
        ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    }
    transfer.readerType = meta;
    markup = type.empty() || type == "text/gemini";
    return S_OK;
}

/// Receives the response into a file, a document stream or the markup buffer.
HRESULT CapsuleClient::ReadBody(const NativeAddress& target, FtpChannel& channel, HANDLE file, bool markup) {
    bool finger = target.protocol == NativeProtocol::Finger;
    if (finger) {
        transfer.readerType = "text/plain";
    }
    std::vector<char> buffer(65536);
    while (!transfer.canceled) {
        int count = 0;
        HRESULT result = channel.Receive(buffer.data(), static_cast<int>(buffer.size()), count);
        if (FAILED(result)) {
            return result;
        }
        if (!count) {
            if (file || transfer.ftpStream) {
                return S_OK;
            }
            if (finger && !transfer.streaming) {
                transfer.decodeText = true;
                transfer.ftpFile = true;
                return S_OK;
            }
            if (markup) {
                return Render(target, true);
            }
            return transfer.DescribeFtpFile(target.selector);
        }
        if (file || markup || finger && transfer.documentKey.empty()) {
            if (!file) {
                transfer.AppendSource(std::string_view(buffer.data(), count));
            }
            result = transfer.WriteData(file, buffer.data(), count);
            if (SUCCEEDED(result) && !file && !transfer.documentKey.empty()) {
                result = Render(target, false);
            }
        } else {
            result = transfer.WriteFtpData(target.selector, buffer.data(), count);
        }
        if (result != S_OK) {
            return result;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Sends the protocol-specific request and dispatches its response to the appropriate reader.
HRESULT CapsuleClient::Fetch(const NativeAddress& target, SOCKET connection, HANDLE file) {
    FtpChannel channel(connection, transfer.canceled);
    std::string request;
    if (target.protocol == NativeProtocol::Gemini) {
        HRESULT secured = channel.SecureGemini(target.host, transfer.serverKey);
        if (FAILED(secured)) {
            return secured;
        }
        request = "gemini://" + Utf8(Authority(target)) + "/" + target.path;
        if (target.query.starts_with("gemini-input=")) {
            std::string answer;
            if (!DecodeSelector(std::string_view(target.query).substr(13), answer, true)) {
                return E_INVALIDARG;
            }
            request += "?" + EncodeSelector(answer);
        } else if (!target.query.empty()) {
            request += "?" + target.query;
        }
        if (request.size() > 1024) {
            return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        }
    } else if (target.protocol == NativeProtocol::Spartan) {
        request = Utf8(target.host) + " /" + target.path + " 0";
    } else {
        request = target.selector;
    }
    if (request.find_first_of("\r\n") != request.npos || request.find('\0') != request.npos) {
        return E_INVALIDARG;
    }
    request += "\r\n";
    HRESULT result = channel.Send(request);
    if (FAILED(result)) {
        return result;
    }
    transfer.ReportProgress(TXT_SERVER_FOUND_WAITING_FOR_A_RESPONSE);
    bool markup = target.protocol == NativeProtocol::Nex
        && (target.selector.empty() || target.selector.ends_with('/'));
    if (target.protocol == NativeProtocol::Gemini || target.protocol == NativeProtocol::Spartan) {
        result = Header(target, channel, file, markup);
        if (result == S_FALSE && !transfer.body.empty()) {
            return S_OK;
        }
        if (result != S_OK) {
            return result;
        }
    }
    transfer.ReportProgress(TXT_DOWNLOADING_PAGE);
    return ReadBody(target, channel, file, markup);
}
