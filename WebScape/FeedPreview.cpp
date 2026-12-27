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

#include "FeedPreview.h"
#include "WebScape.h"
#include "NativeAddress.h"
#include "ImageTools.h"
#include <shlwapi.h>
#include <algorithm>
#include <charconv>
#include <stdexcept>
#include <vector>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>

using namespace NativeText;
using namespace winrt::Windows::Data::Xml::Dom;
using winrt::Windows::Storage::Streams::Buffer;

static constexpr wchar_t AtomNamespace[] = L"http://www.w3.org/2005/Atom";
static constexpr wchar_t EarlyAtomNamespace[] = L"http://purl.org/atom/ns#";
static constexpr wchar_t RdfNamespace[] = L"http://www.w3.org/1999/02/22-rdf-syntax-ns#";
static constexpr wchar_t RssNamespace[] = L"http://purl.org/rss/1.0/";
static constexpr wchar_t ContentNamespace[] = L"http://purl.org/rss/1.0/modules/content/";
static constexpr wchar_t DublinCore[] = L"http://purl.org/dc/elements/1.1/";
static constexpr size_t FeedPageSize = 50;

static constexpr char FeedStyle[] = R"CSS(
* { box-sizing: border-box; }
body#rss {
    margin: 0;
    padding: 10px 1%;
    max-width: none;
    font: 10pt/1.35 monospace;
    overflow-wrap: anywhere;
}
header, article { border: 1px solid color-mix(in srgb, currentColor 42%, transparent); }
header, h2 { background: color-mix(in srgb, currentColor 6%, transparent); }
header { padding: 7px 10px; margin-bottom: 10px; }
h1, h2 { margin: 0; font-size: 1em; }
h1 { font-size: 1.2em; }
header p { margin: 4px 0 0 2ch; }
section { display: none; }
section:target, body:not(:has(> section:target)) > section:first-of-type { display: block; }
nav { display: flex; flex-wrap: wrap; align-items: baseline; gap: 0 1ch; padding: 5px 0; }
nav a, nav strong { padding: 3px 0.5ch; }
nav strong { text-decoration: underline; }
nav span { margin-right: 1ch; }
main {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(min(100%, 76ch), 1fr));
    align-items: start;
    gap: 10px;
}
article { min-width: 0; }
h2 { padding: 6px 9px; }
h2 span { font-weight: normal; }
a { color: var(--link); text-decoration: none; }
a:visited { color: var(--visited); }
a:hover, a:focus-visible { text-decoration: underline; }
.item-desc { padding: 8px 10px; white-space: pre-wrap; tab-size: 4; }
.item-enclosure { padding: 4px 10px; }
small { font-weight: normal; }
footer { display: flex; flex-wrap: wrap; gap: 4px 2ch; padding: 6px 10px; font-size: 92%; }
footer span { margin-inline-start: auto; }
)CSS";

struct FeedItem {
    std::string title;
    std::string description;
    std::wstring link;
    std::wstring author;
    std::wstring date;
    std::vector<std::wstring> enclosures;
    bool markdownLink = false;
    bool mediaEnclosure = false;
};

/// Checks the article path without mistaking a hostname, query or fragment for a filename.
bool MarkdownPreview::IsFile(std::wstring_view address) {
    std::wstring_view path = address.substr(0, address.find_first_of(L"?#"));
    size_t scheme = path.find(L"://");
    if (scheme != path.npos && path.find(L'/', scheme + 3) == path.npos) {
        return false;
    }
    size_t dot = path.rfind(L'.');
    if (dot == path.npos) {
        return false;
    }
    std::wstring_view extension = path.substr(dot);
    return extension.size() == 3 && _wcsnicmp(extension.data(), L".md", 3) == 0
        || extension.size() == 9 && _wcsnicmp(extension.data(), L".markdown", 9) == 0;
}

/// Accepts a Markdown media type with optional parameters.
bool MarkdownPreview::IsType(std::wstring_view type) {
    type = type.substr(0, type.find_first_of(L"; \t"));
    return type.size() == 13 && _wcsnicmp(type.data(), L"text/markdown", 13) == 0
        || type.size() == 15 && _wcsnicmp(type.data(), L"text/x-markdown", 15) == 0;
}

