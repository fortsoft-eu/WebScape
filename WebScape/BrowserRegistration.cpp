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

#include "BrowserRegistration.h"
#include "WebScape.h"
#include "UserChoiceHash.h"
#include "resource.h"
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <sddl.h>
#include <vector>

struct BrowserAssociation {
    const wchar_t* name;
    const wchar_t* program;
    const wchar_t* parent;
};

struct AssociationBackup {
    HKEY key = nullptr;
    bool created = false;
    bool applied = false;
    std::wstring original;
    std::wstring staged;
};

static const wchar_t BrowserProgram[] = PRODUCT_NAME L".URL";
static const wchar_t HtmlProgram[] = PRODUCT_NAME L".HTML";
static const wchar_t XhtmlProgram[] = PRODUCT_NAME L".XHTML";
static const wchar_t MhtmlProgram[] = PRODUCT_NAME L".MHTML";
static const wchar_t* const MhtmlExtensions[] = { L".mht", L".mhtml" };
static const wchar_t BrowserClient[] = L"Software\\Clients\\StartMenuInternet\\" PRODUCT_NAME L".exe";
static const BrowserAssociation Associations[] = {
    BrowserAssociation{
        L"http",
        BrowserProgram,
        L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\"
    }, BrowserAssociation{
        L"https",
        BrowserProgram,
        L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\"
    }, BrowserAssociation{
        L".htm",
        HtmlProgram,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\"
    }, BrowserAssociation{
        L".html",
        HtmlProgram,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\"
    }, BrowserAssociation{
        L".xhtml",
        XhtmlProgram,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\"
    }
};

/// Records an error while registering the application with Windows.
static void RegistrationDiagnostic(const wchar_t* operation, DWORD error) {
    if (error != ERROR_SUCCESS) {
        wchar_t message[256] = {};
        swprintf_s(message, PRODUCT_NAME L": %s failed: 0x%08X\n", operation,
            static_cast<unsigned int>(error));
        OutputDebugStringW(message);
    }
}

/// Obtains the executable path used for browser registration.
static DWORD ModulePath(std::wstring& path) {
    path.resize(32768);
    DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!length) {
        return GetLastError();
    }
    if (length >= path.size()) {
        return ERROR_INSUFFICIENT_BUFFER;
    }
    path.resize(length);
    return ERROR_SUCCESS;
}

/// Checks whether the application is running from a removable volume.
static bool IsRemovableRegistrationVolume(const std::wstring& executable) {
    std::wstring volume(executable.size() + 1, L'\0');
    DWORD length = static_cast<DWORD>(volume.size());
    if (!GetVolumePathNameW(executable.c_str(), volume.data(), length)) {
        RegistrationDiagnostic(L"Identify the browser registration volume", GetLastError());
        return false;
    }
    UINT type = GetDriveTypeW(volume.c_str());
    return type == DRIVE_REMOVABLE || type == DRIVE_CDROM;
}

/// Reports whether the current browser installation can be registered.
bool CanRegisterBrowser() {
    std::wstring path;
    DWORD error = ModulePath(path);
    return error == ERROR_SUCCESS && !IsRemovableRegistrationVolume(path);
}

/// Retrieves the Windows user SID for the registration operation.
DWORD GetRegistrationUserSid(std::wstring& sid) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return GetLastError();
    }
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    DWORD error = GetLastError();
    if (error != ERROR_INSUFFICIENT_BUFFER) {
        CloseHandle(token);
        return error;
    }
    std::vector<BYTE> bytes(size);
    if (!GetTokenInformation(token, TokenUser, bytes.data(), size, &size)) {
        error = GetLastError();
        CloseHandle(token);
        return error;
    }
    CloseHandle(token);
    PTOKEN_USER user = reinterpret_cast<PTOKEN_USER>(bytes.data());
    PWSTR text = nullptr;
    if (!ConvertSidToStringSidW(user->User.Sid, &text)) {
        return GetLastError();
    }
    sid = text;
    LocalFree(text);
    return ERROR_SUCCESS;
}

