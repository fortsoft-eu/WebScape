# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · **Latviešu** · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape ir Windows tīmekļa pārlūks ar cilnēm, satura filtriem un teksta režīmu. Tas ļauj arī pārlūkot attālo
serveru mapes un lejupielādēt failus. Tas rāda arī RSS un Atom plūsmas.

## ATBALSTĪTIE PROTOKOLI
HTTP, HTTPS, Gopher, Gopher ar TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## GRĀMATZĪMES
**Grāmatzīmes → Pārvaldīt grāmatzīmes** (Ctrl+Shift+B)

- Fails → Atvērt (Enter) · Jauna grāmatzīme (Ctrl+N) · Jauna mape (Ctrl+Shift+N)
- Fails → Importēt (Ctrl+I) — XML · ZIP · JSON (Firefox) · Saīsnes
- Fails → Eksportēt (Ctrl+E) — XML · ZIP · Saīsnes
- Fails → Importēt mapi (Ctrl+Shift+I) · Eksportēt uz mapi (Ctrl+Shift+E)
- Labot → Pārdēvēt (F2) · Pārvietot · Dzēst (Del) · Noņemt dublikātus
- Skats → Pārlādēt (F5) · Atjaunināt (Ctrl+F5) · Apturēt atjaunināšanu (Esc)

Saīsnes — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 atkārtoti ielādē koku no datnes `bookmarks.xml`. Ctrl+F5 atjaunina atlasīto grāmatzīmju nosaukumus un
adreses, izmantojot vietņu datus. Esc atceļ iesākto rediģēšanu vai vilkšanu. Pretējā gadījumā Esc aptur
atjaunināšanu.

Lai atvērtu grāmatzīmi, veiciet dubultklikšķi jebkurā vietā tās rindā. Kolonnu “Apmeklējumi” un “Pēdējais
apmeklējums” dati tiek iegūti no profila pārlūkošanas vēstures. WebScape tos saglabā datnē `bookmarks.xml`,
tāpēc tie saglabājas arī pēc vēstures notīrīšanas. Ja pēdējā apmeklējuma laiks nav zināms, attiecīgais lauks
paliek tukšs. Mapēm abi lauki ir tukši.

Kolonnas “Pievienots” un “Pēdējā atjaunināšana” attiecas gan uz grāmatzīmēm, gan mapēm. Pārdēvējot grāmatzīmi,
mainot tās adresi vai sekmīgi atjauninot grāmatzīmi, mainās gan grāmatzīmes, gan tās mapes pēdējās
atjaunināšanas laiks. Tas mainās arī tad, ja pēc atjaunināšanas nosaukums un adrese paliek nemainīgi. Lapas
apmeklēšana šo laiku nemaina. Mapes atjaunināšanas laiks mainās arī tad, ja mapi pārdēvējat vai pārvietojat,
pievienojat vienumu tieši šai mapei vai noņemat to tieši no šīs mapes.

Ja vecākā XML datnē trūkst izveides vai atjaunināšanas datuma, WebScape izmanto datnes pēdējo izmaiņu datumu
un laiku. Visi datumi tiek rādīti pēc vietējā laika un izvēlētajā saskarnes valodā. Eksportējot XML formātā,
tiek saglabāti datumi un apmeklējumu skaits.

## PRASĪBAS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILĒŠANA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instalējiet C++ darbvirsmas lietotņu izstrādes rīkus. Atveriet risinājumu programmā Visual Studio un
kompilējiet to no jauna. Trūkstošās atkarības tiks lejupielādētas automātiski.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SAGLABĀTIE DATI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Iestatījumi
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domēnu grupas, vietņu iestatījumi un saglabātās cilnes
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Grāmatzīmes
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Pārlūkošanas vēsture
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Lejupielāžu vēsture
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Vietņu dati
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrēta sesijas sīkfailu kopija
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Tīkla žurnāls

## LICENCE
WebScape ir pieejams saskaņā ar [MIT licenci](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
