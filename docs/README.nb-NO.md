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

## HURTIGTASTER
- Ctrl+L — Åpne adresse
- Ctrl+K / Ctrl+E — Søk
- Ctrl+T — Ny fane
- Ctrl+W — Lukk fane
- Ctrl+Shift+T — Gjenåpne lukket fane
- Alt+Up — Ett nivå opp
- F5 / Ctrl+R — Oppdater
- Ctrl+F5 — Tving ny innlasting
- Ctrl+F — Finn
- Ctrl+D — Bokmerk gjeldende fane
- Ctrl+Shift+B — Behandle bokmerker
- Ctrl+Shift+H — Vis all historikk
- Ctrl+Shift+Del — Slett data
- Ctrl+O — Åpne fil
- Ctrl+S — Lagre side som
- Ctrl+P — Skriv ut
- Ctrl+I — Sideinformasjon
- Ctrl+Shift+S — Ta bilde av synlig område
- Ctrl+J — Nedlastinger
- Ctrl+G — Innstillinger
- F1 — Hjelp

## ADRESSE OG NETTSØK
Skriv inn en adresse til venstre og trykk Enter. Hvis du utelater protokollen, velger nettleseren den ut fra
porten. Hvis porten mangler eller er ukjent, brukes HTTPS. Tidligere oppføringer finnes i nedtrekkslistene.
Esc gjenoppretter gjeldende adresse. Hvis listen er åpen, lukker det første trykket på Esc den.

Velg søkemotor under Alternativer → Velg søkemotor. Valget lagres. Skriv søket i feltet til høyre og trykk
Enter for å åpne resultatene i en ny fane.

Når siden er lastet inn, lagres den endelige adressen etter eventuelle omdirigeringer i historikken.

## FANER
Ctrl+T åpner en fane, Ctrl+W lukker den og Ctrl+Shift+T gjenåpner den siste lukkede fanen. Ctrl+klikk åpner en
lenke i en ny fane.

Høyreklikk på en fane for å kopiere tittelen eller adressen til siden.

## VIS
**Vis → Vis bare som tekst**

Valget gjelder det gjeldende domenet. Velg standardmodus i innstillingene. Du kan fylle ut og sende skjemaer
som ikke krever JavaScript. Lyden er slått av. I tekstmodus vises bilder som lenker.

Ctrl+M slår lyden av eller på i den aktive fanen. MUT viser at lyden er slått av.

**SKJERMBILDER**

I Verktøy-menyen kan du ta bilde av det synlige området (Ctrl+Shift+S), hele siden eller hele
nettleservinduet. Velg format og plassering i Windows-dialogboksen.

## NETTVERKSBESKYTTELSE OG INNSTILLINGER
Statuslinjen viser innlasting og adressen til lenken under pekeren. Nettverksloggen viser blokkerte
forespørsler. I nettverksunntak kan du tillate domener for det gjeldende nettstedet. Legg domenene i samme
gruppe for å tillate forbindelser mellom nettstedene.

- Fil → Arbeid frakoblet
- Verktøy → Oppdater filterlister nå

## INNSTILLINGER
Ctrl+G åpner innstillingene. Under Generelt kan du vise tittelen på den aktive fanen i fet skrift og bruke
utskriftsdialogen i Windows i stedet for forhåndsvisning.

**Utvidelser og domeneundtagelser**

En fylt boks arver innstillingen fra det opprinnelige domenet eller standard.

I innstillingene for historikk velger du hvor mange besøkte sider og lukkede faner som vises i menyen.

Start WebScape på nytt etter at du har endret proxyinnstillingene.

## STØTTEDE PROTOKOLLER
HTTP, HTTPS, Gopher, Gopher over TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Med FTP, FTPS, SFTP, FSP og WebDAV kan du bla i mapper og laste ned filer. Du har bare lesetilgang. For TFTP
må du angi hele filbanen. Avslutt adressen med en skråstrek for å laste ned en hel mappe via SCP.

**Eksempler på adresser**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-POST · NNTP**

Velg først en mappe hvis du bruker IMAP eller IMAPS. Uleste meldinger forblir uleste på serveren. Klikk på en
melding for å lese den, akkurat som med POP3 eller POP3S. Åpne et NNTP-innlegg fra listen. Klikk på lenken til
et vedlegg for å laste det ned.

## NEDLASTINGER
Skriver du inn en filadresse, blir den stående i adressefeltet under nedlastingen. Laster du ned via en lenke,
blir adressen til siden stående.

Hvis nedlastingen starter i bakgrunnen, vises lagringsdialogen først når du velger fanen. Når du gjenoppretter
en fane, blir du ikke bedt om å lagre filen igjen hvis nedlastingshistorikken viser en fullført nedlasting.
Trykk på F5 i fanen med filadressen for å laste ned filen på nytt.

Velg hvor hver nedlasting skal lagres. Ctrl+J åpner nedlastingsbehandleren. Fjerning av en oppføring beholder
filen på disken.

Du kan også dra et bilde fra siden til en mappe i Filutforsker.

## BOKMERKER
Ctrl+D legger til et bokmerke. Organiser bokmerkene i mapper eller importer en sikkerhetskopi fra Firefox.

**Bokmerker → Legg til en nyhetskilde i bokmerkene**

Velg en av sidens RSS- eller Atom-kilder. Den åpne kilden lastes ikke inn på nytt når du bytter tekstmodus.

**Bokmerker → Behandle bokmerker** (Ctrl+Shift+B)

- Fil → Åpne (Enter) · Nytt bokmerke (Ctrl+N) · Ny mappe (Ctrl+Shift+N)
- Fil → Importer (Ctrl+I) — XML · ZIP · JSON (Firefox) · Snarveier
- Fil → Eksporter (Ctrl+E) — XML · ZIP · Snarveier
- Fil → Importer mappe (Ctrl+Shift+I) · Eksporter til mappe (Ctrl+Shift+E)
- Rediger → Gi nytt navn (F2) · Flytt · Slett (Del) · Fjern duplikater
- Vis → Last inn på nytt (F5) · Oppdater (Ctrl+F5) · Stopp oppdatering (Esc)

Snarveier — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 laster bokmerkelisten på nytt. Ctrl+F5 oppdaterer titlene på valgte bokmerker og lagrer de endelige
adressene etter omdirigeringer. Vanlige besøk endrer ikke adressen til bokmerket. Esc avbryter en pågående
redigering eller draoperasjon. Ellers stopper Esc oppdateringen.

Dobbeltklikk hvor som helst på raden til et bokmerke for å åpne det. Når du tømmer historikken, beholdes
antall besøk og tidspunktet for siste besøk for hvert bokmerke. Hvis tidspunktet for siste besøk er ukjent, er
feltet tomt. For mapper er begge feltene tomme.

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
  - Historikk for adressefeltet · Søkehistorikk
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bokmerker
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Nettleserhistorikk
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Nedlastingshistorikk
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Nettstedsdata
  - `FormHistory.dat` — Lagrede skjemadata
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Kryptert kopi av øktinformasjonskapsler
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Nettverkslogg

## LISENS
WebScape er tilgjengelig under [MIT-lisensen](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
