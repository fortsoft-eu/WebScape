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

#include "PageStyles.h"
#include "Localization.h"
#include "NetworkRules.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <winrt/Windows.Foundation.Collections.h>

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Data::Json;
using namespace winrt::Windows::Data::Xml::Dom;

using StyleKey = std::pair<std::wstring, std::set<std::wstring>>;
using StyleMap = std::map<StyleKey, std::wstring>;
using ZoomMap = std::map<std::wstring, double>;

static constexpr UINT StyleMenu = 43000;
static constexpr UINT NoStyle = StyleMenu + 1;
static constexpr UINT BasicStyle = NoStyle + 1;
static constexpr UINT FirstTitle = BasicStyle + 1;
static constexpr UINT TitleLimit = 1024;
static constexpr double MinimumZoom = 0.25;
static constexpr double MaximumZoom = 5.0;
static StyleMap SavedStyles;
static ZoomMap SavedZoom;
static UINT64 NextDocument = 0;

static constexpr wchar_t InspectStyles[] = LR"JS(
((id) => {
    if (!document.documentElement || !/^(text\/html|application\/xhtml\+xml)$/.test(document.contentType)) {
        return null;
    }
    const key = Symbol.for('browser.pageStyles');
    const previous = window[key];
    if (previous) {
        previous.restore();
    }
    const untitled = new Map();
    const activated = new WeakSet();
    let revision = 0;
    let loading = null;
    let documents = [];
    let entries = [];
    let preferred = '';
    let titles = [];
    let basic = true;
    function collect(doc) {
        documents.push(doc);
        for (const frame of doc.querySelectorAll('iframe,frame')) {
            if (frame.contentDocument) {
                collect(frame.contentDocument);
            }
        }
    }
    function scan() {
        documents = [];
        entries = [];
        collect(document);
        const names = new Set();
        preferred = document.querySelector('meta[http-equiv="default-style" i]')?.content.trim() || '';
        for (const doc of documents) {
            for (const element of doc.querySelectorAll('style,link[rel~="stylesheet" i]')) {
                const name = element.getAttribute('title') || untitled.get(element)
                    || element.getAttribute('data-style-title');
                const media = element.getAttribute('media');
                if (!name?.trim()
                        || name.length > 512
                        || /[\u0000-\u001F\uD800-\uDFFF\uFFFE\uFFFF]/u.test(name)
                        || media && !doc.defaultView.matchMedia(media).matches) {
                    continue;
                }
                const alternate = element.matches('link[rel~="alternate" i]');
                if (element.localName === 'link' && !element.getAttribute('href')?.trim()) {
                    continue;
                }
                if (doc === document && !preferred && !alternate) {
                    preferred = name;
                }
                names.add(name);
                entries.push({ doc, element, name, alternate });
            }
        }
        return names;
    }
    function describe(names) {
        titles = Array.from(names);
        basic = !names.has(preferred);
        let active = titles.findIndex(title => entries.every(item => item.name !== title
            || !item.element.disabled && !item.element.sheet?.disabled && !item.alternate));
        if (active < 0 && !basic) {
            active = titles.indexOf(preferred);
        }
        return { titles, basic, active, revision };
    }
    const disabled = new Set();
    const inline = new Map();
    const observers = [];
    function disableSheets(root) {
        for (const sheet of [...root.styleSheets, ...root.adoptedStyleSheets]) {
            if (!sheet.disabled) {
                disabled.add(sheet);
                sheet.disabled = true;
            }
        }
    }
    function clearInline(element) {
        if (element.style?.cssText) {
            inline.set(element, element.style.cssText);
            element.style.cssText = '';
        }
    }
    function clearTree(node) {
        clearInline(node);
        for (const child of node.querySelectorAll('[style]')) {
            clearInline(child);
        }
    }
    function suppress(doc) {
        disableSheets(doc);
        clearTree(doc);
        const observer = new MutationObserver(records => {
            for (const record of records) {
                if (record.attributeName === 'style') {
                    clearInline(record.target);
                }
                for (const node of record.addedNodes) {
                    if (node.nodeType === Node.ELEMENT_NODE) {
                        clearTree(node);
                    }
                }
            }
            disableSheets(doc);
        });
        observer.observe(doc, { attributes: true, attributeFilter: ['style', 'disabled', 'href', 'rel'],
            childList: true, subtree: true });
        observers.push(observer);
        doc.addEventListener('load', onLoad, true);
    }
    function onLoad(event) {
        if (event.target.localName === 'link') {
            disableSheets(event.target.ownerDocument);
        }
    }
    function restore() {
        for (const observer of observers) {
            observer.disconnect();
        }
        observers.length = 0;
        for (const doc of documents) {
            doc.removeEventListener('load', onLoad, true);
        }
        for (const sheet of disabled) {
            sheet.disabled = false;
        }
        for (const [element, value] of inline) {
            element.style.cssText = value;
        }
        disabled.clear();
        inline.clear();
        for (const [element, name] of untitled) {
            if (!element.hasAttribute('title')) {
                element.title = name;
            }
        }
        untitled.clear();
    }
    function loadLink({ element, alternate, name }, signal) {
        if (element.localName !== 'link') {
            return !!element.sheet;
        }
        const enabled = activated.has(element.sheet) || !alternate && name === preferred;
        if (element.sheet && !element.disabled && enabled) {
            return true;
        }
        return new Promise(resolve => {
            function finish(success) {
                signal.removeEventListener('abort', failed);
                element.removeEventListener('load', loaded);
                element.removeEventListener('error', failed);
                resolve(success);
            }
            function failed() {
                element.disabled = true;
                finish(false);
            }
            function loaded() {
                if (!element.sheet || !element.isConnected || element.disabled) {
                    failed();
                    return;
                }
                activated.add(element.sheet);
                element.sheet.disabled = true;
                finish(true);
            }
            signal.addEventListener('abort', failed);
            element.addEventListener('load', loaded);
            element.addEventListener('error', failed);
            if (element.disabled && element.sheet) {
                element.disabled = false;
            }
            if (!element.disabled) {
                element.disabled = true;
            }
            element.disabled = false;
            if (element.sheet) {
                loaded();
            }
        });
    }
    function switchSheets(title) {
        for (const doc of documents) {
            if (title && !entries.some(item => item.doc === doc && item.name === title)) {
                continue;
            }
            for (const { doc: owner, element, name } of entries) {
                if (owner !== doc) {
                    continue;
                }
                const off = name !== title;
                if (!off && element.localName === 'style') {
                    untitled.set(element, name);
                    element.removeAttribute('title');
                }
                if (element.sheet) {
                    element.sheet.disabled = off;
                } else if (off && element.localName === 'link') {
                    element.disabled = true;
                }
            }
        }
    }
    async function choose(index, manual, request) {
        if (request <= revision || index < -2 || index >= titles.length || index === -1 && !basic) {
            return null;
        }
        revision = request;
        loading?.abort();
        loading = null;
        const title = titles[index] || '';
        const names = scan();
        const hasBasic = !names.has(preferred);
        if (!manual
            && (names.size !== titles.length
                || basic !== hasBasic
                || titles.some(item => !names.has(item)))) {
            return describe(names);
        }
        if (index === -1 && !hasBasic || title && !names.has(title)) {
            return describe(names);
        }
        if (index === -2) {
            restore();
            for (const doc of documents) {
                suppress(doc);
            }
        } else {
            const targets = entries.filter(item => item.name === title);
            loading = new AbortController();
            const { signal } = loading;
            const loaded = await Promise.all(targets.map(item => loadLink(item, signal)));
            if (signal.aborted || window[key]?.id !== id) {
                return null;
            }
            loading = null;
            if (loaded.includes(false)
                    || targets.some(item => !item.element.isConnected || !item.element.sheet)) {
                return null;
            }
            restore();
            switchSheets(title);
            if (targets.some(item => !item.element.sheet || item.element.sheet.disabled)) {
                return null;
            }
        }
        const result = describe(names);
        result.active = title ? titles.indexOf(title) : index;
        result.applied = true;
        return result;
    }
    window[key] = { id, choose, restore };
    return describe(scan());
})(
)JS";

