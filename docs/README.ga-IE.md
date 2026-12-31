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

## LEABHARMHARCANNA
**Leabharmharcanna → Bainistigh Leabharmharcanna** (Ctrl+Shift+B)

- Comhad → Oscail (Enter) · Leabharmharc nua (Ctrl+N) · Fillteán nua (Ctrl+Shift+N)
- Comhad → Iompórtáil (Ctrl+I) — XML · ZIP · JSON (Firefox) · Aicearraí
- Comhad → Easpórtáil (Ctrl+E) — XML · ZIP · Aicearraí
- Comhad → Iompórtáil fillteán (Ctrl+Shift+I) · Easpórtáil chuig fillteán (Ctrl+Shift+E)
- Eagar → Athainmnigh (F2) · Bog · Scrios (Del) · Bain dúblaigh
- Amharc → Athlódáil (F5) · Nuashonraigh (Ctrl+F5) · Stop an nuashonrú (Esc)

Aicearraí — .url, .website, .lnk, .webloc, .inetloc, .desktop

Athlódálann F5 an crann ó `bookmarks.xml`. Nuashonraíonn Ctrl+F5 teidil agus seoltaí na leabharmharcanna
roghnaithe le sonraí ón nGréasán. Cealaíonn Esc eagarthóireacht nó tarraingt atá ar siúl. Seachas sin, stopann
Esc an nuashonrú.

Cliceáil faoi dhó áit ar bith ar ró leabharmhairc chun é a oscailt. Is ó stair bhrabhsála na próifíle a
thagann na sonraí sna colúin Cuairteanna agus Cuairt dheireanach. Sábhálann WebScape iad in `bookmarks.xml`,
mar sin coinnítear iad fiú má ghlanann tú an stair. Mura bhfuil am na cuairte deireanaí ar eolas, fágtar an
réimse sin bán. Bíonn an dá réimse bán i gcás fillteán.

Baineann na colúin Dáta curtha leis agus Nuashonrú deireanach le leabharmharcanna agus le fillteáin araon. Má
athraíonn tú ainm nó seoladh leabharmhairc nó má éiríonn leat é a nuashonrú, athraíonn am an nuashonraithe
dheireanaigh don leabharmharc agus don fhillteán ina bhfuil sé. Tarlaíonn sé seo fiú má fhanann an teideal
agus an seoladh mar a bhí siad tar éis an nuashonraithe. Ní athraíonn an t-am sin nuair a thugann tú cuairt ar
an leathanach. Athraíonn am nuashonraithe fillteáin freisin má athainmníonn tú é, má bhogann tú é, má
chuireann tú mír go díreach ann nó má bhaineann tú mír go díreach as.

Má tá dáta cruthaithe nó nuashonraithe ar iarraidh i seanchomhad XML, úsáideann WebScape an dáta agus an t-am
a athraíodh an comhad go deireanach. Taispeántar na dátaí go léir de réir an ama áitiúil agus i dteanga
roghnaithe an chomhéadain. Coinnítear na dátaí agus líon na gcuairteanna nuair a easpórtálann tú go XML.

## RIACHTANAIS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## TIOMSÚ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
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
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Leabharmharcanna
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Stair bhrabhsála
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Stair na n-íoslódálacha
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Sonraí suíomhanna
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Cóip chriptithe d’fhianáin seisiúin
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Loga líonra

## CEADÚNAS
Tá WebScape ar fáil faoin [gceadúnas MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