/// Starts the browser registration operation in a separate process.
DWORD LaunchBrowserRegistration(HWND owner, HANDLE& process) {
    std::wstring path;
    DWORD error = ModulePath(path);
    std::wstring sid;
    if (error == ERROR_SUCCESS) {
        error = GetRegistrationUserSid(sid);
    }
    if (error != ERROR_SUCCESS) {
        return error;
    }
    std::wstring parameters = std::wstring(REGISTER_BROWSER_ARGUMENT) + L" \"" + sid + L"\"";
    SHELLEXECUTEINFOW action = {};
    action.cbSize = sizeof(action);
    action.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    action.hwnd = owner;
    action.lpVerb = L"runas";
    action.lpFile = path.c_str();
    action.lpParameters = parameters.c_str();
    action.nShow = SW_HIDE;
    if (!ShellExecuteExW(&action)) {
        return GetLastError();
    }
    process = action.hProcess;
    if (process) {
        return ERROR_SUCCESS;
    }
    return ERROR_INVALID_HANDLE;
}

/// Writes a string value belonging to the browser registration.
static DWORD WriteRegistrationString(HKEY root, const std::wstring& path, const wchar_t* name,
    const std::wstring& value) {
    HKEY key = nullptr;
    LSTATUS result = RegCreateKeyExW(root, path.c_str(), 0, nullptr, 0,
        KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &key, nullptr);
    if (result == ERROR_SUCCESS) {
        DWORD size = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
        result = RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()), size);
        RegistrationDiagnostic(L"Close browser registration key", RegCloseKey(key));
    }
    return result;
}

/// Selects the localized name for a registered web document type.
static std::wstring BrowserDocumentTypeName(const std::wstring& executable, UINT typeResource) {
    return L"@" + executable + L",-" + std::to_wstring(typeResource);
}

/// Registers the application's document class and open command.
static DWORD RegisterProgram(const wchar_t* program, const std::wstring& executable, const std::wstring& icon,
    const wchar_t* name, UINT typeResource = 0) {
    std::wstring path = L"Software\\Classes\\" + std::wstring(program);
    std::wstring command = L"\"" + executable + L"\" \"%1\"";
    DWORD error = WriteRegistrationString(HKEY_LOCAL_MACHINE, path, nullptr, name);
    if (error == ERROR_SUCCESS) {
        if (typeResource == 0) {
            error = WriteRegistrationString(HKEY_LOCAL_MACHINE, path, L"URL Protocol", L"");
        } else {
            error = WriteRegistrationString(HKEY_LOCAL_MACHINE, path, L"FriendlyTypeName",
                BrowserDocumentTypeName(executable, typeResource));
        }
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, path + L"\\DefaultIcon", nullptr, icon);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, path + L"\\shell\\open\\command", nullptr,
            command);
    }
    return error;
}

/// Resolves the document icon used by the registered file association.
static std::wstring BrowserDocumentIcon(const std::wstring& library) {
    return L"\"" + library + L"\"," + std::to_wstring(HtmlDocumentIconIndex);
}

/// Registers a protocol handler only when the scheme has no existing open command.
static DWORD RegisterProtocol(const wchar_t* scheme, const wchar_t* name, const std::wstring& executable,
        const std::wstring& icon) {
    std::wstring path = std::wstring(scheme) + L"\\shell\\open\\command";
    DWORD size = 0;
    LSTATUS status = RegGetValueW(HKEY_CLASSES_ROOT, path.c_str(), nullptr, RRF_RT_ANY, nullptr, nullptr,
        &size);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        return RegisterProgram(scheme, executable, icon, name);
    }
    return status;
}

