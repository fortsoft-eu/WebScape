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

#include "BookmarkFiles.h"
#include "DownloadFormat.h"
#include "Localization.h"
#include "NetworkRules.h"
#include "resource.h"
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.Collections.h>
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "../packages/miniz.3.1.2/miniz.h"

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Xml::Dom;
namespace fs = std::filesystem;

/// Indexes the shortcut extensions and the matching file types in the Save As dialog.
enum ShortcutKind : UINT {
    InternetLink,
    PinnedWebsite,
    ShellShortcut,
    WebLocation,
    InternetLocation,
    DesktopLink,
    ShortcutCount
};

static constexpr const wchar_t* ShortcutExtensions[] = {
    L".url",
    L".website",
    L".lnk",
    L".webloc",
    L".inetloc",
    L".desktop"
};

static constexpr DWORD ScopeControl = 1;
static constexpr DWORD FormatControl = 2;
static constexpr DWORD StructureControl = 3;
static constexpr UINT XmlFormat = ShortcutCount;
static constexpr UINT ZipFormat = ShortcutCount + 1;
static constexpr size_t MaximumShortcutBytes = 1024 * 1024;
static constexpr size_t MaximumArchiveBytes = 128 * 1024 * 1024;
static constexpr unsigned int MaximumEntries = 100000;

using FolderIndex = std::map<std::pair<unsigned int, std::wstring>, unsigned int>;
using ZipHandle = std::unique_ptr<mz_zip_archive, decltype(&mz_zip_end)>;

/// Logs the failed bookmark operation and its HRESULT before returning false to the importer.
static bool ShortcutFailure(const wchar_t* operation, HRESULT result) {
    wchar_t error[160] = {};
    swprintf_s(error, PRODUCT_NAME L": %ls: 0x%08X\n", operation, static_cast<unsigned int>(result));
    OutputDebugStringW(error);
    return false;
}

/// Reports invalid input as ERROR_INVALID_DATA through the WinRT error handler.
static void CheckData(bool valid) {
    if (!valid) {
        winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
    }
}

/// Matches a file extension without regard to case and returns ShortcutCount for unsupported files.
static UINT ShortcutType(const fs::path& path) {
    std::wstring extension = path.extension().native();
    for (UINT index = 0; index < ShortcutCount; ++index) {
        if (!_wcsicmp(extension.c_str(), ShortcutExtensions[index])) {
            return index;
        }
    }
    return ShortcutCount;
}

/// Builds a valid file or folder name from the bookmark label and the selected shortcut format.
static std::wstring ShortcutName(const Bookmark& bookmark, UINT format) {
    std::wstring name = bookmark.Label();
    for (wchar_t& character : name) {
        if (character < L' ' || wcschr(L"<>:\"/\\|?*", character)) {
            character = L'_';
        }
    }
    name.erase(name.find_last_not_of(L" .") + 1);
    const wchar_t* extension = bookmark.folder ? L"" : ShortcutExtensions[format];
    fs::path file = AvailableDownloadName({}, DownloadName(name, extension));
    if (name.empty() || !ValidDownloadName(file.native())) {
        return std::wstring(L"WebScape") + extension;
    }
    return file.native();
}

/// Records whether the dialog offers individual shortcuts before the XML and ZIP formats.
BookmarkExportEvents::BookmarkExportEvents(bool single) : single(single) {}

/// Maps the one-based file type index to the export format for the current selection.
HRESULT BookmarkExportEvents::GetFormat(IFileDialog* dialog, UINT& format) const {
    UINT index = 0;
    HRESULT result = dialog->GetFileTypeIndex(&index);
    if (FAILED(result)) {
        return result;
    }
    UINT first = single ? InternetLink : XmlFormat;
    if (!index || index > ZipFormat - first + 1) {
        return E_INVALIDARG;
    }
    format = first + index - 1;
    return S_OK;
}

/// Allows the dialog to accept the selection before Choose reads the final export options.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnFileOk(IFileDialog*) {
    return S_OK;
}

/// Allows navigation to any folder permitted by the file dialog.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnFolderChanging(IFileDialog*, IShellItem*) {
    return S_OK;
}

/// Keeps the export options unchanged when the destination folder changes.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnFolderChange(IFileDialog*) {
    return S_OK;
}

/// Keeps the chosen format when the user selects another file.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnSelectionChange(IFileDialog*) {
    return S_OK;
}

/// Leaves sharing violations to the native file dialog.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnShareViolation(IFileDialog*, IShellItem*,
        FDE_SHAREVIOLATION_RESPONSE* response) {
    *response = FDESVR_DEFAULT;
    return S_OK;
}

