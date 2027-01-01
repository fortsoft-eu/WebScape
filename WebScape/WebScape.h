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

#include "PersistWindowState.h"
#include "Localization.h"
#include "ProgramIcons.h"
#include "StatusIndicators.h"
#include <string>
#include <string_view>
#include <vector>

#define PRODUCT_ID COMPANY_NAME L"." PRODUCT_NAME
#define PRODUCT_PATH COMPANY_NAME L"\\" PRODUCT_NAME

inline constexpr wchar_t WEBSITE_URL[] = L"https://fortsoft.eu/webscape/";
inline constexpr UINT_PTR INFORMATION_TEXT_SUBCLASS_ID = 0xCC01;
inline constexpr UINT helpVisibilityChangedMessage = WM_APP + 8;
inline constexpr int APPLICATION_ICON_INDEX = 0;
inline constexpr int GopherPageIconIndex = 2;
inline constexpr int WhiteGlobeIconIndex = 4;
inline constexpr int DarkGrayGlobeIconIndex = 7;
inline constexpr int FtpPageIconIndex = 9;
inline constexpr int ImageBookmarkIconIndex = 14;
inline constexpr int FIND_ICON_INDEX = 15;
inline constexpr int PreferencesIconIndex = 16;
inline constexpr int HtmlDocumentIconIndex = 18;
inline constexpr int HttpsBookmarkIconIndex = 19;
inline constexpr int HttpBookmarkIconIndex = 20;
inline constexpr int GopherBookmarkIconIndex = 25;
inline constexpr int BookmarkRefreshErrorIconIndex = 27;
inline constexpr int FeedPageIconIndex = 28;
inline constexpr int FeedBookmarkIconIndex = 29;
inline constexpr int DocumentIconIndex = 30;
inline constexpr int TextDocumentIconIndex = 32;
inline constexpr int PdfIconIndex = 35;
inline constexpr int ManageBookmarksIconIndex = 36;
inline constexpr int AddBookmarkIconIndex = 37;
inline constexpr int FullFolderIconIndex = 40;
inline constexpr int OpenFolderIconIndex = 41;
inline constexpr int TransparentFolderIconIndex = 42;
inline constexpr int WhiteFolderIconIndex = 44;
inline constexpr int EmptyFolderIconIndex = 48;
inline constexpr int OpenEmptyFolderIconIndex = 49;
inline constexpr int PodcastFolderIconIndex = 52;
inline constexpr int OpenPodcastFolderIconIndex = 53;
inline constexpr int BlueFolderIconIndex = 54;
inline constexpr int OpenBlueFolderIconIndex = 55;
inline constexpr int FeedFolderIconIndex = 56;
inline constexpr int OpenFeedFolderIconIndex = 57;
inline constexpr int GopherFolderIconIndex = 58;
inline constexpr int OpenGopherFolderIconIndex = 59;

enum class PageContent {
    Unknown,
    Page,
    Feed,
    Podcast,
    Image,
    Pdf
};

struct AppSettings {
    PersistWindowStateData aboutWindowState;
    PersistWindowStateData helpWindowState;
};

constexpr bool IsFeedContent(PageContent content) {
    return content == PageContent::Feed || content == PageContent::Podcast;
}

PageContent PageContentFromMime(std::wstring_view mime);
bool CanShowTabDialog(HWND page);
int WINAPI ComponentMessageBoxW(HWND owner, LPCWSTR text, LPCWSTR title, UINT type);
#ifndef MessageBoxW
#define MessageBoxW ComponentMessageBoxW
#endif

