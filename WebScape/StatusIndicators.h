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

#pragma once

#include <windows.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

inline constexpr UINT BrowserCacheSizeChangedMessage = WM_APP + 85;
inline constexpr UINT StatusNoticeDuration = 30000;

class BrowserCacheMonitor {

public:
    ~BrowserCacheMonitor();
    void Watch(HWND window);
    void Unwatch(HWND window);
    void Refresh();
    void SetProfiles(std::vector<std::wstring> directories);
    INT64 Size() const;
    static INT64 Measure(const std::wstring& webViewData);

private:
    static void CALLBACK Update(PTP_CALLBACK_INSTANCE instance, void* context, PTP_TIMER timer);

    std::mutex mutex;
    std::vector<std::wstring> profiles;
    std::vector<HWND> observers;
    PTP_TIMER timer = nullptr;
    UINT64 revision = 0;
    std::atomic<INT64> size = -1;
};

BrowserCacheMonitor& GetBrowserCacheMonitor();

enum PageFeature : unsigned int {
    AlternateStyles = 1,
    SyndicationFeed = 2
};

enum StatusPart : int {
    StatusMessagePart,
    StatusContainerPart,
    StatusCssPart,
    StatusRssPart,
    StatusMutedPart,
    StatusBookmarkPart,
    StatusZoomPart,
    StatusCachePart,
    StatusCapsPart,
    StatusNumPart,
    StatusScrollPart,
    StatusPartCount
};

HWND CreateListStatusBar(HWND window, bool tooltips = false);
bool InstallFlatStatusBarHandler(HWND status);
void LayoutStatusIndicators(HWND status, bool browserParts, const std::wstring& container = {});
void SetStatusLink(HWND status, const std::wstring& link);
void SetStatusZoom(HWND status, double factor);
void UpdateStatusIndicators(HWND status);
void SetStatusMuted(HWND status, bool muted);
void SetStatusBookmark(HWND status, bool saved);
void SetStatusPageFeatures(HWND status, unsigned int features);
bool HandleStatusContextMenu(HWND status, UINT message, WPARAM wParam, LPARAM lParam,
    bool* showInTree = nullptr);
