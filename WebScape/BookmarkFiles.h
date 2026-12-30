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

#include "BookmarkManager.h"
#include <shobjidl.h>
#include <wrl.h>

/// Adapts the Save As dialog to the formats available for one bookmark or a tree of bookmarks.
class BookmarkExportEvents final
        : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        IFileDialogEvents> {

public:
    explicit BookmarkExportEvents(bool single);
    /// Returns the selected export format or E_INVALIDARG for an invalid file type index.
    HRESULT GetFormat(IFileDialog* dialog, UINT& format) const;
    HRESULT STDMETHODCALLTYPE OnFileOk(IFileDialog* dialog) override;
    HRESULT STDMETHODCALLTYPE OnFolderChanging(IFileDialog* dialog, IShellItem* folder) override;
    HRESULT STDMETHODCALLTYPE OnFolderChange(IFileDialog* dialog) override;
    HRESULT STDMETHODCALLTYPE OnSelectionChange(IFileDialog* dialog) override;
    HRESULT STDMETHODCALLTYPE OnShareViolation(IFileDialog* dialog, IShellItem* item,
        FDE_SHAREVIOLATION_RESPONSE* response) override;
    HRESULT STDMETHODCALLTYPE OnTypeChange(IFileDialog* dialog) override;
    HRESULT STDMETHODCALLTYPE OnOverwrite(IFileDialog* dialog, IShellItem* item,
        FDE_OVERWRITE_RESPONSE* response) override;

private:
    bool single;
};

/// Holds the user's file dialog choices for one bookmark import or export.
class BookmarkFiles {

public:
    /// Prompts for the source or destination and returns the dialog result, including cancellation.
    HRESULT Choose(HWND owner, UINT command, bool hasSelection, const Bookmark* item);

    /// Imports into the chosen folder or the root and reports new links and folder capacity failures.
    bool Import(BookmarkManager& bookmarks, unsigned int folder, size_t& added, bool& folderFull) const;

    /// Writes the selected items or the entire tree and supplies the text for the status bar or error dialog.
    HRESULT Export(const BookmarkManager& bookmarks, std::span<const unsigned int> selection,
        std::wstring& detail) const;

    /// Returns a summary of the paths accepted by Choose.
    std::wstring Location() const;

private:
    enum class Target {
        Files,
        Folder,
        Shortcut,
        Xml,
        Zip
    };

    Target target = Target::Files;
    UINT format = 0;
    bool selected = false;
    bool flat = false;
    std::wstring address;
    std::vector<std::wstring> paths;
};
