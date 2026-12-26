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
#include <vector>

struct MessageAttachment {
    std::string name;
    std::string bytes;
    std::string contentId;
    std::string mediaType;
};

class MimeMessage {

public:
    static std::string Field(std::string_view headers, std::string_view name);
    static std::string DecodeTextPart(std::string_view bytes, std::string_view type);
    static std::string DecodeWords(std::string_view text);
    static std::string Summary(std::string_view headers);
    bool Read(std::string_view message);
    const std::string& Text() const;
    bool IsHtml() const;
    const std::vector<MessageAttachment>& Attachments() const;

private:
    void ExtractImages();
    void ReadPart(std::string_view part, size_t depth);
    void Multipart(std::string_view body, const std::string& boundary, size_t depth);

    std::string plain;
    std::string html;
    std::vector<MessageAttachment> attachments;
    bool hasPlain = false;
    bool invalid = false;
    size_t parts = 0;
};
