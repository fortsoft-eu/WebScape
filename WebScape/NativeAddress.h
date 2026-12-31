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

#include <string>
#include <string_view>

inline constexpr wchar_t GopherPrefix[] = L"gopher://";
inline constexpr wchar_t GophersPrefix[] = L"gophers://";
inline constexpr wchar_t FtpPrefix[] = L"ftp://";
inline constexpr wchar_t FtpsPrefix[] = L"ftps://";
inline constexpr wchar_t SftpPrefix[] = L"sftp://";
inline constexpr wchar_t ScpPrefix[] = L"scp://";
inline constexpr wchar_t TftpPrefix[] = L"tftp://";
inline constexpr wchar_t GeminiPrefix[] = L"gemini://";
inline constexpr wchar_t NexPrefix[] = L"nex://";
inline constexpr wchar_t SpartanPrefix[] = L"spartan://";
inline constexpr wchar_t FspPrefix[] = L"fsp://";
inline constexpr wchar_t WebDavPrefix[] = L"webdav://";
inline constexpr wchar_t WebDavsPrefix[] = L"webdavs://";
inline constexpr wchar_t DavPrefix[] = L"dav://";
inline constexpr wchar_t DavsPrefix[] = L"davs://";
inline constexpr wchar_t NntpPrefix[] = L"nntp://";
inline constexpr wchar_t Pop3Prefix[] = L"pop3://";
inline constexpr wchar_t Pop3sPrefix[] = L"pop3s://";
inline constexpr wchar_t ImapPrefix[] = L"imap://";
inline constexpr wchar_t ImapsPrefix[] = L"imaps://";
inline constexpr wchar_t FingerPrefix[] = L"finger://";
inline constexpr wchar_t FtpScheme[] = L"native-ftp://";

enum class NativeProtocol {
    Gopher,
    Gophers,
    Ftp,
    Ftps,
    Sftp,
    Scp,
    Tftp,
    Gemini,
    Nex,
    Spartan,
    Fsp,
    WebDav,
    WebDavs,
    Dav,
    Davs,
    Nntp,
    Pop3,
    Pop3s,
    Imap,
    Imaps,
    Finger
};

struct NativeService {
    NativeProtocol protocol;
    const wchar_t* prefix;
    const wchar_t* scheme;
    const wchar_t* source;
    unsigned short port;
};

inline constexpr unsigned short ImplicitFtpsPort = 990;

inline constexpr NativeService NativeServices[] = {
    { NativeProtocol::Gopher, GopherPrefix, L"gopher", L"gopher-source", 70 },
    { NativeProtocol::Gophers, GophersPrefix, L"gophers", L"gophers-source", 70 },
    { NativeProtocol::Ftp, FtpPrefix, L"native-ftp", L"ftp-source", 21 },
    { NativeProtocol::Ftps, FtpsPrefix, L"ftps", L"ftps-source", 21 },
    { NativeProtocol::Sftp, SftpPrefix, L"sftp", L"sftp-source", 22 },
    { NativeProtocol::Scp, ScpPrefix, L"scp", L"scp-source", 22 },
    { NativeProtocol::Tftp, TftpPrefix, L"tftp", L"tftp-source", 69 },
    { NativeProtocol::Gemini, GeminiPrefix, L"gemini", L"gemini-source", 1965 },
    { NativeProtocol::Nex, NexPrefix, L"nex", L"nex-source", 1900 },
    { NativeProtocol::Spartan, SpartanPrefix, L"spartan", L"spartan-source", 300 },
    { NativeProtocol::Fsp, FspPrefix, L"fsp", L"fsp-source", 21 },
    { NativeProtocol::WebDav, WebDavPrefix, L"webdav", L"webdav-source", 80 },
    { NativeProtocol::WebDavs, WebDavsPrefix, L"webdavs", L"webdavs-source", 443 },
    { NativeProtocol::Dav, DavPrefix, L"dav", L"dav-source", 80 },
    { NativeProtocol::Davs, DavsPrefix, L"davs", L"davs-source", 443 },
    { NativeProtocol::Nntp, NntpPrefix, L"nntp", L"nntp-source", 119 },
    { NativeProtocol::Pop3, Pop3Prefix, L"pop3", L"pop3-source", 110 },
    { NativeProtocol::Pop3s, Pop3sPrefix, L"pop3s", L"pop3s-source", 995 },
    { NativeProtocol::Imap, ImapPrefix, L"imap", L"imap-source", 143 },
    { NativeProtocol::Imaps, ImapsPrefix, L"imaps", L"imaps-source", 993 },
    { NativeProtocol::Finger, FingerPrefix, L"finger", L"finger-source", 79 },
};

struct NativeAddress {
    std::wstring host;
    unsigned short port = 70;
    NativeProtocol protocol = NativeProtocol::Gopher;
    bool automaticFtps = false;
    bool netAscii = false;
    char type = '1';
    std::string path;
    std::string selector;
    std::string query;
};

namespace NativeText {

    inline constexpr size_t MaximumPageSize = 32 * 1024 * 1024;
    inline constexpr size_t MaximumAddressLength = 65536;
    inline constexpr size_t MaximumLineSize = 65536;
    inline constexpr size_t MaximumListingEntries = 250000;

    std::string Utf8(std::wstring_view text);
    bool HasUtf16Bom(std::string_view bytes);
    std::wstring DecodeText(std::string_view text);
    std::string EncodeSelector(std::string_view bytes);
    bool DecodeSelector(std::string_view text, std::string& value, bool form = false);
    std::string Escape(std::string_view input);
    std::wstring PageTitle(const NativeAddress& target);
    std::wstring Authority(const NativeAddress& target);
    std::wstring Authority(const NativeAddress& target, bool includePort);
    const wchar_t* AddressPrefix(const NativeAddress& target);
    bool ParsePort(std::wstring_view text, unsigned short& port);
    bool IsSafeLink(std::string_view link, bool relative);
    bool ParseServer(std::wstring_view authority, NativeAddress& target);
    bool ParseAddress(const std::wstring& value, NativeAddress& target);
    const NativeService* FindService(std::wstring_view address);
    bool IsGopher(NativeProtocol protocol);
    bool IsFileService(NativeProtocol protocol);
    bool IsWebDav(NativeProtocol protocol);
    bool IsImap(NativeProtocol protocol);
    bool IsMailbox(NativeProtocol protocol);
    bool IsCapsule(NativeProtocol protocol);
    bool UsesNativeScheme(std::wstring_view address);
}