/// Shows the scope option for tree exports and the shortcut and folder options for ZIP files.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnTypeChange(IFileDialog* dialog) {
    UINT type = 0;
    HRESULT result = GetFormat(dialog, type);
    ComPtr<IFileDialogCustomize> options;
    if (SUCCEEDED(result)) {
        result = dialog->QueryInterface(IID_PPV_ARGS(&options));
    }
    if (SUCCEEDED(result) && single) {
        CDCONTROLSTATEF scope = type < ShortcutCount ? CDCS_INACTIVE : CDCS_ENABLEDVISIBLE;
        result = options->SetControlState(ScopeControl, scope);
    }
    CDCONTROLSTATEF state = type == ZipFormat ? CDCS_ENABLEDVISIBLE : CDCS_INACTIVE;
    if (SUCCEEDED(result)) {
        result = options->SetControlState(FormatControl, state);
    }
    if (SUCCEEDED(result)) {
        result = options->SetControlState(StructureControl, state);
    }
    return result;
}

/// Uses the file dialog's standard overwrite confirmation.
HRESULT STDMETHODCALLTYPE BookmarkExportEvents::OnOverwrite(IFileDialog*, IShellItem*,
        FDE_OVERWRITE_RESPONSE* response) {
    *response = FDEOR_DEFAULT;
    return S_OK;
}

/// Sets the available file types and adds shortcut and folder options for bulk exports.
static void SelectBookmarkFormat(IFileDialog* dialog, UINT command, bool single,
        IFileDialogCustomize* options) {
    const COMDLG_FILTERSPEC formats[] = {
        COMDLG_FILTERSPEC{ T(TXT_INTERNET_SHORTCUT), L"*.url" },
        COMDLG_FILTERSPEC{ L"Internet Explorer (*.website)", L"*.website" },
        COMDLG_FILTERSPEC{ L"Windows (*.lnk)", L"*.lnk" },
        COMDLG_FILTERSPEC{ L"macOS (*.webloc)", L"*.webloc" },
        COMDLG_FILTERSPEC{ L"macOS (*.inetloc)", L"*.inetloc" },
        COMDLG_FILTERSPEC{ L"Linux (*.desktop)", L"*.desktop" },
        COMDLG_FILTERSPEC{ T(TXT_BOOKMARKS_XML), L"*.xml" },
        COMDLG_FILTERSPEC{ L"ZIP (*.zip)", L"*.zip" }
    };
    if (command == IDC_BOOKMARK_IMPORT) {
        const wchar_t* links = L"*.url;*.website;*.lnk;*.webloc;*.inetloc;*.desktop";
        const COMDLG_FILTERSPEC imports[] = {
            formats[XmlFormat],
            COMDLG_FILTERSPEC{ T(TXT_FIREFOX_BOOKMARK_BACKUP_JSON), L"*.json" },
            formats[ZipFormat],
            COMDLG_FILTERSPEC{ T(TXT_BOOKMARK_LINK_FILES), links },
            COMDLG_FILTERSPEC{ T(TXT_ALL_FILES), L"*.*" }
        };
        winrt::check_hresult(dialog->SetFileTypes(ARRAYSIZE(imports), imports));
        winrt::check_hresult(dialog->SetFileTypeIndex(1));
        return;
    }
    if (command == ID_BOOKMARK_IMPORT_FOLDER) {
        return;
    }
    if (command == ID_BOOKMARK_EXPORT) {
        UINT first = single ? InternetLink : XmlFormat;
        winrt::check_hresult(dialog->SetFileTypes(ARRAYSIZE(formats) - first, formats + first));
        winrt::check_hresult(dialog->SetFileTypeIndex(1));
    }
    winrt::check_hresult(options->AddComboBox(FormatControl));
    for (UINT index = 0; index < ShortcutCount; ++index) {
        winrt::check_hresult(options->AddControlItem(FormatControl, index + 1, formats[index].pszName));
    }
    winrt::check_hresult(options->SetSelectedControlItem(FormatControl, 1));
    winrt::check_hresult(options->AddCheckButton(StructureControl, T(TXT_BOOKMARK_PRESERVE_FOLDERS), TRUE));
}

/// Copies the file system path from a shell item and releases the shell's string.
static std::wstring DialogPath(IShellItem* item) {
    PWSTR path = nullptr;
    winrt::check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &path));
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> text(path, CoTaskMemFree);
    return path;
}

