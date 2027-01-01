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

#include "BrowserFrame.h"
#include "BrowserRegistration.h"
#include "Localization.h"
#include "DownloadsForm.h"
#include "GopherClient.h"
#include "ContentPolicy.h"
#include "SessionCookies.h"
#include "NetworkRules.h"
#include "WebScape.h"
#include <shellapi.h>
#include <commctrl.h>
#include <roapi.h>
#include <vector>
#include <vssym32.h>
#include "SettingsStorage.h"
#include <shlobj.h>
#include "resource.h"
#include "SystemDialogTemplate.h"
#include "BrowserDialogs.h"
#include <algorithm>
#include <richedit.h>
#include <uxtheme.h>
#include <usp10.h>
#include <new>

#undef MessageBoxW

struct UiTextLine {
    LONG ascent;
    LONG descent;
    LONG gap;
};

struct InformationWordBreakState {
    SCRIPT_STRING_ANALYSIS analysis = nullptr;
    std::wstring text;
};

static const UINT buttonGetIdealSize = BCM_GETIDEALSIZE;
constexpr int COMBO_BOX_MAX_VISIBLE_ITEMS = 13;
constexpr UINT_PTR COMBO_BOX_DROPDOWN_SUBCLASS_ID = 0xF505;
constexpr UINT_PTR COMBO_BOX_EDIT_SUBCLASS_ID = 0xF506;

static InformationWordBreakState informationWordBreakState;
static ProgramIcons programIcons;

/// Allocates a copy of the control's current text.
wchar_t* CopyControlText(HWND control) {
    wchar_t className[32]{};
    GetClassNameW(control, className, ARRAYSIZE(className));
    bool rich = _wcsnicmp(className, L"RichEdit", 8) == 0;
    GETTEXTLENGTHEX lengthRequest{ GTL_PRECISE | GTL_NUMCHARS, 1200 };
    const std::wstring* bookmarks = BookmarksForm::GetFindText(control);
    LRESULT length;
    if (bookmarks) {
        length = static_cast<LRESULT>(bookmarks->size());
    } else if (rich) {
        length = SendMessageW(control, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&lengthRequest), 0);
    } else {
        length = GetWindowTextLengthW(control);
    }
    if (length < 0 || length >= MAXDWORD / sizeof(wchar_t) - 1) {
        return nullptr;
    }
    DWORD bytes = static_cast<DWORD>((length + 1) * sizeof(wchar_t));
    wchar_t* text = static_cast<wchar_t*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes));
    if (text) {
        if (bookmarks) {
            bookmarks->copy(text, length);
        } else if (rich) {
            GETTEXTEX request{ bytes, GT_DEFAULT, 1200, nullptr, nullptr };
            SendMessageW(control, EM_GETTEXTEX, reinterpret_cast<WPARAM>(&request),
                reinterpret_cast<LPARAM>(text));
        } else {
            GetWindowTextW(control, text, static_cast<int>(length + 1));
        }
    }
    return text;
}

/// Classifies a standalone document using the media type reported by the browser or native client.
PageContent PageContentFromMime(std::wstring_view mime) {
    mime = mime.substr(0, mime.find_first_of(L"; \t"));
    if (mime.size() > 6 && _wcsnicmp(mime.data(), L"image/", 6) == 0) {
        return PageContent::Image;
    }
    if (mime.size() == 15 && _wcsnicmp(mime.data(), L"application/pdf", 15) == 0) {
        return PageContent::Pdf;
    }
    return PageContent::Page;
}

/// Places Unicode text on the Windows clipboard.
bool CopyTextToClipboard(HWND owner, const wchar_t* text) {
    SIZE_T bytes = (static_cast<SIZE_T>(lstrlenW(text)) + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory) {
        return false;
    }
    void* destination = GlobalLock(memory);
    if (!destination) {
        GlobalFree(memory);
        return false;
    }
    CopyMemory(destination, text, bytes);
    GlobalUnlock(memory);
    bool success = false;
    if (OpenClipboard(owner)) {
        success = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
        CloseClipboard();
    }
    if (!success) {
        GlobalFree(memory);
    }
    return success;
}

/// Returns a control's bounds in the coordinate space of its parent.
RECT ControlRect(HWND window, HWND parent) {
    RECT rectangle = RECT{};
    GetWindowRect(window, &rectangle);
    MapWindowPoints(HWND_DESKTOP, parent, reinterpret_cast<POINT*>(&rectangle), 2);
    return rectangle;
}

/// Reads text metrics using the font currently assigned to the control.
bool ReadControlMetrics(HWND control, TEXTMETRICW* metrics) {
    HDC dc = GetDC(control);
    if (!dc) {
        return false;
    }
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0));
    HGDIOBJ old = font ? SelectObject(dc, font) : nullptr;
    bool success = GetTextMetricsW(dc, metrics) != FALSE;
    if (old) {
        SelectObject(dc, old);
    }
    ReleaseDC(control, dc);
    return success;
}

/// Returns the native text area of a combo box.
bool ComboBoxTextRect(HWND combo, RECT* rectangle) {
    COMBOBOXINFO information = {};
    information.cbSize = sizeof(information);
    if (!GetComboBoxInfo(combo, &information)) {
        return false;
    }
    *rectangle = information.rcItem;
    return true;
}