/// Publishes the browser's protocol and document capabilities to Windows.
static DWORD RegisterCapabilities(const std::wstring& executable, const std::wstring& iconLibrary) {
    std::wstring applicationIcon = L"\"" + executable + L"\",0";
    DWORD error = RegisterProgram(BrowserProgram, executable, applicationIcon, BrowserProgram);
    if (error == ERROR_SUCCESS) {
        error = RegisterProtocol(L"gopher", L"URL:" PRODUCT_NAME L" Gopher", executable, applicationIcon);
    }
    if (error == ERROR_SUCCESS) {
        error = RegisterProtocol(L"ftp", L"URL:" PRODUCT_NAME L" FTP", executable, applicationIcon);
    }
    std::wstring documentIcon = BrowserDocumentIcon(iconLibrary);
    if (error == ERROR_SUCCESS) {
        error = RegisterProgram(HtmlProgram, executable, documentIcon, L"HTML Document",
            IDS_HTML_DOCUMENT_TYPE);
    }
    if (error == ERROR_SUCCESS) {
        error = RegisterProgram(XhtmlProgram, executable, documentIcon, L"XHTML Document",
            IDS_XHTML_DOCUMENT_TYPE);
    }
    if (error == ERROR_SUCCESS) {
        error = RegisterProgram(MhtmlProgram, executable, documentIcon, L"MHTML Document",
            IDS_MHTML_DOCUMENT_TYPE);
    }
    std::wstring capabilities = std::wstring(BrowserClient) + L"\\Capabilities";
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, BrowserClient, nullptr, PRODUCT_NAME);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, std::wstring(BrowserClient) + L"\\DefaultIcon",
            nullptr, applicationIcon);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE,
            std::wstring(BrowserClient) + L"\\shell\\open\\command", nullptr, L"\"" + executable + L"\"");
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, capabilities, L"ApplicationName", PRODUCT_NAME);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, capabilities, L"ApplicationDescription",
            PRODUCT_NAME);
    }
    for (const BrowserAssociation& association : Associations) {
        if (error != ERROR_SUCCESS) {
            break;
        }
        std::wstring branch = association.name[0] == L'.' ? L"\\FileAssociations" : L"\\URLAssociations";
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, capabilities + branch,
            association.name, association.program);
    }
    for (const wchar_t* extension : MhtmlExtensions) {
        if (error != ERROR_SUCCESS) {
            break;
        }
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, capabilities + L"\\FileAssociations",
            extension, MhtmlProgram);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, capabilities + L"\\URLAssociations",
            L"gopher", BrowserProgram);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, capabilities + L"\\URLAssociations",
            L"ftp", BrowserProgram);
    }
    if (error == ERROR_SUCCESS) {
        error = WriteRegistrationString(HKEY_LOCAL_MACHINE, L"Software\\RegisteredApplications",
            PRODUCT_NAME, capabilities);
    }
    return error;
}

/// Enables the required token privilege for the registration operation.
static DWORD EnableRegistrationPrivilege(const wchar_t* name) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        return GetLastError();
    }
    TOKEN_PRIVILEGES privileges = {};
    privileges.PrivilegeCount = 1;
    DWORD error = ERROR_SUCCESS;
    if (!LookupPrivilegeValueW(nullptr, name, &privileges.Privileges[0].Luid)) {
        error = GetLastError();
    } else {
        privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        SetLastError(ERROR_SUCCESS);
        AdjustTokenPrivileges(token, FALSE, &privileges, 0, nullptr, nullptr);
        error = GetLastError();
    }
    CloseHandle(token);
    return error;
}

/// Creates the registry key used for the pending association change.
static DWORD CreateRegistrationFolder(std::wstring& path) {
    PWSTR local = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &local);
    if (FAILED(result)) {
        return HRESULT_CODE(result);
    }
    path = std::wstring(local) + L"\\" PRODUCT_PATH L"\\Registration\\";
    CoTaskMemFree(local);
    GUID identifier = {};
    result = CoCreateGuid(&identifier);
    if (FAILED(result)) {
        return HRESULT_CODE(result);
    }
    wchar_t text[40] = {};
    if (!StringFromGUID2(identifier, text, ARRAYSIZE(text))) {
        return ERROR_INSUFFICIENT_BUFFER;
    }
    path += text;
    int error = SHCreateDirectoryExW(nullptr, path.c_str(), nullptr);
    if (error == ERROR_ALREADY_EXISTS) {
        return ERROR_SUCCESS;
    }
    return error;
}