/// Collects paths and transfer options without following shortcuts selected for import.
HRESULT BookmarkFiles::Choose(HWND owner, UINT command, bool hasSelection, const Bookmark* item) {
    bool importing = command == IDC_BOOKMARK_IMPORT || command == ID_BOOKMARK_IMPORT_FOLDER;
    bool folder = command == ID_BOOKMARK_IMPORT_FOLDER || command == ID_BOOKMARK_EXPORT_FOLDER;
    bool save = command == ID_BOOKMARK_EXPORT;
    bool single = save && item && !item->folder && !item->url.empty();
    try {
        const CLSID& dialogClass = save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
        ComPtr<IFileDialog> dialog;
        winrt::check_hresult(CoCreateInstance(dialogClass, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&dialog)));
        ComPtr<IFileDialogCustomize> options;
        winrt::check_hresult(dialog.As(&options));
        DWORD flags = FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NODEREFERENCELINKS;
        if (folder) {
            flags |= FOS_PICKFOLDERS;
            target = Target::Folder;
        }
        if (save) {
            flags |= FOS_OVERWRITEPROMPT | FOS_STRICTFILETYPES;
        } else if (importing) {
            flags |= FOS_ALLOWMULTISELECT;
            if (!folder) {
                flags |= FOS_FILEMUSTEXIST;
            }
        }
        winrt::check_hresult(dialog->SetOptions(flags));
        if (hasSelection) {
            TextId label = importing ? TXT_BOOKMARK_INTO_FOLDER : TXT_BOOKMARK_ONLY_SELECTION;
            winrt::check_hresult(options->AddCheckButton(ScopeControl, T(label), !importing));
        }
        SelectBookmarkFormat(dialog.Get(), command, single, options.Get());
        ComPtr<BookmarkExportEvents> events;
        DWORD cookie = 0;
        if (save) {
            std::wstring name = single ? ShortcutName(*item, InternetLink) : L"bookmarks.xml";
            winrt::check_hresult(dialog->SetDefaultExtension(single ? L"url" : L"xml"));
            winrt::check_hresult(dialog->SetFileName(name.c_str()));
            events = Microsoft::WRL::Make<BookmarkExportEvents>(single);
            if (!events) {
                return E_OUTOFMEMORY;
            }
            winrt::check_hresult(events->OnTypeChange(dialog.Get()));
            winrt::check_hresult(dialog->Advise(events.Get(), &cookie));
        }
        HRESULT result = dialog->Show(owner);
        if (events) {
            dialog->Unadvise(cookie);
        }
        if (FAILED(result)) {
            return result;
        }
        const wchar_t* extension = nullptr;
        if (save) {
            UINT type = 0;
            winrt::check_hresult(events->GetFormat(dialog.Get(), type));
            if (type < ShortcutCount) {
                target = Target::Shortcut;
                address = item->url;
                format = type;
                extension = ShortcutExtensions[format];
            } else {
                target = type == XmlFormat ? Target::Xml : Target::Zip;
                extension = type == XmlFormat ? L".xml" : L".zip";
            }
        }
        if (hasSelection && target != Target::Shortcut) {
            BOOL checked = FALSE;
            winrt::check_hresult(options->GetCheckButtonState(ScopeControl, &checked));
            selected = checked != FALSE;
        }
        if (!importing && (folder || target == Target::Zip)) {
            DWORD index = 0;
            winrt::check_hresult(options->GetSelectedControlItem(FormatControl, &index));
            CheckData(index > 0 && index <= ShortcutCount);
            format = index - 1;
            BOOL preserve = TRUE;
            winrt::check_hresult(options->GetCheckButtonState(StructureControl, &preserve));
            flat = !preserve;
        }
        if (importing) {
            ComPtr<IFileOpenDialog> open;
            ComPtr<IShellItemArray> files;
            winrt::check_hresult(dialog.As(&open));
            winrt::check_hresult(open->GetResults(&files));
            DWORD count = 0;
            winrt::check_hresult(files->GetCount(&count));
            for (DWORD index = 0; index < count; ++index) {
                ComPtr<IShellItem> file;
                winrt::check_hresult(files->GetItemAt(index, &file));
                paths.push_back(DialogPath(file.Get()));
            }
        } else {
            ComPtr<IShellItem> file;
            winrt::check_hresult(dialog->GetResult(&file));
            std::wstring path = DialogPath(file.Get());
            if (save) {
                fs::path destination(path);
                fs::path confirmed = destination.filename();
                std::wstring name = DownloadName(confirmed.native(), extension);
                winrt::check_hresult(BuildDownloadPath(destination.parent_path(), name, path, confirmed));
            }
            paths.push_back(std::move(path));
        }
        return S_OK;
    } catch (const winrt::hresult_error& error) {
        return error.code();
    }
}

/// Checks the file size before allocating the buffer and rejects incomplete reads.
static std::string ReadFileData(const fs::path& path, size_t limit) {
    winrt::handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!file) {
        winrt::throw_last_error();
    }
    LARGE_INTEGER size = {};
    winrt::check_bool(GetFileSizeEx(file.get(), &size));
    CheckData(size.QuadPart >= 0 && static_cast<ULONGLONG>(size.QuadPart) <= limit);
    std::string data(size.LowPart, '\0');
    DWORD count = 0;
    winrt::check_bool(ReadFile(file.get(), data.data(), size.LowPart, &count, nullptr));
    CheckData(count == data.size());
    return data;
}

/// Writes the entire buffer, replacing an existing file only when the caller permits it.
static void WriteFileData(const fs::path& path, std::string_view data, bool overwrite) {
    DWORD disposition = overwrite ? CREATE_ALWAYS : CREATE_NEW;
    winrt::handle file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, disposition,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!file) {
        winrt::throw_last_error();
    }
    DWORD count = 0;
    winrt::check_bool(WriteFile(file.get(), data.data(), static_cast<DWORD>(data.size()), &count, nullptr));
    if (count != data.size()) {
        winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_WRITE_FAULT));
    }
}

