# WebScape
**Čeština** · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) ·
[Hrvatski](README.hr-HR.md) · [Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) ·
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je webový prohlížeč pro Windows s panely, filtrováním obsahu a textovým režimem. Umožňuje číst kanály
RSS a Atom, procházet vzdálené adresáře a stahovat soubory.

## PODPOROVANÉ PROTOKOLY
HTTP, HTTPS, Gopher, Gopher přes TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ZÁLOŽKY
**Záložky → Spravovat záložky** (Ctrl+Shift+B)

- Soubor → Otevřít (Enter) · Nová záložka (Ctrl+N) · Nová složka (Ctrl+Shift+N)
- Soubor → Importovat (Ctrl+I) — XML · ZIP · JSON (Firefox) · Zástupci
- Soubor → Exportovat (Ctrl+E) — XML · ZIP · Zástupci
- Soubor → Importovat složku (Ctrl+Shift+I) · Exportovat do složky (Ctrl+Shift+E)
- Úpravy → Přejmenovat (F2) · Přesunout · Odstranit (Del) · Odstranit duplicity
- Zobrazit → Znovu načíst (F5) · Aktualizovat (Ctrl+F5) · Zastavit aktualizaci (Esc)

Zástupci — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 načte strom ze souboru `bookmarks.xml`. Ctrl+F5 aktualizuje názvy a adresy vybraných záložek podle údajů z
webu. Esc zruší probíhající úpravu nebo přetažení. Pokud není co rušit, zastaví aktualizaci.

Záložku otevřete dvojklikem kamkoli na její řádek. Údaje ve sloupcích Počet návštěv a Poslední návštěva
pocházejí z historie prohlížení daného profilu. WebScape je ukládá do souboru `bookmarks.xml`, takže zůstanou
zachovány i po vymazání historie. Pokud čas poslední návštěvy není znám, zůstane příslušné pole prázdné. U
složek jsou obě pole prázdná.

Sloupce Přidáno a Poslední aktualizace se vztahují na záložky i složky. Při přejmenování záložky, změně její
adresy nebo úspěšné aktualizaci se změní čas poslední aktualizace záložky i složky, která ji obsahuje. Platí
to i tehdy, když se při aktualizaci název ani adresa nezmění. Samotná návštěva stránky nemá na tento čas vliv.
U složky se čas změní také při jejím přejmenování nebo přesunutí a při přidání či odebrání položky přímo v
této složce.

Pokud ve starším souboru XML chybí datum vytvoření nebo poslední aktualizace, použije se datum a čas poslední
změny souboru. Všechna data se zobrazují v místním čase a ve zvoleném jazyce rozhraní. Při exportu do XML se
data i počty návštěv zachovají.

## POŽADAVKY
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## SESTAVENÍ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Nainstalujte podporu vývoje desktopových aplikací v C++. Ve Visual Studiu otevřete řešení a zvolte Znovu
sestavit řešení. Chybějící závislosti se stáhnou automaticky.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ULOŽENÁ DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Předvolby
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupiny domén, nastavení webů a uložené panely
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Záložky
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historie prohlížení
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historie stahování
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Data webů
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrovaná kopie relačních cookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Síťový log

## LICENCE
WebScape je dostupný pod [licencí MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
