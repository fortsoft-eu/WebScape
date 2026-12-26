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

(function protectBrowserScrollbars() {
    "use strict";

    const containers = new Set();
    const layers = new Set();
    const changed = new Set();
    const added = new Set();
    const masks = new Map();
    const clips = new Map();
    const roots = new WeakSet();
    const sizes = new ResizeObserver(schedule);
    const mutations = new MutationObserver(update);
    let frame = 0;

    /** Reports the top document's viewport for Back and Forward navigation. */
    function recordScroll() {
        window.chrome.webview.postMessage("scroll:" + Math.round(window.scrollX) + ","
            + Math.round(window.scrollY));
    }

    if (window === window.top) {
        window.addEventListener("scroll", recordScroll, { passive: true });
    }

    function schedule() {
        if (!frame) {
            frame = requestAnimationFrame(refresh);
        }
    }

    function update(records) {
        for (const record of records) {
            if (record.type === "attributes") {
                changed.add(record.target);
            } else {
                for (const node of record.addedNodes) {
                    if (node.nodeType === Node.ELEMENT_NODE) {
                        added.add(node);
                    }
                }
            }
        }
        schedule();
    }

    function observe(root) {
        if (!roots.has(root)) {
            roots.add(root);
            mutations.observe(root, {
                childList: true,
                subtree: true,
                attributes: true,
                attributeFilter: ["style", "class", "hidden", "open", "dir"]
            });
            root.addEventListener("scroll", schedule, true);
            root.addEventListener("transitionend", schedule, true);
            root.addEventListener("animationend", schedule, true);
        }
        added.add(root);
        schedule();
    }

    function scrollable(value) {
        return value === "auto" || value === "scroll" || value === "overlay";
    }

    function classify(element) {
        if (!(element instanceof HTMLElement) || !element.isConnected) {
            return;
        }
        const style = getComputedStyle(element);
        const container = scrollable(style.overflowX) || scrollable(style.overflowY);
        const layer = style.position === "fixed"
            || style.position === "sticky"
            || style.position === "absolute"
            || style.zIndex !== "auto"
            || element.getAttribute("role") === "tooltip"
            || style.backgroundImage.includes("gradient(") && style.pointerEvents === "none";
        if (container) {
            containers.add(element);
        } else {
            containers.delete(element);
        }
        if (layer) {
            layers.add(element);
        } else {
            layers.delete(element);
        }
        if (container || layer) {
            sizes.observe(element);
        } else {
            sizes.unobserve(element);
        }
        if (element.shadowRoot && !roots.has(element.shadowRoot)) {
            observe(element.shadowRoot);
        }
    }

    function scan() {
        observe(document);
    }

    function collect(element, bars) {
        const root = element === document.scrollingElement;
        const width = element.clientWidth;
        const height = element.clientHeight;
        if (!width || !height) {
            return;
        }
        if (!element.checkVisibility({ visibilityProperty: true, opacityProperty: true })) {
            return;
        }
        const style = getComputedStyle(element);
        const left = root ? 0 : element.clientLeft;
        const top = root ? 0 : element.clientTop;
        const outerWidth = root ? innerWidth : element.offsetWidth;
        const outerHeight = root ? innerHeight : element.offsetHeight;
        const box = root ? new DOMRect(0, 0, outerWidth, outerHeight) : element.getBoundingClientRect();
        if (box.right <= 0 || box.bottom <= 0 || box.left >= innerWidth || box.top >= innerHeight) {
            return;
        }
        const scaleX = box.width / outerWidth;
        const scaleY = box.height / outerHeight;
        const x = box.left + left * scaleX;
        const y = box.top + top * scaleY;
        if (element.scrollHeight > height && (root || scrollable(style.overflowY))) {
            const rtl = !root && style.direction === "rtl";
            const border = root ? 0 : parseFloat(rtl ? style.borderLeftWidth : style.borderRightWidth);
            const space = rtl ? left : outerWidth - left - width;
            const size = space - Math.round(border);
            if (size > 0) {
                const start = rtl ? x - size * scaleX : x + width * scaleX;
                bars.push({ element, rect: new DOMRect(start, y, size * scaleX, height * scaleY) });
            }
        }
        if (element.scrollWidth > width && (root || scrollable(style.overflowX))) {
            const border = root ? 0 : parseFloat(style.borderBottomWidth);
            const size = outerHeight - top - height - Math.round(border);
            if (size > 0) {
                const rect = new DOMRect(x, y + height * scaleY, width * scaleX, size * scaleY);
                bars.push({ element, rect });
            }
        }
    }

    function visibleTrack(bar, required) {
        const { rect } = bar;
        let element = bar.element;
        bar.ancestors = new Set();
        while (element) {
            bar.ancestors.add(element);
            const style = getComputedStyle(element);
            if (element !== bar.element && element !== document.scrollingElement) {
                if (style.overflowX !== "visible" || style.overflowY !== "visible") {
                    const box = element.getBoundingClientRect();
                    if (style.overflowX !== "visible") {
                        const right = Math.min(rect.right, box.right);
                        rect.x = Math.max(rect.left, box.left);
                        rect.width = right - rect.x;
                    }
                    if (style.overflowY !== "visible") {
                        const bottom = Math.min(rect.bottom, box.bottom);
                        rect.y = Math.max(rect.top, box.top);
                        rect.height = bottom - rect.y;
                    }
                    if (rect.width <= 0 || rect.height <= 0) {
                        return false;
                    }
                }
            }
            element = element.parentElement || element.getRootNode().host;
        }
        for (const ancestor of bar.ancestors) {
            if (masks.has(ancestor) || getComputedStyle(ancestor).maskImage.includes("gradient(")) {
                required.set(ancestor, "none");
            }
        }
        return true;
    }

    function protectLayer(layer, bars, required) {
        const box = layer.getBoundingClientRect();
        if (!box.width || !box.height) {
            return;
        }
        const scaleX = layer.offsetWidth / box.width;
        const scaleY = layer.offsetHeight / box.height;
        const origin = "-100vmax -100vmax";
        let holes = "";
        for (const { ancestors, rect } of bars) {
            if (box.left >= rect.right
                    || box.right <= rect.left
                    || box.top >= rect.bottom
                    || box.bottom <= rect.top
                    || ancestors.has(layer)) {
                continue;
            }
            const left = (rect.left - box.left) * scaleX + "px";
            const right = (rect.right - box.left) * scaleX + "px";
            const top = (rect.top - box.top) * scaleY + "px";
            const bottom = (rect.bottom - box.top) * scaleY + "px";
            const start = left + " " + top;
            holes += ", " + start + ", " + right + " " + top + ", " + right + " " + bottom + ", "
                + left + " " + bottom + ", " + start + ", " + origin;
        }
        if (holes) {
            const end = "calc(100% + 100vmax)";
            const outline = origin + ", " + end + " -100vmax, " + end + " " + end + ", -100vmax " + end
                + ", " + origin;
            required.set(layer, "polygon(evenodd, " + outline + holes + ")");
        }
    }

    function apply(property, active, required) {
        for (const [element, saved] of active) {
            if (!required.has(element)) {
                if (element.style.getPropertyValue(property) === saved.applied) {
                    element.style.setProperty(property, saved.value, saved.priority);
                }
                active.delete(element);
            }
        }
        for (const [element, value] of required) {
            const style = element.style;
            const current = style.getPropertyValue(property);
            let saved = active.get(element);
            if (!saved || saved.applied !== current) {
                saved = { value: current, priority: style.getPropertyPriority(property) };
                active.set(element, saved);
            } else if (saved.requested === value) {
                continue;
            }
            style.setProperty(property, value, "important");
            saved.requested = value;
            saved.applied = style.getPropertyValue(property);
        }
    }

    function refresh() {
        frame = 0;
        for (const root of added) {
            if (!root.isConnected) {
                continue;
            }
            changed.add(root);
            for (const element of root.querySelectorAll("*")) {
                changed.add(element);
            }
        }
        added.clear();
        for (const element of changed) {
            classify(element);
        }
        changed.clear();
        const bars = [];
        const root = document.scrollingElement;
        if (root) {
            collect(root, bars);
        }
        for (const element of containers) {
            if (!element.isConnected) {
                sizes.unobserve(element);
                containers.delete(element);
            } else if (element !== root) {
                collect(element, bars);
            }
        }
        const requiredMasks = new Map();
        const requiredClips = new Map();
        const tracks = [];
        for (const bar of bars) {
            if (visibleTrack(bar, requiredMasks)) {
                tracks.push(bar);
            }
        }
        for (const layer of layers) {
            if (!layer.isConnected) {
                sizes.unobserve(layer);
                layers.delete(layer);
            } else if (tracks.length) {
                protectLayer(layer, tracks, requiredClips);
            }
        }
        apply("mask-image", masks, requiredMasks);
        apply("clip-path", clips, requiredClips);
    }

    document.addEventListener("DOMContentLoaded", scan, { once: true });
    window.addEventListener("pageshow", scan);
    window.addEventListener("resize", scan);
    observe(document);
})();