/// Recognizes UTF-16 byte order marks and tries UTF-8 before the supplied legacy code page.
static std::wstring DecodeText(std::string_view data, UINT fallback = CP_ACP) {
    bool bigEndian = data.starts_with("\xFE\xFF");
    if (bigEndian || data.starts_with("\xFF\xFE")) {
        CheckData(data.size() % 2 == 0);
        std::wstring text(data.size() / 2 - 1, L'\0');
        memcpy(text.data(), data.data() + 2, data.size() - 2);
        if (bigEndian) {
            for (wchar_t& ch : text) {
                ch = _byteswap_ushort(ch);
            }
        }
        return text;
    }
    if (data.starts_with("\xEF\xBB\xBF")) {
        data.remove_prefix(3);
    }
    if (data.empty()) {
        return {};
    }
    int length = static_cast<int>(data.size());
    std::wstring text(data.size(), L'\0');
    int used = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data.data(), length, text.data(), length);
    if (!used) {
        used = MultiByteToWideChar(fallback, 0, data.data(), length, text.data(), length);
    }
    CheckData(used > 0);
    text.resize(used);
    return text;
}

/// Rejects control characters and supplies a missing scheme only for addresses from the bookmark tree.
static std::wstring LinkAddress(std::wstring_view value, bool fromTree = false) {
    size_t start = value.find_first_not_of(L" \t\r\n");
    if (start == value.npos) {
        return {};
    }
    value = value.substr(start, value.find_last_not_of(L" \t\r\n") - start + 1);
    for (wchar_t ch : value) {
        if (ch < L' ' || ch == 0x7F) {
            return {};
        }
    }
    std::wstring address(value);
    if (HasNavigationScheme(address)) {
        return address;
    }
    if (fromTree) {
        return BuildNavigationTarget(address);
    }
    return {};
}

/// Quotes an address as one Windows argument, escaping quotes and trailing backslashes.
static std::wstring ShortcutArgument(const std::wstring& address) {
    std::wstring argument = L"\"";
    size_t slashes = 0;
    for (wchar_t ch : address) {
        if (ch == L'\\') {
            ++slashes;
            continue;
        }
        if (ch == L'"') {
            slashes = slashes * 2 + 1;
        }
        argument.append(slashes, L'\\');
        slashes = 0;
        argument += ch;
    }
    argument.append(slashes * 2, L'\\');
    argument += L'"';
    return argument;
}

/// Serializes a Windows shortcut that opens the address in the current WebScape executable.
static std::string WriteShellLink(const std::wstring& address) {
    ComPtr<IShellLinkW> link;
    winrt::check_hresult(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&link)));
    std::wstring module(32768, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
    CheckData(length && length < module.size());
    module.resize(length);
    winrt::check_hresult(link->SetPath(module.c_str()));
    std::wstring arguments = ShortcutArgument(address);
    winrt::check_hresult(link->SetArguments(arguments.c_str()));
    ComPtr<IPersistStream> persist;
    winrt::check_hresult(link.As(&persist));
    ComPtr<IStream> stream;
    winrt::check_hresult(CreateStreamOnHGlobal(nullptr, TRUE, &stream));
    winrt::check_hresult(persist->Save(stream.Get(), TRUE));
    ULARGE_INTEGER size = {};
    winrt::check_hresult(IStream_Size(stream.Get(), &size));
    CheckData(size.QuadPart && size.QuadPart <= MaximumShortcutBytes);
    std::string data(size.LowPart, '\0');
    winrt::check_hresult(IStream_Reset(stream.Get()));
    winrt::check_hresult(IStream_Read(stream.Get(), data.data(), size.LowPart));
    return data;
}

/// Reads the first URL argument, including the --app= form, without launching the shortcut.
static std::wstring ReadShellLink(const std::string& data) {
    ComPtr<IShellLinkW> link;
    winrt::check_hresult(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&link)));
    ComPtr<IPersistStream> persist;
    winrt::check_hresult(link.As(&persist));
    ComPtr<IStream> stream;
    const BYTE* bytes = reinterpret_cast<const BYTE*>(data.data());
    stream.Attach(SHCreateMemStream(bytes, static_cast<UINT>(data.size())));
    winrt::check_pointer(stream.Get());
    if (FAILED(persist->Load(stream.Get()))) {
        return {};
    }
    std::wstring arguments(32768, L'\0');
    if (FAILED(link->GetArguments(arguments.data(), static_cast<int>(arguments.size()))) || !arguments[0]) {
        return {};
    }
    int count = 0;
    arguments.insert(0, L"WebScape.exe ");
    LPWSTR* values = CommandLineToArgvW(arguments.c_str(), &count);
    if (!values) {
        winrt::throw_last_error();
    }
    std::unique_ptr<LPWSTR, decltype(&LocalFree)> memory(values, LocalFree);
    for (int index = 1; index < count; ++index) {
        std::wstring_view value(values[index]);
        if (value.starts_with(L"--app=")) {
            value.remove_prefix(6);
        }
        std::wstring address = LinkAddress(value);
        if (!address.empty()) {
            return address;
        }
    }
    return {};
}