/// Resolves zoom independently of the page's set of alternative styles.
static double DomainZoom(std::wstring host) {
    while (!host.empty()) {
        ZoomMap::const_iterator saved = SavedZoom.find(host);
        if (saved != SavedZoom.end()) {
            return saved->second;
        }
        host = ParentDomain(host);
    }
    return 1.0;
}

/// Reads explicit zoom levels for domains and subdomains from the profile.
void PageZoom::Load(const XmlElement& root) {
    ZoomMap loaded;
    for (const IXmlNode& node : root.SelectNodes(L"PageZoom/Site")) {
        XmlElement item = node.as<XmlElement>();
        std::wstring domain(item.GetAttribute(L"domain"));
        winrt::hstring value = item.GetAttribute(L"factor");
        wchar_t* end = nullptr;
        double level = wcstod(value.c_str(), &end);
        if (!domain.empty() && !*end && level >= MinimumZoom && level <= MaximumZoom) {
            loaded.emplace(std::move(domain), level);
        }
    }
    SavedZoom.swap(loaded);
}

/// Writes one zoom level per domain alongside the saved page styles.
void PageZoom::Write(const XmlDocument& document, const XmlElement& root) {
    if (SavedZoom.empty()) {
        return;
    }
    root.AppendChild(document.CreateTextNode(L"\r\n    "));
    XmlElement group = document.CreateElement(L"PageZoom");
    root.AppendChild(group);
    for (const ZoomMap::value_type& choice : SavedZoom) {
        group.AppendChild(document.CreateTextNode(L"\r\n        "));
        XmlElement item = document.CreateElement(L"Site");
        item.SetAttribute(L"domain", choice.first);
        item.SetAttribute(L"factor", std::to_wstring(choice.second));
        group.AppendChild(item);
    }
    group.AppendChild(document.CreateTextNode(L"\r\n    "));
}