/// Recognizes ATX headings outside indented and fenced code, including across response chunks.
size_t MarkdownPreview::HeadingLevel(std::string_view& line) {
    size_t indent = line.find_first_not_of(' ');
    if (indent > 3) {
        return 0;
    }
    std::string_view content = line.substr(indent);
    char marker = content.front();
    if (marker == '`' || marker == '~') {
        size_t count = std::min(content.find_first_not_of(marker), content.size());
        std::string_view rest = content.substr(count);
        if (!fence && count >= 3 && (marker != '`' || rest.find('`') == rest.npos)) {
            fence = marker;
            fenceLength = count;
        } else if (marker == fence
                && count >= fenceLength
                && rest.find_first_not_of(" \t") == rest.npos) {
            fence = 0;
        }
        return 0;
    }
    if (fence || marker != '#') {
        return 0;
    }
    size_t level = content.find_first_not_of('#');
    if (level > 6 || content[level] != ' ' && content[level] != '\t') {
        return 0;
    }
    content.remove_prefix(level);
    content = content.substr(0, content.find_last_not_of(" \t") + 1);
    size_t end = content.find_last_not_of('#');
    if (end != content.npos && (content[end] == ' ' || content[end] == '\t')) {
        content = content.substr(0, content.find_last_not_of(" \t", end) + 1);
    }
    size_t start = content.find_first_not_of(" \t");
    if (start == content.npos) {
        return 0;
    }
    line = content.substr(start);
    return level;
}

/// Adds only fixed emphasis tags and keeps all publisher text literal.
std::string MarkdownPreview::Render(std::string_view text) {
    if (first && text.starts_with("\xEF\xBB\xBF")) {
        text.remove_prefix(3);
    }
    first = false;
    std::string result;
    while (!text.empty()) {
        size_t end = text.find_first_of("\r\n");
        std::string_view line = text.substr(0, end);
        size_t level = HeadingLevel(line);
        if (level == 1) {
            result += "<strong><u>" + Escape(line) + "</u></strong>";
        } else if (level) {
            result += "<strong>" + Escape(line) + "</strong>";
        } else {
            result += Escape(line);
        }
        if (result.size() > MaximumPageSize) {
            throw std::length_error("Markdown preview exceeds the document limit.");
        }
        if (end == text.npos) {
            break;
        }
        text.remove_prefix(end);
        size_t length = text.starts_with("\r\n") ? 2 : 1;
        result += text.substr(0, length);
        text.remove_prefix(length);
    }
    return result;
}

/// Holds possible XML documents until the root can be checked without flashing the raw markup.
bool FeedPreview::MayBeFeed(std::string_view bytes) {
    if (HasUtf16Bom(bytes)) {
        return true;
    }
    if (bytes.starts_with("\xEF\xBB\xBF")) {
        bytes.remove_prefix(3);
    }
    size_t start = bytes.find_first_not_of(" \t\r\n");
    if (start == bytes.npos) {
        return !bytes.empty() && bytes.size() < MaximumLineSize;
    }
    bytes.remove_prefix(start);
    if (!bytes.starts_with('<')) {
        return false;
    }
    if (bytes.starts_with("<?") || bytes.starts_with("<!--")) {
        return true;
    }
    size_t end = bytes.find_first_of(" \t\r\n/>");
    if (end == bytes.npos) {
        return bytes.size() < MaximumLineSize;
    }
    std::string_view name = bytes.substr(1, end - 1);
    name.remove_prefix(name.find(':') + 1);
    return name == "feed" || name == "rss" || name == "RDF";
}

/// Matches vocabulary names independently of the prefix chosen by the publisher.
static std::wstring NodeNamespace(const IXmlNode& node) {
    return std::wstring(winrt::unbox_value_or<winrt::hstring>(node.NamespaceUri(), L""));
}

/// Reads the local part of an XML element name.
static std::wstring ElementName(const IXmlNode& node) {
    std::wstring name(node.NodeName());
    return name.substr(name.find(L':') + 1);
}

