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

const DATABASE_NAME = "WebScapeCompiledFilters";
const STORE_NAME = "engines";
let databasePromise;
let buildPromise;

function openDatabase() {
    if (!databasePromise) {
        databasePromise = new Promise(function openCache(resolve, reject) {
            const request = indexedDB.open(DATABASE_NAME, 1);
            request.onupgradeneeded = function createStore() {
                request.result.createObjectStore(STORE_NAME);
            };
            request.onsuccess = function cacheOpened() {
                const database = request.result;
                database.onversionchange = function closeOldCache() {
                    database.close();
                    databasePromise = undefined;
                };
                resolve(database);
            };
            request.onerror = function cacheOpenFailed() {
                reject(request.error);
            };
        });
    }
    return databasePromise;
}

export async function readFilterCache(key) {
    const database = await openDatabase();
    return new Promise(function readCache(resolve, reject) {
        const request = database.transaction(STORE_NAME).objectStore(STORE_NAME).get(key);
        request.onsuccess = function cacheRead() {
            resolve(request.result);
        };
        request.onerror = function cacheReadFailed() {
            reject(request.error);
        };
    });
}

export async function writeFilterCache(key, value) {
    const database = await openDatabase();
    return new Promise(function writeCache(resolve, reject) {
        const transaction = database.transaction(STORE_NAME, "readwrite");
        transaction.objectStore(STORE_NAME).put(value, key);
        transaction.oncomplete = function cacheWritten() {
            resolve();
        };
        transaction.onabort = function cacheWriteFailed() {
            reject(transaction.error);
        };
    });
}

function hexadecimal(bytes) {
    let result = "";
    for (const value of new Uint8Array(bytes)) {
        result += value.toString(16).padStart(2, "0");
    }
    return result;
}

export async function filterSourceChecksum(text) {
    const bytes = new TextEncoder().encode(text);
    return hexadecimal(await crypto.subtle.digest("SHA-256", bytes));
}

async function readBuildIdentifier() {
    const response = await fetch("./FilterBuild.bin");
    if (!response.ok) {
        throw new Error("Cannot read the compiled-filter build identifier");
    }
    const bytes = await response.arrayBuffer();
    if (bytes.byteLength !== 32) {
        throw new Error("Invalid compiled-filter build identifier");
    }
    return hexadecimal(bytes);
}

export function filterCacheBuildIdentifier() {
    if (!buildPromise) {
        buildPromise = readBuildIdentifier();
    }
    return buildPromise;
}