/// Removes the registry branch used for a failed or superseded registration.
static DWORD DeletePrivateRegistryTree(HKEY parent, const wchar_t* name) {
    HKEY key = nullptr;
    LSTATUS result = RegOpenKeyExW(parent, name, 0, KEY_READ, &key);
    if (result == ERROR_FILE_NOT_FOUND) {
        return ERROR_SUCCESS;
    }
    if (result != ERROR_SUCCESS) {
        return result;
    }
    while (true) {
        wchar_t child[256] = {};
        DWORD length = ARRAYSIZE(child);
        result = RegEnumKeyExW(key, 0, child, &length, nullptr, nullptr, nullptr, nullptr);
        if (result == ERROR_NO_MORE_ITEMS) {
            result = ERROR_SUCCESS;
            break;
        }
        if (result != ERROR_SUCCESS) {
            break;
        }
        result = DeletePrivateRegistryTree(key, child);
        if (result != ERROR_SUCCESS) {
            break;
        }
    }
    RegCloseKey(key);
    if (result == ERROR_SUCCESS) {
        result = RegDeleteKeyW(parent, name);
    }
    return result;
}

/// Obtains the machine identifier used for the current association format.
static DWORD GetChoiceMachineId(const std::wstring& sid, std::wstring& machine) {
    std::wstring path = L"Software\\Microsoft\\Windows\\CurrentVersion\\SystemProtectedUserData\\"
        + sid + L"\\AnyoneRead\\AppDefaults";
    DWORD version = 0;
    DWORD size = sizeof(version);
    DWORD error = RegGetValueW(HKEY_LOCAL_MACHINE, path.c_str(), L"HashVersion",
        RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY, nullptr, &version, &size);
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
        return ERROR_SUCCESS;
    }
    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (version == 0) {
        return ERROR_SUCCESS;
    }
    if (version == 1) {
        return GetLatestUserChoiceMachineId(machine);
    }
    return ERROR_NOT_SUPPORTED;
}

/// Verifies the association value before modifying the user's choice.
static DWORD ValidateOriginalChoice(HKEY parent, const BrowserAssociation& association,
    const std::wstring& sid, const std::wstring& machine) {
    bool latest = !machine.empty();
    const wchar_t* path = latest ? L"UserChoiceLatest\\ProgId" : L"UserChoice";
    const wchar_t* hashPath = latest ? L"UserChoiceLatest" : L"UserChoice";
    HKEY key = nullptr;
    DWORD error = RegOpenKeyExW(parent, path, 0, KEY_QUERY_VALUE, &key);
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
        return ERROR_SUCCESS;
    }
    if (error != ERROR_SUCCESS) {
        return error;
    }
    wchar_t program[256] = {};
    wchar_t stored[128] = {};
    DWORD size = sizeof(program);
    error = RegGetValueW(key, nullptr, L"ProgId", RRF_RT_REG_SZ, nullptr, program, &size);
    if (error == ERROR_SUCCESS) {
        size = sizeof(stored);
        error = RegGetValueW(parent, hashPath, L"Hash", RRF_RT_REG_SZ, nullptr, stored, &size);
    }
    FILETIME timestamp = {};
    if (error == ERROR_SUCCESS) {
        error = RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, nullptr, nullptr,
            nullptr, nullptr, nullptr, nullptr, nullptr, &timestamp);
    }
    RegistrationDiagnostic(L"Close original choice key", RegCloseKey(key));
    std::wstring hash;
    if (error == ERROR_SUCCESS) {
        if (latest) {
            error = GenerateLatestUserChoiceHash(association.name, sid, program, machine, timestamp, hash);
        } else {
            error = GenerateUserChoiceHash(association.name, sid, program, timestamp, hash);
        }
    }
    if (error == ERROR_SUCCESS && hash != stored) {
        error = ERROR_INVALID_DATA;
    }
    return error;
}

