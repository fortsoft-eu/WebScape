# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · **Gaeilge** ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

Is brabhsálaí do Windows é WebScape a bhfuil cluaisíní, scagairí ábhair agus mód téacs ann. Is féidir leat
eolairí cianda a bhrabhsáil agus comhaid a íoslódáil freisin. Taispeánann sé fothaí RSS agus Atom freisin.

## PRÓTACAIL A DTACAÍTEAR LEO
HTTP, HTTPS, Gopher, Gopher thar TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## RIACHTANAIS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## TIOMSÚ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Suiteáil na huirlisí chun feidhmchláir deisce a fhorbairt in C++. Oscail an réiteach in Visual Studio agus
atóg é. Íoslódáiltear spleáchais atá ar iarraidh go huathoibríoch.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SONRAÍ SÁBHÁILTE
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Sainroghanna
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grúpaí fearann, socruithe suíomhanna agus cluaisíní sábháilte
- `%APPDATA%\FortSoft\WebScape\favorites.xml` — Leabharmharcanna
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Stair bhrabhsála
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Stair na n-íoslódálacha
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Sonraí suíomhanna
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Cóip chriptithe d’fhianáin seisiúin
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Loga líonra

## CEADÚNAS
Tá WebScape ar fáil faoin [gceadúnas MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