/// Calculates the screen position of a control's rendered text baseline.
LONG ControlTextBaseline(HWND control) {
    RECT rectangle = RECT{};
    GetClientRect(control, &rectangle);
    POINT origin = POINT{};
    ClientToScreen(control, &origin);
    TEXTMETRICW metrics = TEXTMETRICW{};
    ReadControlMetrics(control, &metrics);
    wchar_t name[32];
    GetClassNameW(control, name, 32);
    LONG textTop = 0;
    if (CompareStringOrdinal(name, -1, L"EDIT", -1, TRUE) == CSTR_EQUAL) {
        SendMessageW(control, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&rectangle));
        textTop = rectangle.top;
    } else if (CompareStringOrdinal(name, -1, L"COMBOBOX", -1, TRUE) == CSTR_EQUAL) {
        if (ComboBoxTextRect(control, &rectangle)) {
            textTop = rectangle.top + (rectangle.bottom - rectangle.top - metrics.tmHeight) / 2;
        }
    } else if (CompareStringOrdinal(name, -1, L"BUTTON", -1, TRUE) == CSTR_EQUAL) {
        HTHEME theme = GetWindowTheme(control);
        LONG textHeight = metrics.tmHeight;
        LONG type = GetWindowLongW(control, GWL_STYLE) & BS_TYPEMASK;
        if (!theme) {
            rectangle.bottom -= GetSystemMetrics(SM_CYBORDER);
        } else if (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON) {
            RECT content = RECT{};
            if (SUCCEEDED(GetThemeBackgroundContentRect(theme, nullptr, 1, 1, &rectangle, &content))) {
                rectangle = content;
            }
        } else if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX) {
            SIZE glyph = SIZE{};
            if (SUCCEEDED(GetThemePartSize(theme, nullptr, 3, 1, nullptr, TS_TRUE, &glyph))
                    && glyph.cy > textHeight) {
                textHeight = glyph.cy;
            }
        }
        textTop = rectangle.top + (rectangle.bottom - rectangle.top - textHeight) / 2;
    } else if (CompareStringOrdinal(name, -1, L"STATIC", -1, TRUE) == CSTR_EQUAL
            && GetWindowLongW(control, GWL_STYLE) & SS_CENTERIMAGE) {
        textTop = (rectangle.bottom - rectangle.top - metrics.tmHeight) / 2;
    }
    return origin.y + textTop + metrics.tmAscent;
}

/// Checks whether Windows classifies the character as whitespace.
bool IsUnicodeWhitespace(wchar_t character) {
    WORD type = 0;
    return GetStringTypeW(CT_CTYPE1, &character, 1, &type) && type & C1_SPACE;
}

/// Clears the cached text analysis used for word breaking.
void ResetInformationWordBreak() {
    if (informationWordBreakState.analysis != nullptr) {
        if (FAILED(ScriptStringFree(&informationWordBreakState.analysis))) {
            OutputDebugStringW(L"ScriptStringFree failed while clearing Unicode word-break analysis.\r\n");
        }
        informationWordBreakState.analysis = nullptr;
    }
    informationWordBreakState.text.clear();
}

/// Supplies Unicode word navigation for an information form text control.
int CALLBACK InformationWordBreakProc(wchar_t* text, int position, int length, int code) {
    if (length <= 0) {
        return 0;
    }
    position = std::clamp(position, 0, length);
    if (informationWordBreakState.text.size() != static_cast<size_t>(length)
            || wmemcmp(informationWordBreakState.text.c_str(), text, length) != 0) {
        ResetInformationWordBreak();
        HRESULT status = S_OK;
        try {
            informationWordBreakState.text.assign(text, length);
            status = ScriptStringAnalyse(nullptr, informationWordBreakState.text.c_str(),
                length, 0, -1, SSA_BREAK, 0, nullptr, nullptr, nullptr, nullptr, nullptr,
                &informationWordBreakState.analysis);
        } catch (const std::bad_alloc& error) {
            status = E_OUTOFMEMORY;
            OutputDebugStringA("Unicode word-break allocation failed; using character classification: ");
            OutputDebugStringA(error.what());
            OutputDebugStringA("\r\n");
        }
        if (FAILED(status)) {
            ResetInformationWordBreak();
            if (code == WB_ISDELIMITER) {
                return position < length && IsUnicodeWhitespace(text[position]);
            }
            if (code == WB_LEFT) {
                return 0;
            }
            return length;
        }
    }
    const SCRIPT_LOGATTR* attributes = ScriptString_pLogAttr(informationWordBreakState.analysis);
    if (code == WB_ISDELIMITER) {
        return position < length && attributes[position].fWhiteSpace;
    }
    if (code == WB_LEFT) {
        if (position == length) {
            position--;
        }
        while (position > 0
            && (!attributes[position].fCharStop
                || !attributes[position].fSoftBreak && !attributes[position - 1].fWhiteSpace)) {
            position--;
        }
    } else if (code == WB_RIGHT) {
        if (position < length) {
            position++;
        }
        while (position < length
            && (!attributes[position].fCharStop
                || !attributes[position].fSoftBreak && !attributes[position - 1].fWhiteSpace)) {
            position++;
        }
    }
    return position;
}

/// Calculates the height metrics used for wrapped native text.
static UiTextLine GetUiTextLine(HDC dc, const std::wstring& text) {
    TEXTMETRICW metrics = {};
    GetTextMetricsW(dc, &metrics);
    UiTextLine line = { metrics.tmAscent, metrics.tmDescent, metrics.tmExternalLeading };
    UINT size = GetOutlineTextMetricsW(dc, 0, nullptr);
    if (size == 0) {
        return line;
    }
    std::vector<BYTE> data(size);
    OUTLINETEXTMETRICW* outline = reinterpret_cast<OUTLINETEXTMETRICW*>(data.data());
    if (GetOutlineTextMetricsW(dc, size, outline) == 0) {
        return line;
    }
    UiTextLine typographic = {
        outline->otmAscent,
        std::abs(outline->otmDescent),
        static_cast<LONG>(outline->otmLineGap)
    };
    MAT2 transform = {
        FIXED{ 0, 1 },
        FIXED{ 0, 0 },
        FIXED{ 0, 0 },
        FIXED{ 0, 1 }
    };
    for (wchar_t character : text) {
        if (IsUnicodeWhitespace(character)) {
            continue;
        }
        GLYPHMETRICS glyph = {};
        if (GetGlyphOutlineW(dc, character, GGO_METRICS, &glyph, 0, nullptr, &transform) != GDI_ERROR) {
            typographic.ascent = std::max(typographic.ascent, glyph.gmptGlyphOrigin.y);
            typographic.descent = std::max(typographic.descent,
                static_cast<LONG>(glyph.gmBlackBoxY) - glyph.gmptGlyphOrigin.y);
        }
    }
    if (typographic.ascent + typographic.descent + typographic.gap
            < metrics.tmHeight + metrics.tmExternalLeading) {
        line = typographic;
    }
    return line;
}

