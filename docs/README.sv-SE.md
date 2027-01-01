# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · **Svenska** ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape är en webbläsare för Windows med flikar, innehållsfilter och textläge. Du kan också bläddra i mappar
på fjärrservrar och hämta filer. WebScape visar även RSS- och Atom-flöden.

## KORTKOMMANDON
- Ctrl+L — Öppna adress
- Ctrl+K / Ctrl+E — Sök
- Ctrl+T — Ny flik
- Ctrl+W — Stäng flik
- Ctrl+Shift+T — Öppna stängd flik igen
- Alt+Up — En nivå upp
- F5 / Ctrl+R — Uppdatera
- Ctrl+F5 — Tvinga omladdning
- Ctrl+F — Sök
- Ctrl+D — Bokmärk aktuell flik
- Ctrl+Shift+B — Hantera bokmärken
- Ctrl+Shift+H — Visa all historik
- Ctrl+Shift+Del — Rensa data
- Ctrl+O — Öppna fil
- Ctrl+S — Spara sida som
- Ctrl+P — Skriv ut
- Ctrl+I — Sidinformation
- Ctrl+Shift+S — Ta bild av synligt område
- Ctrl+J — Hämtningar
- Ctrl+G — Inställningar
- F1 — Hjälp

## ADRESS OCH WEBBSÖKNING
Ange en adress till vänster och tryck på Enter. Om du utelämnar protokollet väljer webbläsaren det utifrån
porten. Om porten saknas eller är okänd används HTTPS. Tidigare inmatningar finns i listrutorna. Esc
återställer den aktuella adressen. Om listan är öppen stängs den första gången du trycker på Esc.

Välj sökmotor under Alternativ → Välj sökmotor. Valet sparas. Skriv sökningen i fältet till höger och tryck på
Enter för att öppna resultaten i en ny flik.

När sidan har lästs in sparas den slutliga adressen efter eventuella omdirigeringar i historiken.

## FLIKAR
Ctrl+T öppnar en flik, Ctrl+W stänger den och Ctrl+Shift+T öppnar den senast stängda fliken igen. Ctrl+klick
öppnar en länk på en ny flik.

Högerklicka på en flik för att kopiera sidans titel eller adress.

## VISA
**Visa → Visa enbart som text**

Valet gäller den aktuella domänen. Välj standardläge i inställningarna. Du kan fylla i och skicka formulär som
inte kräver JavaScript. Ljudet är avstängt. I textläge visas bilder som länkar.

Ctrl+M slår av eller på ljudet på den aktiva fliken. MUT visar att ljudet är avstängt.

**SKÄRMBILDER**

I menyn Verktyg kan du ta en bild av det synliga området (Ctrl+Shift+S), hela sidan eller hela
webbläsarfönstret. Välj format och plats i dialogrutan i Windows.

## NÄTVERKSSKYDD OCH INSTÄLLNINGAR
Statusfältet visar inläsningen och adressen till länken under pekaren. Nätverksloggen visar blockerade
förfrågningar. I nätverksundantagen kan du tillåta domäner för den aktuella webbplatsen. Lägg till
webbplatsernas domäner i samma grupp för att tillåta anslutningar mellan dem.

- Fil → Arbeta nedkopplad
- Verktyg → Uppdatera filterlistor nu

## INSTÄLLNINGAR
Ctrl+G öppnar inställningarna. Under Allmänt kan du visa den aktiva flikens rubrik i fetstil och använda
utskriftsdialogen i Windows i stället för förhandsgranskning.

**Extensioner och domänutskott**

En fylld rutan ärver inställningen från moderdomänen eller standarddomänen.

I historikinställningarna väljer du hur många besökta sidor och stängda flikar som visas i menyn.

Starta om WebScape när du har ändrat proxyinställningarna.

## PROTOKOLL SOM STÖDS
HTTP, HTTPS, Gopher, Gopher över TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Med FTP, FTPS, SFTP, FSP och WebDAV kan du bläddra i mappar och hämta filer. Du har bara läsbehörighet. Ange
hela sökvägen till filen för TFTP. Avsluta adressen med ett snedstreck för att hämta en hel mapp via SCP.

