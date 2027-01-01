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

## KEYBOARD SHORTCUTS
- Ctrl+L — Open Location
- Ctrl+K / Ctrl+E — Search
- Ctrl+T — New Tab
- Ctrl+W — Close Tab
- Ctrl+Shift+T — Reopen Closed Tab
- Ctrl+N — New Window
- Alt+Left — Back
- Alt+Right — Forward
- Alt+Up — Up One Level
- Ctrl+Alt+Up — Up One Level (New Tab)
- F5 / Ctrl+R — Reload
- Ctrl+F5 / Ctrl+Shift+R — Force Reload
- Esc — Stop
- Alt+Home — Home
- Ctrl+U — Source
- Ctrl+0 — Actual Size
- F11 — Full Screen
- F12 — Developer Tools
- Ctrl+F — Find
- F3 — Find Next
- Shift+F3 — Find Previous
- Ctrl+D — Add Bookmark
- Ctrl+Shift+D — Bookmark All Tabs
- Ctrl+Shift+B — Manage Bookmarks
- Ctrl+Shift+H — Show All History
- Ctrl+Shift+Del — Clear Data
- Ctrl+O — Open File
- Ctrl+S — Save Page As
- Ctrl+P — Print
- Ctrl+I — Page Info
- Ctrl+Shift+S — Capture Visible Area
- Ctrl+J — Downloads
- Ctrl+G — Preferences
- F1 — Help

## ADDRESSES AND WEB SEARCH
Press Ctrl+L, type an address in the field on the left and press Enter. If you omit the scheme, the browser
chooses the protocol by port number. If the port is missing or unrecognized, it uses HTTPS. Clicking elsewhere
keeps your edits. Press Esc to restore the current page address. If the address list is open, the first press
of Esc closes it.

Type example and press Ctrl+Enter for www.example.com, Shift+Enter for www.example.net or Ctrl+Shift+Enter for
www.example.org. If you enter a scheme, these shortcuts keep it.

Press Ctrl+K or Ctrl+E to select the search field on the right. Enter a query and press Enter. To switch
search engines, use Options → Choose Search Engine. Your choice is saved. The two drop-down lists show your
previous addresses and searches.

Searches and bookmarks open in the current container. WebScape uses the active tab if it is blank. Otherwise,
it opens a new tab.

When a page loads successfully, browsing history records its final address after any redirects.

## TABS AND WINDOWS
Press Ctrl+T or double-click empty space on the tab bar to open a tab. Hold Ctrl when clicking a link to open
it in a new tab. Use Ctrl+Tab and Ctrl+Shift+Tab to switch tabs. If the tabs do not fit, scroll the tab bar
with the mouse wheel.

Drag a tab left or right to move it. Middle-click a tab to close it or press Ctrl+W to close the active tab.
You can also enable double-click closing in Preferences.

Right-click a tab to copy the page title or address.

Ctrl+N opens another window. Alt+F4 closes the current window. In Preferences, choose whether to restore open
tabs at startup.

## CONTAINER
**File → New Container → Add New Container…**

Ctrl+T opens a tab in Default. Links stay in the current container. To open a link in another container,
right-click it, choose Open Link in New Container Tab and select a container. You cannot move an existing tab
between containers.

Each container has its own sign-ins, site data, history, and proxy settings. Bookmarks and network
protection rules are shared. Select a container on the proxy or history page in Preferences. Double-click a
container name in the status bar to open its proxy settings. Default has no label in the status bar.

Ctrl+Shift+T reopens the last tab closed in the current container.

## VIEW
**View → Display as Text Only**

This choice applies to the current domain. Set the default mode in Preferences → General. Images appear as
links. Follow a link to see the image. You can fill in and submit ordinary forms. Controls that require
JavaScript do not work in the text view. Text mode is silent.

Ctrl+M mutes the current web tab or restores its sound. MUT in the status bar marks a muted tab. The tab keeps
its mute setting when you reopen it.

Use Ctrl+Plus and Ctrl+Minus to zoom in and out. Ctrl+0 restores the actual size. Press F11 to enter or leave
full screen.

Zoom is saved for the current domain. Subdomains inherit it unless you set a different zoom level for them.

View → Page Style
The browser remembers your choice for sites on the same domain that offer the same set of styles. The choice
to disable styles is temporary.

**SCREENSHOTS**

Use the Tools menu to capture the visible area (Ctrl+Shift+S), the full page, or the entire browser window.
Choose the file format and location when saving the image.

## FINDING TEXT
Press Ctrl+F to search a page, Help, or the bookmark manager. Press F3 for the next match or Shift+F3 for the
previous one. You can match case, search for whole words, or use a regular expression.

## NETWORK PROTECTION
The status bar shows loading progress. Move the pointer over a link to see its destination. If part of a page
is missing, choose Tools → Network Log to check for blocked requests.

By default, you can follow links and open search results on other sites without adding an exception. The
page’s own requests to other domains remain blocked. To restrict links you follow as well, select this option.

**Ctrl+G → General → Also block user-initiated navigation to other domains**

**Tools → Network Exceptions**

Select the domains you need under Blocked Requests and allow them. Under Allowed Domains, press F2 to edit a
selected exception or use the remove button to revoke it. Add `*` lets the current site contact any domain,
even in the background.

The rule `example.org` matches only that host. The rule `*.example.org` also covers subdomains such as
`img.example.org`.

**Ctrl+G → Domain Groups**

Create a named group and add the domains one at a time, for example example.org and example.net.

Domains in a group can load content from one another. Adding `*` lets each listed site load content from any
domain. Include at least one named domain.

