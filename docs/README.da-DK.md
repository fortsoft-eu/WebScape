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

## TASTATURGENVEJE
- Ctrl+L — Åbn adresse
- Ctrl+K / Ctrl+E — Søg
- Ctrl+T — Nyt faneblad
- Ctrl+W — Luk faneblad
- Ctrl+Shift+T — Genåbn lukket faneblad
- Ctrl+N — Nyt vindue
- Alt+Left — Tilbage
- Alt+Right — Fremad
- Alt+Up — Et niveau op
- Ctrl+Alt+Up — Et niveau op (Nyt faneblad)
- F5 / Ctrl+R — Genindlæs
- Ctrl+F5 / Ctrl+Shift+R — Gennemtving genindlæsning
- Esc — Stop
- Alt+Home — Hjem
- Ctrl+U — Kildekode
- Ctrl+0 — Faktisk størrelse
- F11 — Fuld skærm
- F12 — Udviklerværktøjer
- Ctrl+F — Find
- F3 — Find næste
- Shift+F3 — Find forrige
- Ctrl+D — Bogmærk dette faneblad
- Ctrl+Shift+D — Bogmærk alle faneblade
- Ctrl+Shift+B — Håndter bogmærker
- Ctrl+Shift+H — Vis al historik
- Ctrl+Shift+Del — Ryd data
- Ctrl+O — Åbn fil
- Ctrl+S — Gem side som
- Ctrl+P — Udskriv
- Ctrl+I — Sideoplysninger
- Ctrl+Shift+S — Tag billede af det synlige område
- Ctrl+J — Downloads
- Ctrl+G — Indstillinger
- F1 — Hjælp

## ADRESSE OG SØGNING
Skriv en adresse til venstre, og tryk på Enter. Uden et skema bestemmer den angivne port protokollen. Hvis
porten mangler eller er ukendt, bruges HTTPS. Tidligere indtastninger findes i rullemenuerne. Tryk på Esc for
at gendanne den aktuelle adresse. Hvis listen er åben, lukker det første tryk på Esc den.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Vælg en søgemaskine under Valgmuligheder → Vælg søgemaskine. Valget gemmes. Skriv i feltet til højre, og tryk
på Enter for at åbne resultaterne i et nyt faneblad.

Hvis det aktive faneblad er tomt, bruger WebScape det til søgeresultater og bogmærker.

Når siden er indlæst, gemmes den endelige adresse efter eventuelle omdirigeringer i historikken.

## FANEBLADE
Ctrl+T åbner et faneblad, Ctrl+W lukker det, og Ctrl+Shift+T genåbner det senest lukkede faneblad. Ctrl+klik
åbner et link i et nyt faneblad.

Træk et faneblad til venstre eller højre for at flytte det. Et klik med midterknappen lukker det. I
indstillingerne kan du også vælge at lukke med dobbeltklik.

Højreklik på et faneblad for at kopiere sidens titel eller adresse.

## BEHOLDER
**Fil → Ny beholder → Tilføj ny beholder…**

Ctrl+T åbner et faneblad i Default. Links åbnes i samme beholder. Højreklik på et link for at vælge en
anden. Hver beholder har egne login, webstedsdata, historik og proxyindstillinger. Bogmærker og regler for
netværksbeskyttelse er fælles. Dobbeltklik på navnet i statuslinjen for at ændre proxyen. Default vises ikke
der.

Ctrl+Shift+T genåbner det senest lukkede faneblad i den aktuelle container.

**Åbn link i et nyt faneblad i en beholder** → [Beholder]

## VIS
**Vis → Vis kun som tekst**

Valget gælder det aktuelle domæne. Vælg standardtilstanden i indstillingerne. Du kan udfylde og sende
formularer, der ikke kræver JavaScript. Lyden er slået fra. I teksttilstand vises billeder som links.

Ctrl+M slår lyden fra eller til på det aktive faneblad. MUT viser, at lyden er slået fra.

Zoomniveauet gemmes for det aktuelle domæne. Underdomæner bruger det samme niveau, medmindre du vælger et
andet for dem.

Vis → Sidestil
Browseren husker den valgte stil for sider på samme domæne med samme udvalg af stilarter. Deaktivering af
stilarter er midlertidig.

**SKÆRMBILLEDER**

Brug menuen Funktioner til at tage et billede af det synlige område (Ctrl+Shift+S), hele siden eller hele
browservinduet. Vælg format og placering i Windows-dialogen.

## REDIGER
Ctrl+F søger på siden, og F3 går til næste resultat.
Forskel på store og små bogstaver · Kun hele ord · Regulært udtryk

## NETVÆRK OG INDSTILLINGER
Statuslinjen viser indlæsning og linkets adresse under markøren. Netværksloggen viser blokerede anmodninger. I
netværksundtagelser kan du tillade domæner for det aktuelle websted.

Du kan følge links og åbne søgeresultater på andre websteder uden at tilføje en undtagelse. Sidens egne
anmodninger til andre domæner blokeres stadig. Markér denne indstilling for også at blokere de links, du
følger.

**Ctrl+G → Generelt → Bloker også brugerstyret navigation til andre domæner**

**Funktioner → Netværksundtagelser**

- Blokerede anmodninger → Tillad udvalgte domæner
- Tilladte domæner → Tilføj `*` · Redigér (F2) · Fjern undtagelsen

En stjerne (`*`) giver det aktuelle websted adgang til alle domæner, også i baggrunden. Tillad kun de
nødvendige domæner for at begrænse adgangen. Tryk på F2 for at redigere den valgte undtagelse.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Domænegrupper**

Tilføj → example.org, example.net