**Exempel på adresser**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-POST · NNTP**

Välj först en mapp om du använder IMAP eller IMAPS. Olästa meddelanden förblir olästa på servern. Klicka på
ett meddelande för att läsa det som med POP3 eller POP3S. Öppna ett NNTP-inlägg i listan. Klicka på länken
till en bilaga för att hämta den.

## HÄMTNINGAR
Om du anger en filadress står den kvar i adressfältet under hämtningen. Om du hämtar via en länk står sidans
adress kvar.

Om hämtningen startar i bakgrunden visas dialogrutan för att spara filen först när du väljer fliken. När en
flik återställs får du ingen ny fråga om att spara filen om hämtningshistoriken visar att hämtningen
slutfördes. Tryck på F5 på fliken med filadressen för att hämta filen igen.

Välj var varje fil ska sparas. Ctrl+J öppnar filhämtningarna. Om du tar bort en post ligger filen kvar på
disken.

Du kan också dra en bild från sidan till en mapp i Utforskaren.

## BOKMÄRKEN
Ctrl+D lägger till ett bokmärke. Ordna bokmärken i mappar eller importera en säkerhetskopia från Firefox.

**Bokmärken → Lägg till ett flöde som bokmärke**

Välj ett av sidans RSS- eller Atom-flöden. Det öppna flödet läses inte in på nytt när du byter textläge.

**Bokmärken → Hantera bokmärken** (Ctrl+Shift+B)

- Fil → Öppna (Enter) · Nytt bokmärke (Ctrl+N) · Ny mapp (Ctrl+Shift+N)
- Fil → Importera (Ctrl+I) — XML · ZIP · JSON (Firefox) · Genvägar
- Fil → Exportera (Ctrl+E) — XML · ZIP · Genvägar
- Fil → Importera mapp (Ctrl+Shift+I) · Exportera till mapp (Ctrl+Shift+E)
- Redigera → Byt namn (F2) · Flytta · Ta bort (Del) · Ta bort dubbletter
- Visa → Läs in igen (F5) · Uppdatera (Ctrl+F5) · Stoppa uppdatering (Esc)

Genvägar — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 läser in bokmärkeslistan på nytt. Ctrl+F5 uppdaterar rubrikerna för valda bokmärken och sparar de slutliga
adresserna efter omdirigeringar. Ett vanligt besök ändrar inte bokmärkets adress. Esc avbryter pågående
redigering eller dragning. Annars stoppar Esc uppdateringen.

Dubbelklicka var som helst på raden för ett bokmärke för att öppna det. När du rensar historiken behålls
antalet besök och tiden för det senaste besöket för varje bokmärke. Om tiden för det senaste besöket är okänd
är fältet tomt. För mappar är båda fälten tomma.

Kolumnerna Tillagd och Senast uppdaterad gäller både bokmärken och mappar. När du byter namn på ett bokmärke,
ändrar dess adress eller genomför en lyckad uppdatering ändras tiden för den senaste uppdateringen av både
bokmärket och mappen där det ligger. Det gäller även om titeln och adressen är oförändrade efter
uppdateringen. Ett besök på sidan ändrar inte tiden. Tiden för en mapp ändras också när du byter namn på den,
flyttar den eller lägger till eller tar bort ett objekt direkt i mappen.

Om ett datum för skapande eller uppdatering saknas i en äldre XML-fil använder WebScape den tidpunkt då filen
senast ändrades. Alla datum visas i lokal tid och på det valda gränssnittsspråket. Datum och antal besök
bevaras vid export till XML.

## SYSTEMKRAV
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILERING
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installera verktygen för att utveckla skrivbordsprogram i C++. Öppna lösningen i Visual Studio och bygg om
den. Beroenden som saknas hämtas automatiskt.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SPARADE DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Inställningar
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domängrupper, webbplatsinställningar och sparade flikar
  - Adressfältets historik · Sökhistorik
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bokmärken
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Webbhistorik
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Nedladdningshistorik
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Webbplatsdata
  - `FormHistory.dat` — Sparade formulärdata
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Krypterad kopia av sessionskakor
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Nätverkslogg

## LICENS
WebScape är tillgängligt under [MIT-licensen](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