/// Removes Windows access-key markers from a caption.
static std::wstring RemoveCaptionMnemonic(const std::wstring& caption) {
    std::wstring text;
    for (size_t index = 0; index < caption.size(); index++) {
        if (caption[index] != L'&') {
            text += caption[index];
        } else if (index + 1 < caption.size() && caption[index + 1] == L'&') {
            text += L'&';
            index++;
        }
    }
    return text;
}

/// Draws or measures descriptive text using the same word wrapping and current font's line height.
static int DrawWordWrappedText(HDC dc, const std::wstring& text, const RECT& bounds,
        UINT prefix = DT_NOPREFIX, std::wstring* wrapped = nullptr) {
    TEXTMETRICW metrics = {};
    if (!GetTextMetricsW(dc, &metrics)) {
        return 0;
    }
    UiTextLine layout = GetUiTextLine(dc, text);
    int lineHeight = std::max(1L, layout.ascent + layout.descent + layout.gap);
    bool measure = (prefix & DT_CALCRECT) != 0;
    int saved = measure ? 0 : SaveDC(dc);
    if (!measure) {
        IntersectClipRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
    }
    int maximumWidth = bounds.right - bounds.left;
    int y = bounds.top;
    size_t position = 0;
    std::wstring line;
    while (position < text.size() && (measure || y < bounds.bottom)) {
        if (text[position] == L'\r' || text[position] == L'\n') {
            if (!measure && !line.empty()) {
                RECT lineRect = {
                    bounds.left,
                    y + layout.ascent - metrics.tmAscent,
                    bounds.right,
                    y + layout.ascent + metrics.tmDescent
                };
                DrawTextW(dc, line.c_str(), -1, &lineRect, DT_LEFT | DT_TOP | DT_SINGLELINE | prefix);
            }
            if (wrapped) {
                *wrapped += line + L"\r\n";
            }
            line.clear();
            wchar_t newline = text[position++];
            if (position < text.size() && newline == L'\r' && text[position] == L'\n') {
                position++;
            }
            y += lineHeight;
            continue;
        }
        size_t whitespaceStart = position;
        while (position < text.size()
                && IsUnicodeWhitespace(text[position])
                && text[position] != L'\r'
                && text[position] != L'\n') {
            position++;
        }
        size_t wordStart = position;
        while (position < text.size() && !IsUnicodeWhitespace(text[position])) {
            position++;
        }
        if (wordStart == position) {
            continue;
        }
        std::wstring word = text.substr(wordStart, position - wordStart);
        std::wstring candidate = word;
        if (!line.empty()) {
            std::wstring whitespace;
            if (wrapped) {
                whitespace = text.substr(whitespaceStart, wordStart - whitespaceStart);
            } else {
                whitespace = L" ";
            }
            candidate = line + whitespace + word;
        }
        SIZE extent = {};
        std::wstring measured = prefix & DT_NOPREFIX ? candidate : RemoveCaptionMnemonic(candidate);
        GetTextExtentPoint32W(dc, measured.c_str(), static_cast<int>(measured.size()), &extent);
        if (!line.empty() && extent.cx > maximumWidth) {
            if (!measure) {
                RECT lineRect = {
                    bounds.left,
                    y + layout.ascent - metrics.tmAscent,
                    bounds.right,
                    y + layout.ascent + metrics.tmDescent
                };
                DrawTextW(dc, line.c_str(), -1, &lineRect, DT_LEFT | DT_TOP | DT_SINGLELINE | prefix);
            }
            if (wrapped) {
                *wrapped += line + L"\r\n";
            }
            y += lineHeight;
            line = word;
        } else {
            line = candidate;
        }
    }
    if (!line.empty() && (measure || y < bounds.bottom)) {
        if (!measure) {
            RECT lineRect = {
                bounds.left,
                y + layout.ascent - metrics.tmAscent,
                bounds.right,
                y + layout.ascent + metrics.tmDescent
            };
            DrawTextW(dc, line.c_str(), -1, &lineRect, DT_LEFT | DT_TOP | DT_SINGLELINE | prefix);
        }
        if (wrapped) {
            *wrapped += line;
        }
        y += lineHeight;
    }
    if (saved) {
        RestoreDC(dc, saved);
    }
    return y - bounds.top;
}

/// Formats diagnostics with the native message font and information labels' whole-word wrapping.
static std::wstring WrapMessageBoxText(HWND owner, const wchar_t* text) {
    if (!text) {
        return std::wstring();
    }
    HFONT font = CreateSystemDialogFont(owner);
    if (!font) {
        return text;
    }
    HDC dc = GetDC(owner);
    if (!dc) {
        DeleteObject(font);
        return text;
    }
    HGDIOBJ previous = SelectObject(dc, font);
    std::wstring wrapped;
    try {
        SIZE width = InformationDialogUnits(font, 180, 0);
        MONITORINFO monitor{ sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor)) {
            width.cx = std::min(width.cx, (monitor.rcWork.right - monitor.rcWork.left) / 2);
        }
        RECT bounds{ 0, 0, width.cx, 0 };
        if (!DrawWordWrappedText(dc, text, bounds, DT_CALCRECT | DT_NOPREFIX, &wrapped)) {
            wrapped = text;
        }
    } catch (...) {
        SelectObject(dc, previous);
        ReleaseDC(owner, dc);
        DeleteObject(font);
        throw;
    }
    SelectObject(dc, previous);
    ReleaseDC(owner, dc);
    DeleteObject(font);
    return wrapped;
}

/// Checks whether the selected tab can show its next dialog.
bool CanShowTabDialog(HWND page) {
    HWND owner = GetAncestor(page, GA_ROOT);
    return IsWindowVisible(page)
        && !IsIconic(owner)
        && IsWindowEnabled(owner)
        && !BrowserFrame::ClosingTabs(owner);
}

/// Wraps component messages to the available width before opening the system message box.
int WINAPI ComponentMessageBoxW(HWND owner, LPCWSTR text, LPCWSTR title, UINT type) {
    std::wstring wrapped = WrapMessageBoxText(owner, text);
    return MessageBoxW(owner, wrapped.c_str(), title, type);
}

