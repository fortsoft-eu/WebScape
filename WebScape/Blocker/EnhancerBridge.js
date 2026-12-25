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

/** Transfers Enhancer preferences from the isolated extension script to the page's main JS context. */
function initializeEnhancerBridge() {
    if (self.webscapeEnhancerListeners) {
        return;
    }
    self.webscapeEnhancerListeners = [];
    const values = {};
    let features;
    let shortcuts = {};

    /** Updates the extension feature gate and command bindings without reloading a document. */
    async function readShortcuts() {
        const stored = await chrome.storage.local.get({ webscapeFeatures: {}, webscapeShortcuts: {} });
        features = stored.webscapeFeatures;
        shortcuts = stored.webscapeShortcuts;
    }

    /** Delivers a configured browser shortcut to the original Enhancer command implementation. */
    function shortcutPressed(event) {
        const context = location.ancestorOrigins.length
            ? location.ancestorOrigins[location.ancestorOrigins.length - 1]
            : location.href;
        if (!features || !featureEnabled(features, "enhancer", context) || event.repeat) {
            return;
        }
        const key = enhancerKey(event);
        for (const [command, assigned] of Object.entries(shortcuts)) {
            if (assigned === key) {
                event.preventDefault();
                event.stopImmediatePropagation();
                chrome.runtime.sendMessage({ request: "webscape-command", command });
                return;
            }
        }
    }

    chrome.storage.onChanged.addListener(readShortcuts);
    readShortcuts();
    document.addEventListener("keydown", shortcutPressed, true);
    const wrapped = new Proxy(values, {
        /** Sends a changed preference object into the page's own JavaScript world. */
        set(target, name, value) {
            target[name] = value;
            document.dispatchEvent(new CustomEvent("WebScapeEnhancerValue", {
                detail: JSON.stringify({ name, value })
            }));
            return true;
        }
    });
    Object.defineProperty(window, "wrappedJSObject", { value: wrapped });
    const port = chrome.runtime.connect({ name: "WebScapeEnhancer" });
    port.onMessage.addListener(
        /** Delivers original Enhancer messages or forwards a host action. */
        function enhancerMessage(message) {
            if (message.message === "webscape-open" || message.message === "webscape-script") {
                document.dispatchEvent(new CustomEvent("WebScapeEnhancerHost", {
                    detail: JSON.stringify(message)
                }));
                return;
            }
            for (const listener of self.webscapeEnhancerListeners) {
                listener(message);
            }
        }
    );
}

/** Retains Firefox's cloned-value assignment semantics across the isolated-world bridge. */
function cloneInto(value) {
    return value;
}

/** Retains the original wrapper call after transferring values through DOM events. */
function XPCNativeWrapper(value) {
    return value;
}

/** Runs an embedded original script in the MAIN world without loading it through page CSP. */
function webscapeRunEnhancer(name, element) {
    document.dispatchEvent(new CustomEvent("WebScapeEnhancerRun", {
        detail: JSON.stringify({ name, dataset: { ...element.dataset } })
    }));
}

initializeEnhancerBridge();
