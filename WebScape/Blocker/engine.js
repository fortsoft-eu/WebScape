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

import { featureEnabled, featureGuard } from "./FeaturePolicy.js";
import "./support.js";
import * as parserAPI from "./ubo/js/static-filtering-parser.js";
import { CompiledListWriter, CompiledListReader } from "./ubo/js/static-filtering-io.js";
import { FilteringContext } from "./ubo/js/filtering-context.js";
import { getTrustedTokens } from "./ubo/js/trusted-tokens.js";
import { domainFromHostname, hostnameFromURI } from "./ubo/js/uri-utils.js";
import publicSuffixList from "./ubo/js/publicsuffix.js";
import punycode from "./ubo/lib/punycode.js";
import network from "./ubo/js/static-net-filtering.js";
import cosmetic from "./ubo/js/cosmetic-filtering.js";
import htmlFilters from "./ubo/js/html-filtering.js";
import headerFilters from "./ubo/js/httpheader-filtering.js";
import { ScriptletFilteringEngine } from "./ubo/js/scriptlet-filtering-core.js";
import { builtinScriptlets } from "./ubo/js/resources/scriptlets.js";
import * as makeScriptlets from "./ubo/js/make-scriptlets.js";
import { redirectEngine } from "./ubo/js/redirect-engine.js";
import { insertCSS } from "./support.js";
import { readFilterCache, writeFilterCache, filterSourceChecksum, filterCacheBuildIdentifier }
    from "./FilterCache.js";

const environment = ["chromium", "ublock", "native_css_has", "ipaddress", "html_filtering"];
const scriptlets = new ScriptletFilteringEngine();
const connectedPorts = new Set();
const blockedResources = new Map();
const context = new FilteringContext();
const activeScriptletFilters = [];
let configuration = { enabled: false, urls: [], filters: "", ignoreGeneric: false, trusted: [] };
let currentConfiguration = "";
let generation = 0;
let ready = false;
let sourcesComplete = false;
let mainCode = "";
let isolatedCode = "";
let compilationErrors = [];
let buildQueue = Promise.resolve();
let resourcesReady = false;
let suffixText = "";
const sourceChecksums = new Map();
const redirectResources = new Map();

function isTrusted(url) {
    if (configuration.features) {
        return !featureEnabled(configuration.features, "ublock", url);
    }
    let hostname = "";
    try {
        hostname = new URL(url).hostname;
    } catch (error) {
        console.debug("uBlock Origin: invalid context URL", String(error));
    }
    for (const domain of configuration.trusted || []) {
        if (hostname === domain || hostname.endsWith("." + domain)) {
            return true;
        }
    }
    return false;
}

function trustedList(url) {
    return url.startsWith("https://ublockorigin.github.io/uAssets/filters/")
        || url.startsWith("https://ublockorigin.github.io/uAssetsCDN/filters/")
        || url.startsWith("https://raw.githubusercontent.com/uBlockOrigin/uAssets/master/filters/");
}

