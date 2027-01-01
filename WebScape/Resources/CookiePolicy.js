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

/** Declares the extension permissions and startup scripts serialized by prepare.ps1. */
export const cookiePolicyManifest = {
    "manifest_version": 3,
    "name": "WebScape Content Policy",
    "version": "1.0.0",
    "default_locale": "en_US",
    "host_permissions": ["<all_urls>"],
    "permissions": [
        "contentSettings",
        "declarativeNetRequest",
        "declarativeNetRequestFeedback",
        "scripting",
        "storage",
        "unlimitedStorage",
        "webNavigation"
    ],
    "content_scripts": [{
        "matches": ["http://*/*", "https://*/*"],
        "all_frames": true,
        "match_about_blank": true,
        "run_at": "document_start",
        "js": [
            "ubo/js/vapi.js",
            "ubo/js/vapi-client.js",
            "ubo/js/contentscript.js",
            "ubo/js/contentscript-extra.js"
        ]
    }]
};
const enhancerStages = [
    { js: "youtube-isolated-start.js", run_at: "document_start" },
    { js: "youtube-isolated-end.js", run_at: "document_end" },
    { js: "idle-isolated.js", run_at: "document_idle" }
];
for (const stage of enhancerStages) {
    cookiePolicyManifest.content_scripts.push({
        matches: ["*://www.youtube.com/*"],
        exclude_matches: ["*://www.youtube.com/embed/*", "*://www.youtube.com/live_chat*"],
        run_at: stage.run_at,
        js: ["FeatureClient.js", "EnhancerKeysClient.js", "EnhancerBridge.js", "js/" + stage.js]
    });
}
const enhancerFrames = [
    { path: "embed/*", js: "embed-isolated.js" },
    { path: "live_chat*", js: "live-chat-isolated.js" },
    { path: "shorts/*", js: "shorts-isolated.js" }
];
for (const frame of enhancerFrames) {
    cookiePolicyManifest.content_scripts.push({
        matches: ["*://www.youtube.com/" + frame.path],
        all_frames: true,
        run_at: "document_start",
        js: ["FeatureClient.js", "EnhancerKeysClient.js", "EnhancerBridge.js", "js/" + frame.js]
    });
}
cookiePolicyManifest.content_scripts.push({
    matches: ["*://*.youtube.com/*"],
    run_at: "document_end",
    js: ["FeatureClient.js", "shorts.js"]
});
cookiePolicyManifest.web_accessible_resources = [
    { resources: ["resources/*"], matches: ["*://*.youtube.com/*"] }
];
cookiePolicyManifest.options_ui = { page: "html/options.html", open_in_tab: true };

