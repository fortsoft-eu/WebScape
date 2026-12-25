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

import { featureGuard } from "./FeaturePolicy.js";

/** Loads the project-local original extension and builds its guarded document-start MAIN script. */
export async function configureSearchLinkFix(features) {
    const responses = await Promise.all([
        fetch(chrome.runtime.getURL("SearchLinkFix/data/content.js")),
        fetch(chrome.runtime.getURL("SearchLinkFix/Domains.txt"))
    ]);
    for (const response of responses) {
        if (!response.ok) {
            throw new Error("Missing Google search link fix resource: " + response.url);
        }
    }
    let source = await responses[0].text();
    source = source.replaceAll("event.DOM_VK_RETURN", "13");
    source = source.replace(/catch \(e\)\s*\{\s*\/\/[^\n]*\n\s*\}/g,
        'catch(e){console.debug("WebScape Search link fix:",String(e));}');
    const domains = (await responses[1].text()).trim().split(/\s+/);
    const guard = featureGuard(features, "searchLinkFix");
    return "(function initializeNativeSearchLinkFix(){if(!(" + guard + "))return;const domains="
        + JSON.stringify(domains) + ";const host=location.hostname.toLowerCase();if(!domains"
        + ".some(function matchesSearchHost(domain){return host===domain||host.endsWith('.'+"
        + "domain);}))return;\n" + source + "\n})();";
}