/// Writes the current-format user choice for a protocol or extension.
static DWORD WriteLatestChoice(HKEY hive, const BrowserAssociation& association, const std::wstring& sid,
    const std::wstring& machine) {
    HKEY choice = nullptr;
    HKEY program = nullptr;
    DWORD error = RegCreateKeyExW(hive, L"UserChoiceLatest", 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
        &choice, nullptr);
    if (error == ERROR_SUCCESS) {
        error = RegCreateKeyExW(choice, L"ProgId", 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &program, nullptr);
    }
    if (error == ERROR_SUCCESS) {
        DWORD size = static_cast<DWORD>((wcslen(association.program) + 1) * sizeof(wchar_t));
        error = RegSetValueExW(program, L"ProgId", 0, REG_SZ,
            reinterpret_cast<const BYTE*>(association.program), size);
    }
    FILETIME timestamp = {};
    if (error == ERROR_SUCCESS) {
        error = RegQueryInfoKeyW(program, nullptr, nullptr, nullptr, nullptr, nullptr,
            nullptr, nullptr, nullptr, nullptr, nullptr, &timestamp);
    }
    std::wstring hash;
    if (error == ERROR_SUCCESS) {
        error = GenerateLatestUserChoiceHash(association.name, sid, association.program, machine,
            timestamp, hash);
    }
    if (error == ERROR_SUCCESS) {
        DWORD size = static_cast<DWORD>((hash.size() + 1) * sizeof(wchar_t));
        error = RegSetValueExW(choice, L"Hash", 0, REG_SZ, reinterpret_cast<const BYTE*>(hash.c_str()), size);
    }
    if (program) {
        RegistrationDiagnostic(L"Close new choice program key", RegCloseKey(program));
    }
    if (choice) {
        RegistrationDiagnostic(L"Close new choice hash key", RegCloseKey(choice));
    }
    return error;
}

/// Writes the legacy-format user choice for a protocol or extension.
static DWORD WriteLegacyChoice(HKEY hive, const BrowserAssociation& association, const std::wstring& sid) {
    DWORD error = ERROR_SUCCESS;
    HKEY choice = nullptr;
    if (error == ERROR_SUCCESS) {
        error = RegCreateKeyExW(hive, L"UserChoice", 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &choice,
            nullptr);
    }
    if (error != ERROR_SUCCESS) {
        return error;
    }
    std::wstring program = association.program;
    DWORD size = static_cast<DWORD>((program.size() + 1) * sizeof(wchar_t));
    error = RegSetValueExW(choice, L"ProgId", 0, REG_SZ,
        reinterpret_cast<const BYTE*>(program.c_str()), size);
    for (int attempt = 0; error == ERROR_SUCCESS && attempt < 2; ++attempt) {
        FILETIME timestamp = {};
        error = RegQueryInfoKeyW(choice, nullptr, nullptr, nullptr, nullptr, nullptr,
            nullptr, nullptr, nullptr, nullptr, nullptr, &timestamp);
        std::wstring hash;
        if (error == ERROR_SUCCESS) {
            error = GenerateUserChoiceHash(association.name, sid, program, timestamp, hash);
        }
        if (error == ERROR_SUCCESS) {
            size = static_cast<DWORD>((hash.size() + 1) * sizeof(wchar_t));
            error = RegSetValueExW(choice, L"Hash", 0, REG_SZ,
                reinterpret_cast<const BYTE*>(hash.c_str()), size);
        }
        FILETIME written = {};
        if (error == ERROR_SUCCESS) {
            error = RegQueryInfoKeyW(choice, nullptr, nullptr, nullptr, nullptr, nullptr,
                nullptr, nullptr, nullptr, nullptr, nullptr, &written);
        }
        ULARGE_INTEGER before = {};
        before.LowPart = timestamp.dwLowDateTime;
        before.HighPart = timestamp.dwHighDateTime;
        ULARGE_INTEGER after = {};
        after.LowPart = written.dwLowDateTime;
        after.HighPart = written.dwHighDateTime;
        if (error != ERROR_SUCCESS || before.QuadPart / 600000000ULL == after.QuadPart / 600000000ULL) {
            break;
        }
        if (attempt == 1) {
            error = ERROR_RETRY;
        }
    }
    RegCloseKey(choice);
    return error;
}

