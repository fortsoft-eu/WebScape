# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) ·
[Hrvatski](README.hr-HR.md) · [Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) ·
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · **Српски** ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape је веб-прегледач за Windows са језичцима, филтерима садржаја и текстуалним режимом. Омогућава и
преглед удаљених директоријума и преузимање датотека. Приказује и RSS и Atom канале.

## ПОДРЖАНИ ПРОТОКОЛИ
HTTP, HTTPS, Gopher, Gopher преко TLS-а (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ОБЕЛЕЖИВАЧИ
**Обележивачи → Управљај обележивачима** (Ctrl+Shift+B)

- Датотека → Отвори (Enter) · Нови обележивач (Ctrl+N) · Нова фасцикла (Ctrl+Shift+N)
- Датотека → Увези (Ctrl+I) — XML · ZIP · JSON (Firefox) · Пречице
- Датотека → Извези (Ctrl+E) — XML · ZIP · Пречице
- Датотека → Увези фасциклу (Ctrl+Shift+I) · Извези у фасциклу (Ctrl+Shift+E)
- Уређивање → Преименуј (F2) · Премести · Избриши (Del) · Уклони дупликате
- Приказ → Поново учитај (F5) · Ажурирај (Ctrl+F5) · Заустави ажурирање (Esc)

Пречице — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 поново учитава стабло из датотеке `bookmarks.xml`. Ctrl+F5 ажурира наслове и адресе изабраних обележивача
подацима са веба. Esc отказује уређивање или превлачење које је у току. У супротном зауставља ажурирање.

Да бисте отворили обележивач, двапут кликните било где у његовом реду. Подаци у колонама „Посете“ и „Последња
посета“ потичу из историје прегледања профила. WebScape их чува у датотеци `bookmarks.xml` па остају сачувани
и након брисања историје. Ако време последње посете није познато, одговарајуће поље остаје празно. За фасцикле
су оба поља празна.

Колоне „Додато“ и „Последње ажурирање“ односе се и на обележиваче и на фасцикле. Када преименујете обележивач,
промените му адресу или га успешно ажурирате, мења се време последњег ажурирања обележивача и фасцикле у којој
се налази. То важи и ако наслов и адреса након ажурирања остану исти. Посета страници не мења то време. Време
ажурирања фасцикле мења се и када је преименујете или преместите, додате ставку директно у њу или уклоните
ставку директно из ње.

Ако у старијој XML датотеци недостаје датум прављења или ажурирања, WebScape користи датум и време последње
измене датотеке. Сви датуми се приказују по локалном времену и на изабраном језику интерфејса. При извозу у
XML чувају се датуми и број посета.

## ЗАХТЕВИ
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ПРЕВОЂЕЊЕ ПРОГРАМА
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Инсталирајте алатке за развој стоних апликација на језику C++. Отворите решење у програму Visual Studio и
поново га изградите. Зависности које недостају преузимају се аутоматски.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## САЧУВАНИ ПОДАЦИ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Подешавања
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Групе домена, подешавања сајтова и сачувани језичци
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Обележивачи
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Историја прегледања
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Историја преузимања
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Подаци сајтова
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Шифрована копија колачића сесије
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Мрежни дневник

## ЛИЦЕНЦА
WebScape је доступан под [лиценцом MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