/// Returns the effective zoom of the displayed document.
double PageZoom::Factor() const {
    return factor;
}

/// Selects the destination's zoom when a new document replaces the previous one.
HRESULT PageZoom::Navigate(ICoreWebView2Controller* controller, const std::wstring& address) {
    host = CanonicalDomain(address);
    factor = DomainZoom(host);
    return controller->put_ZoomFactor(factor);
}

/// Updates open pages affected by a change on the same domain or one of its parents.
HRESULT PageZoom::Refresh(ICoreWebView2Controller* controller) {
    if (host.empty()) {
        return S_OK;
    }
    double level = DomainZoom(host);
    if (level == factor) {
        return S_OK;
    }
    HRESULT result = controller->put_ZoomFactor(level);
    if (SUCCEEDED(result)) {
        factor = level;
    }
    return result;
}

/// Stores a user change only when it overrides the zoom inherited from the parent domain.
HRESULT PageZoom::Change(ICoreWebView2Controller* controller, HWND owner, double value) {
    value = std::clamp(value, MinimumZoom, MaximumZoom);
    double inherited = DomainZoom(ParentDomain(host));
    bool inherit = std::abs(value - inherited) < 0.000001;
    if (inherit) {
        value = inherited;
    }
    if (value == factor) {
        return S_OK;
    }
    HRESULT result = controller->put_ZoomFactor(value);
    if (FAILED(result)) {
        return result;
    }
    factor = value;
    if (!host.empty()) {
        if (inherit) {
            SavedZoom.erase(host);
        } else {
            SavedZoom[host] = factor;
        }
        PostMessageW(owner, PageZoomChangedMessage, 0, 0);
    }
    return S_OK;
}

/// Looks for the nearest domain with a preference for this exact set of styles.
static const std::wstring* SavedPageStyle(const std::wstring& host, const std::set<std::wstring>& choices) {
    StyleKey key = { host, choices };
    while (!key.first.empty()) {
        StyleMap::const_iterator saved = SavedStyles.find(key);
        if (saved != SavedStyles.end()) {
            return &saved->second;
        }
        key.first = ParentDomain(key.first);
    }
    return nullptr;
}

/// Reads the domain and the complete set of style names for each saved choice.
void PageStyles::Load(const XmlElement& root) {
    StyleMap loaded;
    for (const IXmlNode& node : root.SelectNodes(L"PageStyles/Set")) {
        XmlElement item = node.as<XmlElement>();
        StyleKey key;
        key.first = item.GetAttribute(L"domain");
        std::wstring name(item.GetAttribute(L"selected"));
        if (key.first.empty() || !item.GetAttributeNode(L"selected")) {
            continue;
        }
        if (item.GetAttribute(L"basic") == L"1") {
            key.second.emplace();
        }
        for (const IXmlNode& style : item.SelectNodes(L"Style")) {
            key.second.emplace(style.InnerText());
        }
        if (key.second.contains(name)) {
            loaded.emplace(std::move(key), std::move(name));
        }
    }
    SavedStyles.swap(loaded);
}

/// Writes style selections alongside the profile's other site preferences.
void PageStyles::Write(const XmlDocument& document, const XmlElement& root) {
    if (SavedStyles.empty()) {
        return;
    }
    root.AppendChild(document.CreateTextNode(L"\r\n    "));
    XmlElement group = document.CreateElement(L"PageStyles");
    root.AppendChild(group);
    for (const StyleMap::value_type& choice : SavedStyles) {
        group.AppendChild(document.CreateTextNode(L"\r\n        "));
        XmlElement item = document.CreateElement(L"Set");
        item.SetAttribute(L"domain", choice.first.first);
        item.SetAttribute(L"selected", choice.second);
        group.AppendChild(item);
        for (const std::wstring& name : choice.first.second) {
            if (name.empty()) {
                item.SetAttribute(L"basic", L"1");
                continue;
            }
            item.AppendChild(document.CreateTextNode(L"\r\n            "));
            XmlElement style = document.CreateElement(L"Style");
            style.InnerText(name);
            item.AppendChild(style);
        }
        item.AppendChild(document.CreateTextNode(L"\r\n        "));
    }
    group.AppendChild(document.CreateTextNode(L"\r\n    "));
}

