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

## SNELTOETSEN
- Ctrl+L — Locatie openen
- Ctrl+K / Ctrl+E — Zoeken
- Ctrl+T — Nieuw tabblad
- Ctrl+W — Tabblad sluiten
- Ctrl+Shift+T — Gesloten tabblad heropenen
- Alt+Up — Eén niveau omhoog
- F5 / Ctrl+R — Vernieuwen
- Ctrl+F5 — Opnieuw laden forceren
- Ctrl+F — Zoeken
- Ctrl+D — Bladwijzer voor huidige tabblad maken
- Ctrl+Shift+B — Bladwijzers beheren
- Ctrl+Shift+H — Alle geschiedenis tonen
- Ctrl+Shift+Del — Gegevens wissen
- Ctrl+O — Bestand openen
- Ctrl+S — Pagina opslaan als
- Ctrl+P — Afdrukken
- Ctrl+I — Pagina-informatie
- Ctrl+Shift+S — Zichtbaar gebied vastleggen
- Ctrl+J — Downloads
- Ctrl+G — Voorkeuren
- F1 — Help

## ADRES EN ZOEKEN
Typ links een adres en druk op Enter. Als u het protocol weglaat, bepaalt de browser het aan de hand van de
poort. Bij een ontbrekende of onbekende poort gebruikt de browser HTTPS. Eerdere invoer staat in de
vervolgkeuzelijsten. Met Esc herstelt u het huidige adres. Als de lijst open is, sluit u deze door eenmaal op
Esc te drukken.

Kies een zoekmachine via Opties → Zoekmachine kiezen. Uw keuze wordt opgeslagen. Typ de zoekopdracht rechts en
druk op Enter om de resultaten in een nieuw tabblad te openen.

Na het laden van de pagina wordt het uiteindelijke adres na eventuele omleidingen in de geschiedenis
opgeslagen.

## TABBLADEN
Ctrl+T opent een tabblad, Ctrl+W sluit het en Ctrl+Shift+T opent het laatst gesloten tabblad opnieuw. Houd
Ctrl ingedrukt terwijl u op een koppeling klikt om deze in een nieuw tabblad te openen.

Klik met de rechtermuisknop op een tabblad om de titel of het adres van de pagina te kopiëren.

## BEELD
**Beeld → Alleen als tekst weergeven**

Deze keuze geldt voor het huidige domein. Kies de standaardmodus in de voorkeuren. U kunt formulieren invullen
en verzenden als er geen JavaScript voor nodig is. Het geluid staat uit. In de tekstmodus verschijnen
afbeeldingen als koppelingen.

Ctrl+M dempt het actieve tabblad of schakelt het geluid weer in. MUT geeft aan dat het geluid is gedempt.

**SCHERMAFBEELDINGEN**

Gebruik het menu Extra om het zichtbare gebied (Ctrl+Shift+S), de volledige pagina of het hele browservenster
vast te leggen. Kies de indeling en locatie in het Windows-dialoogvenster.

## NETWERKBESCHERMING EN VOORKEUREN
De statusbalk toont de laadvoortgang en het doel van de koppeling onder de aanwijzer. Het netwerklogboek toont
geblokkeerde verzoeken. In de netwerkuitzonderingen kunt u domeinen voor de huidige website toestaan. Voeg de
domeinen van de websites aan dezelfde groep toe om verbindingen tussen die websites toe te staan.

- Bestand → Offline werken
- Extra → Filterlijsten nu bijwerken

## VOORKEUREN
Ctrl+G opent de voorkeuren. Onder Algemeen kunt u de titel van het actieve tabblad vet weergeven en het
Windows-afdrukvenster gebruiken in plaats van het afdrukvoorbeeld.

**Uitbreidingen en domein-excepties**

Een ingevuld vak erfde de instelling van het moederdomein of de standaard.

Kies in de instellingen voor geschiedenis hoeveel bezochte pagina’s en gesloten tabbladen het menu toont.

Start WebScape opnieuw nadat u de proxyinstellingen hebt gewijzigd.