Options → Enable JavaScript · Enable Cookies

If no sites load, check File → Work Offline. This setting applies to all tabs. To refresh the filter lists,
choose Tools → Update Filter Lists Now.

**Tools → Network Log**

- F9 — Pause · Alt+F7 — Reload from Start · F7 — Reload Tail
- Ctrl+Shift+L — Word Wrap · Ctrl+M — Copy File Path
- Ctrl+Shift+T — Always on Top · Ctrl+U — Open With
- Ctrl+J — Copy File Name · Ctrl+K — Copy Folder Path
- F8 clears the display. To clear the file, choose Tools → Truncate Log.

## PREFERENCES
Press Ctrl+G to open Preferences. On the General tab, you can choose the interface language, home page, and
search engine, display the active tab title in bold, or set WebScape as your default browser.

On the Extensions and Domain Exceptions tab, choose filters for all sites, change them for individual domains,
or add a personal filter list. A filled box inherits the setting from the parent domain or the default.

After changing the proxy settings, close all WebScape windows and restart the browser.

## HISTORY
- Ctrl+Shift+H — Show All History
- Ctrl+Shift+Del — Clear Data
- Ctrl+Shift+T — Reopen Closed Tab
- History → Recently Closed Tabs → Restore All Tabs

Use Ctrl+Shift+Del to clear the selected types of data in all containers. To clear just one container, select
it on the History tab in Preferences (Ctrl+G).

The status bar at the bottom right shows the total cache size for all containers. Double-click the size to
clear only the active container’s cache.

Under Preferences → History, choose how many visited pages and closed tabs appear in the History menu.

On the History tab, you can clear the address, search, download and browsing histories separately. You can
also clear the cache, cookies and saved form entries. Clearing cookies may sign you out of websites.

You can turn off form suggestions independently of automatic completion for addresses and searches. Passwords
are excluded from suggestions.

## SUPPORTED PROTOCOLS
HTTP, HTTPS, Gopher, Gopher over TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

You can browse folders and download files over FTP, FTPS, SFTP, FSP, and WebDAV. Access is read-only. For
TFTP, enter the full path to the file. To download an entire folder over SCP, end its address with a slash.

**Address examples**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**MAIL AND NEWSGROUPS**

With IMAP or IMAPS, choose a folder first. Opening a message leaves its read status unchanged on the server.
Select a POP3 or POP3S message or an NNTP article directly from the list. Press Alt+Left to return to the
list. Click an attachment link to download the file.

## DOWNLOADS
When you enter a file address directly, it stays in the address bar during the download. When you download
from a link, the address bar keeps the page address.

If a download starts in a background tab, the save dialog waits until you select that tab. When you restore a
tab, WebScape skips the save prompt if the download history shows a completed download for that address. To
download the file again, press F5 in the tab showing its address.

Press Ctrl+J to open Downloads. Press Enter to open the selected file or Del to remove its entry from the
list. The file stays on disk. Right-click a download to open its folder, pause the download, or resume it.

Right-click an image to save it, copy it, or copy its address. You can also drag an image from a page into a
folder in File Explorer.

Ctrl+P opens print preview. To use the Windows print dialog instead, select the system print dialog on the
General tab in Preferences.

## BOOKMARKS
Press Ctrl+D to bookmark the current page. FAV appears in the status bar when the full address, including the
scheme and query, matches a bookmark.

**Bookmarks → Bookmark a Feed**

Choose one of the RSS or Atom feeds offered by the page. Switching text mode leaves the open feed in place.

**Bookmarks → Manage Bookmarks** (Ctrl+Shift+B)

- File → Open (Enter) · New Bookmark (Ctrl+N) · New Folder (Ctrl+Shift+N)
- File → Import (Ctrl+I) — XML · ZIP · JSON (Firefox) · Shortcuts
- File → Export (Ctrl+E) — XML · ZIP · Shortcuts
- File → Import Folder (Ctrl+Shift+I) · Export to Folder (Ctrl+Shift+E)
- Edit → Rename (F2) · Move · Delete (Del) · Remove Duplicates
- View → Reload (F5) · Update (Ctrl+F5) · Stop Update (Esc)

Shortcuts — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 reloads the bookmark list. Ctrl+F5 updates the titles of selected bookmarks and saves the final addresses
after redirects. Opening a page normally leaves the bookmark address unchanged. Esc cancels an edit or a drag
in progress. Otherwise, it stops the update.

Double-click anywhere on a bookmark row to open it. Clearing browsing history preserves each bookmark’s visit
count and last visit time. Last Visit stays blank when the visit time is unknown. Folders show neither visit
field.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Install the Desktop development with C++ workload and Node.js. Make sure `node` is on the build environment’s
PATH. Open the solution in Visual Studio and choose Build → Rebuild Solution. The build downloads missing
packages automatically.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## STORED DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferences
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domain groups, site settings and saved tabs
  - Containers and their proxy settings
  - Address bar history · Search history
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bookmarks
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Browsing history
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Download history
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Site data
  - `FormHistory.dat` — Saved form entries
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Encrypted copy of session cookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Network Log

The Default container has ID `0`. See `profile.xml` for the other container IDs. Each container stores its own
sign-ins and browsing history.

## LICENSE
WebScape is available under the [MIT License](license.txt).

- [uBlock Origin](WebScape/Blocker/source.txt) · [GPL-3.0-or-later](WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](license.txt)
- [Microsoft WebView2 Loader](WebScape/packages.config) · [BSD 3-Clause](license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](license.txt)

Copyright © Petr Červinka — FortSoft 2026