/// Removes surrounding XML whitespace without losing paragraph breaks in the content.
static std::wstring FeedText(const IXmlNode& node) {
    winrt::hstring text = node.InnerText();
    std::wstring_view value(text);
    size_t first = value.find_first_not_of(L" \t\r\n");
    if (first == value.npos) {
        return {};
    }
    return std::wstring(value.substr(first, value.find_last_not_of(L" \t\r\n") - first + 1));
}

/// Finds the end of a tag without treating a quoted attribute value as markup.
static size_t FeedTagEnd(std::string_view text, size_t position) {
    for (; position < text.size(); ++position) {
        char ch = text[position];
        if (ch == '>') {
            return position;
        }
        if (ch == '"' || ch == '\'') {
            position = text.find(ch, position + 1);
            if (position == text.npos) {
                break;
            }
        }
    }
    return text.npos;
}

/// Keeps character references in HTML text while escaping literal markup in the preview.
static void AppendFeedText(std::string& result, std::string_view text) {
    while (!text.empty()) {
        size_t start = text.find('&');
        result += Escape(text.substr(0, start));
        if (start == text.npos) {
            break;
        }
        text.remove_prefix(start + 1);
        size_t end = text.substr(0, 33).find_first_not_of(
            "#0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
        if (end != text.npos && end && text[end] == ';') {
            result += '&';
            result.append(text.substr(0, end + 1));
            text.remove_prefix(end + 1);
        } else {
            result += "&amp;";
        }
    }
}

/// Extracts display text locally, without loading HTML into a second browser engine.
static std::string FeedDisplayText(const IXmlNode& node, bool html) {
    constexpr std::string_view initials = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ!?";
    std::string source = Utf8(FeedText(node));
    if (!html) {
        return Escape(source);
    }
    std::string result;
    std::string_view text(source);
    std::string hidden;
    while (!text.empty()) {
        size_t start = text.find('<');
        if (hidden.empty()) {
            AppendFeedText(result, text.substr(0, start));
        }
        if (start == text.npos) {
            break;
        }
        text.remove_prefix(start);
        if (hidden.empty() && text.starts_with("<!--")) {
            size_t end = text.find("-->", 4);
            if (end == text.npos) {
                break;
            }
            text.remove_prefix(end + 3);
            continue;
        }
        text.remove_prefix(1);
        bool closing = text.starts_with('/');
        if (closing) {
            text.remove_prefix(1);
        }
        if (!hidden.empty() && !closing) {
            continue;
        }
        if (text.empty() || initials.find(text.front()) == initials.npos) {
            if (hidden.empty()) {
                result += closing ? "&lt;/" : "&lt;";
            }
            continue;
        }
        size_t length = text.find_first_of(" \t\r\n\f/><");
        std::string tag(text.substr(0, length));
        for (char& ch : tag) {
            if (ch >= 'A' && ch <= 'Z') {
                ch = static_cast<char>(ch + 'a' - 'A');
            }
        }
        if (!hidden.empty() && tag != hidden) {
            continue;
        }
        size_t end = FeedTagEnd(text, length);
        if (end == text.npos) {
            if (hidden.empty()) {
                result += closing ? "&lt;/" : "&lt;";
                AppendFeedText(result, text);
            }
            break;
        }
        text.remove_prefix(end + 1);
        if (!hidden.empty()) {
            hidden.clear();
        } else if (!closing && (tag == "script" || tag == "style" || tag == "template")) {
            hidden = tag;
        } else if (tag == "p"
                || tag == "br"
                || tag == "div"
                || tag == "li"
                || tag == "tr"
                || tag.size() == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6') {
            if (!result.empty() && !result.ends_with('\n')) {
                result += "\r\n";
            }
        }
    }
    size_t last = result.find_last_not_of(" \t\r\n");
    result.resize(last + 1);
    result.erase(0, result.find_first_not_of(" \t\r\n"));
    return result;
}

/// Resolves relative references at their XML base, preserving absolute native protocol URLs.
static std::wstring FeedAddress(const std::wstring& base, const std::wstring& link) {
    if (link.empty() || link.size() > MaximumAddressLength) {
        return {};
    }
    size_t separator = link.find_first_of(L":/?#");
    if (separator != link.npos && link[separator] == L':') {
        return link;
    }
    DWORD length = static_cast<DWORD>(std::min(MaximumAddressLength, base.size() + link.size() * 3 + 8));
    std::wstring address(length, L'\0');
    HRESULT result = UrlCombineW(base.c_str(), link.c_str(), address.data(), &length, 0);
    if (FAILED(result)) {
        return {};
    }
    address.resize(length);
    return address;
}

/// Applies the base inherited by links in the channel, item or individual field.
static std::wstring FeedBase(const XmlElement& element, const std::wstring& parent) {
    winrt::hstring base = element.GetAttribute(L"xml:base");
    if (base.empty()) {
        return parent;
    }
    return FeedAddress(parent, std::wstring(base));
}

/// Reads a person's display name without concatenating the URI and email address.
static std::wstring AtomAuthor(const XmlElement& author, const std::wstring& vocabulary) {
    for (const IXmlNode& child : author.ChildNodes()) {
        if (child.NodeType() == NodeType::ElementNode
                && ElementName(child) == L"name"
                && NodeNamespace(child) == vocabulary) {
            return FeedText(child);
        }
    }
    return {};
}

/// Records a podcast episode only for audio and video enclosures.
static void AddFeedEnclosure(FeedItem& item, const XmlElement& element, std::wstring url) {
    winrt::hstring type = element.GetAttribute(L"type");
    if (_wcsnicmp(type.c_str(), L"audio/", 6) == 0 || _wcsnicmp(type.c_str(), L"video/", 6) == 0) {
        item.mediaEnclosure = true;
    }
    item.enclosures.push_back(std::move(url));
}

/// Selects the article rather than the feed's self link and keeps enclosures separate.
static void ReadAtomLink(const XmlElement& element, const std::wstring& base, FeedItem& item) {
    winrt::hstring relation = element.GetAttribute(L"rel");
    std::wstring target(element.GetAttribute(L"href"));
    std::wstring link = FeedAddress(FeedBase(element, base), target);
    if (relation == L"enclosure" && !link.empty()) {
        AddFeedEnclosure(item, element, std::move(link));
    } else if (item.link.empty() && (relation.empty() || relation == L"alternate")) {
        item.link = std::move(link);
        item.markdownLink = MarkdownPreview::IsType(element.GetAttribute(L"type"));
    }
}

/// Collects direct channel or entry fields without mixing in nested items or media metadata.
static FeedItem ReadFeedItem(const XmlElement& element, const std::wstring& vocabulary,
        const std::wstring& base, bool atom) {
    FeedItem item;
    bool plainText = false;
    bool markdownContent = false;
    std::wstring permalink;
    for (IXmlNode child = element.FirstChild(); child; child = child.NextSibling()) {
        if (child.NodeType() != NodeType::ElementNode) {
            continue;
        }
        std::wstring name = ElementName(child);
        std::wstring space = NodeNamespace(child);
        if (!atom && space == ContentNamespace && name == L"encoded") {
            item.description = FeedDisplayText(child, true);
            continue;
        }
        if (!atom && space == DublinCore) {
            if (name == L"creator") {
                item.author = FeedText(child);
            } else if (name == L"date") {
                item.date = FeedText(child);
            }
            continue;
        }
        if (space != vocabulary) {
            continue;
        }
        XmlElement field = child.as<XmlElement>();
        if (name == L"title") {
            item.title = FeedDisplayText(child, atom && field.GetAttribute(L"type") == L"html");
        } else if (name == L"link") {
            if (atom) {
                ReadAtomLink(field, base, item);
            } else {
                item.link = FeedAddress(FeedBase(field, base), FeedText(child));
            }
        } else if (name == L"author") {
            if (atom) {
                item.author = AtomAuthor(field, vocabulary);
            } else {
                item.author = FeedText(child);
            }
        } else if (atom) {
            if (name == L"published" || name == L"issued" || name == L"updated" && item.date.empty()) {
                item.date = FeedText(child);
            } else if (name == L"content"
                    || item.description.empty() && (name == L"summary" || name == L"subtitle")) {
                winrt::hstring type = field.GetAttribute(L"type");
                std::wstring_view format(type);
                format = format.substr(0, format.find_first_of(L"; \t"));
                bool html = format == L"html" || format == L"text/html";
                bool markdown = MarkdownPreview::IsType(format);
                bool plain = format.empty() || format == L"text" || format == L"text/plain" || markdown;
                if (plain || html || format == L"xhtml") {
                    std::string content = plain ? Utf8(child.InnerText()) : FeedDisplayText(child, html);
                    if (content.find_first_not_of(" \t\r\n") != content.npos) {
                        item.description = std::move(content);
                        plainText = plain;
                        markdownContent = markdown;
                    }
                }
            }
        } else if (name == L"description" && item.description.empty()) {
            item.description = FeedDisplayText(child, true);
        } else if (name == L"pubDate") {
            item.date = FeedText(child);
        } else if (name == L"guid" && field.GetAttribute(L"isPermaLink") != L"false") {
            permalink = FeedText(child);
        } else if (name == L"enclosure") {
            std::wstring url(field.GetAttribute(L"url"));
            if (!url.empty()) {
                std::wstring target = FeedAddress(FeedBase(field, base), url);
                if (!target.empty()) {
                    AddFeedEnclosure(item, field, std::move(target));
                }
            }
        }
    }
    if (item.link.empty() && IsSafeLink(Utf8(permalink), false)) {
        item.link = std::move(permalink);
    }
    if (plainText) {
        bool headings = markdownContent || item.markdownLink || MarkdownPreview::IsFile(item.link);
        std::string_view trim = headings ? "\r\n" : " \t\r\n";
        std::string_view text(item.description);
        size_t start = text.find_first_not_of(trim);
        size_t end = text.find_last_not_of(trim);
        text = text.substr(start, end - start + 1);
        MarkdownPreview markdown;
        item.description = headings ? markdown.Render(text) : Escape(text);
    }
    return item;
}

/// Creates a link only when the target can be handled directly by the browser.
static std::string FeedLink(const std::wstring& address, const std::string& escapedTitle) {
    std::string url = Utf8(address);
    std::string label = escapedTitle.empty() ? Escape(url) : escapedTitle;
    if (IsSafeLink(url, false)) {
        return "<a href=\"" + Escape(url) + "\">" + label + "</a>";
    }
    return label;
}

/// Identifies whitespace references without decoding markup in the escaped feed text.
static unsigned FeedReference(std::string_view name) {
    if (name == "nbsp" || name == "NonBreakingSpace") {
        return 160;
    }
    if (name == "Tab") {
        return '\t';
    }
    if (name == "NewLine") {
        return '\n';
    }
    if (!name.starts_with('#')) {
        return 0;
    }
    name.remove_prefix(1);
    bool hex = name.starts_with('x') || name.starts_with('X');
    if (hex) {
        name.remove_prefix(1);
    }
    unsigned value = 0;
    const char* end = name.data() + name.size();
    std::from_chars_result parsed = std::from_chars(name.data(), end, value, hex ? 16 : 10);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return 0;
    }
    return value;
}