async function fetchList(url, force, source, visited, allowExpired) {
    if (visited.has(url) || visited.size >= 32) {
        throw new Error("Cyclic or excessively nested filter list: " + url);
    }
    visited.add(url);
    const key = "list:" + url;
    const metaKey = "meta:" + url;
    const stored = await chrome.storage.local.get([key, metaKey]);
    const cached = stored[key];
    let record = cached;
    let text = "";
    let expires = 24;
    if (cached && !force && (allowExpired || Date.now() - cached.date < cached.expires * 3600000)) {
        text = cached.text;
    } else {
        try {
            const response = await fetch(url, {
                cache: "no-cache",
                headers: { [source.filterListHeader]: "1" },
                signal: AbortSignal.timeout(source.networkTimeout)
            });
            if (!response.ok) {
                throw new Error("HTTP " + response.status);
            }
            text = await response.text();
            if (/^\s*</.test(text) || text.length > 32 * 1024 * 1024) {
                throw new Error("The response is not a filter list");
            }
            const expiration = /^!\s*Expires:\s*(\d+)\s*(hours?)?/im.exec(text);
            if (expiration) {
                expires = Math.max(1, Number(expiration[1]) * (expiration[2] ? 1 : 24));
            }
            record = { text, expires, date: Date.now() };
        } catch (error) {
            if (!cached) {
                throw new Error(url + ": " + String(error));
            }
            text = cached.text;
            const warning = url + ": " + String(error) + " (cached list retained)";
            self.webscapePostMessage("diagnostic:" + warning);
        }
    }
    const checksum = record.checksum || await filterSourceChecksum(text);
    const expiresAt = record.date + record.expires * 3600000;
    if (record !== cached || stored[metaKey]?.checksum !== checksum || !record.checksum) {
        const metadata = { checksum, expiresAt };
        await chrome.storage.local.set({ [key]: { ...record, checksum }, [metaKey]: metadata });
    }
    source.checksums.set(url, checksum);
    const lines = parserAPI.utils.preparser.prune(text, environment).split(/\r?\n/);
    const expanded = [];
    for (const line of lines) {
        const include = /^!#include\s+(\S+)\s*$/.exec(line);
        if (!include) {
            expanded.push(line);
            continue;
        }
        const child = new URL(include[1], url);
        if (child.origin !== new URL(url).origin || include[1].includes("..")) {
            throw new Error("Invalid included list: " + include[1]);
        }
        expanded.push(await fetchList(child.href, force, source, new Set(visited), allowExpired));
    }
    return expanded.join("\n");
}

async function loadSource(url, force, allowExpired, settings) {
    const source = {
        name: url,
        trusted: trustedList(url),
        checksums: new Map(),
        errors: [],
        filterListHeader: settings.filterListHeader,
        networkTimeout: settings.networkTimeout
    };
    try {
        source.raw = await fetchList(url, force, source, new Set(), allowExpired);
    } catch (error) {
        source.errors.push(String(error));
    }
    return source;
}

function compileSource(source) {
    const { raw, name, trusted } = source;
    const filters = [];
    const parser = new parserAPI.AstFilterParser({
        trustedSource: trusted,
        trustedTokens: getTrustedTokens(),
        maxTokenLength: network.MAX_TOKEN_LENGTH,
        nativeCssHas: true,
        canFilterResponseBody: true
    });
    const writer = new CompiledListWriter();
    writer.properties.set("name", name);
    const compiler = network.createCompiler(parser);
    compiler.start(writer);
    const lines = parserAPI.utils.preparser.prune(raw, environment).split(/\r?\n/);
    for (let index = 0; index < lines.length; ++index) {
        let line = lines[index];
        while (line.endsWith(" \\") && lines[index + 1]?.startsWith("    ")) {
            line = line.slice(0, -2).trim() + lines[++index].trim();
        }
        if (line === "flickr.com###stacking-overlay-container"
                && name === "https://ublockorigin.github.io/uAssets/thirdparties/easylist-annoyances.txt") {
            line += ":not(:has(.scrappy-download-droparound))";
        }
        parser.parse(line);
        if (!parser.isFilter()) {
            continue;
        }
        if (parser.hasError()) {
            source.errors.push(name + ": " + line);
            continue;
        }
        if (parser.isCosmeticFilter()) {
            cosmetic.compile(parser, writer);
        } else if (parser.isScriptletFilter()) {
            collectScriptlet(parser, trusted, filters);
            scriptlets.compile(parser, writer);
        } else if (parser.isResponseheaderFilter()) {
            headerFilters.compile(parser, writer);
        } else if (parser.isHtmlFilter()) {
            htmlFilters.compile(parser, writer);
        } else if (parser.isExtendedFilter()) {
            source.errors.push("Unsupported extended filter: " + line);
        } else if (parser.isNetworkFilter() && !compiler.compile(parser, writer)) {
            source.errors.push(name + ": " + (compiler.error || line));
        }
    }
    compiler.finish(writer);
    parser.finish();
    return { data: writer.toString(), filters };
}