/// Invalidates outstanding callbacks before replacing the document or closing the tab.
void PageStyles::Reset(ComPtr<PageStyles>& current) {
    if (current) {
        current->browser.Reset();
        current->owner = nullptr;
        current.Reset();
    }
}

/// Inspects the loaded HTML document using its actual WebView address after redirects.
void PageStyles::Inspect(ComPtr<PageStyles>& current, ICoreWebView2* view, HWND owner) {
    Reset(current);
    PWSTR source = nullptr;
    if (!view || FAILED(view->get_Source(&source)) || !source) {
        return;
    }
    std::wstring address(source);
    CoTaskMemFree(source);
    if (!address.starts_with(L"https://")
            && !address.starts_with(L"http://")
            && !address.starts_with(L"file:///")) {
        return;
    }
    current = Microsoft::WRL::Make<PageStyles>();
    if (!current) {
        return;
    }
    current->browser = view;
    current->owner = owner;
    current->host = CanonicalDomain(address);
    current->documentId = std::to_wstring(++NextDocument);
    std::wstring script = InspectStyles + current->documentId + L")";
    if (FAILED(current->Evaluate(script))) {
        OutputDebugStringW(L"Inspecting page styles failed.\n");
        Reset(current);
    }
}

/// Creates the Page Style submenu in the View menu.
bool PageStyles::AppendMenuTo(HMENU view) {
    HMENU popup = CreatePopupMenu();
    if (!popup) {
        return false;
    }
    MENUITEMINFOW item = {};
    item.cbSize = sizeof(item);
    item.fMask = MIIM_ID | MIIM_SUBMENU | MIIM_STRING | MIIM_STATE;
    item.wID = StyleMenu;
    item.hSubMenu = popup;
    item.dwTypeData = const_cast<LPWSTR>(T(TXT_MENU_PAGE_STYLE));
    item.fState = MFS_DISABLED;
    if (!InsertMenuItemW(view, GetMenuItemCount(view), TRUE, &item)) {
        DestroyMenu(popup);
        return false;
    }
    return true;
}