/** Loads the blocker and connects the hidden policy page to the native host. */
async function initializeCookiePolicy() {
    const { featureEnabled } = await import("./FeaturePolicy.js");
    const { configureEnhancer } = await import("./EnhancerHost.js");
    const { configureSearchLinkFix } = await import("./SearchLinkFixHost.js");
    const versionInterval = 6 * 60 * 60 * 1000;
    let versionUrl = "";
    let versionTimer = 0;
    const requestHeaderRuleId = 2;
    const acceptRuleId = 3;
    const refererRuleId = 4;
    const localMediaRuleId = 5;
    const userAgentHints = [
        "Sec-CH-UA",
        "Sec-CH-UA-Arch",
        "Sec-CH-UA-Bitness",
        "Sec-CH-UA-Form-Factors",
        "Sec-CH-UA-Full-Version",
        "Sec-CH-UA-Full-Version-List",
        "Sec-CH-UA-Mobile",
        "Sec-CH-UA-Model",
        "Sec-CH-UA-Platform",
        "Sec-CH-UA-Platform-Version",
        "Sec-CH-UA-WoW64"
    ];
    const fetchMetadata = ["Sec-Fetch-Dest", "Sec-Fetch-User", "Sec-Fetch-Mode", "Sec-Fetch-Site"];
    const cores = new Map();
    let enhancerScript = "";
    let searchLinkFixScript = "";
    let blockerSettings;
    let cookieSettings = "";
    let networkExceptions = [];
    let networkRuleUpdate = Promise.resolve();
    let networkLogTimer = 0;
    const networkLog = [];
    const navigatingTabs = new Map();
    const downloads = new Map();

    /** Sends a transfer result to the native download list. */
    function reportDownload(id, status, data = "") {
        chrome.webview.postMessage("download:" + JSON.stringify({ id, status, data }));
    }

    /** Opens the requested representation using the current browser profile. */
    async function openDownload(request, transfer) {
        const { id, url, page, etag, offset, total, cookies } = request;
        const context = { url, page, method: "GET", type: "main_frame" };
        const decision = self.webscapeFilterRequest(context);
        if (decision.blocked || decision.replacement) {
            throw new Error("The current content rules blocked the download");
        }
        const headers = { [blockerSettings.downloadHeader]: id };
        if (offset === "0") {
            headers["If-Match"] = etag;
        } else {
            headers.Range = "bytes=" + offset + "-";
            headers["If-Range"] = etag;
        }
        const response = await fetch(url, {
            headers,
            credentials: cookies ? "include" : "omit",
            cache: "no-store",
            redirect: "error",
            signal: transfer.controller.signal
        });
        const encoding = response.headers.get("content-encoding");
        const remaining = BigInt(total) - BigInt(offset);
        const length = response.headers.get("content-length");
        let matches = offset === "0" ? response.status === 200 : response.status === 206;
        if (offset !== "0") {
            const range = "bytes " + offset + "-" + (BigInt(total) - 1n) + "/" + total;
            matches = matches && response.headers.get("content-range") === range;
        }
        if (!matches
                || response.headers.get("etag") !== etag
                || encoding && encoding !== "identity"
                || length !== null && length !== String(remaining)
                || !response.body) {
            downloads.delete(id);
            transfer.controller.abort();
            reportDownload(id, response.status === 401 || response.status === 403 ? "denied" : "changed");
            return;
        }
        const responseContext = {
            ...context,
            status: response.status,
            headers: Array.from(response.headers, downloadHeader)
        };
        if (self.webscapeFilterResponse(responseContext).blocked) {
            throw new Error("The current content rules blocked the download response");
        }
        transfer.reader = response.body.getReader();
        await readDownload(id, transfer);
    }

    /** Converts a Fetch response header to the content filter's format. */
    function downloadHeader([name, value]) {
        return { name, value };
    }

    /** Reads one bounded batch and waits for the host to write it before reading more. */
    async function readDownload(id, transfer) {
        const data = new Uint8Array(262144);
        let used = 0;
        const started = performance.now();
        while (used < data.length) {
            if (transfer.position === transfer.chunk.length && !transfer.done) {
                const next = await transfer.reader.read();
                transfer.done = next.done;
                transfer.chunk = next.value || new Uint8Array();
                transfer.position = 0;
            }
            if (transfer.done) {
                break;
            }
            const count = Math.min(transfer.chunk.length - transfer.position, data.length - used);
            data.set(transfer.chunk.subarray(transfer.position, transfer.position + count), used);
            transfer.position += count;
            used += count;
            if (performance.now() - started >= 1000) {
                break;
            }
        }
        if (downloads.get(id) !== transfer) {
            return;
        }
        if (!used) {
            downloads.delete(id);
            reportDownload(id, "end");
            return;
        }
        let bytes = "";
        for (let index = 0; index < used; index += 8192) {
            bytes += String.fromCharCode(...data.subarray(index, Math.min(used, index + 8192)));
        }
        reportDownload(id, "data", btoa(bytes));
    }

    /** Starts, advances or aborts a transfer at the native download list's request. */
    async function handleDownload(event) {
        const request = event.data;
        if (!request || !request.download) {
            return;
        }
        const id = request.id;
        let transfer = downloads.get(id);
        try {
            if (request.download === "start") {
                transfer = { controller: new AbortController(), chunk: new Uint8Array(), position: 0 };
                downloads.set(id, transfer);
                await openDownload(request, transfer);
            } else if (transfer && request.download === "read") {
                await readDownload(id, transfer);
            } else if (transfer && request.download === "stop") {
                downloads.delete(id);
                transfer.controller.abort();
            }
        } catch (error) {
            if (downloads.get(id) === transfer) {
                downloads.delete(id);
                transfer.controller.abort();
                console.warn("WebScape download interrupted", error);
                reportDownload(id, "error");
            }
        }
    }

    /** Rebuilds the combined native scripts after a list update in either engine. */
    function publishScripts() {
        const result = { main: "", isolated: "", errors: [], responses: false };
        for (const core of cores.values()) {
            const scripts = core.scripts;
            if (!scripts) {
                continue;
            }
            result.main += scripts.main + "\n";
            result.isolated += scripts.isolated + "\n";
            result.errors.push(...scripts.errors);
            result.responses ||= scripts.responses;
        }
        result.main += enhancerScript + searchLinkFixScript;
        chrome.webview.postMessage("blocker:" + JSON.stringify(result));
    }

    /** Forwards engine diagnostics and publishes updated scripts through the parent policy page. */
    function coreMessage(core, message) {
        if (message.startsWith("blocker:")) {
            core.scripts = JSON.parse(message.slice(8));
            publishScripts();
        } else {
            chrome.webview.postMessage(message);
        }
    }

    /** Creates a separate uBlock realm so personal exceptions retain ordinary filter precedence. */
    async function loadCore(scope) {
        if (cores.has(scope)) {
            return cores.get(scope);
        }
        const frame = document.createElement("iframe");
        frame.hidden = true;
        frame.src = "policy.html?core=" + scope;
        const core = { frame };
        cores.set(scope, core);
        await new Promise(function awaitCore(resolve, reject) {
            core.resolve = resolve;
            frame.addEventListener("error", reject, { once: true });
            document.documentElement.appendChild(frame);
        });
        core.api = frame.contentWindow;
        core.api.webscapePostMessage = coreMessage.bind(null, core);
        return core;
    }

    /** Chooses the complete or base filter engine using the top-level page's personal-list setting. */
    function selectedCore(request) {
        const scope = featureEnabled(blockerSettings.features, "personal", request.page) ? "full" : "base";
        return cores.get(scope)?.api;
    }

    /** Filters a network request in the selected synchronous engine. */
    self.webscapeFilterRequest = function evaluateRequest(request) {
        return selectedCore(request)?.webscapeFilterRequest(request) || { blocked: false };
    };

    /** Filters an HTTP response while retaining the server's error-response body. */
    self.webscapeFilterResponse = function evaluateResponse(request) {
        return selectedCore(request)?.webscapeFilterResponse(request)
            || { blocked: false, headers: request.headers, headersChanged: false };
    };

    /** Receives the module-ready notification from a same-origin child engine. */
    self.webscapeCoreReady = function coreReady(source) {
        for (const core of cores.values()) {
            if (core.frame.contentWindow === source) {
                core.resolve();
                return;
            }
        }
    };

    /** Reports a policy configuration failure to the native host. */
    function reportPolicyError(error) {
        chrome.webview.postMessage(error.stack || String(error));
    }

    /** Forwards uncaught JavaScript errors and rejected promises to the network log. */
    function reportPolicyRuntimeError(event) {
        const error = event.error || event.reason || event.message;
        chrome.webview.postMessage("diagnostic:" + (error?.stack || String(error)));
    }

    async function applyNetworkExceptions() {
        const tabIds = new Map();
        if (networkExceptions.length) {
            for (const tab of await chrome.tabs.query({})) {
                const address = navigatingTabs.get(tab.id) || tab.url;
                if (!address || !address.startsWith("http://") && !address.startsWith("https://")) {
                    continue;
                }
                const host = new URL(address).hostname.replace(/^\[|\]$|\.$/g, "");
                let source = "";
                for (const rule of networkExceptions) {
                    if (rule.source.length > source.length
                            && (host === rule.source || host.endsWith("." + rule.source))) {
                        source = rule.source;
                    }
                }
                if (!source) {
                    continue;
                }
                if (!tabIds.has(source)) {
                    tabIds.set(source, []);
                }
                tabIds.get(source).push(tab.id);
            }
        }
        const addRules = [];
        for (const exception of networkExceptions) {
            if (!tabIds.has(exception.source)) {
                continue;
            }
            for (const rule of exception.domains) {
                const condition = {
                    tabIds: tabIds.get(exception.source),
                    topDomains: [exception.source]
                };
                if (rule !== "*") {
                    const subdomains = rule.startsWith("*.");
                    const domain = subdomains ? rule.slice(2) : rule;
                    const hostname = domain.includes(":") ? "[" + domain + "]" : domain;
                    const prefix = subdomains ? "([a-z0-9_-]+\\.)*" : "";
                    const host = hostname.replace(/[.*+?^\$\{\}()|[\]\\]/g, "\\$&");
                    condition.regexFilter = "^(https?|wss?)://([^/?#@]*@)?" + prefix + host
                        + "(:[0-9]+)?([/?#]|$)";
                }
                addRules.push({
                    id: addRules.length + 1,
                    priority: 2,
                    action: { type: "allow" },
                    condition
                });
            }
        }
        const previous = await chrome.declarativeNetRequest.getSessionRules();
        const removeRuleIds = previous.map(function ruleId(rule) {
            return rule.id;
        });
        await chrome.declarativeNetRequest.updateSessionRules({ removeRuleIds, addRules });
    }

    function refreshNetworkExceptions() {
        networkRuleUpdate = networkRuleUpdate.then(applyNetworkExceptions, applyNetworkExceptions);
        return networkRuleUpdate;
    }

    function updateTabExceptionRules() {
        if (networkExceptions.length) {
            refreshNetworkExceptions().catch(reportPolicyRuntimeError);
        }
    }

    function onNetworkTabChanged(_id, change) {
        if (change.url || change.status === "loading") {
            updateTabExceptionRules();
        }
    }

    function onNetworkNavigation(details) {
        if (details.frameId === 0) {
            navigatingTabs.set(details.tabId, details.url);
            updateTabExceptionRules();
        }
    }

    function onNetworkNavigationFailed(details) {
        if (details.frameId === 0 && navigatingTabs.get(details.tabId) === details.url) {
            navigatingTabs.delete(details.tabId);
            updateTabExceptionRules();
        }
    }

    function onNetworkTabClosed(id) {
        navigatingTabs.delete(id);
        updateTabExceptionRules();
    }

    if (chrome.tabs) {
        chrome.tabs.onUpdated.addListener(onNetworkTabChanged);
        chrome.tabs.onRemoved.addListener(onNetworkTabClosed);
    }
    if (chrome.webNavigation) {
        chrome.webNavigation.onBeforeNavigate.addListener(onNetworkNavigation);
        chrome.webNavigation.onCommitted.addListener(onNetworkNavigation);
        chrome.webNavigation.onErrorOccurred.addListener(onNetworkNavigationFailed);
    }

    function validVersion(value) {
        return typeof value === "string" && /^[1-9]\d{0,3}(?:\.\d{1,6}){1,3}$/.test(value);
    }

    async function readBrowserVersion(url) {
        const response = await fetch(url, {
            cache: "no-cache",
            credentials: "omit",
            referrerPolicy: "no-referrer",
            redirect: "error",
            signal: AbortSignal.timeout(blockerSettings.networkTimeout)
        });
        if (!response.ok) {
            throw new Error("HTTP " + response.status);
        }
        const host = new URL(url).hostname;
        if (host === "support.apple.com") {
            const html = await response.text();
            let latest = "";
            for (const match of html.matchAll(/>\s*Safari\s+(\d+\.\d+(?:\.\d+)?)\s*</g)) {
                if (!latest || match[1].localeCompare(latest, "en", { numeric: true }) > 0) {
                    latest = match[1];
                }
            }
            return latest;
        }
        const data = await response.json();
        if (host === "product-details.mozilla.org") {
            return data.LATEST_FIREFOX_VERSION;
        }
        if (host === "versionhistory.googleapis.com") {
            return data.releases[0].version;
        }
        for (const product of data) {
            if (product.Product !== "Stable") {
                continue;
            }
            for (const release of product.Releases) {
                if (release.Platform === "Windows" && release.Architecture === "x64") {
                    return release.ProductVersion;
                }
            }
        }
        throw new Error("Missing stable Edge release for Windows");
    }

    async function refreshBrowserVersion(url) {
        const key = "version:" + url;
        let delay = 60 * 60 * 1000;
        try {
            const version = await readBrowserVersion(url);
            if (!validVersion(version)) {
                throw new Error("Invalid browser version");
            }
            if (url !== versionUrl) {
                return;
            }
            chrome.webview.postMessage(key + " " + version);
            await chrome.storage.local.set({ [key]: { version, date: Date.now() } });
            delay = versionInterval;
        } catch (error) {
            chrome.webview.postMessage("diagnostic:Browser release update failed for " + url + ": " + error);
        }
        if (url === versionUrl) {
            versionTimer = setTimeout(refreshBrowserVersion, delay, url);
        }
    }

    async function configureBrowserVersion(url) {
        if (url === versionUrl) {
            return;
        }
        clearTimeout(versionTimer);
        versionUrl = url;
        if (!url) {
            return;
        }
        const key = "version:" + url;
        try {
            const stored = await chrome.storage.local.get(key);
            const cached = stored[key];
            if (validVersion(cached?.version)) {
                chrome.webview.postMessage(key + " " + cached.version);
                const age = Date.now() - cached.date;
                const delay = age >= 0 && age < versionInterval ? versionInterval - age : 0;
                versionTimer = setTimeout(refreshBrowserVersion, delay, url);
                return;
            }
        } catch (error) {
            chrome.webview.postMessage("diagnostic:Reading the cached browser version failed: " + error);
        }
        await refreshBrowserVersion(url);
    }

    function addHeaderRules(rules, configuration) {
        const encoding = { header: "Accept-Encoding", operation: "set", value: configuration.acceptEncoding };
        const requestHeaders = [encoding];
        if (configuration.sendGpc) {
            requestHeaders.push({ header: "Sec-GPC", operation: "set", value: "1" });
        } else {
            requestHeaders.push({ header: "Sec-GPC", operation: "remove" });
        }
        if (configuration.sendDnt) {
            requestHeaders.push({ header: "DNT", operation: "set", value: "1" });
        } else {
            requestHeaders.push({ header: "DNT", operation: "remove" });
        }
        if (configuration.hideWebViewHeaders) {
            for (const header of userAgentHints) {
                requestHeaders.push({ header, operation: "remove" });
            }
        }
        if (!configuration.sendFetchMetadata) {
            for (const header of fetchMetadata) {
                requestHeaders.push({ header, operation: "remove" });
            }
        }
        if (configuration.omitReferer) {
            requestHeaders.push({ header: "Referer", operation: "remove" });
        }
        rules.push({
            id: requestHeaderRuleId,
            priority: 3,
            action: { type: "modifyHeaders", requestHeaders },
            condition: { resourceTypes: Object.values(chrome.declarativeNetRequest.ResourceType) }
        });
        if (configuration.sameDomainReferer) {
            const resourceTypes = Object.values(chrome.declarativeNetRequest.ResourceType);
            const remove = { header: "Referer", operation: "remove" };
            rules.push({
                id: refererRuleId,
                priority: 3,
                action: { type: "modifyHeaders", requestHeaders: [remove] },
                condition: { domainType: "thirdParty", resourceTypes }
            });
        }
        if (configuration.accept) {
            const accept = { header: "Accept", operation: "set", value: configuration.accept };
            rules.push({
                id: acceptRuleId,
                priority: 3,
                action: { type: "modifyHeaders", requestHeaders: [accept] },
                condition: { resourceTypes: ["main_frame", "sub_frame"] }
            });
        }
    }

    /** Applies cookie rules to each domain and its descendants, with the closest rule taking precedence. */
    async function configureCookies(configuration) {
        const current = JSON.stringify([configuration.cookies, configuration.cookieSites]);
        if (current === cookieSettings) {
            return;
        }
        cookieSettings = "";
        const cookies = chrome.contentSettings.cookies;
        await cookies.clear({ scope: "regular" });
        await cookies.set({
            primaryPattern: "<all_urls>",
            setting: configuration.cookies ? "allow" : "block",
            scope: "regular"
        });
        for (const [host, allow] of Object.entries(configuration.cookieSites)) {
            let domain = host;
            if (host.includes(":")) {
                if (!host.startsWith("[")) {
                    domain = "[" + host + "]";
                }
            } else if (host.includes(".") && !/^\d+(\.\d+){3}$/.test(host)) {
                domain = "*." + host;
            }
            await cookies.set({
                primaryPattern: "<all_urls>",
                secondaryPattern: "*://" + domain + "/*",
                setting: allow ? "allow" : "block",
                scope: "regular"
            });
        }
        cookieSettings = current;
    }

    /** Applies cookie settings, domain exceptions and blocker rules for the requested configuration. */
    async function configureContentPolicy(configuration, refresh) {
        try {
            await configureCookies(configuration);
            const rules = [];
            if (configuration.strict) {
                const condition = {
                    domainType: "thirdParty",
                    excludedResourceTypes: ["main_frame"],
                    excludedInitiatorDomains: [chrome.runtime.id]
                };
                rules.push({ id: 1, priority: 1, action: { type: "block" }, condition });
                rules.push({
                    id: localMediaRuleId,
                    priority: 2,
                    action: { type: "allow" },
                    condition: { urlFilter: "|file:///", resourceTypes: ["media"] }
                });
                for (const group of configuration.groups) {
                    const condition = { topDomains: group.sites };
                    if (!group.domains.includes("*")) {
                        condition.requestDomains = group.domains;
                    }
                    rules.push({
                        id: refererRuleId + rules.length,
                        priority: 2,
                        action: { type: "allow" },
                        condition
                    });
                }
            }
            addHeaderRules(rules, configuration);
            const previous = await chrome.declarativeNetRequest.getDynamicRules();
            const removeRuleIds = previous.map(
                /** Returns the identifier of an existing dynamic request rule. */
                function policyRuleId(rule) {
                    return rule.id;
                });
            await chrome.declarativeNetRequest.updateDynamicRules({ removeRuleIds, addRules: rules });
            blockerSettings = configuration.blocker;
            const versionUpdate = configureBrowserVersion(configuration.versionUrl);
            networkExceptions = configuration.strict ? configuration.networkExceptions : [];
            await refreshNetworkExceptions();
            const features = blockerSettings.features;
            const filters = { ublock: features.ublock, personal: features.personal, sites: [] };
            for (const rule of features.sites) {
                if (rule.ublock !== -1 || rule.personal !== -1) {
                    filters.sites.push({ domain: rule.domain, ublock: rule.ublock, personal: rule.personal });
                }
            }
            const enabled = features.ublock || features.sites.some(function explicitlyEnabled(rule) {
                return rule.ublock === 1;
            });
            const scopes = new Set([features.personal ? "full" : "base"]);
            for (const rule of features.sites) {
                if (rule.personal !== -1) {
                    scopes.add(rule.personal === 1 ? "full" : "base");
                }
            }
            const sources = new Map();
            const engines = Array.from(scopes, async function prepareScope(scope) {
                const core = await loadCore(scope);
                const urls = [...blockerSettings.urls];
                if (scope === "full" && blockerSettings.personalUrl) {
                    urls.push(blockerSettings.personalUrl);
                }
                const value = {
                    enabled,
                    scope,
                    urls,
                    filters: blockerSettings.filters,
                    filterListHeader: blockerSettings.filterListHeader,
                    networkTimeout: blockerSettings.networkTimeout,
                    ignoreGeneric: blockerSettings.ignoreGeneric,
                    downloadPdf: blockerSettings.downloadPdf,
                    features: filters
                };
                core.scripts = await core.api.configureBlocker(value, refresh, false, sources);
            });
            [enhancerScript, searchLinkFixScript] = await Promise.all([
                configureEnhancer(features, configuration.enhancerPreferences),
                configureSearchLinkFix(features),
                ...engines
            ]);
            for (const [scope, core] of cores) {
                if (!scopes.has(scope)) {
                    await core.api.configureBlocker({ ...blockerSettings, enabled: false, urls: [], scope });
                    core.frame.remove();
                    cores.delete(scope);
                }
            }
            publishScripts();
            await versionUpdate;
            chrome.webview.postMessage("ok");
        } catch (error) {
            reportPolicyError(error);
        }
    }

    window.addEventListener("error", reportPolicyRuntimeError);
    window.addEventListener("unhandledrejection", reportPolicyRuntimeError);
    window.removeEventListener("error", reportBlockerBootstrapError);
    window.removeEventListener("unhandledrejection", reportBlockerBootstrapError);

    function flushNetworkLog() {
        clearTimeout(networkLogTimer);
        networkLogTimer = 0;
        chrome.webview.postMessage("blocked:" + JSON.stringify(networkLog.splice(0)));
    }

    /** Sends a blocked cross-domain request to the native network log. */
    async function logBlockedRequest(info) {
        if (info.rule.rulesetId === chrome.declarativeNetRequest.DYNAMIC_RULESET_ID
            && (info.rule.ruleId === requestHeaderRuleId
                || info.rule.ruleId === acceptRuleId
                || info.rule.ruleId === refererRuleId
                || info.rule.ruleId === localMediaRuleId)) {
            return;
        }
        const request = info.request;
        const record = {
            url: request.url,
            page: request.initiator || request.documentUrl || "",
            denied: info.rule.ruleId === 1
                && info.rule.rulesetId === chrome.declarativeNetRequest.DYNAMIC_RULESET_ID
        };
        if (record.denied && request.frameId > 0 && request.tabId >= 0 && chrome.tabs) {
            try {
                record.topPage = navigatingTabs.get(request.tabId);
                if (!record.topPage) {
                    const tab = await chrome.tabs.get(request.tabId);
                    record.topPage = tab.url || "";
                }
            } catch (error) {
                console.warn("Could not identify the top-level page of a blocked request.", error);
            }
        }
        networkLog.push(record);
        if (networkLog.length >= 128) {
            flushNetworkLog();
        } else if (!networkLogTimer) {
            networkLogTimer = setTimeout(flushNetworkLog, 40);
        }
    }

    chrome.declarativeNetRequest.onRuleMatchedDebug.addListener(logBlockedRequest);
    self.configureContentPolicy = configureContentPolicy;
    chrome.webview.addEventListener("message", handleDownload);
    chrome.webview.postMessage("ready");
}

if (typeof window !== "undefined") {
    if (new URL(location.href).searchParams.has("core")) {
        self.webscapePostMessage = parent.chrome.webview.postMessage.bind(parent.chrome.webview);
        const engine = await import("./engine.js");
        self.configureBlocker = engine.configureBlocker;
        parent.webscapeCoreReady(window);
    } else {
        await initializeCookiePolicy();
    }
}
