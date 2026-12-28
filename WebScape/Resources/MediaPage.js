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

(function styleMediaPage(labels) {
    "use strict";

    const media = document.querySelector("body > video, body > audio");
    if (!media) {
        return;
    }
    if (!document.title) {
        const name = location.protocol === "data:" ? "" : location.pathname.split("/").pop();
        try {
            document.title = decodeURIComponent(name) || location.hostname || document.contentType;
        } catch (error) {
            if (!(error instanceof URIError)) {
                throw error;
            }
            document.title = name;
        }
    }

    const bar = document.createElement("div");
    bar.id = "webscape-controls";

    function button(action) {
        const control = document.createElement("button");
        const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
        svg.setAttribute("viewBox", "0 0 24 24");
        svg.append(document.createElementNS(svg.namespaceURI, "path"));
        control.append(svg);
        control.onclick = action;
        bar.append(control);
        return control;
    }

    function icon(control, label, path) {
        control.title = label;
        control.ariaLabel = label;
        control.firstChild.firstChild.setAttribute("d", path);
    }

    function slider(id, label, action) {
        const control = document.createElement("input");
        control.type = "range";
        control.id = id;
        control.ariaLabel = label;
        control.oninput = action;
        bar.append(control);
        return control;
    }

    function togglePlayback() {
        if (media.paused) {
            return media.play();
        }
        media.pause();
    }

    function toggleMute() {
        if (!media.volume) {
            media.volume = 1;
            media.muted = false;
        } else {
            media.muted = !media.muted;
        }
    }

    function toggleScreen() {
        if (document.fullscreenElement) {
            return document.exitFullscreen();
        }
        return document.body.requestFullscreen();
    }

    function seek() {
        media.currentTime = timeline.valueAsNumber;
    }

    function changeVolume() {
        media.volume = volume.valueAsNumber / 100;
        media.muted = false;
    }

    function showPlayback() {
        if (media.paused) {
            icon(play, labels.play, "M8 5v14l11-7z");
        } else {
            icon(play, labels.pause, "M6 5h4v14H6zM14 5h4v14h-4z");
        }
    }

    function showVolume() {
        const value = media.muted ? 0 : Math.round(media.volume * 100);
        volume.value = value;
        volume.ariaValueText = value + "%";
        if (value) {
            icon(mute, labels.mute, "M3 9h4l5-4v14l-5-4H3zM14 8a4.5 4.5 0 0 1 0 8z"
                + "M15 3a9.5 9.5 0 0 1 0 18v-2a7.5 7.5 0 0 0 0-14z");
        } else {
            icon(mute, labels.unmute, "M3 9h4l5-4v14l-5-4H3zM14 9l1.5-1.5L18 10l2.5-2.5L22 9l-2.5 2.5"
                + "L22 14l-1.5 1.5L18 13l-2.5 2.5L14 14l2.5-2.5z");
        }
    }

    function showScreen() {
        fullScreen.hidden = !media.videoHeight || !document.fullscreenEnabled;
        media.onclick = media.videoHeight ? togglePlayback : null;
        media.ondblclick = fullScreen.hidden ? null : toggleScreen;
        if (document.fullscreenElement) {
            icon(fullScreen, labels.exit,
                "M4 8h4V4h2v6H4zM14 4h2v4h4v2h-6zM4 14h6v6H8v-4H4zM14 14h6v2h-4v4h-2z");
        } else {
            icon(fullScreen, labels.full,
                "M4 4h6v2H6v4H4zM14 4h6v6h-2V6h-4zM4 14h2v4h4v2H4zM18 14h2v6h-6v-2h4z");
        }
    }

    function clock(seconds) {
        const hours = Math.floor(seconds / 3600);
        const minutes = Math.floor(seconds / 60) % 60;
        const prefix = hours ? hours + ":" + String(minutes).padStart(2, "0") : minutes;
        return prefix + ":" + String(Math.floor(seconds % 60)).padStart(2, "0");
    }

    function showTime() {
        time.textContent = clock(media.currentTime);
        if (!timeline.disabled) {
            timeline.value = media.currentTime;
            timeline.ariaValueText = time.textContent;
        }
    }

    function showDuration() {
        timeline.disabled = !Number.isFinite(media.duration) || media.duration <= 0;
        timeline.max = timeline.disabled ? 0 : media.duration;
        time.dataset.duration = timeline.disabled ? "" : " / " + clock(media.duration);
        showTime();
    }

    const play = button(togglePlayback);
    const time = document.createElement("time");
    bar.append(time);
    const timeline = slider("timeline", labels.progress, seek);
    timeline.step = "any";
    const mute = button(toggleMute);
    const volume = slider("volume", labels.volume, changeVolume);
    const fullScreen = button(toggleScreen);

    const previous = document.getElementById(bar.id);
    if (previous) {
        previous.replaceWith(bar);
    } else {
        const sheet = new CSSStyleSheet();
        sheet.replaceSync(`
            body {
                color-scheme: light dark;
                background-color: light-dark(ButtonFace, Canvas);
                margin: 0;
                display: grid;
                height: 100vh;
                grid-template-columns: minmax(0, 1fr);
                grid-template-rows: minmax(0, 1fr) auto;
            }
            video, audio {
                display: block;
                position: static;
                width: 100%;
                height: 100%;
                margin: 0;
                background: transparent;
                object-fit: scale-down;
                object-position: left top;
            }
            video::-webkit-media-controls, audio::-webkit-media-controls {
                display: none !important;
            }
            #webscape-controls {
                display: flex;
                align-items: center;
                background: light-dark(#F1F3F4, #303134);
                color: light-dark(#141414, #F1F3F4);
                border-radius: 27px;
                padding: 7px;
                font: 14px Arial, sans-serif;
                user-select: none;
            }
            button {
                border: 0;
                border-radius: 50%;
                padding: 9px;
                background: transparent;
                color: inherit;
                cursor: pointer;
            }
            button:hover {
                background: light-dark(#DDE0E2, #494B4F);
            }
            svg {
                display: block;
                width: 22px;
                height: 22px;
                fill: currentColor;
            }
            input {
                min-width: 0;
                height: 30px;
                margin: 0 7px;
                color: inherit;
                accent-color: currentColor;
                cursor: pointer;
            }
            #timeline {
                flex: 1;
            }
            #volume {
                width: 100px;
            }
            time {
                margin-right: auto;
                padding: 0 5px;
                white-space: nowrap;
            }
            time::after {
                content: attr(data-duration);
            }
            @media (width < 420px) {
                #webscape-controls {
                    flex-wrap: wrap;
                }
                #timeline {
                    order: 1;
                    flex-basis: 100%;
                }
                #volume {
                    width: 22vw;
                }
            }
            @media (width < 355px) {
                time::after {
                    content: none;
                }
            }
            @media (width < 260px) {
                time {
                    display: none;
                }
                #volume {
                    flex: 1;
                }
            }
        `);
        document.adoptedStyleSheets.push(sheet);
        media.controls = false;
        media.disablePictureInPicture = true;
        media.after(bar);
    }
    media.onplay = showPlayback;
    media.onpause = showPlayback;
    media.onvolumechange = showVolume;
    media.ontimeupdate = showTime;
    media.ondurationchange = showDuration;
    media.onresize = showScreen;
    document.onfullscreenchange = showScreen;
    showPlayback();
    showVolume();
    showDuration();
    showScreen();
    return true;
})
