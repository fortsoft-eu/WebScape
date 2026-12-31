# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · **Dansk** · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape er en browser til Windows med faneblade, indholdsfiltre og teksttilstand. Du kan også gennemse mapper
på en server og hente filer. WebScape viser også RSS- og Atom-feeds.

## UNDERSTØTTEDE PROTOKOLLER
HTTP, HTTPS, Gopher, Gopher over TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BOGMÆRKER
**Bogmærker → Håndter bogmærker** (Ctrl+Shift+B)

- Fil → Åbn (Enter) · Nyt bogmærke (Ctrl+N) · Ny mappe (Ctrl+Shift+N)
- Fil → Importér (Ctrl+I) — XML · ZIP · JSON (Firefox) · Genveje
- Fil → Eksportér (Ctrl+E) — XML · ZIP · Genveje
- Fil → Importér mappe (Ctrl+Shift+I) · Eksportér til mappe (Ctrl+Shift+E)
- Rediger → Omdøb (F2) · Flyt · Slet (Del) · Fjern dubletter
- Vis → Genindlæs (F5) · Opdater (Ctrl+F5) · Stop opdatering (Esc)

Genveje — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 genindlæser træet fra `bookmarks.xml`. Ctrl+F5 opdaterer de valgte bogmærkers titler og adresser med
oplysninger fra nettet. Esc annullerer en igangværende redigering eller trækhandling. Ellers stopper Esc
opdateringen.

Dobbeltklik et vilkårligt sted på rækken for at åbne et bogmærke. Oplysningerne i kolonnerne Besøg og Seneste
besøg kommer fra profilens browserhistorik. WebScape gemmer dem i `bookmarks.xml`, så de bevares, når du
rydder historikken. Hvis tidspunktet for det seneste besøg er ukendt, er feltet tomt. For mapper er begge
felter tomme.

Kolonnerne Tilføjet og Senest opdateret gælder både bogmærker og mapper. Når du omdøber et bogmærke, ændrer
dets adresse eller opdaterer det med succes, ændres tidspunktet for den seneste opdatering af både bogmærket
og den mappe, det ligger i. Det gælder også, hvis titlen og adressen er uændrede efter opdateringen. Et besøg
på siden ændrer ikke tidspunktet. Tidspunktet for en mappe ændres også, når du omdøber eller flytter den eller
tilføjer eller fjerner et element direkte i mappen.

Hvis en ældre XML-fil mangler en oprettelses- eller opdateringsdato, bruger WebScape det tidspunkt, hvor filen
sidst blev ændret. Alle datoer vises i lokal tid og på det valgte grænsefladesprog. Ved eksport til XML
bevares datoer og besøgstal.

## SYSTEMKRAV
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILERING
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installer værktøjerne til udvikling af skrivebordsprogrammer i C++. Åbn løsningen i Visual Studio, og byg den
igen. Manglende afhængigheder hentes automatisk.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## GEMTE DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Indstillinger
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domænegrupper, indstillinger for websteder og gemte faneblade
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bogmærker
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Browserhistorik
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Downloadhistorik
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Webstedsdata
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Krypteret kopi af sessionscookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netværkslog

## LICENS
WebScape er tilgængeligt under [MIT-licensen](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