function compileList(source) {
    if (source.raw !== undefined) {
        source.compiled ??= compileSource(source);
    }
    for (const error of source.errors) {
        compilationErrors.push(error);
    }
    if (!source.compiled) {
        return;
    }
    for (const filter of source.compiled.filters) {
        activeScriptletFilters.push(filter);
    }
    const reader = new CompiledListReader(source.compiled.data);
    network.fromCompiled(reader);
    cosmetic.fromCompiledContent(reader, { skipGenericCosmetic: configuration.ignoreGeneric });
    scriptlets.fromCompiledContent(reader);
    htmlFilters.fromCompiledContent(reader);
    headerFilters.fromCompiledContent(reader);
}

async function assembleScriptlets() {
    makeScriptlets.resetAll();
    makeScriptlets.init(builtinScriptlets);
    for (const entry of builtinScriptlets) {
        for (const alias of entry.aliases || []) {
            redirectEngine.aliases.set(alias, entry.name);
        }
    }
    const result = [];
    const templates = await Promise.all([
        fetch("./ubo/js/scriptlet-begin.template.js").then(readTemplate),
        fetch("./ubo/js/scriptlet.template.js").then(readTemplate),
        fetch("./ubo/js/scriptlet-end.template.js").then(readTemplate)
    ]);
    const secret = crypto.randomUUID();
    const trusted = JSON.stringify(configuration.trusted || []);
    let guard = "(function webscapeTrustedContext() {const trusted=" + trusted
        + ";const origins=[location.href,...document.location.ancestorOrigins];"
        + "for(const origin of origins){let hostname;try{hostname=new URL(origin).hostname;}"
        + "catch(error){continue;}for(const domain of trusted){"
        + "if(hostname===domain||hostname.endsWith('.'+domain))return;}}\n";
    if (configuration.features) {
        guard = "(function webscapeFeatureContext(){if (!("
            + featureGuard(configuration.features, "ublock") + "&&"
            + featureGuard(configuration.features, "personal", configuration.scope === "full")
            + "))return;\n";
    }
    for (const filter of activeScriptletFilters) {
        makeScriptlets.compile("WebScape", filter);
    }
    const core = makeScriptlets.commit("WebScape", templates[1], secret);
    const framework = makeScriptlets.commitFramework(templates[0], templates[2], secret);
    for (const world of ["MAIN", "ISOLATED"]) {
        if (!core[world]) {
            result.push("");
        } else {
            result.push(guard + framework[world].beginCode + "\n" + core[world].code + "\n"
                + framework[world].endCode + "\n})();");
        }
    }
    mainCode = result[0];
    isolatedCode = result[1];
}

async function readTemplate(response) {
    if (!response.ok) {
        throw new Error("Missing uBlock Origin template: " + response.url);
    }
    return response.text();
}

function collectScriptlet(parser, trusted, filters) {
    const details = {
        args: parser.getScriptletArgs(),
        matches: [],
        excludeMatches: [],
        trustedSource: trusted
    };
    const exception = parser.isException();
    if (parser.hasOptions()) {
        for (const domain of parser.getExtFilterDomainIterator()) {
            if (domain.bad || exception && domain.not) {
                continue;
            }
            if (exception !== domain.not) {
                details.excludeMatches.push(domain.hn);
            } else {
                details.matches.push(domain.hn);
            }
        }
    } else if (exception) {
        details.excludeMatches.push("*");
    } else {
        return;
    }
    filters.push(details);
}

async function fetchRedirectResource(url, options) {
    const response = await fetch("./ubo" + url);
    if (!response.ok) {
        throw new Error("Missing uBlock Origin resource: " + url);
    }
    const content = options.responseType === "blob" ? await response.blob() : await response.text();
    return { url, content };
}

async function blobAsDataURL(blob) {
    return new Promise(function readResourceBlob(resolve, reject) {
        const reader = new FileReader();
        reader.onload = function resourceRead() {
            resolve(reader.result);
        };
        reader.onerror = function resourceReadFailed() {
            reject(reader.error);
        };
        reader.readAsDataURL(blob);
    });
}