/// Preserves the original markup and indentation, skipping only blank lines beyond the second.
static void AppendFeedDescription(std::string& page, std::string_view text) {
    size_t start = 0;
    size_t blankLines = 0;
    bool blank = true;
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned ch = static_cast<unsigned char>(text[i]);
        if (ch == '\r' && i + 1 < text.size() && text[i + 1] == '\n') {
            ++i;
        } else if (ch == 0xC2 && text.substr(i).starts_with("\xC2\xA0")) {
            ch = 160;
            ++i;
        } else if (ch == '&') {
            std::string_view reference = text.substr(i + 1, 33);
            size_t end = reference.find(';');
            if (end != reference.npos) {
                ch = FeedReference(reference.substr(0, end));
                if (ch) {
                    i += end + 1;
                }
            }
        }
        if (ch == '\r' || ch == '\n') {
            blankLines = blank ? blankLines + 1 : 0;
            if (blankLines <= 2) {
                page += text.substr(start, i + 1 - start);
            }
            start = i + 1;
            blank = true;
        } else if (ch != ' ' && ch != '\t' && ch != '\f' && ch != 160) {
            blank = false;
        }
    }
    if (!blank || blankLines < 2) {
        page += text.substr(start);
    }
}

/// Formats one numbered entry with its attachments and publication details.
static void AppendFeedItem(std::string& page, const FeedItem& item, size_t ordinal) {
    page += "<article><h2><span>" + std::to_string(ordinal) + ". </span>";
    page += FeedLink(item.link, item.title) + "</h2>";
    if (!item.description.empty()) {
        page += "<div class=item-desc dir=auto>";
        AppendFeedDescription(page, item.description);
        page += "</div>";
    }
    for (const std::wstring& url : item.enclosures) {
        size_t start = url.find_last_of(L'/') + 1;
        std::wstring name = url.substr(start, url.find_first_of(L"?#", start) - start);
        page += "<div class=item-enclosure>" + FeedLink(url, Escape(Utf8(name))) + "</div>";
    }
    if (!item.date.empty() || !item.author.empty()) {
        page += "<footer>" + Escape(Utf8(item.date));
        if (!item.author.empty()) {
            page += "<span>" + Escape(Utf8(item.author)) + "</span>";
        }
        page += "</footer>";
    }
    page += "</article>";
}

