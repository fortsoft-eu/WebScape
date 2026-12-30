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

#include <windows.h>
#include <commctrl.h>
#include <wrl.h>
#include <WebView2.h>
#include <winrt/Windows.Data.Json.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "ImageTools.h"
#include "PersistWindowState.h"

class ConnectionStatus;

class PageInfoForm final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {

public:
    void Show(HWND owner, HINSTANCE module, ICoreWebView2* view, const std::wstring& uri,
        const std::wstring& name, ConnectionStatus* connection, std::wstring_view transport = {},
        std::wstring_view endpoint = {});
    static bool Translate(MSG& message);
    static void Disconnect(ICoreWebView2* view);
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, LPCWSTR json) override;

private:
    enum class Step {
        MainFrame,
        DetailsWorld,
        Details,
        Certificate,
        Ready,
        Enable,
        Tree,
        Targets,
        Attach,
        World,
        Inspect,
        Done
    };

    struct Frame {
        std::wstring id;
        std::wstring session;
    };

    struct Target {
        std::wstring id;
        std::wstring parent;
    };

    struct Medium {
        std::wstring url;
        std::wstring mime;
        size_t frame;
        INT64 bytes = -1;
        UINT width = 0;
        UINT height = 0;
        bool available = true;
    };

    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    INT_PTR HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    bool Initialize();
    static LRESULT CALLBACK SplitterProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclass, DWORD_PTR context);
    HWND CreateSplitter();
    void DragSplitter(HWND handle, POINT point);
    void SaveSplitters() const;
    void Layout();
    void SelectPage() const;
    void ReleaseDocument();
    void UpdateDetails();
    void UpdateSecurity();
    void ShowCertificate() const;
    void Close();
    void Call(Step step, const wchar_t* method, const wchar_t* parameters, const std::wstring& session = {});
    void Advance(const winrt::Windows::Data::Json::JsonObject& response);
    void ReadCertificate();
    void FinishDetails();
    void StartMedia();
    void CreateWorld(Step next, const std::wstring& id, const std::wstring& targetSession = {});
    void ReadTree(const winrt::Windows::Data::Json::JsonObject& tree);
    void EvaluateFrame(const winrt::Windows::Data::Json::JsonObject& response);
    void ReadFrame(const winrt::Windows::Data::Json::JsonObject& document);
    void AddMedium(Medium item);
    void InspectNext();
    void AttachNext();
    void Detach(const std::wstring& session) const;
    void SelectMedium();
    void SaveMedium();
    void UpdateMediaDetails();
    void UpdatePreview();
    INT_PTR Notify(const NMHDR& header);

    HWND window = nullptr;
    HWND tabs = nullptr;
    HWND list = nullptr;
    HWND horizontal = nullptr;
    HWND vertical = nullptr;
    HBITMAP preview = nullptr;
    PersistWindowState placement;
    SIZE minimumSize = {};
    SIZE previewRatio = { 2300, 1950 };
    LONG listWidth = 0;
    RECT mediaArea = {};
    POINT dragOffset = {};
    Step step = Step::Ready;
    size_t frameIndex = 0;
    bool connected = true;
    std::wstring title;
    std::wstring address;
    std::wstring protocol;
    std::wstring transport;
    std::wstring endpoint;
    std::wstring session;
    std::vector<std::wstring> sessions;
    std::vector<std::wstring> certificates;
    std::vector<Frame> frames;
    std::vector<Target> targets;
    std::unordered_set<std::wstring> frameIds;
    std::unordered_map<std::wstring, size_t> urls;
    std::vector<Medium> media;
    winrt::Windows::Data::Json::JsonObject document{ nullptr };
    winrt::Windows::Data::Json::JsonObject response{ nullptr };
    winrt::Windows::Data::Json::JsonObject security{ nullptr };
    Microsoft::WRL::ComPtr<ConnectionStatus> connectionStatus;
    Microsoft::WRL::ComPtr<ImageSaver> saving;
    Microsoft::WRL::ComPtr<ImageSaver> previewing;
    Microsoft::WRL::ComPtr<ICoreWebView2> browser;
};
