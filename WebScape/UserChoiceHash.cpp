/**
 * Modifications for WebScape.
 **
 * This is open-source software licensed under the terms of the MIT License.
 *
 * Copyright (c) 2022 Danysys. <danysys.com>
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

#include "UserChoiceHash.h"
#include "HashCodec.h"
#include <bcrypt.h>
#include <wincrypt.h>
#include <winternl.h>
#include <cstring>

static const wchar_t LatestSaltZero[] =
    L"Copyright (C) Microsoft. All rights reserved {3822B7CA-C2F4-4889-B8CC-4CE39A8FB81C}";
static const wchar_t LatestSaltOne[] =
    L"Copyright (C) Microsoft. All rights reserved {D185E0A1-E265-4724-AA21-3A17B038D72E}";
static const wchar_t LatestSaltTwo[] =
    L"Copyright (C) Microsoft. All rights reserved {97B6BCF4-C367-4577-95BE-73BD3053A5E0}";

/// Exchanges the two 16-bit words of a 32-bit value.
static DWORD SwapWords(DWORD value) {
    return value >> 16 | value << 16;
}

/// Generates the legacy Windows user-choice hash for the supplied registration data.
DWORD GenerateUserChoiceHash(const std::wstring& association, const std::wstring& sid,
    const std::wstring& program, FILETIME timestamp, std::wstring& hash) {
    ULARGE_INTEGER minute = {};
    minute.LowPart = timestamp.dwLowDateTime;
    minute.HighPart = timestamp.dwHighDateTime;
    minute.QuadPart -= minute.QuadPart % 600000000ULL;
    wchar_t time[17] = {};
    swprintf_s(time, L"%08X%08X", static_cast<unsigned int>(minute.HighPart),
        static_cast<unsigned int>(minute.LowPart));
    std::wstring input = association + sid + program + time
        + L"User Choice set via Windows User Experience {D18B6DD5-6124-4341-9318-804003BAFA0B}";
    CharLowerBuffW(input.data(), static_cast<DWORD>(input.size()));
    ULONG length = static_cast<ULONG>((input.size() + 1) * sizeof(wchar_t));
    PUCHAR bytes = reinterpret_cast<PUCHAR>(input.data());
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_MD5_ALGORITHM, nullptr, 0);
    if (status < 0) {
        return RtlNtStatusToDosError(status);
    }
    DWORD md5[4] = {};
    status = BCryptHash(algorithm, nullptr, 0, bytes, length, reinterpret_cast<PUCHAR>(md5), sizeof(md5));
    NTSTATUS closed = BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status < 0) {
        return RtlNtStatusToDosError(status);
    }
    if (closed < 0) {
        return RtlNtStatusToDosError(closed);
    }
    const DWORD first[2][5] = {
        { md5[0] | 1, 0xCF98B111, 0x87085B9F, 0x12CEB96D, 0x257E1D83 },
        { md5[1] | 1, 0xA27416F5, 0xD38396FF, 0x7C932B89, 0xBFA49F69 }
    };
    const DWORD second[2][5] = {
        { md5[0] | 1, 0xEF0569FB, 0x689B6B9F, 0x79F8A395, 0xC3EFEA97 },
        { md5[1] | 1, 0xC31713DB, 0xDDCD1F0F, 0x59C3AF2D, 0x35BD1EC9 }
    };
    DWORD left = 0;
    DWORD right = 0;
    DWORD leftTotal = 0;
    DWORD rightTotal = 0;
    for (ULONG block = 0; block < length / 8; ++block) {
        for (ULONG part = 0; part < 2; ++part) {
            DWORD value = 0;
            memcpy(&value, bytes + block * 8 + part * 4, sizeof(value));
            left += value;
            left *= first[part][0];
            left = SwapWords(left) * first[part][1];
            left = SwapWords(left) * first[part][2];
            left = SwapWords(left) * first[part][3];
            left = SwapWords(left) * first[part][4];
            leftTotal += left;
            right += value;
            right = SwapWords(right) * second[part][1] + right * second[part][0];
            right = (right >> 16) * second[part][2] + right * second[part][3];
            right = SwapWords(right) * second[part][4] + right;
            rightTotal += right;
        }
    }
    DWORD result[2] = { left ^ right, leftTotal ^ rightTotal };
    DWORD size = 0;
    DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    if (!CryptBinaryToStringW(reinterpret_cast<const BYTE*>(result), sizeof(result), flags, nullptr, &size)) {
        return GetLastError();
    }
    hash.resize(size);
    BOOL encoded = CryptBinaryToStringW(reinterpret_cast<const BYTE*>(result), sizeof(result), flags,
        hash.data(), &size);
    if (!encoded) {
        return GetLastError();
    }
    hash.resize(wcslen(hash.c_str()));
    return ERROR_SUCCESS;
}

/// Reads the machine identifier used to calculate the current Windows association hash.
DWORD GetLatestUserChoiceMachineId(std::wstring& machine) {
    const wchar_t path[] = L"SOFTWARE\\Microsoft\\SQMClient";
    DWORD size = 0;
    DWORD flags = RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY;
    DWORD error = RegGetValueW(HKEY_LOCAL_MACHINE, path, L"MachineId", flags, nullptr, nullptr, &size);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    machine.resize(size / sizeof(wchar_t));
    error = RegGetValueW(HKEY_LOCAL_MACHINE, path, L"MachineId", flags, nullptr, machine.data(), &size);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    machine.resize(wcslen(machine.c_str()));
    if (machine.size() >= 2 && machine.front() == L'{' && machine.back() == L'}') {
        machine = machine.substr(1, machine.size() - 2);
    }
    if (machine.empty()) {
        return ERROR_INVALID_DATA;
    }
    return ERROR_SUCCESS;
}

/// Calculates the hash for the current Windows UserChoice association format.
DWORD GenerateLatestUserChoiceHash(const std::wstring& association, const std::wstring& sid,
    const std::wstring& program, const std::wstring& machine, FILETIME timestamp, std::wstring& hash) {
    if (machine.empty()) {
        return ERROR_INVALID_DATA;
    }
    SYSTEMTIME time = {};
    FILETIME normalized = {};
    if (!FileTimeToSystemTime(&timestamp, &time) || !SystemTimeToFileTime(&time, &normalized)) {
        return GetLastError();
    }
    wchar_t text[17] = {};
    swprintf_s(text, L"%08X%08X", static_cast<unsigned int>(normalized.dwHighDateTime),
        static_cast<unsigned int>(normalized.dwLowDateTime));
    std::wstring input;
    int order = machine.back() % 3;
    if (order == 0) {
        input = LatestSaltZero + association + text + machine + program + sid;
    } else if (order == 1) {
        input = LatestSaltOne + std::wstring(text) + association + sid + machine + program;
    } else {
        input = sid + text + LatestSaltTwo + association + machine + program;
    }
    UserChoiceLatestHash::WorkingSeeds seeds = {};
    UserChoiceLatestHash::LoadProvidedSeeds(&seeds);
    bool generated = UserChoiceLatestHash::ComputeHash(input, seeds, false, &hash, nullptr);
    if (generated) {
        return ERROR_SUCCESS;
    }
    return ERROR_INVALID_DATA;
}
