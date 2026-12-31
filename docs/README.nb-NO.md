# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · **Norsk (bokmål)** · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape er en nettleser for Windows med faner, innholdsfiltre og tekstmodus. Du kan også bla i mapper på
eksterne servere og laste ned filer. WebScape viser også RSS- og Atom-nyhetsstrømmer.

## STØTTEDE PROTOKOLLER
HTTP, HTTPS, Gopher, Gopher over TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BOKMERKER
**Bokmerker → Behandle bokmerker** (Ctrl+Shift+B)

- Fil → Åpne (Enter) · Nytt bokmerke (Ctrl+N) · Ny mappe (Ctrl+Shift+N)
- Fil → Importer (Ctrl+I) — XML · ZIP · JSON (Firefox) · Snarveier
- Fil → Eksporter (Ctrl+E) — XML · ZIP · Snarveier
- Fil → Importer mappe (Ctrl+Shift+I) · Eksporter til mappe (Ctrl+Shift+E)
- Rediger → Gi nytt navn (F2) · Flytt · Slett (Del) · Fjern duplikater
- Vis → Last inn på nytt (F5) · Oppdater (Ctrl+F5) · Stopp oppdatering (Esc)

Snarveier — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 laster inn treet på nytt fra `bookmarks.xml`. Ctrl+F5 oppdaterer titlene og adressene til valgte bokmerker
med data fra nettet. Esc avbryter en pågående redigering eller draoperasjon. Ellers stopper Esc oppdateringen.

Dobbeltklikk hvor som helst på raden til et bokmerke for å åpne det. Opplysningene i kolonnene Besøk og Siste
besøk kommer fra nettleserhistorikken til profilen. WebScape lagrer dem i `bookmarks.xml`, slik at de beholdes
når du sletter historikken. Hvis tidspunktet for siste besøk er ukjent, er feltet tomt. For mapper er begge
feltene tomme.

Kolonnene Lagt til og Sist oppdatert gjelder både bokmerker og mapper. Når du gir et bokmerke nytt navn,
endrer adressen eller fullfører en oppdatering av bokmerket, endres tidspunktet for siste oppdatering av både
bokmerket og mappen det ligger i. Det gjelder også når tittelen og adressen er uendret etter oppdateringen. Et
besøk på siden endrer ikke tidspunktet. Tidspunktet for en mappe endres også når du gir den nytt navn, flytter
den eller legger til eller fjerner et element direkte i mappen.

Hvis en eldre XML-fil mangler en opprettelses- eller oppdateringsdato, bruker WebScape tidspunktet da filen
sist ble endret. Alle datoer vises i lokal tid og på det valgte grensesnittspråket. Datoer og besøkstall
beholdes ved eksport til XML.

## SYSTEMKRAV
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILERING
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installer verktøyene for utvikling av skrivebordsprogrammer i C++. Åpne løsningen i Visual Studio og bygg den
på nytt. Manglende avhengigheter lastes ned automatisk.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## LAGREDE DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Innstillinger
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domenegrupper, nettstedsinnstillinger og lagrede faner
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bokmerker
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Nettleserhistorikk
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Nedlastingshistorikk
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Nettstedsdata
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Kryptert kopi av øktinformasjonskapsler
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Nettverkslogg

## LISENS
WebScape er tilgjengelig under [MIT-lisensen](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