/// Draws a wrapped text item for an owner-drawn information control.
INT_PTR DrawWrappedTextItem(const DRAWITEMSTRUCT* item) {
    int savedState = SaveDC(item->hDC);
    DrawThemeParentBackground(item->hwndItem, item->hDC, nullptr);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, GetSysColor(IsWindowEnabled(item->hwndItem) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(item->hwndItem, WM_GETFONT, 0, 0));
    if (font != nullptr) {
        SelectObject(item->hDC, font);
    }
    std::wstring text = GetControlText(item->hwndItem);
    RECT textRect = item->rcItem;
    UINT prefix = DT_NOPREFIX;
    DrawWordWrappedText(item->hDC, text, textRect, prefix);
    RestoreDC(item->hDC, savedState);
    return TRUE;
}

/// Returns a copy of the text currently shown by the control.
std::wstring GetControlText(HWND control) {
    wchar_t* text = CopyControlText(control);
    std::wstring result = text ? text : L"";
    if (text) {
        HeapFree(GetProcessHeap(), 0, text);
    }
    return result;
}

/// Returns the localized caption with its Windows mnemonic markers.
std::wstring Mnemonic(AppLanguage language, TextId id) {
    return GetLocalizedText(language, id);
}

/// Places Unicode text on the Windows clipboard.
bool CopyTextToClipboard(HWND owner, const std::wstring& text) {
    return CopyTextToClipboard(owner, text.c_str());
}

/// Reports whether Windows is set to use the dark theme for applications.
bool UsesDarkAppTheme() {
    DWORD light = 1;
    DWORD size = sizeof(light);
    LSTATUS result = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
        RRF_RT_REG_DWORD, nullptr, &light, &size);
    return result == ERROR_SUCCESS && light == 0;
}

/// Reports whether the browser requests that Windows inhibit its screen saver.
bool ShouldInhibitScreenSaver() {
    return false;
}

/// Moves a child control to the requested position in the information form.
void PlaceInformationControl(HWND window, int id, int x, int y, int width, int height) {
    HWND control = GetDlgItem(window, id);
    int controlWidth = std::max(1, width);
    int controlHeight = std::max(1, height);
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    SetWindowPos(control, nullptr, x, y, controlWidth, controlHeight, flags);
}

/// Measures the height required to display the wrapped label.
int InformationLabelHeight(HWND control, int width) {
    HDC dc = GetDC(control);
    if (dc == nullptr) {
        return 0;
    }
    std::wstring text = GetControlText(control);
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0));
    HGDIOBJ oldFont = font == nullptr ? nullptr : SelectObject(dc, font);
    RECT bounds = { 0, 0, std::max(1, width), 0 };
    int height = DrawWordWrappedText(dc, text, bounds, DT_CALCRECT | DT_NOPREFIX);
    if (oldFont != nullptr) {
        SelectObject(dc, oldFont);
    }
    ReleaseDC(control, dc);
    return height;
}

/// Obtains the dialog-unit conversion factors for the specified font.
static bool GetDialogFontBaseUnits(HFONT font, SIZE* units) {
    HDC dc = GetDC(nullptr);
    if (dc == nullptr) {
        return false;
    }
    HGDIOBJ previous = font == nullptr ? nullptr : SelectObject(dc, font);
    SIZE alphabet = {};
    TEXTMETRICW metrics = {};
    bool measured = GetTextExtentPoint32W(dc, L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz",
            52, &alphabet)
        && GetTextMetricsW(dc, &metrics);
    if (measured) {
        units->cx = (alphabet.cx / 26 + 1) / 2;
        units->cy = metrics.tmHeight;
    }
    if (previous != nullptr) {
        SelectObject(dc, previous);
    }
    ReleaseDC(nullptr, dc);
    return measured;
}

/// Converts the specified font's dialog units to pixels.
SIZE InformationDialogUnits(HFONT font, int x, int y) {
    SIZE units = {};
    if (!GetDialogFontBaseUnits(font, &units)) {
        return SIZE{};
    }
    return SIZE{ MulDiv(x, units.cx, 4), MulDiv(y, units.cy, 8) };
}

/// Moves a settings control to the reference text baseline.
void AlignSettingsControl(HWND control, HWND reference, LONG baselineDistance) {
    LONG offset = ControlTextBaseline(reference) + baselineDistance - ControlTextBaseline(control);
    RECT bounds = ControlRect(control, GetParent(control));
    SetWindowPos(control, nullptr, bounds.left, bounds.top + offset, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/// Attaches a tooltip to a control in an information form.
HWND CreateControlTooltip(HWND parent, HWND control, const wchar_t* text) {
    HWND tooltip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, nullptr,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        CW_USEDEFAULT, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!tooltip) {
        return nullptr;
    }
    TOOLINFOW information{ sizeof(information) };
    information.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    information.hwnd = parent;
    information.uId = reinterpret_cast<UINT_PTR>(control);
    information.lpszText = const_cast<wchar_t*>(text);
    if (!SendMessageW(tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&information))) {
        DestroyWindow(tooltip);
        return nullptr;
    }
    return tooltip;
}

/// Places a window at the position chosen by Windows for a new window.
bool PositionInformationWindowByWindowsDefault(HWND window) {
    RECT bounds = {};
    if (!GetWindowRect(window, &bounds)) {
        return false;
    }
    HWND positionWindow = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED, CW_USEDEFAULT, CW_USEDEFAULT,
        bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (positionWindow == nullptr) {
        return false;
    }
    bool positioned = GetWindowRect(positionWindow, &bounds) != FALSE;
    DestroyWindow(positionWindow);
    if (!positioned) {
        return false;
    }
    return SetWindowPos(window, nullptr, bounds.left, bounds.top, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) != FALSE;
}

