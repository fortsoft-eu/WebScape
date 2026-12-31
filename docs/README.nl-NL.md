# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · **Nederlands** · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape is een browser voor Windows met tabbladen, inhoudsfilters en een tekstmodus. U kunt ook door mappen
op externe servers bladeren en bestanden downloaden. WebScape toont ook RSS- en Atom-feeds.

## ONDERSTEUNDE PROTOCOLLEN
HTTP, HTTPS, Gopher, Gopher via TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BLADWIJZERS
**Bladwijzers → Bladwijzers beheren** (Ctrl+Shift+B)

- Bestand → Openen (Enter) · Nieuwe bladwijzer (Ctrl+N) · Nieuwe map (Ctrl+Shift+N)
- Bestand → Importeren (Ctrl+I) — XML · ZIP · JSON (Firefox) · Snelkoppelingen
- Bestand → Exporteren (Ctrl+E) — XML · ZIP · Snelkoppelingen
- Bestand → Map importeren (Ctrl+Shift+I) · Naar map exporteren (Ctrl+Shift+E)
- Bewerken → Naam wijzigen (F2) · Verplaatsen · Verwijderen (Del) · Duplicaten verwijderen
- Beeld → Opnieuw laden (F5) · Bijwerken (Ctrl+F5) · Bijwerken stoppen (Esc)

Snelkoppelingen — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 laadt de boomstructuur opnieuw uit `bookmarks.xml`. Ctrl+F5 werkt de titels en adressen van de
geselecteerde bladwijzers bij met gegevens van het web. Esc annuleert het bewerken of slepen. Anders stopt Esc
het bijwerken.

Dubbelklik ergens op de rij van een bladwijzer om deze te openen. De gegevens in de kolommen Bezoeken en
Laatste bezoek komen uit de browsegeschiedenis van het profiel. WebScape slaat ze op in `bookmarks.xml`, zodat
ze behouden blijven als u de geschiedenis wist. Als het tijdstip van het laatste bezoek onbekend is, blijft
dat veld leeg. Bij mappen blijven beide velden leeg.

De kolommen Toegevoegd en Laatst bijgewerkt gelden voor zowel bladwijzers als mappen. Als u de naam of het
adres van een bladwijzer wijzigt of de bladwijzer met succes bijwerkt, verandert het tijdstip van de laatste
wijziging voor zowel de bladwijzer als de map waarin deze staat. Dit geldt ook als de titel en het adres na
het bijwerken hetzelfde blijven. Een bezoek aan de pagina verandert dit tijdstip niet. Het tijdstip van een
map verandert ook als u de map hernoemt of verplaatst of als u rechtstreeks in die map een item toevoegt of
verwijdert.

Als de aanmaakdatum of wijzigingsdatum in een ouder XML-bestand ontbreekt, gebruikt WebScape het tijdstip
waarop het bestand voor het laatst is gewijzigd. Alle datums worden weergegeven in de lokale tijd en in de
gekozen interfacetaal. Bij het exporteren naar XML blijven de datums en de aantallen bezoeken behouden.

## SYSTEEMVEREISTEN
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILEREN
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installeer de hulpprogramma’s voor de ontwikkeling van bureaubladtoepassingen met C++. Open de oplossing in
Visual Studio en bouw deze opnieuw. Ontbrekende afhankelijkheden worden automatisch gedownload.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## OPGESLAGEN GEGEVENS
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Voorkeuren
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domeingroepen, site-instellingen en opgeslagen tabbladen
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bladwijzers
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Browsegeschiedenis
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Downloadgeschiedenis
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Websitegegevens
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Versleutelde kopie van sessiecookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netwerklogboek

## LICENTIE
WebScape is beschikbaar onder de [MIT-licentie](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
