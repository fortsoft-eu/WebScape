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

#include "DownloadsForm.h"
#include "DownloadFormat.h"
#include <shlwapi.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <cwctype>

using namespace std::literals::string_view_literals;

struct DownloadSignature {
    std::string_view bytes;
    const wchar_t* extension;
};

struct DownloadType {
    std::wstring_view mime;
    const wchar_t* extension;
};

static constexpr size_t DownloadNameLimit = 110;

static constexpr DownloadSignature Signatures[] = {
    DownloadSignature{ "%PDF-", L".pdf" },
    DownloadSignature{ "{\\rtf", L".rtf" },
    DownloadSignature{ "II*\0"sv, L".tif" },
    DownloadSignature{ "MM\0*"sv, L".tif" },
    DownloadSignature{ "8BPS", L".psd" },
    DownloadSignature{ "\xFF\x0A", L".jxl" },
    DownloadSignature{ "\0\0\0\x0CJXL \r\n\x87\n"sv, L".jxl" },
    DownloadSignature{ "Rar!\x1A\x07", L".rar" },
    DownloadSignature{ "7z\xBC\xAF\x27\x1C", L".7z" },
    DownloadSignature{ "\x1F\x8B\x08", L".gz" },
    DownloadSignature{ "BZh", L".bz2" },
    DownloadSignature{ "\xFD" "7zXZ\0"sv, L".xz" },
    DownloadSignature{ "\x28\xB5\x2F\xFD", L".zst" },
    DownloadSignature{ "MSCF", L".cab" },
    DownloadSignature{ "ID3", L".mp3" },
    DownloadSignature{ "fLaC", L".flac" },
    DownloadSignature{ "MThd", L".mid" },
    DownloadSignature{ "FLV\x01", L".flv" },
    DownloadSignature{ "OggS", L".ogg" },
    DownloadSignature{ "wOFF", L".woff" },
    DownloadSignature{ "wOF2", L".woff2" },
    DownloadSignature{ "OTTO", L".otf" },
    DownloadSignature{ "SQLite format 3\0"sv, L".sqlite" }
};

static constexpr DownloadType DownloadTypes[] = {
    DownloadType{ L"application/pdf", L".pdf" },
    DownloadType{ L"application/xhtml+xml", L".xhtml" },
    DownloadType{ L"application/zstd", L".zst" },
    DownloadType{ L"application/x-xz", L".xz" },
    DownloadType{ L"application/x-bzip2", L".bz2" },
    DownloadType{ L"application/x-rar-compressed", L".rar" },
    DownloadType{ L"message/rfc822", L".eml" },
    DownloadType{ L"application/zip", L".zip" },
    DownloadType{ L"application/ogg", L".ogg" },
    DownloadType{ L"application/vnd.oasis.opendocument.text", L".odt" },
    DownloadType{ L"application/vnd.oasis.opendocument.spreadsheet", L".ods" },
    DownloadType{ L"application/vnd.oasis.opendocument.presentation", L".odp" },
    DownloadType{ L"application/x-zip-compressed", L".zip" },
    DownloadType{ L"application/gzip", L".gz" },
    DownloadType{ L"application/x-gzip", L".gz" },
    DownloadType{ L"application/x-7z-compressed", L".7z" },
    DownloadType{ L"application/vnd.rar", L".rar" },
    DownloadType{ L"application/x-tar", L".tar" },
    DownloadType{ L"application/json", L".json" },
    DownloadType{ L"application/xml", L".xml" },
    DownloadType{ L"application/rtf", L".rtf" },
    DownloadType{ L"application/epub+zip", L".epub" },
    DownloadType{ L"application/msword", L".doc" },
    DownloadType{ L"application/vnd.ms-excel", L".xls" },
    DownloadType{ L"application/vnd.ms-powerpoint", L".ppt" },
    DownloadType{ L"application/vnd.openxmlformats-officedocument.wordprocessingml.document", L".docx" },
    DownloadType{ L"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet", L".xlsx" },
    DownloadType{ L"application/vnd.openxmlformats-officedocument.presentationml.presentation", L".pptx" },
    DownloadType{ L"text/plain", L".txt" },
    DownloadType{ L"text/gemini", L".gmi" },
    DownloadType{ L"text/markdown", L".md" },
    DownloadType{ L"text/html", L".html" },
    DownloadType{ L"text/xml", L".xml" },
    DownloadType{ L"text/css", L".css" },
    DownloadType{ L"text/csv", L".csv" },
    DownloadType{ L"audio/mpeg", L".mp3" },
    DownloadType{ L"audio/mp4", L".m4a" },
    DownloadType{ L"audio/wav", L".wav" },
    DownloadType{ L"audio/x-wav", L".wav" },
    DownloadType{ L"audio/ogg", L".ogg" },
    DownloadType{ L"audio/flac", L".flac" },
    DownloadType{ L"audio/webm", L".webm" },
    DownloadType{ L"video/webm", L".webm" },
    DownloadType{ L"video/ogg", L".ogv" },
    DownloadType{ L"video/mp4", L".mp4" },
    DownloadType{ L"video/mpeg", L".mpeg" },
    DownloadType{ L"video/quicktime", L".mov" },
    DownloadType{ L"video/x-msvideo", L".avi" },
    DownloadType{ L"video/x-matroska", L".mkv" },
    DownloadType{ L"image/heic", L".heic" },
    DownloadType{ L"image/heif", L".heif" },
    DownloadType{ L"image/jxl", L".jxl" }
};