/// Escapes backslashes and keeps each desktop entry value on a single line.
static std::wstring DesktopEscape(std::wstring_view input) {
    std::wstring text;
    for (wchar_t ch : input) {
        if (ch == L'\\') {
            text += L"\\\\";
        } else if (ch == L'\n' || ch == L'\r' || ch == L'\t') {
            text += L' ';
        } else {
            text += ch;
        }
    }
    return text;
}

/// Encodes a bookmark in the chosen shortcut format and identifies the bookmark if its URL is invalid.
static std::string ShortcutData(const Bookmark& item, UINT format) {
    std::wstring address = LinkAddress(item.url, true);
    if (address.empty()) {
        std::wstring detail = T(TXT_INVALID_ADDRESS);
        detail += L"\n\n";
        detail += item.Label();
        throw winrt::hresult_invalid_argument(detail);
    }
    if (format == ShellShortcut) {
        return WriteShellLink(address);
    }
    if (format == DesktopLink) {
        std::wstring text = L"[Desktop Entry]\nType=Link\nName=" + DesktopEscape(item.Label());
        text += L"\nURL=" + DesktopEscape(address) + L"\n";
        return winrt::to_string(text);
    }
    if (format == WebLocation || format == InternetLocation) {
        XmlDocument document;
        std::wstring escaped(document.CreateTextNode(address).GetXml());
        std::wstring text = L"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            L"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
            L"\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n"
            L"    <key>URL</key>\n    <string>" + escaped + L"</string>\n</dict>\n</plist>\n";
        return winrt::to_string(text);
    }
    std::wstring text;
    if (format == PinnedWebsite) {
        const unsigned char* bytes = reinterpret_cast<const unsigned char*>(address.data());
        size_t length = address.size() * sizeof(wchar_t);
        wchar_t identifier[32] = {};
        swprintf_s(identifier, L"%08lX.%08lX", mz_crc32(0, bytes, length), mz_crc32(1, bytes, length));
        text = L"[{9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3}]\r\nProp12=19,2\r\nProp5=8,Microsoft.Website.";
        text += identifier;
        text += L"\r\n[{000214A0-0000-0000-C000-000000000046}]\r\nProp3=19,2\r\n";
    }
    text += L"[InternetShortcut]\r\nURL=" + address + L"\r\nIDList=\r\n";
    if (format == PinnedWebsite) {
        text += L"[{A7AF692E-098D-4C08-A225-D433CA835ED0}]\r\nProp5=3,0\r\nProp9=19,0\r\n";
    }
    std::string encoded = winrt::to_string(text);
    if (encoded.size() == text.size()) {
        return encoded;
    }
    text.insert(0, 1, 0xFEFF);
    return std::string(reinterpret_cast<const char*>(text.data()), text.size() * sizeof(wchar_t));
}

/// Reads a big-endian integer and rejects offsets or counts larger than the binary property list.
static size_t PlistNumber(std::string_view bytes, size_t offset, size_t width) {
    CheckData(width && width <= 8 && offset <= bytes.size() && width <= bytes.size() - offset);
    uint64_t value = 0;
    for (size_t index = 0; index < width; ++index) {
        value = value * 256 + static_cast<unsigned char>(bytes[offset + index]);
    }
    CheckData(value <= bytes.size());
    return static_cast<size_t>(value);
}

/// Decodes a short or extended object length and advances the cursor to the payload.
static size_t PlistLength(std::string_view bytes, size_t& pos) {
    CheckData(pos < bytes.size());
    size_t length = bytes[pos++] & 15;
    if (length == 15) {
        CheckData(pos < bytes.size() && (bytes[pos] & 0xFC) == 0x10);
        size_t width = 1U << (bytes[pos++] & 3);
        length = PlistNumber(bytes, pos, width);
        pos += width;
    }
    return length;
}

/// Decodes a string object from a binary property list and skips other object types.
static std::wstring PlistString(std::string_view bytes, size_t pos) {
    CheckData(pos < bytes.size());
    int kind = bytes[pos] & 0xF0;
    if (kind != 0x50 && kind != 0x60 && kind != 0x70) {
        return {};
    }
    size_t length = PlistLength(bytes, pos);
    if (kind == 0x60) {
        CheckData(length * 2 <= bytes.size() - pos);
        std::wstring value(length, L'\0');
        memcpy(value.data(), bytes.data() + pos, length * 2);
        for (wchar_t& ch : value) {
            ch = _byteswap_ushort(ch);
        }
        return value;
    }
    CheckData(length <= bytes.size() - pos);
    return DecodeText(bytes.substr(pos, length));
}