async function prepareRedirectResources(cached = new Map()) {
    if (resourcesReady) {
        return;
    }
    await redirectEngine.loadBuiltinResources(fetchRedirectResource);
    const tasks = [];
    for (const [name, entry] of redirectEngine.resources) {
        if (entry.origin !== "war") {
            continue;
        }
        tasks.push((async function cacheRedirectEntry() {
            if (cached.has(name)) {
                entry.data = cached.get(name);
            } else {
                const response = await fetch("./ubo" + entry.warURL);
                if (!response.ok) {
                    throw new Error("Missing uBlock Origin replacement: " + entry.warURL);
                }
                entry.data = await blobAsDataURL(await response.blob());
            }
            entry.warURL = undefined;
            redirectResources.set(name, entry.data);
        })());
    }
    await Promise.all(tasks);
    resourcesReady = true;
}

function reportFilterCacheFailure(operation, error) {
    self.webscapePostMessage("diagnostic:uBlock Origin cache " + operation + " failed: " + String(error));
}

async function sourcesMatch(sources, checkExpiration) {
    const keys = [];
    for (const [url] of sources) {
        keys.push("meta:" + url);
    }
    const records = await chrome.storage.local.get(keys);
    const now = Date.now();
    for (const [url, checksum] of sources) {
        const record = records["meta:" + url];
        if (record?.checksum !== checksum || checkExpiration && record.expiresAt <= now) {
            return false;
        }
    }
    return true;
}

async function restoreCompiledFilters(value, serialized) {
    try {
        const saved = await readFilterCache(value.scope || "base");
        if (!saved || saved.configuration !== serialized) {
            return false;
        }
        if (saved.build !== await filterCacheBuildIdentifier()) {
            return false;
        }
        if (!await sourcesMatch(saved.sources, false)) {
            return false;
        }
        if (network.fromSelfie(saved.network) !== true) {
            throw new Error("Invalid network-filter snapshot");
        }
        cosmetic.fromSelfie(saved.cosmetic);
        scriptlets.fromSelfie(saved.scriptlets);
        htmlFilters.fromSelfie(saved.html);
        headerFilters.fromSelfie(saved.headers);
        publicSuffixList.parse(saved.suffix, punycode.toASCII);
        await prepareRedirectResources(saved.redirects);
        suffixText = saved.suffix;
        mainCode = saved.main;
        isolatedCode = saved.isolated;
        sourceChecksums.clear();
        for (const [url, checksum] of saved.sources) {
            sourceChecksums.set(url, checksum);
        }
        compilationErrors = saved.errors;
        sourcesComplete = true;
        configuration = value;
        currentConfiguration = serialized;
        ready = true;
        ++generation;
        self.webscapePostMessage("diagnostic:uBlock Origin: compiled filter cache restored ("
            + (value.scope || "base") + ").");
        return true;
    } catch (error) {
        reportFilterCacheFailure("restore", error);
        return false;
    }
}

async function saveCompiledFilters() {
    try {
        const build = await filterCacheBuildIdentifier();
        if (!ready || !sourcesComplete) {
            return;
        }
        const scope = configuration.scope || "base";
        const saved = {
            build,
            configuration: currentConfiguration,
            sources: [...sourceChecksums],
            network: network.toSelfie(),
            cosmetic: cosmetic.toSelfie(),
            scriptlets: scriptlets.toSelfie(),
            html: htmlFilters.toSelfie(),
            headers: headerFilters.toSelfie(),
            suffix: suffixText,
            redirects: redirectResources,
            main: mainCode,
            isolated: isolatedCode,
            errors: compilationErrors
        };
        await writeFilterCache(scope, saved);
        self.webscapePostMessage("diagnostic:uBlock Origin: compiled filter cache saved (" + scope + ").");
    } catch (error) {
        reportFilterCacheFailure("save", error);
    }
}

