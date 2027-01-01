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
- Ctrl+N — Nytt fönster
- Alt+Left — Tillbaka
- Alt+Right — Framåt
- Alt+Up — En nivå upp
- Ctrl+Alt+Up — En nivå upp (Ny flik)
- F5 / Ctrl+R — Uppdatera
- Ctrl+F5 / Ctrl+Shift+R — Tvinga omladdning
- Esc — Stopp
- Alt+Home — Hem
- Ctrl+U — Källkod
- Ctrl+0 — Verklig storlek
- F11 — Helskärm
- F12 — Utvecklarverktyg
- Ctrl+F — Sök
- F3 — Sök nästa
- Shift+F3 — Sök föregående
- Ctrl+D — Bokmärk aktuell flik
- Ctrl+Shift+D — Bokmärk alla flikar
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

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Välj sökmotor under Alternativ → Välj sökmotor. Valet sparas. Skriv sökningen i fältet till höger och tryck på
Enter för att öppna resultaten i en ny flik.

Om den aktiva fliken är tom använder WebScape den för sökresultat och bokmärken.

När sidan har lästs in sparas den slutliga adressen efter eventuella omdirigeringar i historiken.

## FLIKAR
Ctrl+T öppnar en flik, Ctrl+W stänger den och Ctrl+Shift+T öppnar den senast stängda fliken igen. Ctrl+klick
öppnar en länk på en ny flik.

Dra fliken åt vänster eller höger för att flytta den. Ett klick med mittknappen stänger fliken. Du kan även
aktivera stängning med dubbelklick i inställningarna.

Högerklicka på en flik för att kopiera sidans titel eller adress.

## BEHÅLLARE
**Fil → Ny behållare → Lägg till ny behållare…**

Ctrl+T öppnar en flik i Default. Länkar öppnas i samma behållare. Högerklicka på en länk för att välja en
annan. Varje behållare har egna inloggningar, webbplatsdata, historik och proxyinställningar. Bokmärken och
regler för nätverksskydd är gemensamma. Dubbelklicka på namnet i statusfältet för att ändra proxyn. Default
visas inte där.

Ctrl+Shift+T öppnar den senast stängda fliken i den aktuella behållaren igen.

**Öppna länk i ny behållarflik** → [Behållare]

## VISA
**Visa → Visa enbart som text**

Valet gäller den aktuella domänen. Välj standardläge i inställningarna. Du kan fylla i och skicka formulär som
inte kräver JavaScript. Ljudet är avstängt. I textläge visas bilder som länkar.

Ctrl+M slår av eller på ljudet på den aktiva fliken. MUT visar att ljudet är avstängt.

Zoomnivån sparas för den aktuella domänen. Underdomäner använder samma nivå om du inte väljer en annan för
dem.

Visa → Sidstil
Webbläsaren kommer ihåg vald stil för sidor på samma domän med samma uppsättning stilar. Stilar inaktiveras
bara tillfälligt.

**SKÄRMBILDER**

I menyn Verktyg kan du ta en bild av det synliga området (Ctrl+Shift+S), hela sidan eller hela
webbläsarfönstret. Välj format och plats i dialogrutan i Windows.

## REDIGERA
Ctrl+F söker på sidan och F3 går till nästa träff.
Matcha gemener och versaler · Endast hela ord · Reguljärt uttryck

## NÄTVERKSSKYDD OCH INSTÄLLNINGAR
Statusfältet visar inläsningen och adressen till länken under pekaren. Nätverksloggen visar blockerade
förfrågningar. I nätverksundantagen kan du tillåta domäner för den aktuella webbplatsen.

Du kan följa länkar och öppna sökresultat på andra webbplatser utan att lägga till undantag. Sidans egna
förfrågningar till andra domäner blockeras fortfarande. Markera alternativet för att även blockera länkar du
följer.

**Ctrl+G → Allmänt → Blockera även navigering till andra domäner som användaren startar**

**Verktyg → Nätverksundantag**

- Blokerade förfrågningar → Tillåt utvalda domäner
- Tillåtna domäner → Lägg till `*` · Redigera (F2) · Avlägsna undantag

En asterisk (`*`) ger den aktuella webbplatsen tillgång till alla domäner, även i bakgrunden. Begränsa
åtkomsten genom att bara tillåta de domäner som behövs. Tryck på F2 för att redigera det markerade undantaget.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Domängrupper**

Lägg till → example.org, example.net

Domäner i samma grupp kan hämta innehåll från varandra. Med `*` kan varje angiven webbplats hämta innehåll
från alla domäner. Ange minst ett domännamn.

Alternativ → Aktivera JavaScript · Tillåt kakor

- Fil → Arbeta nedkopplad
- Verktyg → Uppdatera filterlistor nu

**Verktyg → Nätverkslogg**

- F9 — Pausa · Alt+F7 — Läs in från början igen · F7 — Läs in slutet av loggen igen
- Ctrl+Shift+L — Automatiskt radbyte · Ctrl+M — Kopiera filsökväg
- Ctrl+Shift+T — Alltid överst · Ctrl+U — Öppna med
- Ctrl+J — Kopiera filnamn · Ctrl+K — Kopiera mappsökväg

## INSTÄLLNINGAR
Ctrl+G öppnar inställningarna. Under Allmänt kan du visa den aktiva flikens rubrik i fetstil och använda
utskriftsdialogen i Windows i stället för förhandsgranskning.

**Extensioner och domänutskott**

En fylld rutan ärver inställningen från moderdomänen eller standarddomänen.

Starta om WebScape när du har ändrat proxyinställningarna.

## HISTORIK
- Ctrl+Shift+H — Visa all historik
- Ctrl+Shift+Del — Rensa data
- Ctrl+Shift+T — Öppna stängd flik igen
- Historik → Nyligen stängda flikar → Återställ alla flikar

Med Ctrl+Shift+Del raderar du valda data i alla behållare. Välj en enskild behållare under Ctrl+G → Historik.

Statusfältet visar den totala cachestorleken för alla behållare. Dubbelklicka på storleken för att bara tömma
den aktiva behållarens cache.

I historikinställningarna väljer du hur många besökta sidor och stängda flikar som visas i menyn.

Under Historik kan du rensa historik, kakor och sparade formulärdata var för sig. Du kan stänga av
formulärförslag och automatisk komplettering av adresser och sökningar oberoende av varandra. Lösenord ingår
inte i förslagen. Om du tar bort kakor kan du behöva logga in på vissa webbplatser igen.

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

Statusfältet visar FAV när sidans fullständiga adress, inklusive protokoll och frågesträng, motsvarar ett
bokmärke.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Behållare · Proxyinställningar
  - Adressfältets historik · Sökhistorik
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bokmärken
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Webbhistorik
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Nedladdningshistorik
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Webbplatsdata
  - `FormHistory.dat` — Sparade formulärdata
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Krypterad kopia av sessionskakor
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Nätverkslogg

Default → `<id> = 0`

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