/// Rebuilds the submenu for the selected tab when the View menu opens.
void PageStyles::UpdateMenu(HMENU view, PageStyles* styles) {
    MENUITEMINFOW item = {};
    item.cbSize = sizeof(item);
    item.fMask = MIIM_SUBMENU;
    if (!GetMenuItemInfoW(view, StyleMenu, FALSE, &item) || !item.hSubMenu) {
        return;
    }
    HMENU menu = item.hSubMenu;
    for (int count = GetMenuItemCount(menu); count > 0; --count) {
        DeleteMenu(menu, count - 1, MF_BYPOSITION);
    }
    bool enabled = styles && styles->ready;
    EnableMenuItem(view, StyleMenu, MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
    if (enabled) {
        styles->FillMenu(menu);
    }
}

/// Lists the current document's styles in declaration order, escaping native menu mnemonics.
void PageStyles::FillMenu(HMENU menu) const {
    AppendMenuW(menu, MF_STRING, NoStyle, T(TXT_MENU_NO_STYLE));
    if (choices.contains(L"")) {
        AppendMenuW(menu, MF_STRING, BasicStyle, T(TXT_MENU_BASIC_STYLE));
    }
    if (!titles.empty()) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    for (UINT index = 0; index < titles.size(); ++index) {
        std::wstring caption;
        for (wchar_t character : titles[index]) {
            if (character == L'&') {
                caption += L'&';
            }
            caption += character;
        }
        AppendMenuW(menu, MF_STRING, FirstTitle + index, caption.c_str());
    }
    UINT last = BasicStyle + static_cast<UINT>(titles.size());
    CheckMenuRadioItem(menu, NoStyle, last, selected, MF_BYCOMMAND);
}

/// Checks the command range reserved for page styles.
bool PageStyles::IsCommand(UINT command) {
    return command >= NoStyle && command < FirstTitle + TitleLimit;
}

/// Reports whether the document offers a choice of authored styles.
bool PageStyles::HasAlternatives() const {
    return ready && choices.size() > 1;
}

/// Applies a user selection to this document only.
void PageStyles::Choose(UINT command) {
    if (ready && IsCommand(command) && command < FirstTitle + titles.size()) {
        Apply(command, true);
    }
}

/// Waits for the document script and its stylesheet requests without blocking the window thread.
HRESULT PageStyles::Evaluate(const std::wstring& script) {
    JsonObject request;
    request.SetNamedValue(L"expression", JsonValue::CreateStringValue(script));
    request.SetNamedValue(L"awaitPromise", JsonValue::CreateBooleanValue(true));
    request.SetNamedValue(L"returnByValue", JsonValue::CreateBooleanValue(true));
    return browser->CallDevToolsProtocolMethod(L"Runtime.evaluate", request.Stringify().c_str(), this);
}

/// Uses a document token and a numeric index so site-provided names never become script code.
void PageStyles::Apply(UINT command, bool remember) {
    int index = static_cast<int>(command) - static_cast<int>(FirstTitle);
    const wchar_t* manual = remember ? L"true" : L"false";
    std::wstring script = L"((styles) => styles?.id === " + documentId + L" && styles.choose("
        + std::to_wstring(index) + L"," + manual + L"," + std::to_wstring(++revision)
        + L"))(window[Symbol.for('browser.pageStyles')])";
    rememberSelection = remember;
    if (FAILED(Evaluate(script))) {
        OutputDebugStringW(L"Applying the page style failed.\n");
    }
}

/// Matches title sets independently of declaration order and restores only an exact match.
void PageStyles::Read(const JsonObject& data, bool restoreSelection) {
    ready = false;
    JsonArray names = data.GetNamedArray(L"titles");
    if (names.Size() > TitleLimit) {
        return;
    }
    titles.clear();
    choices.clear();
    for (const IJsonValue& name : names) {
        std::wstring title(name.GetString());
        if (title.empty() || title.size() > 512 || !choices.insert(title).second) {
            return;
        }
        titles.push_back(std::move(title));
    }
    if (data.GetNamedBoolean(L"basic")) {
        choices.emplace();
    }
    double active = data.GetNamedNumber(L"active");
    selected = BasicStyle;
    if (active == -2) {
        selected = NoStyle;
    } else if (active >= 0 && active < titles.size()) {
        selected = FirstTitle + static_cast<UINT>(active);
    }
    ready = true;
    if (!restoreSelection || !HasAlternatives() || host.empty()) {
        return;
    }
    const std::wstring* saved = SavedPageStyle(host, choices);
    if (!saved) {
        return;
    }
    if (saved->empty()) {
        Apply(BasicStyle, false);
        return;
    }
    std::vector<std::wstring>::const_iterator title = std::find(titles.cbegin(), titles.cend(), *saved);
    if (title != titles.cend()) {
        Apply(FirstTitle + static_cast<UINT>(title - titles.cbegin()), false);
    }
}

/// Saves Basic when it overrides an inherited named style. No Style remains temporary.
bool PageStyles::Remember() const {
    if (host.empty() || !HasAlternatives() || selected == NoStyle) {
        return false;
    }
    StyleKey key = { host, choices };
    if (selected == BasicStyle) {
        const std::wstring* inherited = SavedPageStyle(ParentDomain(host), choices);
        if (!inherited || inherited->empty()) {
            return SavedStyles.erase(key) != 0;
        }
        SavedStyles[key].clear();
        return true;
    }
    SavedStyles[key] = titles[selected - FirstTitle];
    return true;
}

/// Accepts only results from a live document and requests a profile write after a successful choice.
HRESULT STDMETHODCALLTYPE PageStyles::Invoke(HRESULT result, LPCWSTR json) {
    if (!browser) {
        return S_OK;
    }
    bool save = false;
    try {
        JsonObject response{ nullptr };
        if (SUCCEEDED(result)
                && json
                && JsonObject::TryParse(json, response)
                && !response.HasKey(L"exceptionDetails")) {
            JsonObject data = response.GetNamedObject(L"result").GetNamedObject(L"value", nullptr);
            if (!data || data.GetNamedNumber(L"revision") != revision) {
                return S_OK;
            }
            Read(data, revision == 0);
            if (ready && rememberSelection && data.GetNamedBoolean(L"applied", false)) {
                save = Remember();
            }
        } else {
            OutputDebugStringW(L"Querying or applying the document style failed.\n");
        }
    } catch (const winrt::hresult_error& error) {
        OutputDebugStringW(L"Reading the document's style list failed: ");
        OutputDebugStringW(error.message().c_str());
    }
    PostMessageW(owner, PageStylesChangedMessage, save, 0);
    return S_OK;
}
