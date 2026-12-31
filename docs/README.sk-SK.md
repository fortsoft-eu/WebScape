# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · **Slovenčina** · [Dansk](README.da-DK.md) · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je webový prehliadač pre Windows s kartami, filtrovaním obsahu a textovým režimom. Umožňuje tiež
prechádzať vzdialené priečinky a sťahovať súbory. Zobrazuje aj kanály RSS a Atom.

## PODPOROVANÉ PROTOKOLY
HTTP, HTTPS, Gopher, Gopher cez TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ZÁLOŽKY
**Záložky → Spravovať záložky** (Ctrl+Shift+B)

- Súbor → Otvoriť (Enter) · Nová záložka (Ctrl+N) · Nový priečinok (Ctrl+Shift+N)
- Súbor → Importovať (Ctrl+I) — XML · ZIP · JSON (Firefox) · Odkazy
- Súbor → Exportovať (Ctrl+E) — XML · ZIP · Odkazy
- Súbor → Importovať priečinok (Ctrl+Shift+I) · Exportovať do priečinka (Ctrl+Shift+E)
- Upraviť → Premenovať (F2) · Presunúť · Odstrániť (Del) · Odstrániť duplicity
- Zobraziť → Znovu načítať (F5) · Aktualizovať (Ctrl+F5) · Zastaviť aktualizáciu (Esc)

Odkazy — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 znova načíta strom zo súboru `bookmarks.xml`. Ctrl+F5 aktualizuje názvy a adresy vybraných záložiek podľa
údajov z webu. Esc zruší prebiehajúcu úpravu alebo presúvanie myšou. Inak zastaví aktualizáciu.

Záložku otvoríte dvojitým kliknutím kdekoľvek na jej riadku. Údaje v stĺpcoch Návštevy a Posledná návšteva
pochádzajú z histórie prehliadania daného profilu. WebScape ich ukladá do súboru `bookmarks.xml`, takže sa
zachovajú aj po vymazaní histórie. Ak čas poslednej návštevy nie je známy, príslušné pole zostane prázdne. Pri
priečinkoch sú obe polia prázdne.

Stĺpce Pridané a Posledná aktualizácia sa vzťahujú na záložky aj priečinky. Pri premenovaní záložky, zmene jej
adresy alebo úspešnej aktualizácii sa zmení čas poslednej aktualizácie záložky aj priečinka, ktorý ju
obsahuje. Platí to aj vtedy, keď sa pri aktualizácii nezmení názov ani adresa. Samotná návšteva stránky tento
čas nezmení. Pri priečinku sa čas zmení aj vtedy, keď ho premenujete alebo presuniete, pridáte položku priamo
doň alebo ju z neho odstránite.

Ak v staršom súbore XML chýba dátum vytvorenia alebo poslednej aktualizácie, použije sa dátum a čas poslednej
zmeny súboru. Všetky dátumy sa zobrazujú v miestnom čase a vo vybratom jazyku rozhrania. Pri exporte do XML sa
dátumy aj počty návštev zachovajú.

## POŽIADAVKY
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ZOSTAVENIE
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Nainštalujte podporu vývoja počítačových aplikácií v C++. Otvorte riešenie vo Visual Studiu a znovu ho
zostavte. Chýbajúce závislosti sa stiahnu automaticky.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ULOŽENÉ ÚDAJE
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Predvoľby
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupiny domén, nastavenia webov a uložené karty
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Záložky
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — História prehliadania
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — História sťahovania
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Údaje webov
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrovaná kópia súborov cookie relácie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Sieťový denník

## LICENCIA
WebScape je dostupný pod [licenciou MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