/// Handles text-control behavior shared by the information forms.
LRESULT CALLBACK InformationTextSubclassProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR) {
    if (message == WM_CONTEXTMENU) {
        ShowBrowserEditMenu(window, lParam);
        return 0;
    }
    if (message == WM_GETDLGCODE) {
        LRESULT result = DefSubclassProc(window, message, wParam, lParam);
        if (wParam == VK_RETURN || wParam == VK_ESCAPE || wParam == VK_TAB) {
            result &= ~DLGC_WANTALLKEYS;
        }
        return result;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, InformationTextSubclassProc, subclassId);
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

/// Refreshes the information windows associated with an owner.
void RefreshInformationWindows(HWND owner) {
    BrowserFrame* form = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    if (form) {
        form->RefreshInformation();
    }
}

/// Keeps the independent information windows in the same topmost group as their main window.
void UpdateInformationWindowsTopmost(HWND owner) {
    BrowserFrame* form = reinterpret_cast<BrowserFrame*>(GetWindowLongPtrW(owner, GWLP_USERDATA));
    if (!form) {
        return;
    }
    HWND position = HWND_NOTOPMOST;
    if (GetWindowLongPtrW(owner, GWL_EXSTYLE) & WS_EX_TOPMOST) {
        position = HWND_TOPMOST;
    }
    const HWND windows[]{
        form->help.GetWindow(),
        form->about.GetWindow(),
        form->findSession->find.GetWindow()
    };
    for (HWND window : windows) {
        if (window != nullptr) {
            SetWindowPos(window, position, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
}

/// Loads an information window's normal bounds and display state.
static void LoadInformationWindowPosition(const wchar_t* name, PersistWindowStateData& state) {
    PersistWindowStateData placement;
    DWORD size = sizeof(placement);
    LSTATUS result = GetSettingsStorage().Read(name, REG_BINARY, &placement, &size);
    if (result == ERROR_SUCCESS && size == sizeof(placement)) {
        placement.minimized = false;
        state = placement;
    } else if (result != ERROR_FILE_NOT_FOUND && result != ERROR_PATH_NOT_FOUND) {
        OutputDebugStringW(PRODUCT_NAME L": loading information window placement failed.\n");
    }
}

/// Loads the saved placement for information windows.
void LoadInformationWindowPositions(AppSettings& settings) {
    LoadInformationWindowPosition(L"HelpForm", settings.helpWindowState);
    LoadInformationWindowPosition(L"AboutForm", settings.aboutWindowState);
}

/// Loads the application icon library and initializes its shared cache.
HRESULT InitializeApplicationIcons(HINSTANCE instance) {
    if (!programIcons.GetPath().empty()) {
        return S_OK;
    }
    PWSTR local = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local);
    if (FAILED(result)) {
        return result;
    }
    std::wstring cacheRoot = std::wstring(local) + L"\\" PRODUCT_PATH;
    CoTaskMemFree(local);
    return programIcons.Initialize(instance, cacheRoot);
}

/// Returns the path of the extracted application icon library.
HRESULT GetApplicationIconLibraryPath(HINSTANCE instance, std::wstring& path) {
    HRESULT result = InitializeApplicationIcons(instance);
    if (SUCCEEDED(result)) {
        path = programIcons.GetPath();
    }
    return result;
}

/// Returns an icon owned by the application icon library.
HICON LoadApplicationIcon(HINSTANCE instance, int iconIndex, int width, int height) {
    if (FAILED(InitializeApplicationIcons(instance))) {
        OutputDebugStringW(PRODUCT_NAME L": initializing the application icon library failed.\n");
        return nullptr;
    }
    return programIcons.LoadIconAtIndex(iconIndex, width, height);
}

/// Loads an application icon for an information form at native dimensions.
HICON LoadInformationFormIcon(HINSTANCE instance, int size) {
    return LoadApplicationIcon(instance, APPLICATION_ICON_INDEX, size, size);
}

/// Applies the relevant application icons to the information form.
void ApplyInformationFormIcons(HWND window, HINSTANCE instance, int iconIndex) {
    if (FAILED(InitializeApplicationIcons(instance))) {
        OutputDebugStringW(PRODUCT_NAME L": initializing the application icon library failed.\n");
        return;
    }
    programIcons.Apply(window, iconIndex == 1 ? FIND_ICON_INDEX : iconIndex);
}

/// Returns the text shown by the browser's Help form.
std::wstring InformationHelpText(AppLanguage language, bool applicationMode) {
    return GetLocalizedText(language, applicationMode ? TXT_APPLICATION_HELP : TXT_SCREEN_SAVER_HELP);
}

/// Stores the placement data of the information forms.
void SaveInformationWindowPositions(const AppSettings& settings) {
    SettingsStorage& storage = GetSettingsStorage();
    const PersistWindowStateData& help = settings.helpWindowState;
    const PersistWindowStateData& about = settings.aboutWindowState;
    LSTATUS result = storage.Write(L"HelpForm", REG_BINARY, &help, sizeof(help));
    if (result == ERROR_SUCCESS) {
        result = storage.Write(L"AboutForm", REG_BINARY, &about, sizeof(about));
    }
    if (result != ERROR_SUCCESS || !storage.Commit()) {
        wchar_t message[128] = {};
        swprintf_s(message, PRODUCT_NAME L": saving information window placement failed: %ld / %lu\n",
            result, storage.Error());
        OutputDebugStringW(message);
    }
}

/// Runs a native modal dialog for callers that request one.
INT_PTR ShowModalInformationForm(HINSTANCE instance, const DLGTEMPLATE* definition, HWND owner,
        DLGPROC procedure, LPARAM parameter) {
    return DialogBoxIndirectParamW(instance, definition, owner, procedure, parameter);
}

/// Returns the DPI currently associated with the native window.
UINT WindowDpi(HWND window) {
    return GetSystemDialogDpi(window);
}

/// Creates the font used to draw browser controls.
HFONT CreateUiFont(HWND window) {
    return CreateSystemDialogFont(window);
}

/// Converts native dialog units to pixels using the given font.
SIZE DialogUnits(HFONT font, int x, int y) {
    HDC dc = GetDC(nullptr);
    SIZE extent = SIZE{};
    TEXTMETRICW metrics = TEXTMETRICW{};
    if (!dc) {
        return SIZE{ x, y };
    }
    HGDIOBJ old = SelectObject(dc, font);
    GetTextExtentPoint32W(dc, L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, &extent);
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, old);
    ReleaseDC(nullptr, dc);
    int baseX = (extent.cx / 26 + 1) / 2;
    return SIZE{ MulDiv(x, baseX, 4), MulDiv(y, metrics.tmHeight, 8) };
}

/// Measures a native button while preserving its minimum dimensions.
SIZE PreferredButtonSize(HWND button, const SIZE& minimum) {
    SIZE size = SIZE{};
    if (!SendMessageW(button, buttonGetIdealSize, 0, reinterpret_cast<LPARAM>(&size))) {
        wchar_t* text = CopyControlText(button);
        HDC dc = GetDC(button);
        if (text && dc) {
            HFONT font = reinterpret_cast<HFONT>(SendMessageW(button, WM_GETFONT, 0, 0));
            HGDIOBJ previous = font ? SelectObject(dc, font) : nullptr;
            RECT bounds = RECT{};
            DrawTextW(dc, text, -1, &bounds, DT_CALCRECT | DT_SINGLELINE);
            SIZE padding = DialogUnits(font, 12, 0);
            size.cx = bounds.right + padding.cx + 2 * GetSystemMetrics(SM_CXEDGE);
            size.cy = bounds.bottom + 2 * GetSystemMetrics(SM_CYEDGE);
            if (previous) {
                SelectObject(dc, previous);
            }
        }
        if (dc) {
            ReleaseDC(button, dc);
        }
        if (text) {
            HeapFree(GetProcessHeap(), 0, text);
        }
    }
    if (size.cx < minimum.cx) {
        size.cx = minimum.cx;
    }
    if (size.cy < minimum.cy) {
        size.cy = minimum.cy;
    }
    return size;
}

/// Positions and sizes the native control in its parent.
void PlaceControl(HWND window, int x, int y, int width, int height) {
    SetWindowPos(window, nullptr, x, y, width > 0 ? width : 1, height > 0 ? height : 1,
        SWP_NOZORDER | SWP_NOACTIVATE);
}

/// Resizes the combo box items using the current font metrics.
void UpdateComboBoxMetrics(HWND combo) {
    LRESULT selectionHeight = SendMessageW(combo, CB_GETITEMHEIGHT, static_cast<WPARAM>(-1), 0);
    TEXTMETRICW metrics = TEXTMETRICW{};
    if (selectionHeight == CB_ERR || !ReadControlMetrics(combo, &metrics)) {
        return;
    }
    LONG height = metrics.tmHeight + 2 * GetSystemMetrics(SM_CYBORDER);
    if (selectionHeight != height) {
        SendMessageW(combo, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), height);
    }
    if (SendMessageW(combo, CB_GETITEMHEIGHT, 0, 0) != metrics.tmHeight) {
        SendMessageW(combo, CB_SETITEMHEIGHT, 0, metrics.tmHeight);
    }
}

/// Fits the native dropdown list within the monitor work area.
static LRESULT CALLBACK ComboBoxDropDownSubclassProc(HWND window, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR referenceData) {
    if (msg == WM_WINDOWPOSCHANGING) {
        WINDOWPOS* position = reinterpret_cast<WINDOWPOS*>(lParam);
        HWND combo = reinterpret_cast<HWND>(referenceData);
        HMONITOR monitor = MonitorFromWindow(combo, MONITOR_DEFAULTTONEAREST);
        MONITORINFO information = {};
        information.cbSize = sizeof(information);
        RECT current = {};
        RECT comboRect = {};
        if (position != nullptr
                && GetMonitorInfoW(monitor, &information)
                && GetWindowRect(window, &current)
                && GetWindowRect(combo, &comboRect)) {
            LONG workWidth = information.rcWork.right - information.rcWork.left;
            if (workWidth > 0) {
                LONG currentWidth;
                if (position->flags & SWP_NOSIZE) {
                    currentWidth = current.right - current.left;
                } else {
                    currentWidth = position->cx;
                }
                LONG minimumWidth = std::max(1L, comboRect.right - comboRect.left);
                LONG width = std::max(minimumWidth, std::min(currentWidth, workWidth));
                LONG left = position->flags & SWP_NOMOVE ? current.left : position->x;
                LONG maximumLeft = information.rcWork.right - width;
                LONG minimumLeft = std::min(information.rcWork.left, maximumLeft);
                LONG fittedLeft = std::clamp(left, minimumLeft, maximumLeft);
                if (width != currentWidth) {
                    position->cx = width;
                    if (position->flags & SWP_NOSIZE) {
                        position->cy = current.bottom - current.top;
                    }
                    position->flags &= ~SWP_NOSIZE;
                }
                if (fittedLeft != left) {
                    position->x = fittedLeft;
                    if (position->flags & SWP_NOMOVE) {
                        position->y = current.top;
                    }
                    position->flags &= ~SWP_NOMOVE;
                }
            }
        }
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(window, ComboBoxDropDownSubclassProc, subclassId);
    }
    return DefSubclassProc(window, msg, wParam, lParam);
}

/// Measures the list contents and sets the native dropdown width.
void UpdateComboBoxDropDownSize(HWND combo) {
    if (combo == nullptr) {
        return;
    }
    SendMessageW(combo, CB_SETMINVISIBLE, COMBO_BOX_MAX_VISIBLE_ITEMS, 0);
    COMBOBOXINFO information = {};
    information.cbSize = sizeof(information);
    HWND list = combo;
    if (GetComboBoxInfo(combo, &information) && information.hwndList != nullptr) {
        list = information.hwndList;
        SetWindowSubclass(information.hwndList, ComboBoxDropDownSubclassProc, COMBO_BOX_DROPDOWN_SUBCLASS_ID,
            reinterpret_cast<DWORD_PTR>(combo));
    }
    HDC dc = GetDC(list);
    if (dc == nullptr) {
        return;
    }
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(list, WM_GETFONT, 0, 0));
    if (font == nullptr) {
        font = reinterpret_cast<HFONT>(SendMessageW(combo, WM_GETFONT, 0, 0));
    }
    if (font == nullptr) {
        ReleaseDC(list, dc);
        return;
    }
    HGDIOBJ previousFont = SelectObject(dc, font);
    LONG maximumWidth = 0;
    int count = static_cast<int>(SendMessageW(combo, CB_GETCOUNT, 0, 0));
    for (int index = 0; index < count; index++) {
        int length = static_cast<int>(SendMessageW(combo, CB_GETLBTEXTLEN, index, 0));
        if (length <= 0) {
            continue;
        }
        std::wstring text(length + 1, L'\0');
        if (SendMessageW(combo, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(text.data())) == CB_ERR) {
            continue;
        }
        SIZE size = {};
        if (GetTextExtentPoint32W(dc, text.c_str(), length, &size)) {
            ABC spacing = {};
            wchar_t lastCharacter = text[length - 1];
            if (GetCharABCWidthsW(dc, lastCharacter, lastCharacter, &spacing)) {
                size.cx += std::max(0, -spacing.abcC);
            }
            maximumWidth = std::max(maximumWidth, size.cx);
        }
    }
    SelectObject(dc, previousFont);
    ReleaseDC(list, dc);
    UINT dpi = GetSystemDialogDpi(combo);
    LONG width = maximumWidth + 2 * GetUiSystemMetric(SM_CXEDGE, dpi);
    DWORD listStyle = WS_BORDER;
    DWORD listExtendedStyle = 0;
    if (information.hwndList != nullptr) {
        listStyle = static_cast<DWORD>(GetWindowLongPtrW(information.hwndList, GWL_STYLE));
        listExtendedStyle = static_cast<DWORD>(GetWindowLongPtrW(information.hwndList, GWL_EXSTYLE));
    }
    RECT listRect = { 0, 0, width, 1 };
    if (AdjustWindowRectEx(&listRect, listStyle, FALSE, listExtendedStyle)) {
        width = listRect.right - listRect.left;
    } else {
        width += 2 * GetUiSystemMetric(SM_CXBORDER, dpi);
    }
    if (count > COMBO_BOX_MAX_VISIBLE_ITEMS) {
        width += GetUiSystemMetric(SM_CXVSCROLL, dpi);
    }
    RECT rect = {};
    if (GetWindowRect(combo, &rect)) {
        width = std::max(width, rect.right - rect.left);
    }
    SendMessageW(combo, CB_SETDROPPEDWIDTH, width, 0);
}

