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

#include <windows.h>
#include <filesystem>
#include <set>
#include <span>
#include <string>
#include <string_view>

class DownloadsForm;

inline constexpr size_t DownloadHeaderSize = 8192;

const wchar_t* ImageMime(std::string_view bytes);
const wchar_t* ImageExtension(std::wstring_view mime);
bool IsImageExtension(const wchar_t* extension);
std::wstring DownloadExtension(std::wstring_view mime, std::span<const BYTE> content = {});
std::wstring DownloadName(const std::wstring& name, const std::wstring& extension);
std::filesystem::path AvailableDownloadName(const std::filesystem::path& directory,
    const std::filesystem::path& name, const std::filesystem::path& confirmed = {},
    const DownloadsForm* downloads = nullptr, std::set<std::wstring>* reserved = nullptr);
HRESULT BuildDownloadPath(const std::filesystem::path& directory, const std::filesystem::path& name,
    std::wstring& path, const std::filesystem::path& confirmed = {},
    const DownloadsForm* downloads = nullptr);
bool ValidDownloadName(std::wstring_view name);
HRESULT CheckDownloadAttachment(const std::wstring& path, const std::wstring& address);
HRESULT ReadDownloadHeader(const std::wstring& path, std::wstring& extension, bool complete);
HRESULT CompleteDownloadFile(std::wstring& path, bool replace = true);
