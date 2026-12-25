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

using ContextMenuCommands = void (*)(HWND owner, HMENU menu);
using ContextMenuSaveTarget = bool (*)(HWND owner, HMENU menu, const wchar_t* address);

class ContextMenu final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2ContextMenuRequestedEventHandler,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler,
        ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler> {

public:
    ~ContextMenu();
    void PromptImage(ImageSavedHandler saved = nullptr);
    HRESULT Initialize(ICoreWebView2* browser, ICoreWebView2Controller* controller, HWND owner,
        ContextMenuCommands commands = nullptr, ContextMenuSaveTarget saveTarget = nullptr);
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
        bool mainFrame;
        UINT width = 0;
        UINT height = 0;
    };

    static void Diagnose(const wchar_t* operation, HRESULT result);
    static LRESULT CALLBACK KeepMenuCursor(int code, WPARAM wParam, LPARAM lParam);
    void OpenMenu();
    void AddCommands(HMENU menu, ICoreWebView2ContextMenuItemCollection* defaults,
        ICoreWebView2ContextMenuTarget* target, HWND input) const;
    LONG_PTR TrackMenu(HMENU menu, POINT point) const;
    HRESULT CompleteRegistration(HRESULT result, LPCWSTR id);
    void AddHitImages(HMENU menu, ICoreWebView2ContextMenuTarget* target, bool hasNativeImage);
    void SaveHitImage(const HitImage& image);
    static HRESULT ReadNativeImage(ICoreWebView2ContextMenuTarget* target, HitImage& image);
    void SaveNativeImage(ICoreWebView2ContextMenuTarget* target);
    void AddNative(HMENU menu, ICoreWebView2ContextMenuItemCollection* items, const wchar_t* name,
        const wchar_t* caption);

    HWND owner = nullptr;
    bool showing = false;
    bool hitTestComplete = false;
    ContextMenuCommands commands = nullptr;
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