/// Aligns the rendered text with the baseline of the reference control.
void AlignControlBaseline(HWND control, HWND reference) {
    LONG distance = ControlTextBaseline(reference) - ControlTextBaseline(control);
    if (distance) {
        RECT bounds = ControlRect(control, GetParent(control));
        SetWindowPos(control, nullptr, bounds.left, bounds.top + distance, 0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    }
}

/// Keeps the text origin one pixel from the left edge of the edit's client area.
void UpdateEditLeftMargin(HWND edit) {
    DWORD margins = static_cast<DWORD>(SendMessageW(edit, EM_GETMARGINS, 0, 0));
    RECT text = {};
    SendMessageW(edit, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&text));
    LONG nativePadding = text.left - LOWORD(margins);
    LONG leftMargin = std::max(0L, 1 - nativePadding);
    if (LOWORD(margins) != leftMargin) {
        SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN, MAKELPARAM(leftMargin, 0));
    }
}

/// Keeps the edit aligned when Windows resizes it while opening the combo box list.
static LRESULT CALLBACK ComboBoxEditSubclassProc(HWND window, UINT msg, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclassId, DWORD_PTR referenceData) {
    if (msg == WM_WINDOWPOSCHANGING) {
        WINDOWPOS* position = reinterpret_cast<WINDOWPOS*>(lParam);
        if (!(position->flags & SWP_NOMOVE)) {
            int left = static_cast<int>(referenceData);
            if (!(position->flags & SWP_NOSIZE)) {
                position->cx = std::max(1, position->cx + position->x - left);
            }
            position->x = left;
        }
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(window, ComboBoxEditSubclassProc, subclassId);
    }
    return DefSubclassProc(window, msg, wParam, lParam);
}

