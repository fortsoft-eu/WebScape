# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · **Malti** · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape huwa brawżer għall-Windows b’tabs, filtri tal-kontenut u mod tat-test. Jippermettilek ukoll tfittex
f’direttorji remoti u tniżżel fajls. Juri wkoll feeds RSS u Atom.

## PROTOKOLLI APPOĠĠJATI
HTTP, HTTPS, Gopher, Gopher fuq TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BOOKMARKS
**Bookmarks → Immaniġġja l-bookmarks** (Ctrl+Shift+B)

- Fajl → Iftaħ (Enter) · Bookmark ġdid (Ctrl+N) · Folder ġdid (Ctrl+Shift+N)
- Fajl → Importa (Ctrl+I) — XML · ZIP · JSON (Firefox) · Shortcuts
- Fajl → Esporta (Ctrl+E) — XML · ZIP · Shortcuts
- Fajl → Importa folder (Ctrl+Shift+I) · Esporta f’folder (Ctrl+Shift+E)
- Editja → Ibdel l-isem (F2) · Mexxi · Ħassar (Del) · Neħħi d-duplikati
- Ara → Erġa’ tella’ (F5) · Aġġorna (Ctrl+F5) · Waqqaf l-aġġornament (Esc)

Shortcuts — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 jerġa’ jtella’ s-siġra mill-fajl `bookmarks.xml`. Ctrl+F5 jaġġorna t-titli u l-indirizzi tal-bookmarks
magħżula bid-data mill-web. Esc jikkanċella l-editjar jew it-tkaxkir li jkun għaddej. Inkella jwaqqaf
l-aġġornament.

## REKWIŻITI
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILAZZJONI
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installa l-għodod għall-iżvilupp ta’ applikazzjonijiet tad-desktop b’C++. Iftaħ is-soluzzjoni f’Visual Studio
u erġa’ kkompilaha. Id-dipendenzi nieqsa jitniżżlu awtomatikament.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## DATA SSEJVJATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferenzi
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Gruppi ta’ dominji, settings tas-siti u tabs issejvjati
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bookmarks
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Kronoloġija tal-ibbrawżjar
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Kronoloġija tat-tniżżil
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Data tas-siti
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Kopja kriptata tal-cookies tas-sessjoni
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Reġistru tan-netwerk

## LIĊENZJA
WebScape huwa disponibbli taħt il-[liċenzja MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
