# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) ·
[Hrvatski](README.hr-HR.md) · **Slovenščina** · [Crnogorski](README.cnr-Latn-ME.md) ·
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je spletni brskalnik za Windows z zavihki, filtri vsebine in besedilnim načinom. Omogoča tudi
brskanje po oddaljenih mapah in prenos datotek. Prikazuje tudi vire RSS in Atom.

## PODPRTI PROTOKOLI
HTTP, HTTPS, Gopher, Gopher prek TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ZAZNAMKI
**Zaznamki → Upravljanje zaznamkov** (Ctrl+Shift+B)

- Datoteka → Odpri (Enter) · Nov zaznamek (Ctrl+N) · Nova mapa (Ctrl+Shift+N)
- Datoteka → Uvozi (Ctrl+I) — XML · ZIP · JSON (Firefox) · Bližnjice
- Datoteka → Izvozi (Ctrl+E) — XML · ZIP · Bližnjice
- Datoteka → Uvozi mapo (Ctrl+Shift+I) · Izvozi v mapo (Ctrl+Shift+E)
- Uredi → Preimenuj (F2) · Premakni · Izbriši (Del) · Odstrani dvojnike
- Pogled → Znova naloži (F5) · Posodobi (Ctrl+F5) · Ustavi posodabljanje (Esc)

Bližnjice — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 znova naloži drevo iz datoteke `bookmarks.xml`. Ctrl+F5 posodobi naslove in spletne naslove izbranih
zaznamkov s podatki s spleta. Esc prekliče urejanje ali vlečenje z miško. Sicer ustavi posodabljanje.

Zaznamek odprete tako, da dvokliknete kjer koli v njegovi vrstici. Podatki v stolpcih »Obiski« in »Zadnji
obisk« izvirajo iz zgodovine brskanja v profilu. WebScape jih shrani v datoteko `bookmarks.xml`, zato se
ohranijo tudi po brisanju zgodovine. Če čas zadnjega obiska ni znan, ostane ustrezno polje prazno. Pri mapah
sta obe polji prazni.

Stolpca »Dodano« in »Zadnja posodobitev« veljata za zaznamke in mape. Ko zaznamek preimenujete, spremenite
njegov spletni naslov ali ga uspešno posodobite, se spremeni čas zadnje posodobitve zaznamka in mape, v kateri
je. To velja tudi, če naslov in spletni naslov po posodobitvi ostaneta enaka. Obisk strani ne spremeni časa
posodobitve. Čas posodobitve mape se spremeni tudi, ko mapo preimenujete ali premaknete, dodate element
neposredno vanjo ali ga odstranite neposredno iz nje.

Če v starejši datoteki XML manjka datum nastanka ali posodobitve, WebScape uporabi datum in čas zadnje
spremembe datoteke. Vsi datumi so prikazani po lokalnem času in v izbranem jeziku vmesnika. Pri izvozu v XML
se ohranijo datumi in število obiskov.

## ZAHTEVE
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## PREVAJANJE PROGRAMA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Namestite orodja za razvoj namiznih programov v jeziku C++. Odprite rešitev v programu Visual Studio in jo
znova prevedite. Manjkajoče odvisnosti se prenesejo samodejno.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SHRANJENI PODATKI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Nastavitve
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupine domen, nastavitve spletnih mest in shranjeni zavihki
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Zaznamki
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Zgodovina brskanja
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Zgodovina prenosov
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Podatki spletnih mest
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrirana kopija sejnih piškotkov
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Omrežni dnevnik

## LICENCA
WebScape je na voljo pod [licenco MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