/// Identifies an image format from its leading bytes.
const wchar_t* ImageMime(std::string_view bytes) {
    if (bytes.starts_with("GIF87a") || bytes.starts_with("GIF89a")) {
        return L"image/gif";
    }
    if (bytes.starts_with("\x89PNG\r\n\x1A\n")) {
        return L"image/png";
    }
    if (bytes.starts_with("\xFF\xD8\xFF")) {
        return L"image/jpeg";
    }
    if (bytes.starts_with("BM")
            && bytes.size() >= 14
            && bytes.substr(6, 4) == std::string_view("\0\0\0\0", 4)) {
        return L"image/bmp";
    }
    if (bytes.starts_with("RIFF") && bytes.size() >= 12 && bytes.substr(8, 4) == "WEBP") {
        return L"image/webp";
    }
    if (bytes.size() >= 12 && bytes.substr(4, 4) == "ftyp") {
        std::string_view brand = bytes.substr(8, 4);
        if (brand == "avif" || brand == "avis") {
            return L"image/avif";
        }
    }
    if (bytes.starts_with("\0\0\x01\0"sv) && bytes.size() >= 6 && (bytes[4] || bytes[5])) {
        return L"image/x-icon";
    }
    return nullptr;
}

/// Maps an image media type to its preferred filename extension.
const wchar_t* ImageExtension(std::wstring_view mime) {
    if (mime == L"image/png" || mime == L"image/x-png") {
        return L".png";
    }
    if (mime == L"image/jpeg" || mime == L"image/pjpeg" || mime == L"image/jpg") {
        return L".jpg";
    }
    if (mime == L"image/gif") {
        return L".gif";
    }
    if (mime == L"image/webp") {
        return L".webp";
    }
    if (mime == L"image/avif") {
        return L".avif";
    }
    if (mime == L"image/svg+xml") {
        return L".svg";
    }
    if (mime == L"image/bmp") {
        return L".bmp";
    }
    if (mime == L"image/tiff") {
        return L".tif";
    }
    if (mime == L"image/x-icon" || mime == L"image/vnd.microsoft.icon") {
        return L".ico";
    }
    return nullptr;
}