Domæner i samme gruppe kan hente indhold fra hinanden. Med `*` kan hvert angivet websted hente indhold fra
alle domæner. Angiv mindst ét domænenavn.

Valgmuligheder → Aktivér JavaScript · Tillad cookies

- Fil → Arbejd offline
- Funktioner → Opdater filterlister nu

**Funktioner → Netværkslog**

- F9 — Sæt på pause · Alt+F7 — Genindlæs fra starten · F7 — Genindlæs slutningen af loggen
- Ctrl+Shift+L — Tekstombrydning · Ctrl+M — Kopiér filsti
- Ctrl+Shift+T — Altid øverst · Ctrl+U — Åbn med
- Ctrl+J — Kopiér filnavn · Ctrl+K — Kopiér mappesti

## INDSTILLINGER
Ctrl+G åbner indstillingerne. Under Generelt kan du vise det aktive faneblads titel med fed skrift og bruge
Windows’ udskriftsdialog i stedet for en forhåndsvisning.

**Udvidelser og undtagelser fra domæne**

En fyldt boks arver indstilling fra moders domæne eller standard.

Genstart WebScape, når du har ændret proxyindstillingerne.

## HISTORIK
- Ctrl+Shift+H — Vis al historik
- Ctrl+Shift+Del — Ryd data
- Ctrl+Shift+T — Genåbn lukket faneblad
- Historik → Senest lukkede faneblade → Gendan alle faneblade

Med Ctrl+Shift+Del sletter du de valgte data i alle beholdere. Vælg en enkelt beholder under Ctrl+G →
Historik.

Statuslinjen viser den samlede cachestørrelse for alle beholdere. Dobbeltklik på størrelsen for kun at rydde
den aktive beholders cache.

I indstillingerne for historik kan du vælge, hvor mange besøgte sider og lukkede faneblade der vises i menuen.

Under Historik kan du slette historik, cookies og gemte formulardata hver for sig. Du kan slå formularforslag
og automatisk fuldførelse af adresser og søgninger fra uafhængigt af hinanden. Forslagene indeholder ikke
adgangskoder. Når du sletter cookies, skal du muligvis logge ind på nogle websteder igen.

## UNDERSTØTTEDE PROTOKOLLER
HTTP, HTTPS, Gopher, Gopher over TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Med FTP, FTPS, SFTP, FSP og WebDAV kan du gennemse mapper og hente filer. Du har kun læseadgang. Ved TFTP skal
du angive hele filstien. Afslut adressen med en skråstreg for at hente en hel mappe via SCP.

**Eksempler på adresser**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-MAIL · NNTP**

Vælg først en mappe, hvis du bruger IMAP eller IMAPS. Ulæste beskeder forbliver ulæste på serveren. Klik på en
besked for at læse den som med POP3 eller POP3S. Åbn et NNTP-indlæg fra listen. Klik på linket til en
vedhæftet fil for at hente den.

## DOWNLOADS
Skriver du en filadresse, bliver den stående i adresselinjen under overførslen. Henter du filen via et link,
bliver sidens adresse stående.

Hvis en fil hentes i baggrunden, vises dialogboksen til lagring først, når du vælger fanebladet. Når du
gendanner et faneblad, bliver du ikke bedt om at gemme filen igen, hvis overførslen står som fuldført i
historikken. Tryk på F5 på fanebladet med filadressen for at hente den igen.

Vælg placering for hver hentning. Ctrl+J åbner listen over hentede filer. En fil bliver på disken, når dens
post fjernes.

Du kan også trække et billede fra siden til en mappe i Stifinder.

## BOGMÆRKER
Ctrl+D tilføjer et bogmærke. Bogmærker kan ordnes i mapper eller importeres fra Firefox.

Statuslinjen viser FAV, når hele sidens adresse inklusive protokol og forespørgsel svarer til et bogmærke.

**Bogmærker → Føj et feed til bogmærker**

Vælg et af sidens RSS- eller Atom-feeds. Skift af teksttilstand genindlæser ikke det åbne feed.

**Bogmærker → Håndter bogmærker** (Ctrl+Shift+B)

- Fil → Åbn (Enter) · Nyt bogmærke (Ctrl+N) · Ny mappe (Ctrl+Shift+N)
- Fil → Importér (Ctrl+I) — XML · ZIP · JSON (Firefox) · Genveje
- Fil → Eksportér (Ctrl+E) — XML · ZIP · Genveje
- Fil → Importér mappe (Ctrl+Shift+I) · Eksportér til mappe (Ctrl+Shift+E)
- Rediger → Omdøb (F2) · Flyt · Slet (Del) · Fjern dubletter
- Vis → Genindlæs (F5) · Opdater (Ctrl+F5) · Stop opdatering (Esc)

Genveje — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 genindlæser bogmærkelisten. Ctrl+F5 opdaterer titlerne på de valgte bogmærker og gemmer de endelige
adresser efter omdirigeringer. Et almindeligt besøg ændrer ikke bogmærkets adresse. Esc annullerer en
igangværende redigering eller trækhandling. Ellers stopper Esc opdateringen.

Dobbeltklik et vilkårligt sted på rækken for at åbne et bogmærke. Når du rydder historikken, bevares antal
besøg og tidspunktet for sidste besøg for hvert bogmærke. Hvis tidspunktet for det seneste besøg er ukendt, er
feltet tomt. For mapper er begge felter tomme.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Beholder · Proxyindstillinger
  - Adresselinjens historik · Søgehistorik
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bogmærker
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Browserhistorik
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Downloadhistorik
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Webstedsdata
  - `FormHistory.dat` — Gemte formulardata
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Krypteret kopi af sessionscookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netværkslog

Default → `<id> = 0`

## LICENS
WebScape er tilgængeligt under [MIT-licensen](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