/// Uses the text background with contrasting ink, borders and link colors.
static std::string FeedHeader(const FeedItem& channel, const std::wstring& address, COLORREF background,
        bool atom) {
    int brightness = 299 * GetRValue(background) + 587 * GetGValue(background) + 114 * GetBValue(background);
    std::string colors = brightness < 128000
        ? "color:#FFF;--link:#9ECBFF;--visited:#E3B8FF"
        : "color:#111;--link:#004694;--visited:#663689";
    std::string title = channel.title.empty() ? Escape(Utf8(address)) : channel.title;
    std::string type = atom ? "application/atom+xml" : "application/rss+xml";
    std::string page = "<!DOCTYPE html><html><head><meta http-equiv=\"Content-Type\" content=\"text/html; "
        "charset=utf-8\"><title>" + title + "</title><link rel=alternate type=\"" + type
        + "\" href=\"" + Escape(Utf8(address)) + "\"><style>body#rss{background:" + Utf8(CssColor(background))
        + ";" + colors + "}" + FeedStyle + "</style></head><body id=rss><header><h1>";
    page += FeedLink(channel.link, title) + "</h1>";
    if (!channel.description.empty()) {
        page += "<p>" + channel.description + "</p>";
    }
    return page + "</header>";
}

static std::string FeedPageLink(size_t number, const std::string& caption) {
    return "<a href=\"#page-" + std::to_string(number) + "\">" + caption + "</a>";
}

