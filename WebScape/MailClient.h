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

#include "GopherClient.h"
#include "FtpChannel.h"
#include <map>

struct NewsGroup {
    std::string name;
    size_t row = 0;
    unsigned int low = 0;
    unsigned int high = 0;
    mutable NewsStatus status = NewsStatus::ReportedEmpty;

    static bool Less(std::string_view left, std::string_view right);
    void SetAvailable(bool found) const;
};

struct NewsRange;
struct NewsArticle;
struct NewsListing;

class MailClient {

public:
    static constexpr unsigned int PageSize = 50;

    MailClient(GopherClient& transfer, const NativeAddress& target, const SOCKET& connection);
    HRESULT Fetch(HANDLE file);
    static HRESULT GroupPage(GopherClient& transfer, const NativeAddress& target, MailClient* mail = nullptr);

private:
    struct ImapReply {
        std::string line;
        std::string literal;
    };

    struct ImapFolder {
        std::string path;
        std::string name;
        unsigned int validity = 0;
        unsigned int uid = 0;
        unsigned int count = 0;
        unsigned int first = 0;
        unsigned int last = 0;
        bool found = false;
        size_t listingSize = 0;
        std::map<std::string, std::string> children;
        std::map<unsigned int, std::string> rows;
    };

    HRESULT ImapLogin();
    HRESULT ImapCommand(std::string_view command, std::vector<char>* password = nullptr,
        ImapFolder* listing = nullptr);
    HRESULT ReadFolder(ImapFolder& folder, const ImapReply& entry);
    HRESULT ReadSummary(ImapFolder& folder, ImapReply& entry);
    HRESULT ImapLiteral(ImapReply& reply, size_t limit);
    HRESULT Imap(HANDLE file);
    HRESULT ImapFolders(ImapFolder& folder, std::string& page);
    HRESULT Examine(ImapFolder& folder);
    HRESULT ImapList(ImapFolder& folder, std::string& page);
    HRESULT ImapMessage(const ImapFolder& folder, HANDLE file);
    bool ImapPath(ImapFolder& folder) const;
    HRESULT Command(std::string_view command);
    HRESULT Block(std::string& data, size_t limit);
    HRESULT Capabilities();
    HRESULT Login();
    HRESULT Password();
    HRESULT Pop(HANDLE file);
    HRESULT PopList(const std::map<unsigned int, std::string>& identifiers);
    HRESULT Groups();
    HRESULT SendGroupChecks(size_t first, size_t end, std::deque<size_t>& pending);
    HRESULT CheckGroup(const NewsGroup& group);
    HRESULT VerifyGroup(const NewsGroup& group);
    HRESULT ReadOverview(const std::string& group, const NewsRange& range,
        std::map<unsigned int, NewsArticle>* articles = nullptr);
    HRESULT ReadArticles(const std::string& group, const NewsRange& range,
        std::map<unsigned int, NewsArticle>* articles = nullptr);
    HRESULT News(HANDLE file);
    HRESULT GroupHeader(const std::string& group, const NewsRange& range);
    HRESULT Articles(const std::string& group);
    HRESULT PublishArticle(NewsListing& listing, NewsArticle& article, const std::string& path);
    HRESULT ShowMessage(HANDLE file);
    HRESULT RenderMessage(HANDLE file, const std::string& raw);
    HRESULT FinishList(std::string& page, unsigned int first, unsigned int low);
    HRESULT AddMessage(std::string& page, const std::string& path, const std::string& summary) const;

    GopherClient& transfer;
    const NativeAddress& target;
    FtpChannel channel;
    std::string base;
    std::string response;
    std::vector<ImapReply> replies;
    unsigned int tag = 0;
    bool pop;
    bool upgrade = false;
    bool expires = false;
    unsigned int code = 0;
};