/// Stores the browser choice in the appropriate registry entry.
static DWORD WritePrivateChoice(HKEY hive, const BrowserAssociation& association, const std::wstring& sid,
    const std::wstring& machine) {
    DWORD error = DeletePrivateRegistryTree(hive, L"UserChoiceLatest");
    if (error == ERROR_SUCCESS) {
        error = DeletePrivateRegistryTree(hive, L"UserChoice");
    }
    if (error == ERROR_SUCCESS) {
        error = WriteLegacyChoice(hive, association, sid);
    }
    if (error == ERROR_SUCCESS && !machine.empty()) {
        error = WriteLatestChoice(hive, association, sid, machine);
    }
    return error;
}

/// Prepares the registration state for the requested Windows association.
static DWORD PrepareAssociation(const BrowserAssociation& association, const std::wstring& sid,
    const std::wstring& machine, const std::wstring& folder, AssociationBackup& backup) {
    std::wstring path = std::wstring(association.parent) + association.name;
    DWORD disposition = 0;
    DWORD error = RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, REG_OPTION_BACKUP_RESTORE,
        KEY_ALL_ACCESS, nullptr, &backup.key, &disposition);
    backup.created = error == ERROR_SUCCESS && disposition == REG_CREATED_NEW_KEY;
    if (error != ERROR_SUCCESS) {
        return error;
    }
    backup.original = folder + L"\\" + association.name + L"-original.hiv";
    backup.staged = folder + L"\\" + association.name + L"-staged.hiv";
    error = ValidateOriginalChoice(backup.key, association, sid, machine);
    if (error == ERROR_SUCCESS) {
        error = RegSaveKeyExW(backup.key, backup.original.c_str(), nullptr, REG_LATEST_FORMAT);
    }
    if (error == ERROR_SUCCESS && !CopyFileW(backup.original.c_str(), backup.staged.c_str(), TRUE)) {
        error = GetLastError();
    }
    std::wstring mount = PRODUCT_NAME L"-" + folder.substr(folder.find_last_of(L'\\') + 1) + association.name;
    bool loaded = false;
    if (error == ERROR_SUCCESS) {
        error = RegLoadKeyW(HKEY_USERS, mount.c_str(), backup.staged.c_str());
        loaded = error == ERROR_SUCCESS;
    }
    HKEY hive = nullptr;
    if (error == ERROR_SUCCESS) {
        error = RegOpenKeyExW(HKEY_USERS, mount.c_str(), 0, KEY_ALL_ACCESS, &hive);
    }
    if (error == ERROR_SUCCESS) {
        error = WritePrivateChoice(hive, association, sid, machine);
        if (error == ERROR_SUCCESS) {
            error = RegFlushKey(hive);
        }
        DWORD closed = RegCloseKey(hive);
        RegistrationDiagnostic(L"Close staged association hive", closed);
        if (error == ERROR_SUCCESS) {
            error = closed;
        }
    }
    if (loaded) {
        DWORD unloaded = RegUnLoadKeyW(HKEY_USERS, mount.c_str());
        RegistrationDiagnostic(L"Unload staged association hive", unloaded);
        if (error == ERROR_SUCCESS) {
            error = unloaded;
        }
    }
    return error;
}