/// Follows the root dictionary's object references to find the URL in a binary property list.
static std::wstring BinaryLocation(std::string_view bytes) {
    CheckData(bytes.size() >= 40);
    size_t trailer = bytes.size() - 32;
    size_t offsetSize = PlistNumber(bytes, trailer + 6, 1);
    size_t refSize = PlistNumber(bytes, trailer + 7, 1);
    size_t objects = PlistNumber(bytes, trailer + 8, 8);
    size_t root = PlistNumber(bytes, trailer + 16, 8);
    size_t table = PlistNumber(bytes, trailer + 24, 8);
    CheckData(root < objects && offsetSize <= 8 && refSize <= 8 && table + objects * offsetSize <= trailer);
    size_t pos = PlistNumber(bytes, table + root * offsetSize, offsetSize);
    CheckData(pos < table && (bytes[pos] & 0xF0) == 0xD0);
    size_t count = PlistLength(bytes, pos);
    CheckData(count <= 1024 && pos + 2 * count * refSize <= table);
    for (size_t index = 0; index < count; ++index) {
        size_t key = PlistNumber(bytes, pos + index * refSize, refSize);
        CheckData(key < objects);
        size_t offset = PlistNumber(bytes, table + key * offsetSize, offsetSize);
        if (PlistString(bytes, offset) == L"URL") {
            size_t value = PlistNumber(bytes, pos + (index + count) * refSize, refSize);
            CheckData(value < objects);
            return PlistString(bytes, PlistNumber(bytes, table + value * offsetSize, offsetSize));
        }
    }
    return {};
}

/// Extracts the URL from a binary or XML property list with external XML resources disabled.
static std::wstring ReadLocation(const std::string& data) {
    if (data.starts_with("bplist00")) {
        return BinaryLocation(data);
    }
    std::wstring text = DecodeText(data);
    size_t start = text.find(L"<!DOCTYPE plist");
    if (start != text.npos) {
        size_t end = text.find_first_of(L"[>", start);
        CheckData(end != text.npos && text[end] == L'>');
        text.erase(start, end - start + 1);
    }
    XmlLoadSettings settings;
    settings.ProhibitDtd(true);
    settings.ResolveExternals(false);
    settings.MaxElementDepth(32);
    XmlDocument document;
    document.LoadXml(text, settings);
    IXmlNode node = document.SelectSingleNode(
        L"/plist/dict/key[.='URL']/following-sibling::*[1][self::string]");
    if (node) {
        return std::wstring(node.InnerText());
    }
    return {};
}

/// Reads the URL from an Internet shortcut or a desktop entry whose type is Link.
static std::wstring ReadLinkText(const std::string& data, bool desktop) {
    std::wstring text = DecodeText(data);
    std::wstring address;
    bool section = false;
    bool link = !desktop;
    size_t offset = 0;
    while (offset < text.size()) {
        size_t end = text.find_first_of(L"\r\n", offset);
        std::wstring line = text.substr(offset, end - offset);
        offset = end == text.npos ? text.size() : end + 1;
        line.erase(0, line.find_first_not_of(L" \t"));
        line.erase(line.find_last_not_of(L" \t") + 1);
        if (line.starts_with(L'[')) {
            const wchar_t* name = desktop ? L"[Desktop Entry]" : L"[InternetShortcut]";
            section = !_wcsicmp(line.c_str(), name);
        } else if (section) {
            size_t equal = line.find(L'=');
            if (equal != line.npos) {
                std::wstring key = line.substr(0, equal);
                key.erase(key.find_last_not_of(L" \t") + 1);
                if (!_wcsicmp(key.c_str(), L"URL")) {
                    address = line.substr(equal + 1);
                } else if (desktop && key == L"Type") {
                    link = line.substr(equal + 1) == L"Link";
                }
            }
        }
    }
    if (!link) {
        return {};
    }
    if (desktop) {
        size_t slash = 0;
        while ((slash = address.find(L"\\\\", slash)) != address.npos) {
            address.erase(slash++, 1);
        }
    }
    return address;
}

/// Adds a bookmark named after the shortcut file when its contents yield a usable address.
static void AddShortcut(std::vector<Bookmark>& items, unsigned int parent, const fs::path& file,
        const std::string& data) {
    UINT type = ShortcutType(file);
    std::wstring address;
    if (type == ShellShortcut) {
        address = ReadShellLink(data);
    } else if (type == WebLocation || type == InternetLocation) {
        address = LinkAddress(ReadLocation(data));
    } else {
        address = LinkAddress(ReadLinkText(data, type == DesktopLink));
    }
    if (!address.empty()) {
        CheckData(items.size() < MaximumEntries);
        unsigned int id = static_cast<unsigned int>(items.size()) + 1;
        items.push_back(Bookmark{ address, file.stem().native(), id, parent });
    }
}

/// Assigns a temporary folder ID for child entries in the incoming tree.
static unsigned int AddFolder(std::vector<Bookmark>& items, unsigned int parent, const std::wstring& name) {
    CheckData(items.size() < MaximumEntries && !name.empty());
    unsigned int id = static_cast<unsigned int>(items.size()) + 1;
    items.push_back(Bookmark{ L"", name, id, parent, true });
    return id;
}