function blockerResult() {
    const responses = configuration.enabled
        && (network.getFilterCount() > 0
            || htmlFilters.getFilterCount() > 0
            || headerFilters.acceptedCount > 0);
    return { main: mainCode, isolated: isolatedCode, errors: compilationErrors, responses };
}

async function buildBlocker(value, force, checkExpiration, shared) {
    const serialized = JSON.stringify(value);
    if (ready && serialized === currentConfiguration && !force && !checkExpiration) {
        return blockerResult();
    }
    if (!ready && !force && await restoreCompiledFilters(value, serialized)) {
        return blockerResult();
    }
    await prepareRedirectResources();
    const urls = value.enabled ? value.urls : [];
    const allowExpired = !ready && !force && !checkExpiration;
    const sources = await Promise.all(urls.map(function loadFilterSource(url) {
        if (!shared.has(url)) {
            shared.set(url, loadSource(url, force, allowExpired, value));
        }
        return shared.get(url);
    }));
    const checksums = new Map();
    let complete = true;
    let changed = false;
    for (const source of sources) {
        if (source.raw === undefined) {
            complete = false;
        }
        for (const [url, checksum] of source.checksums) {
            checksums.set(url, checksum);
            changed ||= sourceChecksums.get(url) !== checksum;
        }
    }
    if (ready && serialized === currentConfiguration && !complete && sourcesComplete) {
        for (const source of sources) {
            for (const error of source.errors) {
                self.webscapePostMessage("diagnostic:" + error);
            }
        }
        return blockerResult();
    }
    if (ready
            && serialized === currentConfiguration
            && complete === sourcesComplete
            && !changed
            && sourceChecksums.size === checksums.size) {
        return blockerResult();
    }
    ready = false;
    configuration = value;
    network.reset();
    cosmetic.reset();
    scriptlets.reset();
    htmlFilters.reset();
    headerFilters.reset();
    compilationErrors = [];
    activeScriptletFilters.length = 0;
    suffixText = await fetch("./public_suffix_list.dat").then(readTemplate);
    publicSuffixList.parse(suffixText, punycode.toASCII);
    for (const source of sources) {
        compileList(source);
    }
    const raw = configuration.enabled ? configuration.filters || "" : "";
    compileList({ raw, name: "My filters", trusted: true, errors: [] });
    network.freeze();
    cosmetic.freeze();
    scriptlets.freeze();
    htmlFilters.freeze();
    headerFilters.freeze();
    await assembleScriptlets();
    activeScriptletFilters.length = 0;
    sourceChecksums.clear();
    for (const [url, checksum] of checksums) {
        sourceChecksums.set(url, checksum);
    }
    ready = true;
    currentConfiguration = serialized;
    ++generation;
    sourcesComplete = complete;
    if (complete) {
        setTimeout(saveCompiledFilters, 0);
    }
    return blockerResult();
}

function reportPreviousBuildFailure(error) {
    console.error("uBlock Origin previous update:", error);
}

export function configureBlocker(value, force = false, checkExpiration = false, shared = new Map()) {
    const initialize = !ready && value.enabled && !force && !checkExpiration;
    buildQueue = buildQueue.catch(reportPreviousBuildFailure).then(function queueFilterBuild() {
        return buildBlocker(value, force, checkExpiration, shared);
    });
    if (initialize) {
        buildQueue.then(function scheduleInitialUpdate() {
            setTimeout(updateExpiredLists, 0);
        }, reportPreviousBuildFailure);
    }
    return buildQueue;
}

async function updateExpiredLists() {
    if (!ready || !configuration.enabled) {
        return;
    }
    const previous = generation;
    try {
        if (sourcesComplete && await sourcesMatch(sourceChecksums, true)) {
            return;
        }
        const result = await configureBlocker(configuration, false, true);
        if (generation !== previous) {
            self.webscapePostMessage("blocker:" + JSON.stringify(result));
        }
        if (result.errors.length) {
            self.webscapePostMessage("diagnostic:" + result.errors.join("\n"));
        }
    } catch (error) {
        self.webscapePostMessage("diagnostic:uBlock Origin update failed: " + String(error));
    }
}

