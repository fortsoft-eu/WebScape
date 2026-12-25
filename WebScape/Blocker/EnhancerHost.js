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

import { enhancerDefaults } from "./EnhancerDefaults.js";
import { featureGuard } from "./FeaturePolicy.js";

const enhancerPorts = new Set();
let enhancerPreferences;

/** Records connected YouTube frames and delivers commands without native browser windows. */
function connectEnhancer(port) {
    if (port.name !== "WebScapeEnhancer") {
        return;
    }
    enhancerPorts.add(port);
    port.onDisconnect.addListener(
        /** Removes a closed document from the active message endpoints. */
        function disconnectEnhancer() {
            enhancerPorts.delete(port);
        }
    );
}

/** Delivers an original Enhancer message to all frames in one WebView tab. */
function sendEnhancer(tabId, message) {
    for (const port of enhancerPorts) {
        if (port.sender.tab?.id === tabId) {
            port.postMessage(message);
        }
    }
}

async function executeEnhancerCommand(tabId, command) {
    if (command === "c000-options-page") {
        const url = chrome.runtime.getURL("html/options.html");
        sendEnhancer(tabId, { message: "webscape-open", url });
    } else if (command === "c020-theme-youtube-dark") {
        await chrome.storage.local.set({ darktheme: true, theme: "default-dark" });
    } else if (command === "c030-theme-youtube-deep-dark") {
        await chrome.storage.local.set({ darktheme: true, theme: "youtube-deep-dark" });
    } else if (command === "c040-theme-youtube-deep-dark-custom") {
        await chrome.storage.local.set({ darktheme: true, theme: "youtube-deep-dark-custom" });
    } else if (command === "c050-theme-custom-theme") {
        const stored = await chrome.storage.local.get({ customtheme: false });
        await chrome.storage.local.set({ customtheme: !stored.customtheme });
    } else {
        const controls = {
            "c070-toggle-loop": "loop",
            "c080-stop-video": "stop",
            "c090-reverse-playlist": "reverse-playlist",
            "c100-toggle-volume-booster": "volume-booster",
            "c130-toggle-annotations": "cards-end-screens",
            "c140-toggle-cinema-mode": "cinema-mode",
            "c150-toggle-player-size": "size",
            "c160-center-video-player": "size",
            "c180-decrease-speed": "speed-minus",
            "c190-increase-speed": "speed-plus",
            "c200-default-speed": "speed",
            "c210-normal-speed": "speed",
            "c220-toggle-video-filters": "video-filters",
            "c230-flip-horizontally": "flip-horizontally",
            "c240-flip-vertically": "flip-vertically",
            "c250-take-screenshot": "screenshot",
            "c260-keyboard-shortcuts": "keyboard-shortcuts",
            "c270-custom-script": "custom-script"
        };
        sendEnhancer(tabId, { message: "command", command, control: controls[command] || "" });
    }
}

async function insertEnhancerCss(tabId, sender, path) {
    const response = await fetch(chrome.runtime.getURL(path));
    if (!response.ok) {
        throw new Error("Missing YouTube stylesheet: " + path);
    }
    await chrome.scripting.insertCSS({
        target: { tabId, frameIds: [sender.frameId || 0] },
        css: await response.text(),
        origin: "AUTHOR"
    });
}

async function sendEnhancerMessages(tabId) {
    const stored = await chrome.storage.local.get({ localecode: "en_US" });
    const path = "_locales/" + stored.localecode + "/messages.json";
    const response = await fetch(chrome.runtime.getURL(path));
    if (!response.ok) {
        throw new Error("Missing Enhancer translations");
    }
    const source = await response.json();
    const messages = {};
    for (const [name, value] of Object.entries(source)) {
        messages[name] = value.message;
    }
    sendEnhancer(tabId, { message: "set-messages", messages });
}

async function sendEnhancerScript(tabId) {
    const stored = await chrome.storage.local.get({ customscript: "" });
    sendEnhancer(tabId, { message: "webscape-script", code: stored.customscript });
}

