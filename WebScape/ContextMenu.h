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

#pragma once

#include "ImageTools.h"
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>
#include <vector>

inline constexpr UINT WEB_CONTEXT_MENU_READY = WM_APP + 71;
inline constexpr UINT WEB_CONTEXT_MENU_SHOW = WM_APP + 72;
inline constexpr UINT WEB_IMAGE_COPY_READY = WM_APP + 110;

class RequestPolicy;

enum class ContextAction {
    Tab, Window, Bookmark
};

struct ContextPage {
    RequestPolicy* policy = nullptr;
    const ImageDocument* document = nullptr;
    bool back = false;
    bool forward = false;
    bool loading = false;
    bool reload = false;
    bool loaded = false;
    bool source = false;
    bool newWindow = false;
};

using ContextMenuState = ContextPage(*)(HWND owner);
using ContextMenuOpen = void (*)(HWND root, ContextAction action, const std::wstring& address,
    const std::wstring& title);
using ContextMenuSaveTarget = bool (*)(HWND owner, HMENU menu, const wchar_t* address);

class ContextMenu final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ContextMenuRequestedEventHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
        ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler> {

public:
    ~ContextMenu();
    void CopyImage();
    void PromptImage(ConnectionStatus* connection, const DownloadManager* history);
    HRESULT Initialize(ICoreWebView2* browser, ICoreWebView2Controller* controller, HWND owner,
        ContextMenuState state, ContextMenuOpen open, ContextMenuSaveTarget saveTarget = nullptr);
    void Show();
    void ShowEdit(HWND input, LPARAM position);
    static Microsoft::WRL::ComPtr<ICoreWebView2ContextMenuItem> FindItem(
        ICoreWebView2ContextMenuItemCollection* items, const wchar_t* name);
    static void AddItem(HMENU menu, const wchar_t* caption, ICoreWebView2ContextMenuItem* item,
        UINT command = 0, bool enabled = false);
    void Close();
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
        ICoreWebView2ContextMenuRequestedEventArgs* arguments) override;
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR id) override;

private:
    struct HitImage {
        std::wstring address;
        std::wstring frame;
        std::wstring fallback;
        bool mainFrame = false;
        UINT width = 0;
        UINT height = 0;
    };

    struct MediaState {
        POINT point = {};
        bool available = false;
        bool enabled = false;
        bool paused = false;
        bool muted = false;
        bool fullscreen = false;
        std::wstring rate;
    };

    struct Target {
        std::wstring page;
        std::wstring frame;
        std::wstring link;
        std::wstring title;
        std::wstring source;
        bool selected = false;
        bool editable = false;
        bool image = false;
        bool media = false;
        bool canvas = false;
    };

    static void Diagnose(const wchar_t* operation, HRESULT result);
    static LRESULT CALLBACK KeepMenuCursor(int code, WPARAM wParam, LPARAM lParam);
    void OpenMenu();
    Target ReadTarget(ICoreWebView2ContextMenuItemCollection* defaults,
        ICoreWebView2ContextMenuTarget* hit) const;
    void AddEditCommands(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults, HWND input,
        bool selection) const;
    void AddCommands(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        ICoreWebView2ContextMenuTarget* hit, const Target& target);
    void AddLink(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults, const ContextPage& page,
        const Target& target);
    void AddImages(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults, const ContextPage& page,
        ICoreWebView2ContextMenuTarget* hit, const Target& target);
    void AddMedia(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults, const ContextPage& page,
        const Target& target);
    void AddPlayback(HMENU menu) const;
    HRESULT InspectMedia(const wchar_t* command, const std::wstring& source);
    void AddFrame(HMENU menu, const ContextPage& page, const Target& target) const;
    void ExecuteTarget(UINT command, const Target& target);
    LONG_PTR TrackMenu(HMENU menu, POINT point) const;
    HRESULT CompleteRegistration(HRESULT result, LPCWSTR id);
    static std::wstring ImageCaption(const HitImage& image, size_t index);
    void ExecuteImage(UINT command);
    static HRESULT ReadNativeImage(ICoreWebView2ContextMenuTarget* target, HitImage& image);
    void AddNative(HMENU menu, ICoreWebView2ContextMenuItemCollection* items, const wchar_t* name,
        const wchar_t* caption = nullptr);

    HWND owner = nullptr;
    bool showing = false;
    bool hitTestComplete = false;
    bool readOnly = false;
    MediaState media;
    ContextMenuState state = nullptr;
    ContextMenuOpen open = nullptr;
    ContextMenuSaveTarget saveTarget = nullptr;
    std::wstring scriptId;
    std::vector<HitImage> hitImages;
    EventRegistrationToken token = {};
    Microsoft::WRL::ComPtr<ImageSaver> imageSaver;
    Microsoft::WRL::ComPtr<ICoreWebView2_11> browser;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller;
    Microsoft::WRL::ComPtr<ICoreWebView2ContextMenuRequestedEventArgs> pending;
    Microsoft::WRL::ComPtr<ICoreWebView2Deferral> pendingDeferral;
};
