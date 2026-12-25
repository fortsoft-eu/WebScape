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

/** Resolves one feature independently, choosing the most specific matching domain. */
export function featureEnabled(settings, name, address) {
    let host = "";
    try {
        host = new URL(address).hostname.toLowerCase().replace(/\.$/, "");
    } catch (error) {
        console.debug("WebScape: invalid feature context", address, String(error));
    }
    let enabled = settings[name];
    let length = -1;
    for (const rule of settings.sites || []) {
        if (rule[name] !== -1
            && rule[name] !== undefined
            && rule.domain.length > length
            && (host === rule.domain || host.endsWith("." + rule.domain))) {
            enabled = rule[name] === 1;
            length = rule.domain.length;
        }
    }
    return enabled;
}

/** Builds a document-start condition using the top-level page, including cross-origin frames. */
export function featureGuard(settings, name, expected = true) {
    return "(" + featureEnabled.toString() + ")(" + JSON.stringify(settings) + ","
        + JSON.stringify(name) + ",location.ancestorOrigins.length?"
        + "location.ancestorOrigins[location.ancestorOrigins.length-1]:location.href)===" + expected;
}