## ONDERSTEUNDE PROTOCOLLEN
HTTP, HTTPS, Gopher, Gopher via TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Met FTP, FTPS, SFTP, FSP en WebDAV kunt u door mappen bladeren en bestanden downloaden. U hebt alleen
leestoegang. Geef voor TFTP het volledige bestandspad op. Sluit het adres af met een schuine streep om een
hele map via SCP te downloaden.

**Voorbeeldadressen**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-MAIL · NNTP**

Kies bij IMAP of IMAPS eerst een map. Ongelezen berichten blijven op de server als ongelezen gemarkeerd. Klik
net als bij POP3 of POP3S op een bericht om het te lezen. Open een NNTP-artikel uit de lijst. Klik op de
koppeling van een bijlage om deze te downloaden.

## DOWNLOADS
Als u een bestandsadres invoert, blijft dat tijdens de download in de adresbalk staan. Bij een download via
een koppeling blijft het adres van de pagina staan.

Als een download op de achtergrond begint, verschijnt het opslagvenster pas wanneer u het tabblad selecteert.
Bij het herstellen van een tabblad vraagt WebScape niet opnieuw om het bestand op te slaan als de
downloadgeschiedenis een voltooide download voor dit adres bevat. Druk op F5 in het tabblad met het
bestandsadres om het bestand opnieuw te downloaden.

Kies voor elke download een bestemming. Ctrl+J opent het downloadbeheer. Als u een vermelding verwijdert,
blijft het bestand op de schijf staan.

U kunt een afbeelding ook van de pagina naar een map in Verkenner slepen.

## BLADWIJZERS
Ctrl+D voegt een bladwijzer toe. U kunt bladwijzers in mappen ordenen of uit een Firefox-reservekopie
importeren.

**Bladwijzers → Feed aan bladwijzers toevoegen**

Kies een van de RSS- of Atom-feeds die de pagina aanbiedt. Bij het wisselen van tekstmodus wordt de geopende
feed niet opnieuw geladen.

**Bladwijzers → Bladwijzers beheren** (Ctrl+Shift+B)

- Bestand → Openen (Enter) · Nieuwe bladwijzer (Ctrl+N) · Nieuwe map (Ctrl+Shift+N)
- Bestand → Importeren (Ctrl+I) — XML · ZIP · JSON (Firefox) · Snelkoppelingen
- Bestand → Exporteren (Ctrl+E) — XML · ZIP · Snelkoppelingen
- Bestand → Map importeren (Ctrl+Shift+I) · Naar map exporteren (Ctrl+Shift+E)
- Bewerken → Naam wijzigen (F2) · Verplaatsen · Verwijderen (Del) · Duplicaten verwijderen
- Beeld → Opnieuw laden (F5) · Bijwerken (Ctrl+F5) · Bijwerken stoppen (Esc)

Snelkoppelingen — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 laadt de lijst met bladwijzers opnieuw. Ctrl+F5 werkt de titels van de geselecteerde bladwijzers bij en
slaat na omleidingen de uiteindelijke adressen op. Een gewoon bezoek wijzigt het adres van de bladwijzer niet.
Esc annuleert het bewerken of slepen. Anders stopt Esc het bijwerken.

Dubbelklik ergens op de rij van een bladwijzer om deze te openen. Bij het wissen van de geschiedenis blijven
het aantal bezoeken en het tijdstip van het laatste bezoek per bladwijzer bewaard. Als het tijdstip van het
laatste bezoek onbekend is, blijft dat veld leeg. Bij mappen blijven beide velden leeg.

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
  - Geschiedenis van de adresbalk · Zoekgeschiedenis
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bladwijzers
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Browsegeschiedenis
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Downloadgeschiedenis
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Websitegegevens
  - `FormHistory.dat` — Opgeslagen formuliergegevens
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Versleutelde kopie van sessiecookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netwerklogboek

## LICENTIE
WebScape is beschikbaar onder de [MIT-licentie](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
