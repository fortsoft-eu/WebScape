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

## PROTOKOLL SOM STÖDS
HTTP, HTTPS, Gopher, Gopher över TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BOKMÄRKEN
**Bokmärken → Hantera bokmärken** (Ctrl+Shift+B)

- Fil → Öppna (Enter) · Nytt bokmärke (Ctrl+N) · Ny mapp (Ctrl+Shift+N)
- Fil → Importera (Ctrl+I) — XML · ZIP · JSON (Firefox) · Genvägar
- Fil → Exportera (Ctrl+E) — XML · ZIP · Genvägar
- Fil → Importera mapp (Ctrl+Shift+I) · Exportera till mapp (Ctrl+Shift+E)
- Redigera → Byt namn (F2) · Flytta · Ta bort (Del) · Ta bort dubbletter
- Visa → Läs in igen (F5) · Uppdatera (Ctrl+F5) · Stoppa uppdatering (Esc)

Genvägar — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 läser in trädet på nytt från `bookmarks.xml`. Ctrl+F5 uppdaterar de markerade bokmärkenas titlar och
adresser med uppgifter från webben. Esc avbryter pågående redigering eller dragning. Annars stoppar Esc
uppdateringen.

Dubbelklicka var som helst på raden för ett bokmärke för att öppna det. Uppgifterna i kolumnerna Besök och
Senaste besök hämtas från profilens webbhistorik. WebScape sparar dem i `bookmarks.xml` så att de finns kvar
när du rensar historiken. Om tiden för det senaste besöket är okänd är fältet tomt. För mappar är båda fälten
tomma.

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
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bokmärken
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Webbhistorik
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Nedladdningshistorik
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Webbplatsdata
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Krypterad kopia av sessionskakor
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Nätverkslogg

## LICENS
WebScape är tillgängligt under [MIT-licensen](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