/// Recognizes file containers and other binary formats by their signatures.
static const wchar_t* ContainerExtension(std::string_view bytes) {
    if (bytes.starts_with("PK\x03\x04")
            || bytes.starts_with("PK\x05\x06")
            || bytes.starts_with("PK\x07\x08")) {
        if (bytes.find("mimetypeapplication/epub+zip") != std::string_view::npos) {
            return L".epub";
        }
        if (bytes.find("mimetypeapplication/vnd.oasis.opendocument.text") != std::string_view::npos) {
            return L".odt";
        }
        if (bytes.find("mimetypeapplication/vnd.oasis.opendocument.spreadsheet") != std::string_view::npos) {
            return L".ods";
        }
        if (bytes.find("mimetypeapplication/vnd.oasis.opendocument.presentation") != std::string_view::npos) {
            return L".odp";
        }
        if (bytes.find("[Content_Types].xml") != std::string_view::npos) {
            if (bytes.find("word/") != std::string_view::npos) {
                return L".docx";
            }
            if (bytes.find("xl/") != std::string_view::npos) {
                return L".xlsx";
            }
            if (bytes.find("ppt/") != std::string_view::npos) {
                return L".pptx";
            }
        }
        return L".zip";
    }
    if (bytes.size() >= 12 && bytes.starts_with("RIFF")) {
        std::string_view format = bytes.substr(8, 4);
        if (format == "WAVE") {
            return L".wav";
        }
        if (format == "AVI ") {
            return L".avi";
        }
    }
    if (bytes.size() >= 12 && bytes.substr(4, 4) == "ftyp") {
        std::string_view brand = bytes.substr(8, 4);
        if (brand == "heic" || brand == "heix" || brand == "hevc" || brand == "hevx") {
            return L".heic";
        }
        if (brand == "mif1" || brand == "msf1") {
            return L".heif";
        }
        if (brand == "qt  ") {
            return L".mov";
        }
        if (brand == "M4A " || brand == "M4B ") {
            return L".m4a";
        }
        if (brand.starts_with("3gp")) {
            return L".3gp";
        }
        if (brand.starts_with("iso") || brand.starts_with("mp4") || brand == "M4V " || brand == "avc1") {
            return L".mp4";
        }
    }
    if (bytes.starts_with("\x1A\x45\xDF\xA3")) {
        if (bytes.substr(0, 256).find("webm") != std::string_view::npos) {
            return L".webm";
        }
        if (bytes.substr(0, 256).find("matroska") != std::string_view::npos) {
            return L".mkv";
        }
    }
    if (bytes.size() >= 262 && bytes.substr(257, 5) == "ustar") {
        return L".tar";
    }
    return nullptr;
}

/// Selects a filename extension from the file signature, including recognized image formats.
static const wchar_t* SignatureExtension(std::string_view bytes) {
    const wchar_t* image = ImageMime(bytes);
    if (image) {
        return ImageExtension(image);
    }
    for (const DownloadSignature& signature : Signatures) {
        if (bytes.starts_with(signature.bytes)) {
            return signature.extension;
        }
    }
    return ContainerExtension(bytes);
}

