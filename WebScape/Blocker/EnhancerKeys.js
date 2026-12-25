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

/** Creates a layout-independent key identifier shared by the shortcut editor and page bridge. */
export function enhancerKey(event) {
    if (["Control", "Shift", "Alt", "Meta"].includes(event.key)) {
        return "";
    }
    const modifiers = [];
    if (event.ctrlKey) {
        modifiers.push("Ctrl");
    }
    if (event.altKey) {
        modifiers.push("Alt");
    }
    if (event.shiftKey) {
        modifiers.push("Shift");
    }
    if (event.metaKey) {
        modifiers.push("Win");
    }
    modifiers.push(event.code);
    return modifiers.join("+");
}

/** Rejects text-only shortcuts while retaining function keys and modified key combinations. */
export function validEnhancerKey(key) {
    return /^(?:(?:Ctrl|Alt|Shift|Win)\+)+(?:Key[A-Z]|Digit[0-9]|[A-Za-z0-9]+)$/.test(key)
        || /^F(?:[1-9]|1[0-9]|2[0-4])$/.test(key);
}
