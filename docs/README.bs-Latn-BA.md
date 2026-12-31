# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · **Bosanski** · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je web preglednik za Windows s karticama, filtrima sadržaja i tekstualnim načinom prikaza. Omogućava
i pregled udaljenih direktorija i preuzimanje datoteka. Prikazuje i RSS i Atom kanale.

## PODRŽANI PROTOKOLI
HTTP, HTTPS, Gopher, Gopher preko TLS-a (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ZABILJEŠKE
**Zabilješke → Upravljaj zabilješkama** (Ctrl+Shift+B)

- Datoteka → Otvori (Enter) · Nova zabilješka (Ctrl+N) · Nova fascikla (Ctrl+Shift+N)
- Datoteka → Uvezi (Ctrl+I) — XML · ZIP · JSON (Firefox) · Prečice
- Datoteka → Izvezi (Ctrl+E) — XML · ZIP · Prečice
- Datoteka → Uvezi fasciklu (Ctrl+Shift+I) · Izvezi u fasciklu (Ctrl+Shift+E)
- Uredi → Preimenuj (F2) · Premjesti · Obriši (Del) · Ukloni duplikate
- Prikaz → Ponovo učitaj (F5) · Ažuriraj (Ctrl+F5) · Zaustavi ažuriranje (Esc)

Prečice — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 ponovo učitava stablo iz datoteke `bookmarks.xml`. Ctrl+F5 ažurira naslove i adrese odabranih zabilješki
podacima s weba. Esc prekida uređivanje ili povlačenje mišem. U suprotnom zaustavlja ažuriranje.

Da biste otvorili zabilješku, dvaput kliknite bilo gdje u njenom redu. Podaci u kolonama „Posjete“ i
„Posljednja posjeta“ potiču iz historije pregledavanja profila. WebScape ih čuva u datoteci `bookmarks.xml` pa
ostaju sačuvani i nakon brisanja historije. Ako vrijeme posljednje posjete nije poznato, odgovarajuće polje
ostaje prazno. Za fascikle su oba polja prazna.

Kolone „Dodano“ i „Posljednje ažuriranje“ odnose se i na zabilješke i na fascikle. Kad preimenujete
zabilješku, promijenite joj adresu ili je uspješno ažurirate, mijenja se vrijeme posljednjeg ažuriranja
zabilješke i fascikle u kojoj se nalazi. To vrijedi i ako naslov i adresa nakon ažuriranja ostanu isti.
Posjeta stranici ne mijenja to vrijeme. Vrijeme ažuriranja fascikle mijenja se i kad je preimenujete ili
premjestite, dodate stavku direktno u nju ili uklonite stavku direktno iz nje.

Ako u starijoj XML datoteci nedostaje datum kreiranja ili ažuriranja, WebScape koristi datum i vrijeme
posljednje izmjene datoteke. Svi datumi prikazuju se prema lokalnom vremenu i na odabranom jeziku interfejsa.
Pri izvozu u XML čuvaju se datumi i broj posjeta.

## ZAHTJEVI
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## PREVOĐENJE PROGRAMA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instalirajte alate za razvoj desktop aplikacija u jeziku C++. Otvorite rješenje u programu Visual Studio i
ponovo ga izgradite. Zavisnosti koje nedostaju preuzimaju se automatski.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SPREMLJENI PODACI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Postavke
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupe domena, postavke web lokacija i sačuvane kartice
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Zabilješke
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historija pregledavanja
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historija preuzimanja
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Podaci web lokacija
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrirana kopija kolačića sesije
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Mrežni dnevnik

## LICENCA
WebScape je dostupan pod [licencom MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
