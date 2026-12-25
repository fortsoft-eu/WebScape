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

import { enhancerCommands } from "./EnhancerCommands.js";
import { enhancerKey, validEnhancerKey } from "./EnhancerKeys.js";

const list = document.getElementById("commands");
const notice = document.getElementById("notice");
let shortcuts = {};

/** Stores the updated shortcut map through the same preferences and XML persistence as Enhancer. */
async function saveShortcut(command, input, event) {
    event.preventDefault();
    if (event.repeat) {
        return;
    }
    if (event.key === "Backspace" || event.key === "Delete") {
        delete shortcuts[command];
        input.value = "";
    } else {
        const key = enhancerKey(event);
        if (!key || !validEnhancerKey(key)) {
            return;
        }
        for (const assigned of Object.values(shortcuts)) {
            if (assigned === key && shortcuts[command] !== key) {
                notice.textContent = "Tato klávesová zkratka už je přiřazena.";
                return;
            }
        }
        shortcuts[command] = key;
        input.value = key.replace(/Key(?=[A-Z]$)|Digit(?=[0-9]$)/, "");
    }
    notice.textContent = "";
    await chrome.storage.local.set({ webscapeShortcuts: shortcuts });
}

/** Builds the complete original command list using the selected Enhancer translations. */
async function initializeShortcuts() {
    const stored = await chrome.storage.local.get({ localecode: "en_US", webscapeShortcuts: {} });
    shortcuts = stored.webscapeShortcuts;
    const response = await fetch("_locales/" + stored.localecode + "/messages.json");
    if (!response.ok) {
        throw new Error("Missing Enhancer shortcut translations");
    }
    const messages = await response.json();
    for (const [command, description] of Object.entries(enhancerCommands)) {
        const row = document.createElement("label");
        const caption = document.createElement("span");
        const input = document.createElement("input");
        const key = description.description.slice(6, -2);
        caption.textContent = messages[key]?.message || command;
        input.readOnly = true;
        input.dataset.command = command;
        input.value = (shortcuts[command] || "").replace(/Key(?=[A-Z]$)|Digit(?=[0-9]$)/, "");
        input.addEventListener("keydown", saveShortcut.bind(null, command, input));
        row.append(caption, input);
        list.append(row);
    }
}

initializeShortcuts().catch(
    /** Displays an initialization failure within the shortcut editor. */
    function reportShortcutFailure(error) {
        notice.textContent = String(error);
    }
);
