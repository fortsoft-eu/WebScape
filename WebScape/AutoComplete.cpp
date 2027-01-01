/**
 * This is open-source software licensed under the terms of the MIT License.
 *
 * Copyright (c) 2026-2027 Petr Červinka - FortSoft <cervinka@fortsoft.eu>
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

#include "AutoComplete.h"
#include "ContextMenu.h"
#include "SelectionEdit.h"
#include "SystemDialogTemplate.h"
#include APPLICATION_HEADER
#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <windowsx.h>
#include <string_view>

using namespace winrt::Windows::Data::Json;

static constexpr wchar_t FormScript[] = LR"JS(
(function installFormSuggestions() {
    "use strict";
    const passwordStyle = new CSSStyleSheet();
    passwordStyle.replaceSync("input[type=password]:focus::-ms-reveal { display: none !important }");
    document.adoptedStyleSheets.push(passwordStyle);
    let restoreSelection = null;
    let releaseFrame = 0;
    function endClick() {
        if (restoreSelection) {
            cancelAnimationFrame(releaseFrame);
            restoreSelection();
            restoreSelection = null;
        }
    }
    function beginClick(event) {
        if (!event.isTrusted) {
            return;
        }
        endClick();
        const field = event.composedPath()[0];
        if (event.button !== 0
                || event.ctrlKey
                || event.shiftKey
                || event.altKey
                || event.metaKey
                || !(field instanceof HTMLInputElement || field instanceof HTMLTextAreaElement)
                || field.type === "password"
                || field.selectionStart === null
                || field.disabled
                || field.readOnly
                || !field.value.length) {
            return;
        }
        if (field.selectionStart === 0 && field.selectionEnd === field.value.length) {
            document.getSelection()?.removeAllRanges();
            field.selectionEnd = 0;
        }
        const original = new Map();
        function guard(key, descriptor) {
            const previous = Object.getOwnPropertyDescriptor(field, key);
            if (Reflect.defineProperty(field, key, { configurable: true, ...descriptor })) {
                original.set(key, previous);
            }
        }
        const prototype = field instanceof HTMLInputElement
            ? HTMLInputElement.prototype
            : HTMLTextAreaElement.prototype;
        const range = field.setSelectionRange;
        guard("select", { value() {}, writable: true });
        guard("setSelectionRange", {
            writable: true,
            value(start, end) {
                if (start !== 0 || end < this.value.length) {
                    return range.apply(this, arguments);
                }
            }
        });
        for (const key of ["selectionStart", "selectionEnd"]) {
            const { get, set } = Object.getOwnPropertyDescriptor(prototype, key);
            guard(key, {
                get,
                set(position) {
                    const start = key === "selectionStart" ? position : this.selectionStart;
                    const end = key === "selectionEnd" ? position : this.selectionEnd;
                    if (start !== 0 || end < this.value.length) {
                        set.call(this, position);
                    }
                }
            });
        }
        restoreSelection = function restore() {
            for (const [key, descriptor] of original) {
                if (descriptor) {
                    Object.defineProperty(field, key, descriptor);
                } else {
                    delete field[key];
                }
            }
        };
    }
    window.addEventListener("pointerdown", beginClick, true);
    window.addEventListener("mousedown", function repeat(event) {
        if (event.detail > 1) {
            endClick();
        }
    }, true);
    window.addEventListener("pointerup", function released() {
        if (restoreSelection) {
            releaseFrame = requestAnimationFrame(function afterClick() {
                releaseFrame = requestAnimationFrame(endClick);
            });
        }
    }, true);
    window.addEventListener("pointercancel", endClick, true);
    window.addEventListener("keydown", endClick, true);
    window.addEventListener("blur", endClick);
    const root = window.top;
    for (let view = window; view !== root; view = view.parent) {
        if (!view.frameElement) {
            return;
        }
    }
    const host = root.chrome?.webview;
    if (!host || !/^(https?|gophers?):$/.test(root.location.protocol)) {
        return;
    }
    const post = host.postMessage.bind(host);
    const stringify = JSON.stringify;
    const value = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value");
    const read = Function.prototype.call.bind(value.get);
    const write = Function.prototype.call.bind(value.set);
    const types = new Set(["text", "search", "url", "email", "tel", "number"]);
    const masked = new WeakSet();
    let edited = new WeakMap();
    let maskActive = false;
    let maskState = "";
    let enabled = false;
    let active = null;
    let address = "";
    let ticket = "";
    let rectangle = null;
    let pendingLayout = null;
    let pendingMenu = null;
    let clipState = "";
    let frame = 0;
    let changed = false;
    let browserEdited = false;
    function send(message) {
        post("__FORM_CHANNEL__" + stringify(message));
    }
    function fieldName(field) {
        if (!(field instanceof HTMLInputElement)) {
            return "";
        }
        const style = getComputedStyle(field);
        if (field.type === "password"
                || style.webkitTextSecurity && style.webkitTextSecurity !== "none"
                || /\b(?:current|new)-password\b/i.test(field.autocomplete)) {
            masked.add(field);
            edited.delete(field);
        }
        if (!types.has(field.type) && field.type !== "password"
                || field.matches(":disabled")
                || field.readOnly
                || !field.isConnected
                || style.visibility !== "visible"
                || style.opacity === "0") {
            return "";
        }
        if (masked.has(field)) {
            return "password";
        }
        const name = field.name || field.id || field.placeholder;
        if (name) {
            return field.type + ":" + name.slice(0, 240);
        }
        const inputs = document.getElementsByTagName("input");
        return field.type + ":" + location.pathname.slice(0, 210) + ":" + Array.from(inputs).indexOf(field);
    }
    function detach() {
        cancelAnimationFrame(frame);
        maskActive = false;
        maskState = "";
        pendingLayout = null;
        pendingMenu = null;
        active = null;
    }
    function release() {
        if (active) {
            detach();
            send({ action: "close", ticket });
        }
    }
    function bounds(field) {
        const box = field.getBoundingClientRect();
        for (let view = window; view !== root; view = view.parent) {
            const owner = view.frameElement;
            if (!owner
                    || box.left < 0
                    || box.top < 0
                    || box.right > view.innerWidth
                    || box.bottom > view.innerHeight) {
                return null;
            }
            const outer = owner.getBoundingClientRect();
            box.x += outer.left + owner.clientLeft;
            box.y += outer.top + owner.clientTop;
        }
        return box;
    }
    function borderClip(field, box) {
        const style = getComputedStyle(field);
        const scale = root.devicePixelRatio * root.visualViewport.scale;
        const zoom = scale * (field.currentCSSZoom || 1);
        const width = box.width * scale;
        const height = box.height * scale;
        const outline = style.outlineStyle === "none" ? 0 : Math.max(0, -parseFloat(style.outlineOffset));
        function inset(value) {
            return Math.round(Math.max(outline, parseFloat(value)) * zoom);
        }
        function length(value, span) {
            const amount = parseFloat(value) || 0;
            return value.endsWith("%") ? span * amount / 100 : amount * zoom;
        }
        function radius(value) {
            const parts = value.split(" ");
            return [length(parts[0], width), length(parts[1] || parts[0], height)];
        }
        const left = inset(style.borderLeftWidth);
        const top = inset(style.borderTopWidth);
        const right = inset(style.borderRightWidth);
        const bottom = inset(style.borderBottomWidth);
        const tl = radius(style.borderTopLeftRadius);
        const tr = radius(style.borderTopRightRadius);
        const br = radius(style.borderBottomRightRadius);
        const bl = radius(style.borderBottomLeftRadius);
        const ratio = Math.min(1, width / (tl[0] + tr[0]), width / (bl[0] + br[0]),
            height / (tl[1] + bl[1]), height / (tr[1] + br[1]));
        function inner(pair, x, y) {
            const rx = Math.max(0, Math.round(pair[0] * ratio) - x);
            const ry = Math.max(0, Math.round(pair[1] * ratio) - y);
            return [rx, ry];
        }
        const corners = [
            inner(tl, left, top),
            inner(tr, right, top),
            inner(br, right, bottom),
            inner(bl, left, bottom)
        ];
        return { left, top, right, bottom, corners };
    }
    function checkPosition() {
        if (!active) {
            return;
        }
        const box = bounds(active);
        if (!box
                || address !== root.location.href
                || !fieldName(active)
                || maskActive !== masked.has(active)
                || maskActive && !document.hasFocus()
                || active !== document.activeElement) {
            release();
            return;
        }
        if (pendingMenu) {
            send({ action: "menu", ticket, ...pendingMenu });
            pendingMenu = null;
        }
        const clip = borderClip(active, box);
        const state = stringify(clip);
        if (box.left !== rectangle.left
                || box.top !== rectangle.top
                || box.width !== rectangle.width
                || box.height !== rectangle.height) {
            if (maskActive || !box.width || !box.height) {
                release();
                return;
            }
            const position = fieldLayout(active, box);
            rectangle = box;
            clipState = state;
            pendingLayout = read(active) ? null : position.layout;
            send({ action: "position", ticket, ...position, clip });
        } else if (pendingLayout && read(active)) {
            const { layout } = fieldLayout(active, box);
            if (layout.left !== pendingLayout.left
                    || layout.right !== pendingLayout.right
                    || layout.baseline !== pendingLayout.baseline) {
                send({ action: "align", ticket, layout });
            }
            pendingLayout = null;
        }
        if (state !== clipState) {
            clipState = state;
            send({ action: "clip", ticket, clip });
        }
        frame = requestAnimationFrame(checkPosition);
    }
    function fontFace(context, prefix, family, sample, width) {
        const families = family.match(/"[^"]*"|'[^']*'|[^,]+/g) || [];
        for (const entry of families) {
            const face = entry.trim().replace(/^["']|["']$/g, "");
            if (face === "system-ui") {
                return "";
            }
            if (face === "monospace" || face === "ui-monospace") {
                context.font = prefix + "Consolas";
                return context.measureText(sample).width === width ? "Consolas" : "Courier New";
            }
            if (face === "sans-serif") {
                return "Arial";
            }
            if (face === "serif") {
                return "Times New Roman";
            }
            context.font = prefix + '"' + face + '", monospace';
            if (context.measureText(sample).width === width) {
                context.font = prefix + '"' + face + '", sans-serif';
                if (context.measureText(sample).width === width) {
                    return face;
                }
            }
        }
        return "";
    }
    function valueBounds(field) {
        const length = read(field).length;
        if (!length || field.selectionStart === null || typeof field.createValueRange !== "function") {
            return null;
        }
        const range = field.createValueRange(0, length);
        try {
            const rect = range.getBoundingClientRect();
            if (!rect.height) {
                return null;
            }
            const box = field.getBoundingClientRect();
            rect.x += field.scrollLeft - box.left;
            rect.y += field.scrollTop - box.top;
            return rect;
        } finally {
            range.disconnect();
        }
    }
    function fieldLayout(field, box) {
        const view = root.visualViewport;
        const scale = root.devicePixelRatio * view.scale;
        const originX = (box.left - view.offsetLeft) * scale;
        const originY = (box.top - view.offsetTop) * scale;
        const x = Math.round(originX);
        const y = Math.round(originY);
        const width = Math.round(box.width * scale);
        const height = Math.round(box.height * scale);
        const layout = textLayout(field, box, scale, originX - x, originY - y);
        return { x, y, width, height, layout };
    }
    function textLayout(field, box, scale, dx, dy) {
        const style = getComputedStyle(field);
        const zoom = scale * (field.currentCSSZoom || 1);
        const size = parseFloat(style.fontSize) * zoom;
        const weight = Number(style.fontWeight);
        const italic = style.fontStyle !== "normal";
        const rtl = style.direction === "rtl";
        let align = style.textAlign;
        if (align === "start" || align === "end") {
            align = (align === "start") === rtl ? "right" : "left";
        }
        const top = parseFloat(style.borderTopWidth) + parseFloat(style.paddingTop);
        const bottom = parseFloat(style.borderBottomWidth) + parseFloat(style.paddingBottom);
        let left = parseFloat(style.borderLeftWidth) + parseFloat(style.paddingLeft);
        let right = parseFloat(style.borderRightWidth) + parseFloat(style.paddingRight);
        let indent = parseFloat(style.textIndent) || 0;
        if (style.textIndent.endsWith("%")) {
            indent *= (box.width * scale / zoom - left - right) / 100;
        }
        if (rtl) {
            right += indent;
        } else {
            left += indent;
        }
        const rect = masked.has(field) ? null : valueBounds(field);
        const width = box.width * scale;
        let center = dy + (box.height * scale + (top - bottom) * zoom) / 2;
        left *= zoom;
        right = width - right * zoom;
        if (rect) {
            center = dy + (rect.top + rect.height / 2) * scale;
            if (field.scrollWidth <= field.clientWidth) {
                if (align === "left") {
                    left = rect.left * scale;
                } else if (align === "right") {
                    right = rect.right * scale;
                }
            }
        }
        const context = document.createElement("canvas").getContext("2d");
        let face = "";
        let baseline = 0;
        if (context) {
            const prefix = (italic ? "italic " : "") + weight + " " + size + "px ";
            const sample = "MiWg 0123456789";
            context.font = prefix + style.fontFamily;
            const metrics = context.measureText(sample);
            const ascent = Math.round(metrics.fontBoundingBoxAscent);
            const descent = Math.round(metrics.fontBoundingBoxDescent);
            if (Number.isFinite(ascent + descent)) {
                const line = rect ? dy + rect.top * scale + ascent : center + (ascent - descent) / 2;
                baseline = Math.round(line);
            }
            face = fontFace(context, prefix, style.fontFamily, sample, metrics.width);
        }
        return {
            size: Math.round(size),
            face,
            weight,
            italic,
            rtl,
            align,
            left: Math.round(dx + left),
            right: Math.round(width) - Math.round(dx + right),
            baseline,
            center
        };
    }
    function selection(field) {
        const length = read(field).length;
        const start = field.selectionStart ?? length;
        const end = field.selectionEnd ?? start;
        const backward = field.selectionDirection === "backward";
        return { length, start, end, backward };
    }
    function updateMask() {
        const mask = selection(active);
        const state = stringify(mask);
        if (maskState !== state) {
            maskState = state;
            send({ action: "mask", ticket, mask });
        }
    }
    function menuPosition(event, field) {
        event.preventDefault();
        if (event.button !== 2) {
            return { x: -1, y: -1 };
        }
        const box = field.getBoundingClientRect();
        const scale = root.devicePixelRatio * root.visualViewport.scale;
        const x = Math.round((event.clientX - box.left) * scale);
        const y = Math.round((event.clientY - box.top) * scale);
        return { x, y };
    }
    function focus(event) {
        const menu = event.type === "contextmenu";
        if (!event.isTrusted
                || !menu && !document.hasFocus()
                || event.type === "keyup" && event.key !== "Tab"
                || event.type === "click" && event.button !== 0) {
            return;
        }
        const field = event.target;
        const clickCount = event.type === "click" && !event.ctrlKey && !event.shiftKey ? event.detail : 0;
        if (clickCount === 3
                && field instanceof HTMLTextAreaElement
                && field.rows === 1
                && field === document.activeElement
                && !field.value.includes("\n")) {
            field.select();
            return;
        }
        if (menu && field !== document.activeElement && fieldName(field)) {
            field.focus({ preventScroll: true });
        }
        const name = fieldName(field);
        if (!name || field !== document.activeElement || event.isComposing) {
            return;
        }
        const password = name === "password";
        if (!password && event.type === "click" && field.matches('[role="combobox"][aria-expanded]')) {
            return;
        }
        if (active === field && password === maskActive) {
            if (password) {
                updateMask();
                return;
            }
            if (menu) {
                pendingMenu = menuPosition(event, field);
                return;
            }
        }
        const text = password ? "" : read(field);
        if (enabled && !password && event.type === "input") {
            if (text.length <= 256) {
                edited.set(field, text);
            } else {
                edited.delete(field);
            }
        }
        const box = bounds(field);
        if (!box || !box.width || !box.height) {
            release();
            return;
        }
        const mask = selection(field);
        let click;
        if (clickCount && !password) {
            const repeat = active === field && !maskActive && clickCount > 1;
            const rect = field.getBoundingClientRect();
            if (repeat) {
                rect.x += rectangle.left - box.left;
                rect.y += rectangle.top - box.top;
            }
            const scale = root.devicePixelRatio * root.visualViewport.scale;
            click = {
                count: clickCount,
                x: Math.round((event.clientX - rect.left) * scale),
                y: Math.round((event.clientY - rect.top) * scale)
            };
            if (repeat) {
                send({ action: "select", ticket, mask, click });
                return;
            }
        }
        release();
        const { x, y, width, height, layout } = fieldLayout(field, box);
        maskActive = password;
        pendingLayout = !password && !text ? layout : null;
        maskState = stringify(mask);
        const limit = field.maxLength;
        if (menu && !password && limit && layout.size > 0 && layout.size <= height) {
            const view = root.visualViewport;
            const scale = root.devicePixelRatio * view.scale;
            if (x >= 0
                    && y >= 0
                    && x + width <= Math.round(view.width * scale) + 1
                    && y + height <= Math.round(view.height * scale) + 1) {
                pendingMenu = menuPosition(event, field);
            }
        }
        const clip = borderClip(field, box);
        clipState = stringify(clip);
        rectangle = box;
        active = field;
        address = root.location.href;
        ticket = Array.from(crypto.getRandomValues(new Uint32Array(4))).join("-");
        changed = false;
        browserEdited = event.type === "input";
        send({ action: "open", ticket, name, text, mask, x, y, width, height, layout, clip, limit, click });
    }
    function remember(event) {
        if (!enabled || !event.isTrusted) {
            return;
        }
        const target = event.target;
        if (event.type === "change" && target.form) {
            return;
        }
        const fields = [];
        const inputs = event.type === "submit" ? target.elements : [target];
        for (const field of inputs) {
            if (!edited.has(field)) {
                continue;
            }
            const name = fieldName(field);
            const text = edited.get(field);
            if (name && name !== "password" && text === read(field) && text.trim() && text.length <= 256) {
                fields.push({ name, value: text });
            }
        }
        if (fields.length) {
            send({ action: "save", fields });
        }
    }
    function receive(event) {
        const data = event.type === "forms:edit" ? event.detail : event.data;
        if (data === "forms:enable") {
            enabled = true;
            return;
        }
        if (data === "forms:disable") {
            enabled = false;
            edited = new WeakMap();
            return;
        }
        if (!active || data?.formTicket !== ticket) {
            return;
        }
        const field = active;
        if (data.action === "skip" || data.action === "detach") {
            detach();
            return;
        }
        if (data.name !== fieldName(field) || document.activeElement !== field) {
            release();
            return;
        }
        if (maskActive) {
            if (data.action === "attached") {
                updateMask();
                checkPosition();
            }
            return;
        }
        if (data.action === "attached") {
            if (data.value !== read(field)) {
                release();
                return;
            }
            checkPosition();
            return;
        }
        if (data.value !== read(field)) {
            write(field, data.value);
            if (enabled) {
                edited.set(field, read(field));
            }
            changed = true;
            field.dispatchEvent(new Event("input", { bubbles: true, composed: true }));
        }
        if (field.selectionStart !== null) {
            field.setSelectionRange(data.start, data.end);
        }
        if (data.action === "finish" || data.action === "enter") {
            detach();
            if (changed && fieldName(field) === data.name) {
                if (!browserEdited) {
                    field.dispatchEvent(new Event("change", { bubbles: true }));
                }
                if (enabled && !field.form && fieldName(field) === data.name && read(field) === data.value) {
                    send({ action: "save", fields: [{ name: data.name, value: data.value }] });
                }
            }
            if (data.action === "enter") {
                const ready = field === document.activeElement && fieldName(field) === data.name;
                send({ action: ready ? "enter" : "close", ticket: data.formTicket });
            }
        }
    }
    function connect() {
        host.addEventListener("message", receive);
        root.addEventListener("forms:edit", receive);
        send({ action: "ready" });
    }
    function disconnect() {
        release();
        host.removeEventListener("message", receive);
        root.removeEventListener("forms:edit", receive);
    }
    window.addEventListener("click", focus, true);
    window.addEventListener("contextmenu", focus, true);
    window.addEventListener("blur", function blur(event) {
        if (maskActive && (event.target === active || event.target === window)) {
            release();
        }
    }, true);
    document.addEventListener("selectionchange", function selectionChanged() {
        if (maskActive && active === document.activeElement) {
            updateMask();
        }
    }, true);
    window.addEventListener("keyup", focus, true);
    window.addEventListener("input", focus, true);
    window.addEventListener("submit", remember, true);
    window.addEventListener("change", remember, true);
    window.addEventListener("pagehide", disconnect);
    window.addEventListener("scroll", function scroll(event) {
        if (event.target !== active) {
            release();
        }
    }, true);
    window.addEventListener("resize", release);
    document.addEventListener("DOMContentLoaded", function ready() {
        for (const field of document.querySelectorAll("input[type=password]")) {
            masked.add(field);
        }
        connect();
    });
    window.addEventListener("pageshow", function restored(event) {
        if (event.persisted) {
            connect();
        }
    });
})()
)JS";
static constexpr std::wstring_view ChannelToken = L"__FORM_CHANNEL__";

/// Writes the failed form operation and its HRESULT to the debugger.
static void ReportFormError(const wchar_t* operation, HRESULT result) {
    wchar_t diagnostic[160] = {};
    swprintf_s(diagnostic, L"AutoComplete: %s failed (0x%08X).\n", operation, static_cast<UINT>(result));
    OutputDebugStringW(diagnostic);
}

/// Extracts the site prefix used to keep suggestions separate for each supported origin.
static std::wstring FormSite(const std::wstring& address) {
    if (!address.starts_with(L"https://")
            && !address.starts_with(L"http://")
            && !address.starts_with(L"gopher://")
            && !address.starts_with(L"gophers://")) {
        return {};
    }
    size_t start = address.find(L"://") + 3;
    size_t end = address.find_first_of(L"/?#", start);
    if (end == start || address.find(L'@', start) < end) {
        return {};
    }
    return address.substr(0, end) + L"\n";
}

/// Registers the form script with a unique message identifier for this WebView.
void AutoComplete::Initialize(HWND host, ICoreWebView2Controller* view, ICoreWebView2* page,
        ContextMenu* menu, bool enable) {
    contextMenu = menu;
    parent = host;
    controller = view;
    browser = page;
    enabled = enable;
    GUID id = {};
    HRESULT result = history.Open(browser);
    if (FAILED(result)) {
        ReportFormError(L"Open form history", result);
    }
    wchar_t identifier[40] = {};
    result = CoCreateGuid(&id);
    if (SUCCEEDED(result) && !StringFromGUID2(id, identifier, ARRAYSIZE(identifier))) {
        result = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    if (SUCCEEDED(result)) {
        channel = std::wstring(L"form:") + identifier;
        std::wstring script = FormScript;
        script.replace(script.find(ChannelToken), ChannelToken.size(), channel);
        result = browser->AddScriptToExecuteOnDocumentCreated(script.c_str(), nullptr);
    }
    if (FAILED(result)) {
        ReportFormError(L"Initialize", result);
        Close();
    }
}

/// Updates the suggestion setting and refreshes the active field when it changes.
void AutoComplete::Enable(bool value) {
    bool changed = enabled != value;
    enabled = value;
    if (changed && editing && !password) {
        RefreshSuggestions();
    }
    if (browser) {
        HRESULT result = browser->PostWebMessageAsString(enabled ? L"forms:enable" : L"forms:disable");
        if (FAILED(result)) {
            ReportFormError(L"Configure form suggestions", result);
        }
    }
}

/// Hides the native field and optionally returns keyboard focus to the page.
void AutoComplete::Hide(bool returnFocus) {
    bool focused = returnFocus && editing && GetFocus() == edit;
    enterPending = false;
    if (editing) {
        editing = false;
        if (password) {
            HideMaskCaret();
        } else {
            KeepPageFocus(false);
        }
        UpdateField(L"detach");
        suggestions.Enable(false);
        SetWindowPos(edit, nullptr, 0, 0, 0, 0,
            SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW);
        SetWindowTextW(edit, L"");
        suggestions.SetHistory({});
    }
    password = false;
    ticket.clear();
    name.clear();
    address.clear();
    if (focused && controller) {
        HRESULT result = controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        if (FAILED(result)) {
            ReportFormError(L"Return focus to page", result);
        }
    }
}

/// Disconnects the editor from its host and releases the resources retained for the page.
void AutoComplete::Close() {
    contextMenu = nullptr;
    ticket.clear();
    Hide();
    browser = nullptr;
    if (parent) {
        RemoveWindowSubclass(parent, ParentProc, reinterpret_cast<UINT_PTR>(this));
    }
    if (edit) {
        DestroyWindow(edit);
        edit = nullptr;
    }
    suggestions = HistoryAutoComplete{};
    if (font) {
        DeleteObject(font);
        font = nullptr;
    }
    history.Close();
    channel.clear();
    controller = nullptr;
    parent = nullptr;
}

/// Checks that the WebView still displays the page that requested the edit.
bool AutoComplete::IsCurrent(const wchar_t* source) const {
    PWSTR current = nullptr;
    HRESULT result = browser->get_Source(&current);
    bool same = SUCCEEDED(result) && current && wcscmp(current, source) == 0;
    CoTaskMemFree(current);
    return same;
}

/// Validates messages from the form script and dispatches changes for the active field.
bool AutoComplete::HandleMessage(const wchar_t* message, const wchar_t* source) {
    if (channel.empty() || wcsncmp(message, channel.c_str(), channel.size()) != 0) {
        return false;
    }
    if (!source || !IsCurrent(source)) {
        return true;
    }
    try {
        JsonObject request = JsonObject::Parse(message + channel.size());
        winrt::hstring action = request.GetNamedString(L"action");
        if (action == L"ready") {
            Enable(enabled);
        } else if (action == L"close") {
            if (request.GetNamedString(L"ticket") == ticket) {
                ticket.clear();
                Hide(true);
            }
        } else {
            std::wstring site = FormSite(source);
            if (site.empty()) {
                return true;
            }
            if (action == L"open") {
                Hide();
                ticket = request.GetNamedString(L"ticket");
                name = request.GetNamedString(L"name");
                password = name == L"password";
                address = source;
                if (Show(request)) {
                    UpdateField(L"attached");
                } else {
                    UpdateField(L"skip");
                    Hide();
                }
            } else if (action == L"enter") {
                if (enterPending && request.GetNamedString(L"ticket") == ticket && GetFocus() == edit) {
                    SendKey(VK_RETURN, shiftEnter);
                    ticket.clear();
                    Hide(true);
                }
            } else if (action == L"menu") {
                if (editing
                        && !password
                        && request.GetNamedString(L"ticket") == ticket
                        && GetFocus() == edit) {
                    LONG x = static_cast<LONG>(request.GetNamedNumber(L"x"));
                    LONG y = static_cast<LONG>(request.GetNamedNumber(L"y"));
                    LPARAM position = -1;
                    if (x != -1 || y != -1) {
                        RECT bounds = {};
                        if (!GetWindowRect(edit, &bounds)) {
                            return true;
                        }
                        position = MAKELPARAM(bounds.left + x, bounds.top + y);
                    }
                    if (!PostMessageW(edit, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(edit), position)) {
                        ReportFormError(L"Open form context menu", HRESULT_FROM_WIN32(GetLastError()));
                    }
                }
            } else if (action == L"select") {
                if (editing && !password && request.GetNamedString(L"ticket") == ticket) {
                    UpdateSelection(request);
                }
            } else if (action == L"mask") {
                if (editing && password && request.GetNamedString(L"ticket") == ticket) {
                    UpdateMask(request.GetNamedObject(L"mask"));
                }
            } else if (action == L"position") {
                if (editing
                        && !password
                        && request.GetNamedString(L"ticket") == ticket
                        && !PlaceEdit(request)) {
                    Hide(true);
                }
            } else if (action == L"align") {
                if (editing && !password && request.GetNamedString(L"ticket") == ticket) {
                    AlignText(request.GetNamedObject(L"layout"));
                }
            } else if (action == L"clip") {
                if (editing
                        && request.GetNamedString(L"ticket") == ticket
                        && !ClipEdit(request.GetNamedObject(L"clip"))) {
                    Hide(true);
                }
            } else if (enabled && action == L"save") {
                history.Remember(site, request.GetNamedArray(L"fields"));
            }
        }
    } catch (const winrt::hresult_error& error) {
        Hide();
        ReportFormError(L"Process form message", error.code());
    }
    return true;
}

/// Creates the native edit with the alignment and input behavior of the page field.
bool AutoComplete::CreateEdit(const JsonObject& layout) {
    winrt::hstring align = layout.GetNamedString(L"align");
    DWORD alignment = ES_LEFT;
    if (align == L"right") {
        alignment = ES_RIGHT;
    } else if (align == L"center") {
        alignment = ES_CENTER;
    }
    DWORD extended = 0;
    if (layout.GetNamedBoolean(L"rtl")) {
        extended |= WS_EX_RTLREADING;
    }
    if (password) {
        extended |= WS_EX_LAYERED | WS_EX_TRANSPARENT;
        alignment |= ES_PASSWORD | ES_NOHIDESEL;
    }
    if (edit) {
        DestroyWindow(edit);
        suggestions = HistoryAutoComplete{};
    }
    DWORD style = WS_CHILD | WS_CLIPSIBLINGS | ES_AUTOHSCROLL | alignment;
    edit = CreateWindowExW(extended, WC_EDITW, nullptr, style, 0, 0, 0, 0,
        parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!edit) {
        return false;
    }
    if (!InstallSelectionEditHandler(edit)) {
        DestroyWindow(edit);
        edit = nullptr;
        return false;
    }
    if (password) {
        if (!SetLayeredWindowAttributes(edit, 0, 255, LWA_ALPHA)) {
            DestroyWindow(edit);
            edit = nullptr;
            return false;
        }
        SendMessageW(edit, EM_SETPASSWORDCHAR, L'*', 0);
    } else {
        suggestions.Attach(edit, false, false);
    }
    UINT_PTR id = reinterpret_cast<UINT_PTR>(this);
    if (!SetWindowSubclass(edit, EditProc, id, id) || !SetWindowSubclass(parent, ParentProc, id, id)) {
        DestroyWindow(edit);
        suggestions = HistoryAutoComplete{};
        edit = nullptr;
        return false;
    }
    return true;
}

/// Selects a font for the native editor using the page field's text metrics.
void AutoComplete::SetEditFont(const JsonObject& layout) {
    HFONT replacement = CreateSystemDialogFont(parent);
    if (!replacement) {
        return;
    }
    LOGFONTW metrics = {};
    if (GetObjectW(replacement, sizeof(metrics), &metrics)) {
        metrics.lfHeight = -static_cast<LONG>(layout.GetNamedNumber(L"size"));
        metrics.lfWeight = static_cast<LONG>(layout.GetNamedNumber(L"weight"));
        metrics.lfItalic = layout.GetNamedBoolean(L"italic");
        winrt::hstring face = layout.GetNamedString(L"face");
        if (!face.empty() && face.size() < LF_FACESIZE) {
            wcscpy_s(metrics.lfFaceName, face.c_str());
            metrics.lfCharSet = DEFAULT_CHARSET;
            metrics.lfPitchAndFamily = DEFAULT_PITCH;
        }
        HFONT scaled = CreateFontIndirectW(&metrics);
        if (scaled) {
            DeleteObject(replacement);
            replacement = scaled;
        }
    }
    SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), FALSE);
    DeleteObject(font);
    font = replacement;
}

/// Positions the native text relative to the original field's content rectangle.
void AutoComplete::AlignText(const JsonObject& layout) {
    RECT bounds = {};
    POINT origin = {};
    RECT client = {};
    RECT text = {};
    TEXTMETRICW metrics = {};
    GetWindowRect(edit, &bounds);
    ClientToScreen(edit, &origin);
    GetClientRect(edit, &client);
    DWORD margins = static_cast<DWORD>(SendMessageW(edit, EM_GETMARGINS, 0, 0));
    SendMessageW(edit, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&text));
    text.left -= LOWORD(margins);
    text.right += HIWORD(margins);
    LONG leftInset = origin.x + text.left - bounds.left;
    LONG rightInset = bounds.right - origin.x - text.right;
    LONG left = static_cast<LONG>(layout.GetNamedNumber(L"left")) - leftInset;
    LONG right = static_cast<LONG>(layout.GetNamedNumber(L"right")) - rightInset;
    left = std::max(0L, left);
    right = std::max(0L, right);
    if (!ReadControlMetrics(edit, &metrics)) {
        return;
    }
    DWORD target = 0;
    if (left + right + metrics.tmAveCharWidth <= text.right - text.left) {
        target = MAKELONG(left, right);
    }
    if (target != margins) {
        SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, target);
    }
    LONG baseline = static_cast<LONG>(layout.GetNamedNumber(L"baseline"));
    if (!baseline) {
        double center = layout.GetNamedNumber(L"center");
        baseline = std::lround(center + (metrics.tmAscent - metrics.tmDescent) / 2.0);
    }
    LONG nativeBaseline = origin.y + text.top + metrics.tmAscent - bounds.top - topInset;
    LONG spare = std::max(0L, client.bottom + topInset - text.top - metrics.tmHeight);
    LONG inset = std::clamp(baseline - nativeBaseline, 0L, spare);
    if (inset != topInset) {
        topInset = inset;
        if (editing) {
            SetWindowPos(edit, nullptr, 0, 0, 0, 0,
                SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
        }
    }
}

/// Measures the distance from the top of the edit window to its text area.
RECT AutoComplete::TopInset() const {
    RECT bounds = {};
    RECT client = {};
    GetWindowRect(edit, &bounds);
    GetClientRect(edit, &client);
    MapWindowPoints(edit, HWND_DESKTOP, reinterpret_cast<POINT*>(&client), 2);
    OffsetRect(&client, -bounds.left, -bounds.top);
    client.bottom = client.top;
    client.top -= topInset;
    return client;
}

/// Cuts the area outside a rounded corner from the editor's visible region.
static bool ClipCorner(HRGN region, const RECT& box, UINT index, LONG rx, LONG ry) {
    if (!rx || !ry) {
        return true;
    }
    bool right = index == 1 || index == 2;
    bool bottom = index >= 2;
    LONG x = right ? box.right - rx : box.left + rx;
    LONG y = bottom ? box.bottom - ry : box.top + ry;
    LONG left = right ? x : box.left;
    LONG top = bottom ? y : box.top;
    HRGN corner = CreateRectRgn(left, top, left + rx, top + ry);
    HRGN ellipse = CreateEllipticRgn(x - rx, y - ry, x + rx, y + ry);
    bool success = corner
        && ellipse
        && CombineRgn(corner, corner, ellipse, RGN_DIFF) != ERROR
        && CombineRgn(region, region, corner, RGN_DIFF) != ERROR;
    if (ellipse) {
        DeleteObject(ellipse);
    }
    if (corner) {
        DeleteObject(corner);
    }
    return success;
}

/// Clips the editor to the visible field and its rounded corners.
bool AutoComplete::ClipEdit(const JsonObject& clip) const {
    RECT bounds = {};
    if (!GetWindowRect(edit, &bounds)) {
        return false;
    }
    LONG width = bounds.right - bounds.left;
    LONG height = bounds.bottom - bounds.top;
    RECT box = {
        static_cast<LONG>(clip.GetNamedNumber(L"left")),
        static_cast<LONG>(clip.GetNamedNumber(L"top")),
        width - static_cast<LONG>(clip.GetNamedNumber(L"right")),
        height - static_cast<LONG>(clip.GetNamedNumber(L"bottom"))
    };
    if (IsRectEmpty(&box) || box.left < 0 || box.top < 0 || box.right > width || box.bottom > height) {
        return false;
    }
    JsonArray corners = clip.GetNamedArray(L"corners");
    POINT radii[4] = {};
    for (UINT index = 0; index < ARRAYSIZE(radii); ++index) {
        JsonArray radius = corners.GetArrayAt(index);
        radii[index].x = std::clamp(static_cast<LONG>(radius.GetNumberAt(0)), 0L, width);
        radii[index].y = std::clamp(static_cast<LONG>(radius.GetNumberAt(1)), 0L, height);
    }
    HRGN region = CreateRectRgnIndirect(&box);
    if (!region) {
        return false;
    }
    for (UINT index = 0; index < ARRAYSIZE(radii); ++index) {
        if (!ClipCorner(region, box, index, radii[index].x, radii[index].y)) {
            DeleteObject(region);
            return false;
        }
    }
    if (!SetWindowRgn(edit, region, editing)) {
        DeleteObject(region);
        return false;
    }
    return true;
}

/// Controls WebView focus emulation while the native edit receives keyboard input.
void AutoComplete::KeepPageFocus(bool value) const {
    const wchar_t* arguments = value ? L"{\"enabled\":true}" : L"{\"enabled\":false}";
    HRESULT result = browser->CallDevToolsProtocolMethod(L"Emulation.setFocusEmulationEnabled", arguments,
        nullptr);
    if (FAILED(result)) {
        ReportFormError(L"Synchronize form focus", result);
    }
}

/// Mirrors the password length and selection without copying the password into the native edit.
void AutoComplete::UpdateMask(const JsonObject& mask) const {
    int length = static_cast<int>(mask.GetNamedNumber(L"length"));
    int start = static_cast<int>(mask.GetNamedNumber(L"start"));
    int end = static_cast<int>(mask.GetNamedNumber(L"end"));
    if (length < 0 || length > 524288 || start < 0 || start > end || end > length) {
        return;
    }
    HideMaskCaret();
    if (length != GetWindowTextLengthW(edit)) {
        std::wstring stars(length, L'*');
        SetWindowTextW(edit, stars.c_str());
    }
    if (mask.GetNamedBoolean(L"backward")) {
        std::swap(start, end);
    }
    SendMessageW(edit, EM_SETSEL, start, end);
    SendMessageW(edit, EM_SCROLLCARET, 0, 0);
    if (start == end) {
        ShowMaskCaret(end, length);
    }
}

/// Removes the password caret only when it belongs to the native editor.
void AutoComplete::HideMaskCaret() const {
    GUITHREADINFO state = { sizeof(state) };
    if (GetGUIThreadInfo(GetCurrentThreadId(), &state) && state.hwndCaret == edit) {
        DestroyCaret();
    }
}

/// Positions the system caret in the masked field using the current font and caret width.
void AutoComplete::ShowMaskCaret(int offset, int length) const {
    GUITHREADINFO state = { sizeof(state) };
    if (!GetGUIThreadInfo(GetCurrentThreadId(), &state)
            || state.hwndCaret
            || GetForegroundWindow() != GetAncestor(parent, GA_ROOT)) {
        return;
    }
    TEXTMETRICW metrics = {};
    if (!ReadControlMetrics(edit, &metrics)) {
        return;
    }
    RECT line = {};
    SendMessageW(edit, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&line));
    LONG x = line.left;
    if (length) {
        int index = std::min(offset, length - 1);
        LRESULT position = SendMessageW(edit, EM_POSFROMCHAR, index, 0);
        if (position == -1) {
            return;
        }
        x = GET_X_LPARAM(position);
        if (offset == length) {
            HDC dc = GetDC(edit);
            if (!dc) {
                return;
            }
            HGDIOBJ previous = SelectObject(dc, font);
            SIZE size = {};
            GetTextExtentPoint32W(dc, L"*", 1, &size);
            SelectObject(dc, previous);
            ReleaseDC(edit, dc);
            x += size.cx;
        }
    } else {
        LONG style = GetWindowLongW(edit, GWL_STYLE);
        if (style & ES_RIGHT) {
            x = line.right;
        } else if (style & ES_CENTER) {
            x = (line.left + line.right) / 2;
        }
    }
    UINT width = 0;
    SystemParametersInfoW(SPI_GETCARETWIDTH, 0, &width, 0);
    x = std::clamp(x, line.left, std::max(line.left, line.right - static_cast<LONG>(width)));
    if (CreateCaret(edit, nullptr, width, metrics.tmHeight)) {
        SetCaretPos(x, line.top);
        ShowCaret(edit);
    }
}

/// Loads suggestions for the active field when form completion is enabled.
void AutoComplete::RefreshSuggestions() {
    std::vector<std::wstring> values;
    if (enabled) {
        try {
            std::wstring key = FormSite(address) + name;
            values = history.Read(key);
        } catch (const winrt::hresult_error& error) {
            ReportFormError(L"Read form history", error.code());
        }
    }
    suggestions.SetHistory(values);
    suggestions.Enable(enabled);
}

/// Places the native editor over a visible input on the current page.
bool AutoComplete::PlaceEdit(const JsonObject& request) {
    BOOL visible = FALSE;
    RECT bounds = {};
    if (GetForegroundWindow() != GetAncestor(parent, GA_ROOT)
            || !IsWindowVisible(parent)
            || FAILED(controller->get_IsVisible(&visible))
            || !visible
            || FAILED(controller->get_Bounds(&bounds))) {
        return false;
    }
    double x = request.GetNamedNumber(L"x");
    double y = request.GetNamedNumber(L"y");
    double width = request.GetNamedNumber(L"width");
    double height = request.GetNamedNumber(L"height");
    JsonObject layout = request.GetNamedObject(L"layout");
    double size = layout.GetNamedNumber(L"size");
    if (x < 0
            || y < 0
            || width < 1
            || height < 1
            || size < 1
            || size > height
            || x + width > bounds.right - bounds.left + 1
            || y + height > bounds.bottom - bounds.top + 1) {
        return false;
    }
    if (!editing) {
        if (!CreateEdit(layout)) {
            return false;
        }
        topInset = 0;
    }
    SetEditFont(layout);
    int left = bounds.left + static_cast<int>(x);
    int top = bounds.top + static_cast<int>(y);
    BOOL placed = SetWindowPos(edit, HWND_TOP, left, top, static_cast<int>(width), static_cast<int>(height),
        SWP_NOACTIVATE | SWP_FRAMECHANGED);
    if (!placed || !ClipEdit(request.GetNamedObject(L"clip"))) {
        return false;
    }
    AlignText(layout);
    return true;
}

bool AutoComplete::Show(const JsonObject& request) {
    if (!PlaceEdit(request)) {
        return false;
    }
    if (!password) {
        winrt::hstring text = request.GetNamedString(L"text");
        int limit = static_cast<int>(request.GetNamedNumber(L"limit"));
        if (!limit) {
            return false;
        }
        SendMessageW(edit, EM_SETLIMITTEXT, limit < 0 ? 32767 : limit, 0);
        if (!SetWindowTextW(edit, text.c_str())) {
            return false;
        }
        RefreshSuggestions();
        UpdateSelection(request);
    }
    BOOL shown = SetWindowPos(edit, HWND_TOP, 0, 0, 0, 0,
        SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
    if (!shown) {
        suggestions.Enable(false);
        suggestions.SetHistory({});
        SetWindowTextW(edit, L"");
        return false;
    }
    editing = true;
    if (password) {
        UpdateMask(request.GetNamedObject(L"mask"));
        return true;
    }
    KeepPageFocus(true);
    SetFocus(edit);
    if (GetFocus() != edit) {
        return false;
    }
    SendMessageW(edit, EM_EMPTYUNDOBUFFER, 0, 0);
    return true;
}

void AutoComplete::UpdateSelection(const JsonObject& request) {
    JsonObject mask = request.GetNamedObject(L"mask");
    WPARAM start = static_cast<WPARAM>(mask.GetNamedNumber(L"start"));
    LPARAM end = static_cast<LPARAM>(mask.GetNamedNumber(L"end"));
    JsonObject click = request.GetNamedObject(L"click", nullptr);
    if (click) {
        RECT bounds = {};
        GetWindowRect(edit, &bounds);
        clickPoint.x = bounds.left + static_cast<LONG>(click.GetNamedNumber(L"x"));
        clickPoint.y = bounds.top + static_cast<LONG>(click.GetNamedNumber(L"y"));
        clickTime = GetTickCount64();
        clicks = static_cast<int>(click.GetNamedNumber(L"count"));
        pageClick = clicks == 1;
        if (clicks == 3) {
            clicks = 0;
            start = 0;
            end = -1;
        }
    }
    SendMessageW(edit, EM_SETSEL, start, end);
}

bool AutoComplete::InClickArea(POINT point) const {
    return abs(point.x - clickPoint.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2
        && abs(point.y - clickPoint.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
}

bool AutoComplete::HandleClick(WPARAM keys, LPARAM position) {
    if (keys & (MK_SHIFT | MK_CONTROL)) {
        clicks = 0;
        return false;
    }
    POINT point = { GET_X_LPARAM(position), GET_Y_LPARAM(position) };
    ClientToScreen(edit, &point);
    ULONGLONG time = GetTickCount64();
    bool repeat = clicks && time - clickTime <= GetDoubleClickTime() && InClickArea(point);
    if (repeat && clicks == 2) {
        clicks = 0;
        return true;
    }
    if (repeat && pageClick) {
        DefSubclassProc(edit, WM_LBUTTONDOWN, MK_LBUTTON, position);
        DefSubclassProc(edit, WM_LBUTTONUP, 0, position);
    }
    pageClick = false;
    clicks = repeat ? 2 : 1;
    clickPoint = point;
    clickTime = time;
    return false;
}

/// Sends the active field's edit state back to the page using its request identifier.
bool AutoComplete::UpdateField(const wchar_t* action) {
    if (ticket.empty() || !browser || !IsCurrent(address.c_str())) {
        return false;
    }
    try {
        JsonObject detail;
        detail.SetNamedValue(L"formTicket", JsonValue::CreateStringValue(ticket));
        detail.SetNamedValue(L"name", JsonValue::CreateStringValue(name));
        detail.SetNamedValue(L"action", JsonValue::CreateStringValue(action));
        if (editing && !password) {
            DWORD start = 0;
            DWORD end = 0;
            SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
            int length = GetWindowTextLengthW(edit);
            std::wstring text(length + 1, L'\0');
            int copied = GetWindowTextW(edit, text.data(), length + 1);
            text.resize(copied);
            detail.SetNamedValue(L"value", JsonValue::CreateStringValue(text));
            detail.SetNamedValue(L"start", JsonValue::CreateNumberValue(start));
            detail.SetNamedValue(L"end", JsonValue::CreateNumberValue(end));
        }
        std::wstring script = L"if(location.href===";
        script += JsonValue::CreateStringValue(address).Stringify();
        script += L")window.dispatchEvent(new CustomEvent('forms:edit',{detail:";
        script += detail.Stringify();
        script += L"}))";
        winrt::check_hresult(browser->ExecuteScript(script.c_str(), nullptr));
        return true;
    } catch (const winrt::hresult_error& error) {
        ReportFormError(L"Update form field", error.code());
        return false;
    }
}

void AutoComplete::SendKey(UINT key, bool shift) const {
    const wchar_t* keyName = key == VK_TAB ? L"Tab" : L"Enter";
    int modifiers = shift ? 8 : 0;
    const wchar_t format[] = L"{\"type\":\"%s\",\"key\":\"%s\",\"code\":\"%s\",\"windowsVirtualKeyCode\":"
        L"%u,\"modifiers\":%d%s}";
    wchar_t params[192] = {};
    const wchar_t* text = key == VK_RETURN ? L",\"text\":\"\\r\"" : L"";
    swprintf_s(params, format, L"keyDown", keyName, keyName, key, modifiers, text);
    HRESULT result = browser->CallDevToolsProtocolMethod(L"Input.dispatchKeyEvent", params, nullptr);
    if (SUCCEEDED(result)) {
        swprintf_s(params, format, L"keyUp", keyName, keyName, key, modifiers, L"");
        result = browser->CallDevToolsProtocolMethod(L"Input.dispatchKeyEvent", params, nullptr);
    }
    if (FAILED(result)) {
        ReportFormError(L"Forward form key", result);
    }
}

/// Ends the edit and forwards Tab or Enter to the page when appropriate.
void AutoComplete::Finish(UINT key) {
    if (!editing) {
        return;
    }
    if (password) {
        Hide();
        return;
    }
    if (key == VK_RETURN) {
        if (!enterPending) {
            shiftEnter = GetKeyState(VK_SHIFT) < 0;
            enterPending = UpdateField(L"enter");
        }
        return;
    }
    UpdateField(L"finish");
    ticket.clear();
    Hide();
    if (!key || !controller) {
        return;
    }
    HRESULT result = controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    if (FAILED(result)) {
        ReportFormError(L"Return focus to form", result);
    } else if (key == VK_TAB) {
        SendKey(key, GetKeyState(VK_SHIFT) < 0);
    }
}

/// Handles input and focus changes without forwarding the Enter that AutoComplete sends on a mouse click.
LRESULT CALLBACK AutoComplete::EditProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR data) {
    AutoComplete* form = reinterpret_cast<AutoComplete*>(data);
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) {
        if (form->HandleClick(wParam, lParam)) {
            DefSubclassProc(window, WM_CANCELMODE, 0, 0);
            SendMessageW(window, EM_SETSEL, 0, -1);
            return 0;
        }
    } else if (message == WM_LBUTTONUP && form->clicks) {
        POINT point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ClientToScreen(window, &point);
        if (!form->InClickArea(point)) {
            form->clicks = 0;
        }
    } else if (message == WM_KEYDOWN
            || message == WM_CANCELMODE
            || message == WM_KILLFOCUS
            || message == WM_RBUTTONDOWN
            || message == WM_MBUTTONDOWN
            || message == WM_XBUTTONDOWN
            || message == WM_SETTEXT
            || message == EM_REPLACESEL) {
        form->clicks = 0;
    }
    if (message == WM_NCHITTEST && form->password) {
        return HTTRANSPARENT;
    }
    if (message == WM_NCCALCSIZE && form->topInset) {
        LRESULT result = DefSubclassProc(window, message, wParam, lParam);
        RECT* client = wParam
            ? &reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam)->rgrc[0]
            : reinterpret_cast<RECT*>(lParam);
        client->top = std::min(client->bottom, client->top + form->topInset);
        return result;
    }
    if (message == WM_NCPAINT && form->topInset) {
        LRESULT result = DefSubclassProc(window, message, wParam, lParam);
        HDC dc = GetWindowDC(window);
        if (dc) {
            RECT inset = form->TopInset();
            FillRect(dc, &inset, GetSysColorBrush(COLOR_WINDOW));
            ReleaseDC(window, dc);
        }
        return result;
    }
    if (message == WM_NCHITTEST && form->topInset) {
        RECT bounds = {};
        GetWindowRect(window, &bounds);
        RECT inset = form->TopInset();
        OffsetRect(&inset, bounds.left, bounds.top);
        POINT point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (PtInRect(&inset, point)) {
            return HTCLIENT;
        }
    }
    if (message == WM_CONTEXTMENU) {
        if (form->editing && !form->password && form->contextMenu && form->edit == window) {
            form->contextMenu->ShowEdit(window, lParam);
        }
        return 0;
    }
    if (message == WM_KEYDOWN && form->editing) {
        if (form->suggestions.HandleKey(window, wParam, lParam) || wParam == VK_RETURN) {
            return 0;
        }
        if (wParam == VK_ESCAPE || wParam == VK_TAB && GetKeyState(VK_CONTROL) >= 0) {
            form->Finish(static_cast<UINT>(wParam));
            return 0;
        }
    }
    if (message == WM_CHAR && wParam == VK_RETURN) {
        form->Finish(VK_RETURN);
        return 0;
    }
    if (message == WM_CHAR && (wParam == VK_ESCAPE || wParam == VK_TAB)) {
        return 0;
    }
    if (message == WM_KILLFOCUS) {
        form->Finish(0);
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, EditProc, subclass);
        form->editing = false;
        form->edit = nullptr;
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

/// Routes parent window notifications for the overlaid form field.
LRESULT CALLBACK AutoComplete::ParentProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR data) {
    AutoComplete* form = reinterpret_cast<AutoComplete*>(data);
    if (message == WM_COMMAND && form->edit && reinterpret_cast<HWND>(lParam) == form->edit) {
        if (form->editing && !form->password && HIWORD(wParam) == EN_CHANGE) {
            form->UpdateField(L"input");
        }
        return 0;
    }
    if (message == WM_SIZE || message == WM_DPICHANGED || message == WM_CANCELMODE) {
        form->Finish(0);
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, ParentProc, subclass);
        form->parent = nullptr;
    }
    return DefSubclassProc(window, message, wParam, lParam);
}