/// Queries the application associated with a Windows protocol or extension.
DWORD QueryBrowserDefault(bool& selected) {
    selected = false;
    for (const BrowserAssociation& association : Associations) {
        ASSOCF flags = association.name[0] == L'.' ? ASSOCF_NONE : ASSOCF_IS_PROTOCOL;
        DWORD size = 0;
        HRESULT result = AssocQueryStringW(flags, ASSOCSTR_PROGID, association.name, nullptr, nullptr, &size);
        if (FAILED(result)) {
            return HRESULT_CODE(result);
        }
        if (!size) {
            return ERROR_NO_ASSOCIATION;
        }
        std::wstring program(size, L'\0');
        result = AssocQueryStringW(flags, ASSOCSTR_PROGID, association.name, nullptr, program.data(), &size);
        if (FAILED(result)) {
            return HRESULT_CODE(result);
        }
        if (_wcsicmp(program.c_str(), association.program) != 0) {
            return ERROR_SUCCESS;
        }
    }
    selected = true;
    return ERROR_SUCCESS;
}

/// Checks whether the existing registration value matches the expected one.
static bool RegistrationValueMatches(const std::wstring& path, const wchar_t* name,
    const std::wstring& expected) {
    std::wstring current(expected.size() + 1, L'\0');
    DWORD bytes = static_cast<DWORD>(current.size() * sizeof(wchar_t));
    LSTATUS result = RegGetValueW(HKEY_LOCAL_MACHINE, path.c_str(), name,
        RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, current.data(), &bytes);
    return result == ERROR_SUCCESS && _wcsicmp(expected.c_str(), current.c_str()) == 0;
}

/// Verifies the registered description and icon of a document type.
static bool DocumentRegistrationMatches(const wchar_t* program, const std::wstring& executable,
    const std::wstring& icon, UINT typeResource) {
    std::wstring path = L"Software\\Classes\\" + std::wstring(program);
    std::wstring name = BrowserDocumentTypeName(executable, typeResource);
    return RegistrationValueMatches(path + L"\\DefaultIcon", nullptr, icon)
        && RegistrationValueMatches(path, L"FriendlyTypeName", name);
}

/// Checks whether Windows has all the requested browser associations.
static DWORD QueryDocumentRegistration(const std::wstring& iconLibrary, bool& registered) {
    DWORD error = QueryBrowserDefault(registered);
    if (error != ERROR_SUCCESS || !registered) {
        return error;
    }
    std::wstring executable;
    error = ModulePath(executable);
    std::wstring icon = BrowserDocumentIcon(iconLibrary);
    registered = error == ERROR_SUCCESS
        && DocumentRegistrationMatches(HtmlProgram, executable, icon, IDS_HTML_DOCUMENT_TYPE)
        && DocumentRegistrationMatches(XhtmlProgram, executable, icon, IDS_XHTML_DOCUMENT_TYPE)
        && DocumentRegistrationMatches(MhtmlProgram, executable, icon, IDS_MHTML_DOCUMENT_TYPE);
    std::wstring path = std::wstring(BrowserClient) + L"\\Capabilities\\FileAssociations";
    for (const wchar_t* extension : MhtmlExtensions) {
        registered = registered && RegistrationValueMatches(path, extension, MhtmlProgram);
    }
    return error;
}

/// Checks the advertised native protocols and the Gopher handler selected by Windows.
DWORD QueryBrowserRegistration(const std::wstring& iconLibrary, bool& registered) {
    DWORD error = QueryDocumentRegistration(iconLibrary, registered);
    if (error != ERROR_SUCCESS || !registered) {
        return error;
    }
    registered = false;
    std::wstring path = std::wstring(BrowserClient) + L"\\Capabilities\\URLAssociations";
    if (!RegistrationValueMatches(path, L"gopher", BrowserProgram)
            || !RegistrationValueMatches(path, L"ftp", BrowserProgram)) {
        return ERROR_SUCCESS;
    }
    std::wstring executable;
    error = ModulePath(executable);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    DWORD size = 0;
    HRESULT result = AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_EXECUTABLE, L"gopher", nullptr,
        nullptr, &size);
    if (FAILED(result) || !size) {
        return ERROR_NO_ASSOCIATION;
    }
    std::wstring current(size, L'\0');
    result = AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_EXECUTABLE, L"gopher", nullptr,
        current.data(), &size);
    if (FAILED(result)) {
        return HRESULT_CODE(result);
    }
    registered = _wcsicmp(executable.c_str(), current.c_str()) == 0;
    return ERROR_SUCCESS;
}