/** Handles the original extension's translation, pause, CSS, script and options requests. */
async function enhancerRequest(request, sender) {
    const tabId = sender.tab?.id;
    switch (request.request) {
        case "webscape-command":
            await executeEnhancerCommand(tabId, request.command);
            break;
        case "webscape-css":
            await insertEnhancerCss(tabId, sender, request.path);
            break;
        case "get-messages":
            await sendEnhancerMessages(tabId);
            break;
        case "pause-videos":
            for (const port of enhancerPorts) {
                if (port.sender.tab?.id !== tabId) {
                    port.postMessage({ message: "pause-video" });
                }
            }
            break;
        case "custom-script":
            await sendEnhancerScript(tabId);
            break;
        case "dark-theme-off":
            await chrome.storage.local.set({ darktheme: false });
            break;
        case "options-page":
            sendEnhancer(tabId, {
                message: "webscape-open",
                url: chrome.runtime.getURL("html/options.html")
            });
            break;
        case "configure-keyboard-shortcuts":
            chrome.webview.postMessage("open:" + chrome.runtime.getURL("Shortcuts.html"));
            break;
        case "keyboard-shortcuts":
            chrome.webview.postMessage("open:https://www.mrfdev.com/youtube-keyboard-shortcuts");
            break;
    }
}

/** Receives a request while reporting asynchronous failures to the native network log. */
function receiveEnhancerRequest(request, sender, reply) {
    if (!request.request) {
        return;
    }
    enhancerRequest(request, sender).then(reply,
        /** Reports an unsuccessful extension operation. */
        function reportEnhancerError(error) {
            chrome.webview.postMessage("diagnostic:Enhancer: " + (error.stack || String(error)));
            reply({ error: String(error) });
        }
    );
    return true;
}

/** Publishes changed options to the original player code and the native XML profile. */
async function enhancerChanged(changes, area) {
    if (area !== "local" || !enhancerPreferences) {
        return;
    }
    let changed = false;
    for (const [name, change] of Object.entries(changes)) {
        if (!Object.hasOwn(enhancerDefaults, name) || change.newValue === undefined) {
            continue;
        }
        enhancerPreferences[name] = change.newValue;
        changed = true;
        for (const port of enhancerPorts) {
            port.postMessage({ message: "preference-changed", name, value: change.newValue });
        }
    }
    if (changed) {
        chrome.webview.postMessage("preferences:" + JSON.stringify(enhancerPreferences));
    }
}

/** Imports Firefox preferences once and builds the original MAIN-world player implementation. */
export async function configureEnhancer(features, preferences) {
    await chrome.storage.local.set({
        webscapeFeatures: features,
        isEnable: true,
        isHideTabs: true,
        isHideVideos: true
    });
    if (!enhancerPreferences) {
        const stored = await chrome.storage.local.get("webscapeEnhancerImported");
        if (preferences || !stored.webscapeEnhancerImported) {
            await chrome.storage.local.set(preferences || enhancerDefaults);
            await chrome.storage.local.set({ webscapeEnhancerImported: true });
        }
        enhancerPreferences = await chrome.storage.local.get(enhancerDefaults);
    }
    const names = ["youtube-main-start", "youtube-main-end", "embed-main", "live-chat-main"];
    const functions = [];
    for (const name of names) {
        const response = await fetch(chrome.runtime.getURL("resources/" + name + ".js"));
        if (!response.ok) {
            throw new Error("Missing Enhancer player implementation: " + name);
        }
        const source = (await response.text()).replaceAll(".currentScript", ".webscapeEnhancerScript");
        functions.push(JSON.stringify(name) + ":function executeOriginalEnhancer(){\n" + source + "\n}");
    }
    const guard = featureGuard(features, "enhancer");
    return "(function initializeNativeEnhancer(){if(location.hostname!=='www.youtube.com'||!("
        + guard + "))return;" + "const scripts={" + functions.join(",\n") + "};"
        + "document.addEventListener('WebScapeEnhancerValue',function transferEnhancerValue(event){"
        + "const data=JSON.parse(event.detail);window[data.name]=data.value;});"
        + "document.addEventListener('WebScapeEnhancerRun',function executeEnhancerStage(event){"
        + "const data=JSON.parse(event.detail);document.webscapeEnhancerScript={dataset:data.dataset};"
        + "scripts[data.name]?.();});document.addEventListener('WebScapeEnhancerHost',function "
        + "forwardEnhancerAction(event){chrome.webview.postMessage('enhancer:'+event.detail);});})();";
}

chrome.runtime.onConnect.addListener(connectEnhancer);
chrome.runtime.onMessage.addListener(receiveEnhancerRequest);
chrome.storage.onChanged.addListener(enhancerChanged);