/// Applies the text inset and fits standalone edits to the current native height.
void UpdateEditMetrics(HWND edit, HWND enclosingCombo) {
    if (enclosingCombo) {
        RECT bounds = ControlRect(edit, enclosingCombo);
        int metric = GetWindowTheme(enclosingCombo) ? SM_CXBORDER : SM_CXEDGE;
        int left = GetUiSystemMetric(metric, GetSystemDialogDpi(enclosingCombo)) + 1;
        if (!SetWindowSubclass(edit, ComboBoxEditSubclassProc, COMBO_BOX_EDIT_SUBCLASS_ID, left)) {
            UpdateEditLeftMargin(edit);
            return;
        }
        if (bounds.left != left) {
            PlaceControl(edit, left, bounds.top, bounds.right - left, bounds.bottom - bounds.top);
        }
        DWORD margins = static_cast<DWORD>(SendMessageW(edit, EM_GETMARGINS, 0, 0));
        if (LOWORD(margins)) {
            SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN, 0);
        }
        return;
    }
    UpdateEditLeftMargin(edit);
    RECT bounds = {};
    TEXTMETRICW metrics = {};
    if (!GetWindowRect(edit, &bounds) || !ReadControlMetrics(edit, &metrics)) {
        return;
    }
    LONG contentTop = GetSystemMetrics(SM_CYEDGE) + GetSystemMetrics(SM_CYBORDER);
    LONG contentBottom = contentTop;
    if (GetWindowTheme(edit)) {
        HTHEME theme = OpenThemeData(nullptr, L"Combobox");
        if (theme) {
            RECT frame = RECT{ 0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top };
            RECT content = RECT{};
            HRESULT result = GetThemeBackgroundContentRect(theme, nullptr, CP_READONLY, CBRO_NORMAL,
                &frame, &content);
            if (SUCCEEDED(result)) {
                contentTop = content.top;
                contentBottom = frame.bottom - content.bottom;
            }
            CloseThemeData(theme);
        }
    }
    LONG height = metrics.tmHeight + contentTop + contentBottom + 2 * GetSystemMetrics(SM_CYBORDER);
    if (height != bounds.bottom - bounds.top) {
        SetWindowPos(edit, nullptr, 0, 0, bounds.right - bounds.left, height,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

/// Applies the application icon to the native window.
void ApplyBrowserWindowIcons(HWND window) {
    if (window) {
        ApplyInformationFormIcons(window, GetModuleHandleW(nullptr));
    }
}

/// Sends startup addresses to the existing WebScape instance.
static bool ForwardToExisting(HWND target, const std::vector<std::wstring>& targets) {
    std::vector<wchar_t> data;
    for (const std::wstring& address : targets) {
        data.insert(data.end(), address.begin(), address.end());
        data.push_back(L'\0');
    }
    data.push_back(L'\0');
    DWORD process = 0;
    GetWindowThreadProcessId(target, &process);
    AllowSetForegroundWindow(process);
    COPYDATASTRUCT request = {
        BrowserOpenRequestIdentifier,
        static_cast<DWORD>(data.size() * sizeof(wchar_t)),
        data.data()
    };
    DWORD_PTR accepted = 0;
    LRESULT sent = SendMessageTimeoutW(target, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&request),
        SMTO_ABORTIFHUNG | SMTO_BLOCK, 10000, &accepted);
    return sent && accepted;
}

/// Runs WebScape's native message loop and manages startup and shutdown.
static int RunBrowser(HINSTANCE instance, int showCommand, const std::vector<std::wstring>& targets,
    HANDLE* startup) {
    HRESULT initialization = RoInitialize(RO_INIT_SINGLETHREADED);
    if (FAILED(initialization)) {
        ComponentMessageBoxW(nullptr, L"Nelze inicializovat COM.", PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }
    SetApplicationLanguage(GetBrowserSettings().language);
    const DWORD controlClasses = ICC_BAR_CLASSES
        | ICC_STANDARD_CLASSES
        | ICC_TAB_CLASSES
        | ICC_UPDOWN_CLASS
        | ICC_TREEVIEW_CLASSES
        | ICC_LISTVIEW_CLASSES
        | ICC_USEREX_CLASSES;
    INITCOMMONCONTROLSEX controls = { sizeof(controls), controlClasses };
    InitCommonControlsEx(&controls);
    int exitCode = 1;
    if (BrowserFrame::Register(instance)) {
        std::wstring target = targets.empty() ? InitialPage : targets.front();
        if (BrowserFrame::CreateInitial(instance, target, showCommand)) {
            HWND window = FindWindowW(BrowserFrameClassName, nullptr);
            for (size_t index = 1; index < targets.size(); ++index) {
                if (!BrowserFrame::OpenTab(window, targets[index], true)) {
                    ComponentMessageBoxW(window, T(TXT_THE_FILE_OR_ADDRESS_COULD_NOT_BE_OPENED),
                        PRODUCT_NAME, MB_OK | MB_ICONERROR);
                }
            }
            ReleaseMutex(*startup);
            CloseHandle(*startup);
            *startup = nullptr;
            MSG message = {};
            int status = 0;
            while (true) {
                if (!PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE)) {
                    BrowserFrame::UpdateIdleStatus();
                }
                status = GetMessageW(&message, nullptr, 0, 0);
                if (status <= 0) {
                    break;
                }
                if (BrowserFrame::Translate(message)) {
                    continue;
                }
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            if (status == -1) {
                exitCode = 1;
            } else {
                exitCode = static_cast<int>(message.wParam);
            }
        }
    } else {
        ComponentMessageBoxW(nullptr, T(TXT_THE_MAIN_WINDOW_COULD_NOT_BE_REGISTERED), PRODUCT_NAME,
            MB_OK | MB_ICONERROR);
    }
    GetDownloadsForm().Shutdown();
    ImageDrag::RemoveTemporaryFiles();
    GopherClient::CloseFtpSessions();
    CloseSessionCookies();
    CloseContentPolicy();
    RoUninitialize();
    return exitCode;
}

/// Enforces single-instance startup and starts the app on its GUI thread.
int APIENTRY wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE previousInstance, _In_ LPWSTR commandLine,
        _In_ int showCommand) {
    UNREFERENCED_PARAMETER(previousInstance);
    UNREFERENCED_PARAMETER(commandLine);
    SetApplicationLanguage(DetectSystemLanguage());
    int count = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (arguments && count == 3 && _wcsicmp(arguments[1], REGISTER_BROWSER_ARGUMENT) == 0) {
        HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        DWORD result = HRESULT_CODE(initialized);
        if (SUCCEEDED(initialized)) {
            std::wstring iconLibrary;
            HRESULT iconResult = GetApplicationIconLibraryPath(instance, iconLibrary);
            if (SUCCEEDED(iconResult)) {
                result = RegisterDefaultBrowser(arguments[2], iconLibrary);
            } else {
                result = HRESULT_CODE(iconResult);
            }
            CoUninitialize();
        }
        LocalFree(arguments);
        return static_cast<int>(result);
    }
    std::vector<std::wstring> targets;
    for (int index = 1; arguments && index < count; ++index) {
        std::wstring target = BuildExternalTarget(arguments[index]);
        if (!target.empty()) {
            targets.push_back(target);
        }
    }
    LocalFree(arguments);
    HANDLE startup = CreateMutexW(nullptr, FALSE, L"Local\\" PRODUCT_ID L".Instance");
    DWORD waited = startup ? WaitForSingleObject(startup, INFINITE) : WAIT_FAILED;
    if (waited != WAIT_OBJECT_0 && waited != WAIT_ABANDONED) {
        if (startup) {
            CloseHandle(startup);
        }
        ComponentMessageBoxW(nullptr, T(TXT_THE_EXISTING_APPLICATION_INSTANCE_COULD_NOT_BE_CHECKED),
            PRODUCT_NAME, MB_OK | MB_ICONERROR);
        return 1;
    }
    int result = 0;
    HWND existing = FindWindowW(BrowserFrameClassName, nullptr);
    if (existing) {
        if (!ForwardToExisting(existing, targets)) {
            ComponentMessageBoxW(nullptr, T(TXT_THE_REQUEST_COULD_NOT_BE_FORWARDED_TO_THE), PRODUCT_NAME,
                MB_OK | MB_ICONERROR);
            result = 1;
        }
    } else {
        result = RunBrowser(instance, showCommand, targets, &startup);
    }
    if (startup) {
        ReleaseMutex(startup);
        CloseHandle(startup);
    }
    return result;
}
