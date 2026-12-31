# WebScape
[Čeština](docs/README.cs-CZ.md) · **English (US)** · [English (UK)](docs/README.en-GB.md) ·
[English (Australia)](docs/README.en-AU.md) · [Deutsch](docs/README.de-DE.md) ·
[Français](docs/README.fr-FR.md) · [Español](docs/README.es-ES.md) · [Italiano](docs/README.it-IT.md) ·
[Português](docs/README.pt-PT.md) · [Polski](docs/README.pl-PL.md) · [Slovenčina](docs/README.sk-SK.md) ·
[Dansk](docs/README.da-DK.md) · [Suomi](docs/README.fi-FI.md) · [Íslenska](docs/README.is-IS.md) ·
[Norsk (bokmål)](docs/README.nb-NO.md) · [Svenska](docs/README.sv-SE.md) · [Türkçe](docs/README.tr-TR.md) ·
[Eesti](docs/README.et-EE.md) · [Gaeilge](docs/README.ga-IE.md) · [Lietuvių](docs/README.lt-LT.md) ·
[Latviešu](docs/README.lv-LV.md) · [Magyar](docs/README.hu-HU.md) · [Malti](docs/README.mt-MT.md) ·
[Nederlands](docs/README.nl-NL.md) · [Română](docs/README.ro-RO.md) · [Ελληνικά](docs/README.el-GR.md) ·
[Bosanski](docs/README.bs-Latn-BA.md) · [Hrvatski](docs/README.hr-HR.md) ·
[Slovenščina](docs/README.sl-SI.md) · [Crnogorski](docs/README.cnr-Latn-ME.md) ·
[Беларуская](docs/README.be-BY.md) · [Български](docs/README.bg-BG.md) · [Македонски](docs/README.mk-MK.md) ·
[Српски](docs/README.sr-Cyrl-RS.md) · [Українська](docs/README.uk-UA.md) · [Русский](docs/README.ru-RU.md)

WebScape is a tabbed browser for Windows with content filtering and a text-only mode. You can read RSS and
Atom feeds, browse remote directories, and download files.

## SUPPORTED PROTOCOLS
HTTP, HTTPS, Gopher, Gopher over TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BOOKMARKS
**Bookmarks → Manage Bookmarks** (Ctrl+Shift+B)

- File → Open (Enter) · New Bookmark (Ctrl+N) · New Folder (Ctrl+Shift+N)
- File → Import (Ctrl+I) — XML · ZIP · JSON (Firefox) · Shortcuts
- File → Export (Ctrl+E) — XML · ZIP · Shortcuts
- File → Import Folder (Ctrl+Shift+I) · Export to Folder (Ctrl+Shift+E)
- Edit → Rename (F2) · Move · Delete (Del) · Remove Duplicates
- View → Reload (F5) · Update (Ctrl+F5) · Stop Update (Esc)

Shortcuts — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 reloads the tree from `bookmarks.xml`. Ctrl+F5 updates the titles and addresses of selected bookmarks from
the web. Esc cancels an edit or a drag in progress. Otherwise, it stops the update.

Double-click anywhere on a bookmark row to open it. Visit Count and Last Visit come from the profile's
browsing history. WebScape saves both in `bookmarks.xml`, so clearing history keeps them. Last Visit stays
blank when the visit time is unknown. Folders show neither visit field.

Date Added and Last Updated apply to bookmarks and folders. Renaming a bookmark, changing its address, or
successfully refreshing it updates both the bookmark and its containing folder. A refresh counts even when
the title and address stay the same. Visiting the page leaves Last Updated unchanged. A folder's timestamp
also changes when you rename or move it or add or remove a direct child.

Missing creation or update dates in older XML files use the file's last modified time. All dates use local
time and the selected interface language. XML exports preserve dates and counts.

## REQUIREMENTS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## BUILD
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Install the Desktop development with C++ workload. Open the solution in Visual Studio and choose Build →
Rebuild Solution. The build downloads missing dependencies automatically.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## STORED DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferences
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domain groups, site settings and saved tabs
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bookmarks
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Browsing history
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Download history
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Site data
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Encrypted copy of session cookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Network Log

## LICENSE
WebScape is available under the [MIT License](license.txt).

- [uBlock Origin](WebScape/Blocker/source.txt) · [GPL-3.0-or-later](WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](license.txt)

Copyright © Petr Červinka — FortSoft 2026