/// Normalizes a declared media type and looks up its filename extension.
static std::wstring MimeExtension(std::wstring_view value) {
    value = value.substr(0, value.find(L';'));
    size_t first = value.find_first_not_of(L" \t");
    if (first == std::wstring_view::npos) {
        return {};
    }
    size_t length = value.find_last_not_of(L" \t") - first + 1;
    if (length > 255) {
        return {};
    }
    std::wstring mime(value.substr(first, length));
    CharLowerBuffW(mime.data(), static_cast<DWORD>(mime.size()));
    if (mime.find(L'\0') != mime.npos || mime.find(L'/') == mime.npos) {
        return {};
    }
    if (mime == L"application/octet-stream"
            || mime == L"application/x-octet-stream"
            || mime == L"application/force-download"
            || mime == L"application/download"
            || mime == L"application/x-download"
            || mime == L"binary/octet-stream"
            || mime == L"application/binary"
            || mime == L"application/unknown"
            || mime == L"application/x-binary"
            || mime.find(L'\\') != std::wstring::npos) {
        return {};
    }
    const wchar_t* image = ImageExtension(mime);
    if (image) {
        return image;
    }
    for (const DownloadType& type : DownloadTypes) {
        if (type.mime == mime) {
            return type.extension;
        }
    }
    std::wstring key = L"MIME\\Database\\Content Type\\" + mime;
    wchar_t extension[32] = {};
    DWORD size = sizeof(extension);
    LSTATUS result = RegGetValueW(HKEY_CLASSES_ROOT, key.c_str(), L"Extension", RRF_RT_REG_SZ,
        nullptr, extension, &size);
    if (result != ERROR_SUCCESS || extension[0] != L'.' || !extension[1]) {
        return {};
    }
    for (size_t index = 1; extension[index]; ++index) {
        if (!iswalnum(extension[index])) {
            return {};
        }
    }
    CharLowerBuffW(extension, static_cast<DWORD>(wcslen(extension)));
    return extension;
}

/// Checks whether the existing suffix is an accepted spelling for the detected file type.
static bool MatchesExtension(const std::wstring& current, const std::wstring& extension) {
    if (current == extension) {
        return true;
    }
    if (current.empty()) {
        return false;
    }
    if (extension == L".zip") {
        return PathMatchSpecW(current.c_str(), L".docx;.xlsx;.pptx;.docm;.xlsm;.pptm;.dotx;.xltx;.potx;"
            L".odt;.ods;.odp;.odg;.epub;.jar;.apk;.aab;.xpi;.vsix;.nupkg;.cbz;.kmz;.msix;.appx;.zfo");
    }
    if (extension == L".jpg") {
        return current == L".jpeg" || current == L".jpe" || current == L".jfif";
    }
    if (extension == L".ogg") {
        return current == L".oga" || current == L".ogv" || current == L".opus";
    }
    if (extension == L".mp4") {
        return current == L".m4a" || current == L".m4v" || current == L".m4b";
    }
    return extension == L".tif" && current == L".tiff"
        || extension == L".png" && current == L".apng"
        || extension == L".html" && current == L".htm"
        || extension == L".gmi" && current == L".gemini"
        || extension == L".md" && current == L".markdown"
        || extension == L".mpeg" && current == L".mpg"
        || extension == L".gz" && current == L".tgz"
        || extension == L".bz2" && current == L".tbz2"
        || extension == L".xz" && current == L".txz"
        || extension == L".mkv" && current == L".mka"
        || extension == L".m4a" && current == L".m4b"
        || extension == L".heif" && current == L".heic"
        || extension == L".sqlite" && (current == L".db" || current == L".sqlite3")
        || extension == L".docx" && current == L".docm"
        || extension == L".xlsx" && current == L".xlsm"
        || extension == L".pptx" && current == L".pptm";
}

/// Uses a specific media type first and inspects the actual bytes for untyped downloads.
std::wstring DownloadExtension(std::wstring_view mime, std::span<const BYTE> content) {
    std::wstring declared = MimeExtension(mime);
    if (!declared.empty() || content.empty()) {
        return declared;
    }
    size_t length = std::min(content.size(), DownloadHeaderSize);
    std::string_view bytes(reinterpret_cast<const char*>(content.data()), length);
    const wchar_t* detected = SignatureExtension(bytes);
    if (detected) {
        return detected;
    }
    return L"";
}

/// Recognizes the image suffixes supported by the MIME and signature checks.
bool IsImageExtension(const wchar_t* extension) {
    return PathMatchSpecW(extension,
        L".jpg;.jpeg;.jpe;.jfif;.gif;.png;.apng;.bmp;.webp;.avif;.ico;.tif;.tiff;.svg;.heic;.heif;.jxl");
}