/// Imports the selected folder and its descendants, skipping reparse points and Apple metadata.
static void ReadFolder(std::vector<Bookmark>& items, unsigned int parent, const fs::path& path,
        unsigned int depth) {
    CheckData(depth < 60);
    std::wstring title = path.filename().native();
    if (title.empty()) {
        title = path.root_name().native();
    }
    unsigned int folder = AddFolder(items, parent, title);
    for (const fs::directory_entry& entry : fs::directory_iterator(path)) {
        const fs::path& file = entry.path();
        DWORD flags = GetFileAttributesW(file.c_str());
        if (flags == INVALID_FILE_ATTRIBUTES) {
            winrt::throw_last_error();
        }
        if (flags & FILE_ATTRIBUTE_REPARSE_POINT || file.filename().native().starts_with(L"._")) {
            continue;
        }
        if (flags & FILE_ATTRIBUTE_DIRECTORY) {
            ReadFolder(items, folder, file, depth + 1);
        } else if (ShortcutType(file) != ShortcutCount) {
            AddShortcut(items, folder, file, ReadFileData(file, MaximumShortcutBytes));
        }
    }
}

/// Rebuilds folders from ZIP entry paths and reads supported shortcuts directly into memory.
/// Rejects unsafe paths and limits both individual entries and the total amount of decompressed data.
static void ReadArchive(std::vector<Bookmark>& items, FolderIndex& folders, const fs::path& path) {
    std::string data = ReadFileData(path, MaximumArchiveBytes);
    mz_zip_archive zip = {};
    CheckData(mz_zip_reader_init_mem(&zip, data.data(), data.size(), 0) != 0);
    ZipHandle handle(&zip, mz_zip_end);
    size_t total = 0;
    mz_uint count = mz_zip_reader_get_num_files(&zip);
    CheckData(count <= MaximumEntries);
    for (mz_uint index = 0; index < count; ++index) {
        mz_zip_archive_file_stat info = {};
        CheckData(mz_zip_reader_file_stat(&zip, index, &info) != 0);
        mz_uint length = mz_zip_reader_get_filename(&zip, index, nullptr, 0);
        CheckData(length > 1 && length <= 32768);
        std::string raw(length, '\0');
        CheckData(mz_zip_reader_get_filename(&zip, index, raw.data(), length) == length);
        raw.pop_back();
        CheckData(raw.find('\0') == raw.npos);
        std::wstring name = DecodeText(raw, CP_OEMCP);
        std::replace(name.begin(), name.end(), L'\\', L'/');
        CheckData(!name.starts_with(L'/') && name.find(L':') == name.npos && name.find(L'\0') == name.npos);
        fs::path file(name);
        if (name.starts_with(L"__MACOSX/") || file.filename().native().starts_with(L"._")) {
            continue;
        }
        if (!info.m_is_directory && ShortcutType(file) == ShortcutCount) {
            continue;
        }
        unsigned int parent = 0;
        unsigned int depth = 0;
        size_t start = 0;
        while (start < name.size()) {
            size_t end = name.find(L'/', start);
            if (end == name.npos && !info.m_is_directory) {
                break;
            }
            std::wstring part = name.substr(start, end - start);
            start = end == name.npos ? name.size() : end + 1;
            if (part.empty() || part == L".") {
                continue;
            }
            CheckData(part != L".." && ++depth < 60);
            std::wstring key = part;
            CharUpperBuffW(key.data(), static_cast<DWORD>(key.size()));
            unsigned int& folder = folders[std::make_pair(parent, key)];
            if (!folder) {
                folder = AddFolder(items, parent, part);
            }
            parent = folder;
        }
        if (!info.m_is_directory) {
            CheckData(info.m_uncomp_size <= MaximumShortcutBytes);
            total += static_cast<size_t>(info.m_uncomp_size);
            CheckData(total <= MaximumArchiveBytes);
            std::string bytes(static_cast<size_t>(info.m_uncomp_size), '\0');
            CheckData(mz_zip_reader_extract_to_mem(&zip, index, bytes.data(), bytes.size(), 0) != 0);
            AddShortcut(items, parent, file, bytes);
        }
    }
}

/// Stages all selected sources in a working copy and applies the changes only if every import succeeds.
bool BookmarkFiles::Import(BookmarkManager& bookmarks, unsigned int folder, size_t& added,
        bool& folderFull) const {
    added = 0;
    folderFull = false;
    try {
        BookmarkManager staged = bookmarks;
        staged.BeginEdit();
        unsigned int parent = selected ? folder : 0;
        std::vector<Bookmark> incoming;
        FolderIndex folders;
        for (const std::wstring& path : paths) {
            const wchar_t* extension = PathFindExtensionW(path.c_str());
            size_t count = 0;
            if (target == Target::Folder) {
                ReadFolder(incoming, 0, path, 0);
            } else if (!_wcsicmp(extension, L".xml")) {
                if (!staged.ImportXml(path, count, &folderFull, parent)) {
                    return false;
                }
            } else if (!_wcsicmp(extension, L".json")) {
                if (!staged.ImportFirefox(path, count, &folderFull, parent)) {
                    return false;
                }
            } else if (!_wcsicmp(extension, L".zip")) {
                ReadArchive(incoming, folders, path);
            } else {
                CheckData(ShortcutType(path) != ShortcutCount);
                AddShortcut(incoming, 0, path, ReadFileData(path, MaximumShortcutBytes));
            }
            added += count;
        }
        if (!incoming.empty()) {
            size_t count = 0;
            if (!staged.ImportTree(incoming, parent, count, &folderFull)) {
                return false;
            }
            added += count;
        }
        if (staged.Revision() != bookmarks.Revision()) {
            bookmarks = std::move(staged);
        }
        return true;
    } catch (const winrt::hresult_error& error) {
        return ShortcutFailure(L"Import bookmarks", error.code());
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        return ShortcutFailure(L"Import bookmarks", E_FAIL);
    }
}

