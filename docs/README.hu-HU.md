# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · **Magyar** ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

A WebScape egy Windowsra készült, többlapos böngésző tartalomszűréssel és szöveges móddal. Távoli könyvtárak
böngészésére és fájlok letöltésére is alkalmas. Az RSS- és Atom-hírcsatornákat is megjeleníti.

## TÁMOGATOTT PROTOKOLLOK
HTTP, HTTPS, Gopher, Gopher TLS-kapcsolaton (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## KÖNYVJELZŐK
**Könyvjelzők → Könyvjelzők kezelése** (Ctrl+Shift+B)

- Fájl → Megnyitás (Enter) · Új könyvjelző (Ctrl+N) · Új mappa (Ctrl+Shift+N)
- Fájl → Importálás (Ctrl+I) — XML · ZIP · JSON (Firefox) · Parancsikonok
- Fájl → Exportálás (Ctrl+E) — XML · ZIP · Parancsikonok
- Fájl → Mappa importálása (Ctrl+Shift+I) · Exportálás mappába (Ctrl+Shift+E)
- Szerkesztés → Átnevezés (F2) · Áthelyezés · Törlés (Del) · Ismétlődések eltávolítása
- Nézet → Újratöltés (F5) · Frissítés (Ctrl+F5) · Frissítés leállítása (Esc)

Parancsikonok — .url, .website, .lnk, .webloc, .inetloc, .desktop

Az F5 újratölti a fát a `bookmarks.xml` fájlból. A Ctrl+F5 a webhelyek adatai alapján frissíti a kijelölt
könyvjelzők címét és webcímét. Az Esc megszakítja a folyamatban lévő szerkesztést vagy húzást. Egyébként
leállítja a frissítést.

A könyvjelző megnyitásához kattintson duplán a sor bármely pontjára. A Látogatások és az Utolsó látogatás
oszlop adatai a profil böngészési előzményeiből származnak. A WebScape a `bookmarks.xml` fájlba menti ezeket,
így az előzmények törlése után is megmaradnak. Ha az utolsó látogatás időpontja ismeretlen, a megfelelő mező
üres marad. A mappáknál mindkét mező üres.

A Hozzáadva és az Utolsó frissítés oszlop a könyvjelzőkre és a mappákra is vonatkozik. A könyvjelző
átnevezése, webcímének módosítása vagy sikeres frissítése a könyvjelző és az azt tartalmazó mappa utolsó
frissítési időpontját is módosítja. Ez akkor is megtörténik, ha a frissítés során a cím és a webcím
változatlan marad. Az oldal meglátogatása nem módosítja ezt az időpontot. A mappa frissítési időpontja akkor
is változik, ha átnevezi vagy áthelyezi a mappát, közvetlenül hozzáad egy elemet a mappához, vagy közvetlenül
belőle távolít el egy elemet.

Ha egy régebbi XML-fájlból hiányzik a létrehozás vagy a frissítés dátuma, a WebScape a fájl utolsó
módosításának időpontját használja. Minden dátum helyi idő szerint, a kezelőfelület kiválasztott nyelvén
jelenik meg. Az XML-formátumú exportálás megőrzi a dátumokat és a látogatások számát.

## KÖVETELMÉNYEK
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## FORDÍTÁS
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Telepítse a C++ asztali alkalmazások fejlesztéséhez szükséges eszközöket. Nyissa meg a megoldást a Visual
Studióban, majd fordítsa újra. A hiányzó függőségek automatikusan letöltődnek.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## TÁROLT ADATOK
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Beállítások
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Tartománycsoportok, webhelybeállítások és mentett lapok
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Könyvjelzők
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Böngészési előzmények
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Letöltési előzmények
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Webhelyadatok
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — A munkamenetsütik titkosított másolata
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Hálózati napló

## LICENC
A WebScape az [MIT-licenc](../license.txt) feltételeivel érhető el.

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