std::wstring GetControlText(HWND control);
std::wstring Mnemonic(AppLanguage language, TextId id);
bool CopyTextToClipboard(HWND owner, const wchar_t* text);
bool CopyTextToClipboard(HWND owner, const std::wstring& text);
bool IsUnicodeWhitespace(wchar_t character);
bool UsesDarkAppTheme();
bool ShouldInhibitScreenSaver();
SIZE InformationDialogUnits(HFONT font, int x, int y);
int InformationLabelHeight(HWND control, int width);
void PlaceInformationControl(HWND window, int id, int x, int y, int width, int height);
void AlignSettingsControl(HWND control, HWND reference, LONG baselineDistance = 0);
HWND CreateControlTooltip(HWND parent, HWND control, const wchar_t* text);
bool PositionInformationWindowByWindowsDefault(HWND window);
void RefreshInformationWindows(HWND owner);
void UpdateInformationWindowsTopmost(HWND owner);
void LoadInformationWindowPositions(AppSettings& settings);
int CALLBACK InformationWordBreakProc(wchar_t* text, int position, int length, int code);
void ResetInformationWordBreak();
LRESULT CALLBACK InformationTextSubclassProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR referenceData);
INT_PTR DrawWrappedTextItem(const DRAWITEMSTRUCT* item);
RECT ControlRect(HWND window, HWND parent);
bool ReadControlMetrics(HWND control, TEXTMETRICW* metrics);
bool ComboBoxTextRect(HWND combo, RECT* rectangle);
LONG ControlTextBaseline(HWND control);

inline constexpr UINT findVisibilityChangedMessage = WM_APP + 6;
inline constexpr UINT findMatchMessage = WM_APP + 7;

wchar_t* CopyControlText(HWND control);
UINT WindowDpi(HWND window);
HFONT CreateUiFont(HWND window);
SIZE DialogUnits(HFONT font, int x, int y);
SIZE PreferredButtonSize(HWND button, const SIZE& minimum);
void PlaceControl(HWND window, int x, int y, int width, int height);
void UpdateComboBoxMetrics(HWND combo);
void UpdateComboBoxDropDownSize(HWND combo);
void AlignControlBaseline(HWND control, HWND reference);
void UpdateEditLeftMargin(HWND edit);
void UpdateEditMetrics(HWND edit, HWND enclosingCombo = nullptr);

/// Connects window placement and search history to the shared Find form.
bool AttachFindForm(HWND dialog, bool& hasQuery, std::vector<std::wstring>& history);
bool AttachWindowPlacement(PersistWindowState& placement, HWND window, const char* identity);

HRESULT InitializeApplicationIcons(HINSTANCE instance);
HRESULT GetApplicationIconLibraryPath(HINSTANCE instance, std::wstring& path);
void ApplyBrowserWindowIcons(HWND window);
std::wstring ShowSize(INT64 length, LCID provider = LOCALE_USER_DEFAULT, bool useDecimalPrefix = false);

HICON LoadApplicationIcon(HINSTANCE instance, int iconIndex, int width, int height);
HICON LoadInformationFormIcon(HINSTANCE instance, int size);
void ApplyInformationFormIcons(HWND window, HINSTANCE instance, int iconIndex = 0);
std::wstring InformationHelpText(AppLanguage language, bool applicationMode);
void SaveInformationWindowPositions(const AppSettings& settings);
INT_PTR ShowModalInformationForm(HINSTANCE instance, const DLGTEMPLATE* definition, HWND owner,
    DLGPROC procedure, LPARAM parameter);

/// Loads the Help template with the application's effective initial dialog font.
DLGTEMPLATE* LoadHelpFormTemplate(HINSTANCE instance, HWND owner);

/// Applies application-specific Help icons and native themes.
void ApplyHelpFormStyle(HWND window);

/// Updates the Help captions and text from the owning application's current preferences.
void RefreshHelpForm(HWND window, HWND owner);

/// Attaches the application's Help text behavior and persisted placement.
bool InitializeHelpForm(HWND window, HWND owner, PersistWindowState& placement);

/// Handles application-specific Help messages without changing the shared form's lifetime.
INT_PTR HandleHelpFormMessage(HWND window, HWND owner, PersistWindowState& placement, UINT message,
    WPARAM wParam, LPARAM lParam);

/// Synchronizes application commands after Help is shown or closed.
void HelpFormVisibilityChanged(HWND window, HWND owner);

int GetUiSystemMetric(int metric, UINT dpi);
bool GetUiNonClientMetrics(UINT dpi, NONCLIENTMETRICSW& metrics);