export function filterRequest(request) {
    if (!configuration.enabled || isTrusted(request.page)) {
        return { blocked: false };
    }
    if (request.type === "csp_report") {
        return { blocked: true, rule: "no-csp-reports: * true" };
    }
    context.redirectURL = undefined;
    context.setURL(request.url);
    context.setDocOriginFromURL(request.page);
    context.setType(request.type);
    context.setMethod(request.method || "GET");
    const decision = network.matchRequest(context);
    const log = network.toLogData();
    const output = { blocked: decision === 1, rule: log?.raw || "" };
    if (output.blocked) {
        network.redirectRequest(redirectEngine, context);
        if (context.redirectURL?.startsWith("data:")) {
            output.replacement = context.redirectURL;
        }
    } else {
        network.filterQuery(context);
        if (context.redirectURL) {
            output.url = context.redirectURL;
        }
    }
    if (output.blocked) {
        if (!blockedResources.has(request.page)) {
            blockedResources.set(request.page, new Set());
        }
        blockedResources.get(request.page).add(request.type + " " + request.url);
    }
    return output;
}

async function contentMessage(port, envelope) {
    if (!ready) {
        await buildQueue;
    }
    if (configuration.features
        && featureEnabled(configuration.features, "personal", port.sender.tab?.url || "")
            !== (configuration.scope === "full")) {
        return;
    }
    const request = envelope.msg;
    const sender = port.sender;
    const tabId = sender.tab?.id;
    const frameId = sender.frameId || 0;
    if (tabId === undefined || !request || !ready) {
        return;
    }
    const page = sender.url || "";
    let response = null;
    if (envelope.channel === "vapi"
            && request.what === "userCSS"
            && configuration.enabled
            && !isTrusted(sender.tab.url)) {
        const target = { tabId, frameIds: [frameId] };
        for (const css of request.add || []) {
            await chrome.scripting.insertCSS({ target, css, origin: "USER" });
        }
        for (const css of request.remove || []) {
            await chrome.scripting.removeCSS({ target, css, origin: "USER" });
        }
    } else if (envelope.channel === "contentscript"
            && configuration.enabled
            && !isTrusted(sender.tab.url)) {
        request.tabId = tabId;
        request.frameId = frameId;
        request.hostname = hostnameFromURI(page);
        request.domain = domainFromHostname(request.hostname);
        request.url = page;
        switch (request.what) {
            case "retrieveContentScriptParameters":
                response = {
                    collapseBlocked: true,
                    noGenericCosmeticFiltering: configuration.ignoreGeneric,
                    noSpecificCosmeticFiltering: false
                };
                response.specificCosmeticFilters = cosmetic.retrieveSpecificSelectors(request, response);
                if (response.specificCosmeticFilters.injectedCSS) {
                    await insertCSS(tabId, { code: response.specificCosmeticFilters.injectedCSS, frameId });
                }
                break;
            case "retrieveGenericCosmeticSelectors":
                response = { result: cosmetic.retrieveGenericSelectors(request) };
                break;
            case "cosmeticFiltersInjected":
                cosmetic.addToSelectorCache(request);
                break;
            case "disableGenericCosmeticFilteringSurveyor":
                cosmetic.disableSurveyor(request);
                break;
            case "getCollapsibleBlockedRequests":
                response = {
                    id: request.id,
                    hash: String(generation),
                    netSelectorCacheCountMax: 150,
                    blockedResources: Array.from(blockedResources.get(sender.tab.url) || [])
                };
                break;
        }
    }
    if (envelope.msgId !== undefined) {
        port.postMessage({ msgId: envelope.msgId, msg: response });
    }
}