/// Links to adjacent pages and both ends of a feed without another network request.
static std::string FeedNavigation(size_t first, size_t last, size_t count) {
    size_t number = first / FeedPageSize + 1;
    size_t pages = (count - 1) / FeedPageSize + 1;
    std::string links = "<nav><span>" + std::to_string(first + 1) + "–" + std::to_string(last) + " / "
        + std::to_string(count) + "</span>";
    if (number > 1) {
        links += FeedPageLink(number - 1, "←");
    }
    size_t start = number > 3 ? number - 2 : 1;
    size_t end = std::min(pages, number + 2);
    if (start > 1) {
        links += FeedPageLink(1, "1");
        if (start > 2) {
            links += "…";
        }
    }
    for (size_t i = start; i <= end; ++i) {
        if (i == number) {
            links += "<strong aria-current=page>" + std::to_string(i) + "</strong>";
        } else {
            links += FeedPageLink(i, std::to_string(i));
        }
    }
    if (end < pages) {
        if (end + 1 < pages) {
            links += "…";
        }
        links += FeedPageLink(pages, std::to_string(pages));
    }
    if (number < pages) {
        links += FeedPageLink(number + 1, "→");
    }
    return links + "</nav>";
}

/// Locates the channel shared by RSS 2.0 and RDF-based RSS 1.0 documents.
static XmlElement RssChannel(const XmlElement& root, const std::wstring& vocabulary) {
    for (const IXmlNode& child : root.ChildNodes()) {
        if (child.NodeType() == NodeType::ElementNode
                && ElementName(child) == L"channel"
                && NodeNamespace(child) == vocabulary) {
            return child.as<XmlElement>();
        }
    }
    return nullptr;
}