/// Registers the browser and applies the requested protocol and file associations.
DWORD RegisterDefaultBrowser(const std::wstring& expectedSid, const std::wstring& iconLibrary) {
    std::wstring sid;
    DWORD error = GetRegistrationUserSid(sid);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (sid != expectedSid) {
        return ERROR_BAD_USERNAME;
    }
    std::wstring executable;
    error = ModulePath(executable);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (IsRemovableRegistrationVolume(executable)) {
        return ERROR_NOT_SUPPORTED;
    }
    bool selected = false;
    QueryBrowserDefault(selected);
    if (!selected) {
        error = EnableRegistrationPrivilege(SE_BACKUP_NAME);
        if (error == ERROR_SUCCESS) {
            error = EnableRegistrationPrivilege(SE_RESTORE_NAME);
        }
    }
    if (error == ERROR_SUCCESS) {
        error = RegisterCapabilities(executable, iconLibrary);
    }
    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (selected) {
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
        return ERROR_SUCCESS;
    }
    std::wstring folder;
    if (error == ERROR_SUCCESS) {
        error = CreateRegistrationFolder(folder);
    }
    std::wstring machine;
    if (error == ERROR_SUCCESS) {
        error = GetChoiceMachineId(sid, machine);
    }
    AssociationBackup backups[ARRAYSIZE(Associations)];
    for (size_t index = 0; error == ERROR_SUCCESS && index < ARRAYSIZE(Associations); ++index) {
        error = PrepareAssociation(Associations[index], sid, machine, folder, backups[index]);
    }
    for (AssociationBackup& backup : backups) {
        if (error != ERROR_SUCCESS) {
            break;
        }
        error = RegRestoreKeyW(backup.key, backup.staged.c_str(), REG_FORCE_RESTORE);
        backup.applied = error == ERROR_SUCCESS;
    }
    if (error == ERROR_SUCCESS) {
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
        error = QueryDocumentRegistration(iconLibrary, selected);
        if (error == ERROR_SUCCESS && !selected) {
            error = ERROR_NO_ASSOCIATION;
        }
    }
    bool rollbackFailed = false;
    if (error != ERROR_SUCCESS) {
        RegistrationDiagnostic(L"Set default browser", error);
        for (size_t index = ARRAYSIZE(Associations); index > 0; --index) {
            AssociationBackup& backup = backups[index - 1];
            if (backup.applied) {
                DWORD restored = RegRestoreKeyW(backup.key, backup.original.c_str(), REG_FORCE_RESTORE);
                RegistrationDiagnostic(L"Restore original browser association", restored);
                rollbackFailed = rollbackFailed || restored != ERROR_SUCCESS;
            }
        }
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
    }
    for (size_t index = 0; index < ARRAYSIZE(Associations); ++index) {
        AssociationBackup& backup = backups[index];
        if (backup.key) {
            RegistrationDiagnostic(L"Close browser association key", RegCloseKey(backup.key));
        }
        if (error != ERROR_SUCCESS && backup.created && !rollbackFailed) {
            std::wstring path = std::wstring(Associations[index].parent) + Associations[index].name;
            DWORD deleted = RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
            RegistrationDiagnostic(L"Remove unused new association key", deleted);
            rollbackFailed = rollbackFailed || deleted != ERROR_SUCCESS;
        }
    }
    if (rollbackFailed) {
        return error | BrowserRegistrationRollbackFailed;
    }
    return error;
}
