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
#include <string>
#include <string_view>

enum class PageContent;

class MarkdownPreview {

public:
    static bool IsFile(std::wstring_view address);
    static bool IsType(std::wstring_view type);
    std::string Render(std::string_view text);

private:
    size_t HeadingLevel(std::string_view& line);
    char fence = 0;
    size_t fenceLength = 0;
    bool first = true;
};

namespace FeedPreview {

    inline constexpr size_t MaximumFeedSize = 8 * 1024 * 1024;

    bool IsFeedAddress(std::wstring_view path, std::wstring_view query, bool includeXml = false);
    bool MayBeFeed(std::string_view bytes);
    std::string Render(std::string_view bytes, const std::wstring& address, PageContent& content);
}