function connectContent(port) {
    connectedPorts.add(port);
    port.onDisconnect.addListener(function removeDisconnectedPort() {
        connectedPorts.delete(port);
    });
    port.onMessage.addListener(function receiveContentMessage(message) {
        contentMessage(port, message).catch(function reportContentError(error) {
            console.error("uBlock Origin content bridge:", error);
            if (message.msgId !== undefined) {
                port.postMessage({ msgId: message.msgId, msg: null });
            }
        });
    });
}

function applyTextReplacement(text, directive) {
    if (directive.result !== 1) {
        return text;
    }
    const parsed = parserAPI.parseReplaceValue(directive.value);
    if (!parsed) {
        return text;
    }
    if (parsed.type === "text") {
        parsed.re.lastIndex = 0;
        return text.replace(parsed.re, parsed.replacement);
    }
    if (parsed.type === "json" || parsed.type === "jsonl") {
        const lines = parsed.type === "jsonl" ? text.split(/\n+/) : [text];
        const output = [];
        for (const line of lines) {
            try {
                const original = JSON.parse(line);
                const modified = parsed.jsonp.apply(original);
                output.push(modified === undefined ? line : parsed.jsonp.toJSON(modified));
            } catch (error) {
                console.debug("uBlock Origin JSON replacement:", String(error));
                output.push(line);
            }
        }
        return output.join("\n");
    }
    return text;
}

