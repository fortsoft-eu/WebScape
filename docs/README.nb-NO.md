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
- Ctrl+N — Nytt vindu
- Alt+Left — Tilbake
- Alt+Right — Frem
- Alt+Up — Ett nivå opp
- Ctrl+Alt+Up — Ett nivå opp (Ny fane)
- F5 / Ctrl+R — Oppdater
- Ctrl+F5 / Ctrl+Shift+R — Tving ny innlasting
- Esc — Stopp
- Alt+Home — Hjem
- Ctrl+U — Kildekode
- Ctrl+0 — Faktisk størrelse
- F11 — Fullskjerm
- F12 — Utviklerverktøy
- Ctrl+F — Finn
- F3 — Finn neste
- Shift+F3 — Finn forrige
- Ctrl+D — Bokmerk gjeldende fane
- Ctrl+Shift+D — Bokmerk alle faner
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

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Velg søkemotor under Alternativer → Velg søkemotor. Valget lagres. Skriv søket i feltet til høyre og trykk
Enter for å åpne resultatene i en ny fane.

Hvis den aktive fanen er tom, bruker WebScape den til søkeresultater og bokmerker.

Når siden er lastet inn, lagres den endelige adressen etter eventuelle omdirigeringer i historikken.

## FANER
Ctrl+T åpner en fane, Ctrl+W lukker den og Ctrl+Shift+T gjenåpner den siste lukkede fanen. Ctrl+klikk åpner en
lenke i en ny fane.

Dra en fane mot venstre eller høyre for å flytte den. Et klikk med midtknappen lukker den. Du kan også
aktivere lukking med dobbeltklikk i innstillingene.

Høyreklikk på en fane for å kopiere tittelen eller adressen til siden.

## BEHOLDER
**Fil → Ny beholder → Legg til ny beholder…**

Ctrl+T åpner en fane i Default. Lenker åpnes i samme beholder. Høyreklikk på en lenke for å velge en annen.
Hver beholder har egne innlogginger, nettstedsdata, historikk og proxyinnstillinger. Bokmerker og regler for
nettverksbeskyttelse er felles. Dobbeltklikk på navnet i statuslinjen for å endre proxyen. Default vises
ikke der.

Ctrl+Shift+T åpner fanen som sist ble lukket i den gjeldende beholderen.

**Åpne lenke i en ny beholderfane** → [Beholder]

## VIS
**Vis → Vis bare som tekst**

Valget gjelder det gjeldende domenet. Velg standardmodus i innstillingene. Du kan fylle ut og sende skjemaer
som ikke krever JavaScript. Lyden er slått av. I tekstmodus vises bilder som lenker.

Ctrl+M slår lyden av eller på i den aktive fanen. MUT viser at lyden er slått av.

Zoomnivået lagres for det gjeldende domenet. Underdomener bruker samme nivå med mindre du velger et annet for
dem.

Vis → Sidestil
Nettleseren husker valgt stil for sider på samme domene med samme utvalg av stiler. Deaktivering av stiler er
midlertidig.

**SKJERMBILDER**

I Verktøy-menyen kan du ta bilde av det synlige området (Ctrl+Shift+S), hele siden eller hele
nettleservinduet. Velg format og plassering i Windows-dialogboksen.

## REDIGER
Ctrl+F søker på siden, og F3 går til neste treff.
Skill mellom store og små bokstaver · Bare hele ord · Regulært uttrykk

## NETTVERKSBESKYTTELSE OG INNSTILLINGER
Statuslinjen viser innlasting og adressen til lenken under pekeren. Nettverksloggen viser blokkerte
forespørsler. I nettverksunntak kan du tillate domener for det gjeldende nettstedet.

Du kan følge lenker og åpne søkeresultater på andre nettsteder uten å legge til unntak. Sidens egne
forespørsler til andre domener blokkeres fortsatt. Merk av her for å blokkere lenkene du følger også.

**Ctrl+G → Generelt → Blokker også navigering til andre domener startet av brukeren**

**Verktøy → Nettverksunntak**

- Blokkerte anmodninger → Tillat utvalgte domener
- Tillatte domener → Legg til `*` · Redigere (F2) · Fjern unntak

En stjerne (`*`) lar det gjeldende nettstedet kontakte alle domener, også i bakgrunnen. Tillat bare domenene
du trenger for å begrense tilgangen. Trykk F2 for å redigere det valgte unntaket.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Domenegrupper**

Legg til → example.org, example.net

Domener i samme gruppe kan hente innhold fra hverandre. Med `*` kan hvert oppførte nettsted hente innhold fra
alle domener. Oppgi minst ett domenenavn.

Alternativer → Aktiver JavaScript · Tillat informasjonskapsler

- Fil → Arbeid frakoblet
- Verktøy → Oppdater filterlister nå

**Verktøy → Nettverkslogg**

- F9 — Sett på pause · Alt+F7 — Last inn på nytt fra starten · F7 — Last inn slutten av loggen på nytt
- Ctrl+Shift+L — Tekstbryting · Ctrl+M — Kopier filbane
- Ctrl+Shift+T — Alltid øverst · Ctrl+U — Åpne med
- Ctrl+J — Kopier filnavn · Ctrl+K — Kopier mappebane

## INNSTILLINGER
Ctrl+G åpner innstillingene. Under Generelt kan du vise tittelen på den aktive fanen i fet skrift og bruke
utskriftsdialogen i Windows i stedet for forhåndsvisning.

**Utvidelser og domeneundtagelser**

En fylt boks arver innstillingen fra det opprinnelige domenet eller standard.

Start WebScape på nytt etter at du har endret proxyinnstillingene.

## HISTORIKK
- Ctrl+Shift+H — Vis all historikk
- Ctrl+Shift+Del — Slett data
- Ctrl+Shift+T — Gjenåpne lukket fane
- Historikk → Nylig lukkede faner → Gjenopprett alle faner

Med Ctrl+Shift+Del sletter du valgte data i alle beholdere. Velg én beholder under Ctrl+G → Historikk for å
slette bare der.

Statuslinjen viser samlet størrelse på hurtigbufferne for alle beholdere. Dobbeltklikk på størrelsen for å
tømme bare hurtigbufferen til den aktive beholderen.

I innstillingene for historikk velger du hvor mange besøkte sider og lukkede faner som vises i menyen.

Under Historikk kan du slette historikk, informasjonskapsler og lagrede skjemadata hver for seg. Du kan slå av
skjemaforslag og automatisk fullføring av adresser og søk uavhengig av hverandre. Forslagene inneholder ikke
passord. Hvis du sletter informasjonskapsler, må du kanskje logge inn på noen nettsteder igjen.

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

Statuslinjen viser FAV når hele adressen til siden, inkludert protokoll og spørring, samsvarer med et
bokmerke.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Beholder · Innstillinger for proxy
  - Historikk for adressefeltet · Søkehistorikk
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bokmerker
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Nettleserhistorikk
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Nedlastingshistorikk
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Nettstedsdata
  - `FormHistory.dat` — Lagrede skjemadata
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Kryptert kopi av øktinformasjonskapsler
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Nettverkslogg

Default → `<id> = 0`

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