/// Verifies the root element and namespace before converting the feed in publisher order.
static std::string RenderChannel(const XmlElement& root, const std::wstring& address, COLORREF background,
        PageContent& content) {
    std::wstring name = ElementName(root);
    std::wstring vocabulary = NodeNamespace(root);
    bool atom = name == L"feed" && (vocabulary == AtomNamespace || vocabulary == EarlyAtomNamespace);
    bool rdf = name == L"RDF" && vocabulary == RdfNamespace;
    if (!atom && !rdf && (name != L"rss" || !vocabulary.empty())) {
        return {};
    }
    if (rdf) {
        vocabulary = RssNamespace;
    }
    XmlElement channel = atom ? root : RssChannel(root, vocabulary);
    if (!channel) {
        return {};
    }
    std::wstring base = FeedBase(root, address);
    std::wstring channelBase = atom ? base : FeedBase(channel, base);
    FeedItem header = ReadFeedItem(channel, vocabulary, channelBase, atom);
    std::string page = FeedHeader(header, address, background, atom);
    XmlElement entries = rdf ? root : channel;
    const wchar_t* itemName = atom ? L"entry" : L"item";
    std::vector<XmlElement> items;
    for (IXmlNode node = entries.FirstChild(); node; node = node.NextSibling()) {
        if (node.NodeType() == NodeType::ElementNode
                && ElementName(node) == itemName
                && NodeNamespace(node) == vocabulary) {
            items.push_back(node.as<XmlElement>());
        }
    }
    bool podcast = false;
    bool paged = items.size() > FeedPageSize;
    for (size_t first = 0; first < items.size(); first += FeedPageSize) {
        size_t last = std::min(items.size(), first + FeedPageSize);
        std::string navigation;
        if (paged) {
            navigation = FeedNavigation(first, last, items.size());
            page += "<section id=page-" + std::to_string(first / FeedPageSize + 1) + ">" + navigation;
        }
        page += "<main>";
        for (size_t i = first; i < last; ++i) {
            const XmlElement& entry = items[i];
            std::wstring itemBase = FeedBase(entry, rdf ? base : channelBase);
            FeedItem item = ReadFeedItem(entry, vocabulary, itemBase, atom);
            podcast = podcast || item.mediaEnclosure;
            AppendFeedItem(page, item, i + 1);
            if (page.size() > MaximumPageSize) {
                return {};
            }
        }
        page += "</main>";
        if (paged) {
            page += navigation + "</section>";
        }
    }
    content = podcast ? PageContent::Podcast : PageContent::Feed;
    return page + "</body></html>";
}

/// Parses bounded XML without DTDs or external resources. Other documents keep their original response.
std::string FeedPreview::Render(std::string_view bytes, const std::wstring& address, COLORREF background,
        PageContent& content) {
    if (bytes.size() > MaximumFeedSize || !MayBeFeed(bytes)) {
        return {};
    }
    try {
        XmlLoadSettings settings;
        settings.ProhibitDtd(true);
        settings.ResolveExternals(false);
        settings.MaxElementDepth(64);
        Buffer buffer(static_cast<uint32_t>(bytes.size()));
        buffer.Length(buffer.Capacity());
        memcpy(buffer.data(), bytes.data(), bytes.size());
        XmlDocument document;
        document.LoadXmlFromBuffer(buffer, settings);
        return RenderChannel(document.DocumentElement(), address, background, content);
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(PRODUCT_NAME L": could not parse the feed preview.\n");
        OutputDebugStringW(error.message().c_str());
    } catch (const std::exception& error) {
        OutputDebugStringA(error.what());
    }
    return {};
}