function decodeResponseBody(request, type) {
    if (!request.base64Encoded) {
        return request.body;
    }
    const binary = atob(request.body);
    const bytes = Uint8Array.from(binary, function byteFromCharacter(character) {
        return character.charCodeAt(0);
    });
    const prefix = String.fromCharCode(...bytes.slice(0, 4096));
    const charset = /charset\s*=\s*["']?([a-z0-9_-]+)/i.exec(type)
        || /charset\s*=\s*["']?([a-z0-9_-]+)/i.exec(prefix);
    if (charset) {
        return new TextDecoder(charset[1]).decode(bytes);
    }
    return new TextDecoder("utf-8").decode(bytes);
}

function responseAsBase64(text) {
    const bytes = new TextEncoder().encode(text);
    const chunks = [];
    for (let start = 0; start < bytes.length; start += 32768) {
        chunks.push(String.fromCharCode(...bytes.subarray(start, start + 32768)));
    }
    return btoa(chunks.join(""));
}

function filterResponse(request) {
    const output = { blocked: false, headersChanged: false, bodyNeeded: false, headers: request.headers };
    const errorDocument = request.status >= 400
        && request.status <= 599
        && ["main_frame", "sub_frame"].includes(request.type);
    if (errorDocument) {
        const length = request.headers.find(function contentLength(header) {
            return header.name.toLowerCase() === "content-length";
        });
        if (!("body" in request) && (!length || Number(length.value) === 0)) {
            output.bodyNeeded = true;
            return output;
        }
        if (request.body === "") {
            output.body = btoa("<!doctype html><html><head></head><body></body></html>");
            output.headers = request.headers.filter(function emptyDocumentHeader(header) {
                return !["content-type", "content-length", "content-encoding", "transfer-encoding"]
                    .includes(header.name.toLowerCase());
            });
            output.headers.push({ name: "Content-Type", value: "text/html; charset=utf-8" });
            output.headersChanged = true;
            return output;
        }
    }
    if (!configuration.enabled || isTrusted(request.page)) {
        return output;
    }
    const context = new FilteringContext();
    context.setURL(request.url);
    context.setDocOriginFromURL(request.page);
    context.setType(request.type);
    context.setMethod(request.method || "GET");
    if (network.matchHeaders(context, request.headers) === 1) {
        output.blocked = true;
        return output;
    }
    output.headersChanged = headerFilters.apply(context, output.headers) === true;
    for (const modifier of ["csp", "permissions"]) {
        const directives = network.matchAndFetchModifiers(context, modifier);
        for (const directive of directives || []) {
            if (directive.result !== 1) {
                continue;
            }
            const name = modifier === "csp" ? "Content-Security-Policy" : "Permissions-Policy";
            const value = modifier === "csp" ? directive.value : directive.value.replaceAll("|", ", ");
            output.headers.push({ name, value });
            output.headersChanged = true;
        }
    }
    const typeHeader = request.headers.find(function isContentType(header) {
        return header.name.toLowerCase() === "content-type";
    });
    const contentType = typeHeader?.value || "";
    const isHtml = /^(?:text\/html|application\/xhtml\+xml)\b/i.test(contentType);
    const selectors = isHtml ? htmlFilters.retrieve(context) : undefined;
    const replacements = network.matchAndFetchModifiers(context, "replace") || [];
    const canHaveBody = request.status >= 200 && request.status < 300 && request.status !== 204;
    output.bodyNeeded = canHaveBody && (selectors !== undefined || replacements.some(isBlockingDirective));
    if (!output.bodyNeeded || request.body === undefined) {
        return output;
    }
    let text = decodeResponseBody(request, contentType);
    const original = text;
    for (const directive of replacements) {
        text = applyTextReplacement(text, directive);
    }
    if (selectors) {
        const document = new DOMParser().parseFromString(text, "text/html");
        if (htmlFilters.apply(document, { url: request.url }, selectors)) {
            for (const meta of document.querySelectorAll("meta[charset]")) {
                meta.setAttribute("charset", "utf-8");
            }
            for (const meta of document.querySelectorAll('meta[http-equiv="Content-Type" i]')) {
                meta.setAttribute("content", "text/html; charset=utf-8");
            }
            const doctype = document.doctype
                ? new XMLSerializer().serializeToString(document.doctype) + "\n"
                : "";
            text = doctype + document.documentElement.outerHTML;
        }
    }
    if (text !== original) {
        output.body = responseAsBase64(text);
        output.headers = output.headers.filter(function retainUnchangedHeader(header) {
            return !["content-length", "content-encoding", "transfer-encoding", "etag", "content-md5"]
                .includes(header.name.toLowerCase());
        });
        for (const header of output.headers) {
            if (header.name.toLowerCase() === "content-type") {
                header.value = contentType.split(";")[0] + "; charset=utf-8";
            }
        }
        output.headersChanged = true;
    }
    return output;
}

function isBlockingDirective(directive) {
    return directive.result === 1;
}

function offerPdfDownload(request, output) {
    if (output.blocked
            || request.type !== "main_frame"
            || request.status < 200
            || request.status >= 300
            || request.status === 204
            || request.status === 205) {
        return;
    }
    const contentType = output.headers.find(function isContentType(header) {
        return header.name.toLowerCase() === "content-type";
    });
    if (contentType?.value.split(";", 1)[0].trim().toLowerCase() !== "application/pdf") {
        return;
    }
    const disposition = output.headers.find(function isContentDisposition(header) {
        return header.name.toLowerCase() === "content-disposition";
    });
    if (disposition) {
        const attachment = disposition.value.replace(/^[^;]*/, "attachment");
        if (attachment === disposition.value) {
            return;
        }
        disposition.value = attachment;
    } else {
        output.headers.push({ name: "Content-Disposition", value: "attachment" });
    }
    output.headersChanged = true;
}

self.webscapeFilterResponse = function evaluateResponseFilter(request) {
    try {
        const output = filterResponse(request);
        if (configuration.downloadPdf) {
            offerPdfDownload(request, output);
        }
        return output;
    } catch (error) {
        const detail = "uBlock Origin response: " + (error.stack || String(error));
        self.webscapePostMessage("diagnostic:" + detail);
        return { blocked: true, error: detail };
    }
};

chrome.runtime.onConnect.addListener(connectContent);
self.webscapeFilterRequest = function evaluateNetworkFilter(request) {
    try {
        return filterRequest(request);
    } catch (error) {
        const detail = "uBlock Origin request: " + String(error);
        self.webscapePostMessage("diagnostic:" + detail);
        return { blocked: true, error: detail };
    }
};

setInterval(updateExpiredLists, 60 * 60 * 1000);