/// Replaces a conflicting image suffix while preserving other parts of the suggested name.
std::wstring DownloadName(const std::wstring& name, const std::wstring& extension) {
    if (extension.empty()) {
        return name;
    }
    std::wstring current = PathFindExtensionW(name.c_str());
    CharLowerBuffW(current.data(), static_cast<DWORD>(current.size()));
    if (MatchesExtension(current, extension)) {
        return name;
    }
    if (IsImageExtension(current.c_str()) && IsImageExtension(extension.c_str())) {
        return name.substr(0, name.size() - current.size()) + extension;
    }
    return name + extension;
}

/// Reserves active destinations even before WebView moves the file out of its temporary directory.
static bool DownloadNameAvailable(const std::filesystem::path& path, bool confirmed,
        const DownloadsForm* downloads) {
    if (downloads && downloads->HasActivePath(path.native())) {
        return false;
    }
    if (confirmed) {
        return true;
    }
    std::wstring partial = path.native() + DOWNLOAD_PART_SUFFIX;
    return GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES
        && GetFileAttributesW(partial.c_str()) == INVALID_FILE_ATTRIBUTES;
}

/// Increments the bracketed decimal suffix without losing leading zeros or overflowing an integer.
static void IncrementDownloadNumber(std::wstring& number) {
    if (number.empty()) {
        number = L"[1]";
        return;
    }
    for (size_t digit = number.size() - 2; digit > 0; --digit) {
        if (number[digit] != L'9') {
            ++number[digit];
            return;
        }
        number[digit] = L'0';
    }
    number.insert(1, 1, L'1');
}

/// Keeps the extension and collision number within the filename and attachment path limits.
std::filesystem::path AvailableDownloadName(const std::filesystem::path& directory,
        const std::filesystem::path& name, const std::filesystem::path& confirmed,
        const DownloadsForm* downloads, std::set<std::wstring>* reserved) {
    size_t prefix = (directory / L"").native().size();
    if (prefix >= MAX_PATH - 1) {
        return {};
    }
    size_t limit = std::min<size_t>(DownloadNameLimit, MAX_PATH - 1 - prefix);
    std::wstring stem = name.stem().native();
    std::wstring extension = name.extension().native();
    std::wstring number;
    size_t bracket = stem.rfind(L'[');
    if (bracket != std::wstring::npos
            && stem.ends_with(L']')
            && bracket + 2 < stem.size()
            && stem.find_first_not_of(L"0123456789", bracket + 1) == stem.size() - 1) {
        number = stem.substr(bracket);
        stem.resize(bracket);
    }
    while(true) {
        size_t suffix = number.size() + extension.size();
        if (suffix > limit) {
            return {};
        }
        if (stem.size() > limit - suffix) {
            stem.resize(limit - suffix);
            if (!stem.empty() && IS_HIGH_SURROGATE(stem.back())) {
                stem.pop_back();
            }
            while (stem.ends_with(L' ') || stem.ends_with(L'.')) {
                stem.pop_back();
            }
        }
        if (stem.empty() && number.empty()) {
            return {};
        }
        std::filesystem::path candidate(stem + number + extension);
        if (reserved) {
            std::wstring key = candidate.native();
            CharUpperBuffW(key.data(), static_cast<DWORD>(key.size()));
            if (reserved->insert(key).second) {
                return candidate;
            }
        } else if (directory.empty()
                || DownloadNameAvailable(directory / candidate, candidate == confirmed, downloads)) {
            return candidate;
        }
        IncrementDownloadNumber(number);
    }
}

/// Validates the final name after accounting for the selected folder and any existing files.
HRESULT BuildDownloadPath(const std::filesystem::path& directory, const std::filesystem::path& name,
        std::wstring& path, const std::filesystem::path& confirmed, const DownloadsForm* downloads) {
    std::filesystem::path file = AvailableDownloadName(directory, name, confirmed, downloads);
    if (file.empty()) {
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }
    if (!ValidDownloadName(file.native())) {
        return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
    }
    path = (directory / file).native();
    return S_OK;
}

