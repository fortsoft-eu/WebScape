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

(async function buildTextPage() {
    "use strict";

    const reader = !["http:", "https:"].includes(location.protocol)
        && document.querySelector("template#reader-body");
    const mail = reader && ["nntp:", "pop3:", "pop3s:", "imap:", "imaps:"].includes(location.protocol);
    const inlineImages = new Map();
    const maximumBytes = 32 * 1024 * 1024;
    let remainingNodes = 500000;
    let depth = 0;
    const blocks = new Set([
        "address",
        "article",
        "aside",
        "blockquote",
        "br",
        "caption",
        "code",
        "dd",
        "div",
        "dl",
        "dt",
        "em",
        "figcaption",
        "figure",
        "footer",
        "h1",
        "h2",
        "h3",
        "h4",
        "h5",
        "h6",
        "header",
        "hr",
        "li",
        "main",
        "nav",
        "ol",
        "p",
        "pre",
        "section",
        "strong",
        "sub",
        "sup",
        "table",
        "tbody",
        "td",
        "tfoot",
        "th",
        "thead",
        "tr",
        "ul"
    ]);
    const ignored = "head,script,style,link,meta,template,noembed,noframes,dialog,[popover],[role=dialog],"
        + "[role=alertdialog],[role=tooltip],[aria-modal=true],canvas";
    const formParts = "form,fieldset,legend,label,input,button,textarea,select,optgroup,option,datalist";
    const inline = "span,strong,em,sub,sup,label";
    const scriptingDisabled = window.matchMedia("(scripting: none)").matches;
    const output = document.implementation.createHTMLDocument();
    const sheet = output.createElement("style");
    sheet.textContent = "body{font:10pt/1.2 monospace;overflow-wrap:anywhere}pre,code{font:inherit}"
        + "pre{white-space:pre-wrap}h1,h2,h3,h4,h5,h6,dt{font-size:inherit;font-weight:bold}"
        + "h1,h2,h3,h4,h5,h6,p,pre,dl,ol,ul,figure,blockquote{margin:.65em 0}"
        + "ul,ol,dd,blockquote{padding-inline-start:3ch;margin-inline:0}li>ul,li>ol{margin:0}"
        + "table{border-collapse:collapse;max-width:100%}td,th{padding-inline-end:2ch;vertical-align:top}"
        + "th{text-align:start}a[download]::before{content:'↓ '}form{margin:.65em 0}"
        + "input,button,textarea,select{font:inherit;max-width:100%;box-sizing:border-box}";
    const presentation = output.createElement("style");
    presentation.id = "page-presentation";
    presentation.textContent = "__PAGE_STYLE__";
    output.head.append(sheet, presentation);

    function settle(done) {
        const observer = new MutationObserver(changed);
        const resources = new PerformanceObserver(loaded);
        const limit = setTimeout(finish, 6000);
        const attributes = [
            "href",
            "src",
            "srcset",
            "alt",
            "title",
            "aria-label",
            "hidden",
            "class",
            "style"
        ];
        let quiet;
        observer.observe(document.documentElement, {
            subtree: true,
            childList: true,
            characterData: true,
            attributeFilter: attributes
        });
        resources.observe({ type: "resource" });
        window.addEventListener("load", changed, true);
        changed();

        function loaded(list) {
            for (const entry of list.getEntries()) {
                if (entry.initiatorType === "fetch"
                        || entry.initiatorType === "xmlhttprequest"
                        || entry.initiatorType === "script"
                        || entry.initiatorType === "iframe") {
                    changed();
                    return;
                }
            }
        }

        function changed() {
            clearTimeout(quiet);
            quiet = setTimeout(finish, 1000);
        }

        function finish() {
            observer.disconnect();
            resources.disconnect();
            window.removeEventListener("load", changed, true);
            clearTimeout(quiet);
            clearTimeout(limit);
            done();
        }
    }

    function address(value) {
        if (!value || value.length > 65536 || /[\x00-\x1F\x7F]/.test(value)) {
            return "";
        }
        if (mail) {
            const id = value.replace(/^cid:/i, "");
            let attachment = inlineImages.get(id);
            if (!attachment && /^cid:/i.test(value)) {
                try {
                    attachment = inlineImages.get(decodeURIComponent(id));
                } catch (error) {
                    if (!(error instanceof URIError)) {
                        throw error;
                    }
                    return "";
                }
            }
            if (attachment) {
                attachment.hidden = true;
                return attachment.href;
            }
            if (value.startsWith("//")) {
                value = "https:" + value;
            }
            if (!/^https?:\/\//i.test(value)) {
                return "";
            }
        }
        if (!URL.canParse(value, document.baseURI)) {
            return "";
        }
        const url = new URL(value, document.baseURI);
        if (url.username || url.password || url.href.length > 65536) {
            return "";
        }
        if (url.protocol === "https:"
                || url.protocol === "http:"
                || url.protocol === "gopher:"
                || url.protocol === "gophers:"
                || url.protocol === "gemini:"
                || url.protocol === "nex:"
                || url.protocol === "finger:"
                || url.protocol === "spartan:"
                || url.protocol === "fsp:"
                || url.protocol === "dav:"
                || url.protocol === "davs:"
                || url.protocol === "webdav:"
                || url.protocol === "webdavs:"
                || url.protocol === "nntp:"
                || url.protocol === "pop3:"
                || url.protocol === "pop3s:"
                || url.protocol === "imap:"
                || url.protocol === "imaps:"
                || url.protocol === "mailto:"
                || url.protocol === "ftps:"
                || url.protocol === "sftp:"
                || url.protocol === "scp:"
                || url.protocol === "tftp:"
                || url.protocol === "ftp:") {
            return url.href;
        }
        return "";
    }

    function label(element) {
        return element.getAttribute("alt")?.trim()
            || element.getAttribute("aria-label")?.trim()
            || element.getAttribute("title")?.trim();
    }

    function fileName(url) {
        const address = new URL(url);
        if (mail && address.searchParams.has("image") && address.searchParams.has("name")) {
            return address.searchParams.get("name");
        }
        const name = address.pathname.split("/").pop();
        if (!name) {
            return url;
        }
        try {
            return decodeURIComponent(name);
        } catch (error) {
            if (error instanceof URIError) {
                return name;
            }
            throw error;
        }
    }

    function appendResource(element, parent, linked) {
        const url = address(element.currentSrc)
            || address(element.getAttribute("data-src"))
            || address(element.getAttribute("src"))
            || address(element.getAttribute("data"));
        const alt = label(element);
        if (!url) {
            if (alt) {
                parent.append(alt);
            }
            return;
        }
        const resource = output.createElement("a");
        resource.href = url;
        resource.textContent = "[" + (alt || fileName(url)) + "]";
        if (linked) {
            if (linked.href === url) {
                parent.append(alt || fileName(url));
            } else {
                linked.resources.push(resource);
            }
        } else {
            parent.append(" ", resource, " ");
        }
    }

    function appendLink(element, parent, url) {
        const link = output.createElement("a");
        const linked = { href: url, resources: [] };
        link.href = url;
        if (element.hasAttribute("download")) {
            link.download = element.getAttribute("download");
        }
        if (element.relList?.contains("noreferrer")) {
            link.rel = "noreferrer";
        }
        if (element.referrerPolicy) {
            link.referrerPolicy = element.referrerPolicy;
        }
        appendChildren(element, link, linked);
        if (!link.textContent.trim()) {
            link.textContent = label(element) || url;
        }
        parent.append(link);
        for (const resource of linked.resources) {
            parent.append(" ", resource);
        }
    }

    function separateLinks(parent, gap = null) {
        for (let node = parent.firstChild; node; node = node.nextSibling) {
            if (node.nodeType === Node.TEXT_NODE) {
                if (!gap) {
                    continue;
                }
                if (/[^\s\p{Default_Ignorable_Code_Point}]/u.test(node.data)
                        || /[\r\n]/.test(node.data) && parent.closest("pre")) {
                    gap = null;
                } else {
                    gap.push(node);
                }
            } else if (node.localName === "a") {
                if (node.firstElementChild && node.querySelector(":not(" + inline + ")")) {
                    gap = null;
                    continue;
                }
                if (gap) {
                    const text = node.textContent.trim();
                    const bracketed = text.startsWith("[") && text.endsWith("]");
                    for (const space of gap) {
                        space.remove();
                    }
                    node.before(bracketed ? " " : " | ");
                }
                gap = [];
            } else if (node.matches(inline)) {
                gap = separateLinks(node, gap);
            } else if (!node.matches("[hidden],input[type=hidden],datalist")) {
                separateLinks(node);
                gap = null;
            }
        }
        return gap;
    }

    function copyFormPolicies() {
        for (const meta of document.querySelectorAll('meta[http-equiv="Content-Security-Policy" i]')) {
            for (const directive of meta.content.split(/[;,]/)) {
                if (/^\s*(form-action|upgrade-insecure-requests)(\s|$)/i.test(directive)) {
                    const rule = output.createElement("meta");
                    rule.httpEquiv = "Content-Security-Policy";
                    rule.content = directive;
                    output.head.append(rule);
                }
            }
        }
    }

    function copyAttributes(source, target, names) {
        for (const name of names.split(" ")) {
            if (source.hasAttribute(name)) {
                target.setAttribute(name, source.getAttribute(name));
            }
        }
    }

    function formAddress(value) {
        const url = address(value || location.href);
        if (url.startsWith("https://") || url.startsWith("http://")) {
            return url;
        }
        return "";
    }

    function createForm(element) {
        const action = formAddress(element.getAttribute("action"));
        if (!action || element.matches("[method=dialog i]")) {
            const group = output.createElement("fieldset");
            group.disabled = true;
            return group;
        }
        const form = output.createElement("form");
        form.action = action;
        copyAttributes(element, form, "id method enctype autocomplete novalidate rel");
        return form;
    }

    function setSubmitAction(element, target) {
        if (element.hasAttribute("formaction")) {
            const action = formAddress(element.getAttribute("formaction"));
            if (!action) {
                target.disabled = true;
                return;
            }
            target.formAction = action;
        }
        copyAttributes(element, target, "formmethod formenctype formnovalidate");
    }

    function createInput(element) {
        const input = output.createElement("input");
        const type = element.type;
        const mask = getComputedStyle(element).webkitTextSecurity;
        if (mask && mask !== "none" && /^(text|search|email|tel|url|number)$/.test(type)) {
            input.type = "password";
        } else if (type === "image") {
            input.type = "submit";
            const text = label(element) || element.getAttribute("value");
            if (text) {
                input.defaultValue = text;
            }
        } else {
            input.type = type;
            if (type === "search" || type === "text") {
                input.defaultValue = element.value;
            } else if (type !== "password" && type !== "file") {
                copyAttributes(element, input, "value");
            }
        }
        if (type === "checkbox" || type === "radio") {
            input.defaultChecked = element.checked;
        }
        if (input.type === "submit") {
            setSubmitAction(element, input);
        }
        copyAttributes(element, input, "accept min max step pattern list size");
        return input;
    }

    function appendFormPart(element, parent, linked) {
        const tag = element.localName;
        if (tag === "form") {
            const form = createForm(element);
            appendChildren(element, form, linked);
            parent.append(form);
            return;
        }
        if (tag === "input" || tag === "button" || tag === "textarea" || tag === "select") {
            if (!element.form || element.type === "button") {
                return;
            }
        }
        const target = tag === "input" ? createInput(element) : output.createElement(tag);
        copyAttributes(element, target, "id name form disabled title aria-label");
        if (tag === "input" || tag === "textarea" || tag === "select") {
            copyAttributes(element, target, "required multiple autocomplete");
        }
        if (tag === "input" || tag === "textarea") {
            copyAttributes(element, target, "readonly placeholder minlength maxlength inputmode");
        }
        if (tag === "textarea") {
            copyAttributes(element, target, "rows cols wrap");
            target.defaultValue = element.value;
        } else if (tag === "button") {
            target.type = element.type;
            copyAttributes(element, target, "value");
            if (target.type === "submit") {
                setSubmitAction(element, target);
            }
            const content = output.createDocumentFragment();
            appendChildren(element, content, null);
            const fallback = target.type === "reset" ? "↺" : "↵";
            target.textContent = content.textContent.trim() || label(element) || element.value || fallback;
        } else if (tag === "option") {
            copyAttributes(element, target, "label value");
            target.defaultSelected = element.selected;
            target.textContent = element.text;
        } else if (tag !== "input") {
            if (tag === "label") {
                copyAttributes(element, target, "for");
            } else if (tag === "select") {
                copyAttributes(element, target, "size");
            } else if (tag === "optgroup") {
                copyAttributes(element, target, "label");
            }
            appendChildren(element, target, linked);
        }
        parent.append(target);
    }

    function appendChildren(element, parent, linked) {
        if (++depth > 256) {
            throw new RangeError("Document nesting limit exceeded");
        }
        let children = element.shadowRoot?.childNodes || element.childNodes;
        if (element.localName === "slot" && element.assignedNodes) {
            children = element.assignedNodes({ flatten: true });
        }
        for (const child of children) {
            if (--remainingNodes < 0) {
                throw new RangeError("Document node limit exceeded");
            }
            if (child.nodeType === Node.TEXT_NODE) {
                parent.append(child.data);
            } else if (child.nodeType === Node.ELEMENT_NODE) {
                appendElement(child, parent, linked);
            }
        }
        --depth;
    }

    function hasListContent(element) {
        for (const child of element.childNodes) {
            if (child.nodeType === Node.TEXT_NODE) {
                if (/[^\s\p{Default_Ignorable_Code_Point}]/u.test(child.data)) {
                    return true;
                }
                continue;
            }
            if (child.matches("input:not([type=hidden]),button,select,textarea")) {
                return true;
            }
            if (child.localName !== "datalist" && hasListContent(child)) {
                return true;
            }
        }
        return false;
    }

    function appendElement(element, parent, linked) {
        const tag = element.localName;
        if (element.matches(ignored) || tag === "noscript" && !scriptingDisabled) {
            return;
        }
        if (reader && (element.hidden || tag === "noscript" || element.matches(formParts))) {
            if (!element.hidden && (tag === "form" || tag === "fieldset" || tag === "label")) {
                appendChildren(element, parent, linked);
            }
            return;
        }
        if (tag === "input" && element.type === "hidden" || tag === "datalist") {
            appendFormPart(element, parent, linked);
            return;
        }
        const style = reader ? element.style : getComputedStyle(element);
        const map = tag === "map" || tag === "area";
        const hidden = style.display === "none"
            || style.visibility === "hidden"
            || style.visibility === "collapse"
            || style.opacity === "0";
        if (reader && hidden) {
            return;
        }
        if (!map && hidden) {
            for (const input of element.querySelectorAll("input[type=hidden]")) {
                if (input.form && !element.contains(input.form) && !input.matches(":disabled")) {
                    appendFormPart(input, parent, linked);
                }
            }
            return;
        }
        if (element.matches(formParts)) {
            appendFormPart(element, parent, linked);
            return;
        }
        const id = element.id || tag === "a" && element.getAttribute("name");
        if (id) {
            const anchor = output.createElement("span");
            anchor.id = id;
            parent.append(anchor);
        }
        if (tag === "img"
                || tag === "audio"
                || tag === "video"
                || tag === "iframe"
                || tag === "frame"
                || tag === "object"
                || tag === "embed") {
            appendResource(element, parent, linked);
            return;
        }
        if (!linked && (tag === "a" || tag === "area")) {
            const url = address(element.getAttribute("href"));
            if (url) {
                appendLink(element, parent, url);
                return;
            }
        }
        if (tag === "svg") {
            const text = label(element) || element.querySelector("title")?.textContent;
            if (text) {
                parent.append(text);
            }
            return;
        }
        let target = parent;
        if (blocks.has(tag)) {
            target = output.createElement(tag);
            if (tag === "ol" && element.hasAttribute("start")) {
                target.start = element.start;
            }
            if (tag === "td" || tag === "th") {
                target.colSpan = element.colSpan;
                target.rowSpan = element.rowSpan;
            }
        } else if (style.display === "block" || style.display === "flex" || style.display === "grid") {
            target = output.createElement("div");
        }
        appendChildren(element, target, linked);
        if (target !== parent) {
            if (target.matches("li,dt,dd,ul,ol,dl") && !hasListContent(target)) {
                if (!target.querySelector("input,form,datalist,[id]")) {
                    return;
                }
                target.hidden = true;
            }
            parent.append(target);
        }
    }

    if (reader) {
        for (const link of document.querySelectorAll("a[data-content-id]")) {
            inlineImages.set(link.dataset.contentId, link);
        }
        const source = document.createElement("template");
        source.innerHTML = reader.content.textContent;
        appendChildren(source.content, output.body, null);
        separateLinks(output.body);
        document.head.append(sheet);
        const reduced = document.createDocumentFragment();
        while (output.body.firstChild) {
            reduced.append(output.body.firstChild);
        }
        reader.replaceWith(reduced);
        return;
    }
    const media = document.contentType.startsWith("audio/") || document.contentType.startsWith("video/");
    if (!media && (document.scripts.length || document.readyState !== "complete")) {
        await new Promise(settle);
    }
    if (!reader) {
        const selector = 'link[rel~="alternate" i][type][href], a[type][href]';
        const seen = new Set();
        for (const link of document.querySelectorAll(selector)) {
            const type = link.getAttribute("type").split(";", 1)[0].trim().toLowerCase();
            if (!/^application\/(?:(?:rss|atom|rdf)\+xml|feed\+json)$/.test(type)) {
                continue;
            }
            const href = address(link.getAttribute("href").trim());
            if (!href || seen.has(href)) {
                continue;
            }
            const feed = output.createElement("link");
            feed.rel = "alternate";
            feed.type = type;
            feed.href = href;
            feed.title = link.getAttribute("title") || link.textContent.trim();
            output.head.append(feed);
            seen.add(href);
            if (seen.size >= 1000) {
                break;
            }
        }
    }
    output.title = document.title;
    output.documentElement.lang = document.documentElement.lang;
    output.documentElement.dir = document.documentElement.dir || "auto";
    if (media) {
        const download = output.createElement("a");
        download.href = location.href;
        download.download = "";
        download.textContent = fileName(location.href);
        output.body.append(download);
    } else {
        copyFormPolicies();
        appendChildren(document.body || document.documentElement, output.body, null);
        separateLinks(output.body);
    }
    const html = "<!doctype html>" + output.documentElement.outerHTML;
    if (html.length > maximumBytes) {
        throw new RangeError("Text document too large");
    }
    const bytes = new TextEncoder().encode(html);
    if (bytes.length > maximumBytes) {
        throw new RangeError("Encoded text document too large");
    }
    const chunks = [];
    const size = 24576;
    for (let offset = 0; offset < bytes.length; offset += size) {
        chunks.push(btoa(String.fromCharCode(...bytes.subarray(offset, offset + size))));
    }
    return { address: location.href, body: chunks.join("") };
})();