/// Writes a branch to disk or ZIP, sharing the name set across folders when flattening the tree.
/// Returns the number of shortcuts written, excluding folder entries.
static size_t WriteBranch(const BookmarkChildren& children, unsigned int parent, const fs::path& directory,
        UINT format, bool flat, mz_zip_archive* zip, std::set<std::wstring>& names) {
    BookmarkChildren::const_iterator entries = children.find(parent);
    if (entries == children.end()) {
        return 0;
    }
    size_t count = 0;
    for (const Bookmark* item : entries->second) {
        if (item->folder && flat) {
            count += WriteBranch(children, item->id, directory, format, true, zip, names);
            continue;
        }
        if (!item->folder && item->url.empty()) {
            continue;
        }
        fs::path name = ShortcutName(*item, format);
        fs::path file;
        if (zip) {
            file = directory / AvailableDownloadName({}, name, {}, nullptr, &names);
        } else {
            std::wstring path;
            winrt::check_hresult(BuildDownloadPath(directory, name, path));
            file = path;
        }
        std::string bytes;
        if (!item->folder) {
            bytes = ShortcutData(*item, format);
            CheckData(bytes.size() <= MaximumShortcutBytes);
        }
        if (zip) {
            std::string entry = winrt::to_string(file.generic_wstring());
            if (item->folder) {
                entry += '/';
            }
            mz_bool written = mz_zip_writer_add_mem(zip, entry.c_str(), bytes.data(), bytes.size(),
                MZ_DEFAULT_LEVEL);
            CheckData(written != 0);
            CheckData(zip->m_archive_size <= MaximumArchiveBytes);
        } else if (item->folder) {
            winrt::check_bool(CreateDirectoryW(file.c_str(), nullptr));
        } else {
            WriteFileData(file, bytes, false);
        }
        if (item->folder) {
            std::set<std::wstring> nested;
            count += WriteBranch(children, item->id, file, format, false, zip, nested);
        } else {
            ++count;
        }
    }
    return count;
}

/// Finishes the ZIP archive in memory before opening the destination file for writing.
static size_t ExportArchive(const BookmarkChildren& children, const fs::path& path, UINT format, bool flat) {
    mz_zip_archive zip = {};
    CheckData(mz_zip_writer_init_heap(&zip, 0, 0) != 0);
    ZipHandle handle(&zip, mz_zip_end);
    std::set<std::wstring> names;
    size_t count = WriteBranch(children, 0, {}, format, flat, &zip, names);
    void* bytes = nullptr;
    size_t size = 0;
    CheckData(mz_zip_writer_finalize_heap_archive(&zip, &bytes, &size) != 0);
    std::unique_ptr<void, decltype(&mz_free)> data(bytes, mz_free);
    CheckData(size <= MaximumArchiveBytes);
    std::string_view contents(static_cast<const char*>(bytes), size);
    WriteFileData(path, contents, true);
    return count;
}

/// Formats the first path and the number of additional selections for the status bar.
std::wstring BookmarkFiles::Location() const {
    std::wstring location = paths.front();
    if (paths.size() > 1) {
        location += L" (+" + std::to_wstring(paths.size() - 1) + L")";
    }
    return location;
}

/// Writes a shortcut, XML file, ZIP archive or folder tree and prepares the result for the status bar.
HRESULT BookmarkFiles::Export(const BookmarkManager& bookmarks, std::span<const unsigned int> selection,
        std::wstring& detail) const {
    try {
        const std::wstring& path = paths.front();
        size_t written = 0;
        if (!selected) {
            selection = {};
        }
        if (target == Target::Shortcut) {
            Bookmark item;
            item.title = fs::path(path).stem().native();
            item.url = address;
            WriteFileData(path, ShortcutData(item, format), true);
            written = 1;
        } else if (target == Target::Xml) {
            winrt::check_hresult(bookmarks.ExportXml(path, selection, &written));
        } else {
            BookmarkChildren children = bookmarks.ExportChildren(selection);
            if (target == Target::Zip) {
                written = ExportArchive(children, path, format, flat);
            } else {
                std::set<std::wstring> names;
                written = WriteBranch(children, 0, path, format, flat, nullptr, names);
            }
        }
        detail = T(TXT_EXPORT_BOOKMARKS);
        detail += L" (" + std::to_wstring(written) + L")   " + path;
        if (target == Target::Folder || target == Target::Zip) {
            detail += L"   *";
            detail += ShortcutExtensions[format];
        }
        return S_OK;
    } catch (const winrt::hresult_error& error) {
        detail = error.message();
        return error.code();
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
        return E_FAIL;
    }
}