/// Reads the leading bytes of a download while allowing the transfer to continue.
HRESULT ReadDownloadHeader(const std::wstring& path, std::wstring& extension, bool complete) {
    DWORD sharing = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, sharing, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    std::array<char, DownloadHeaderSize> buffer = {};
    DWORD length = 0;
    BY_HANDLE_FILE_INFORMATION info = {};
    HRESULT result = S_OK;
    if (!GetFileInformationByHandle(file, &info)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    } else if (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) {
        result = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    } else if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &length, nullptr)) {
        result = HRESULT_FROM_WIN32(GetLastError());
    }
    CloseHandle(file);
    if (SUCCEEDED(result) && !complete && length < buffer.size()) {
        return E_PENDING;
    }
    if (SUCCEEDED(result) && length) {
        std::string_view bytes(buffer.data(), length);
        const wchar_t* detected = SignatureExtension(bytes);
        if (detected) {
            extension = detected;
        }
    }
    return result;
}

/// Checks that a server-supplied name denotes one ordinary Windows path component.
bool ValidDownloadName(std::wstring_view name) {
    if (name.empty()
            || name.size() > 255
            || name.ends_with(L'.')
            || name.ends_with(L' ')
            || name.find_first_of(L"<>:\"/\\|?*") != name.npos) {
        return false;
    }
    for (wchar_t ch : name) {
        if (ch < L' ' || ch == 0x7F || ch >= 0x202A && ch <= 0x202E || ch >= 0x2066 && ch <= 0x2069) {
            return false;
        }
    }
    std::wstring base(name.substr(0, name.find(L'.')));
    while (base.ends_with(L' ')) {
        base.pop_back();
    }
    std::transform(base.begin(), base.end(), base.begin(), towupper);
    if (base == L"CON"
            || base == L"PRN"
            || base == L"AUX"
            || base == L"NUL"
            || base == L"CONIN$"
            || base == L"CONOUT$") {
        return false;
    }
    if (base.size() == 4 && (base.starts_with(L"COM") || base.starts_with(L"LPT"))) {
        return !wcschr(L"0123456789\u00B9\u00B2\u00B3", base.back());
    }
    return true;
}

/// Applies Windows attachment handling to a completed download.
HRESULT CheckDownloadAttachment(const std::wstring& path, const std::wstring& address) {
    Microsoft::WRL::ComPtr<IAttachmentExecute> attachment;
    HRESULT result = CoCreateInstance(CLSID_AttachmentServices, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&attachment));
    if (SUCCEEDED(result)) {
        result = attachment->SetLocalPath(path.c_str());
    }
    if (SUCCEEDED(result)) {
        result = attachment->SetSource(address.c_str());
    }
    if (SUCCEEDED(result)) {
        result = attachment->Save();
    }
    return result;
}

/// Keeps the chosen name. Only an unprompted directory member still needs signature detection.
HRESULT CompleteDownloadFile(std::wstring& path, bool replace) {
    std::wstring source = path + DOWNLOAD_PART_SUFFIX;
    DWORD flags = MOVEFILE_WRITE_THROUGH;
    std::wstring destination = path;
    if (replace) {
        flags |= MOVEFILE_REPLACE_EXISTING;
    } else {
        std::wstring extension;
        HRESULT result = ReadDownloadHeader(source, extension, true);
        if (FAILED(result)) {
            return result;
        }
        std::filesystem::path original(path);
        std::filesystem::path file = original.filename();
        std::filesystem::path name = DownloadName(file.native(), extension);
        result = BuildDownloadPath(original.parent_path(), name, destination, file);
        if (FAILED(result)) {
            return result;
        }
    }
    if (!MoveFileExW(source.c_str(), destination.c_str(), flags)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    path = std::move(destination);
    return S_OK;
}
