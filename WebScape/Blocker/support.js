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

import { createDeferred } from "./deferred.js";

export const settings = {
    hiddenSettings: { allowGenericProceduralFilters: false },
    userSettings: { advancedUserEnabled: false },
    canFilterResponseData: true
};
export const sessionFirewall = {};
export const logger = {
    enabled: false,
    writeOne: function reportEngineDiagnostic(record) {
        console.error("uBlock Origin:", record.text || record);
    }
};

function noSecret() {
    return "";
}

export async function insertCSS(tabId, details) {
    const target = { tabId, frameIds: [details.frameId || 0] };
    await chrome.scripting.insertCSS({ target, css: details.code, origin: "USER" });
}

self.vAPI = {
    defer: { create: createDeferred },
    tabs: { insertCSS },
    warSecret: { short: noSecret },
    localStorage: self.localStorage,
    canWASM: false
};
