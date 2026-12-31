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
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · **Македонски** ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape е прелистувач за Windows со јазичиња, филтри за содржина и текстуален режим. Овозможува и преглед на
оддалечени директориуми и преземање датотеки. Ги прикажува и каналите RSS и Atom.

## ПОДДРЖАНИ ПРОТОКОЛИ
HTTP, HTTPS, Gopher, Gopher преку TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ОБЕЛЕЖУВАЧИ
**Обележувачи → Управувај со обележувачите** (Ctrl+Shift+B)

- Датотека → Отвори (Enter) · Нов обележувач (Ctrl+N) · Нова папка (Ctrl+Shift+N)
- Датотека → Увези (Ctrl+I) — XML · ZIP · JSON (Firefox) · Кратенки
- Датотека → Извези (Ctrl+E) — XML · ZIP · Кратенки
- Датотека → Увези папка (Ctrl+Shift+I) · Извези во папка (Ctrl+Shift+E)
- Уредување → Преименувај (F2) · Премести · Избриши (Del) · Отстрани дупликати
- Поглед → Вчитај повторно (F5) · Ажурирај (Ctrl+F5) · Запри ажурирање (Esc)

Кратенки — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 повторно го вчитува стеблото од датотеката `bookmarks.xml`. Ctrl+F5 ги ажурира насловите и адресите на
избраните обележувачи со податоци од веб-страниците. Esc го откажува тековното уредување или влечење. Инаку го
запира ажурирањето.

За да отворите обележувач, кликнете двапати каде било во неговиот ред. Податоците во колоните „Посети“ и
„Последна посета“ се преземаат од историјата на прелистување на профилот. WebScape ги зачувува во датотеката
`bookmarks.xml`, па остануваат зачувани и откако ќе ја избришете историјата. Ако времето на последната посета
не е познато, соодветното поле останува празно. Кај папките и двете полиња се празни.

Колоните „Додадено“ и „Последно ажурирање“ важат и за обележувачите и за папките. Кога ќе преименувате
обележувач, ќе му ја промените адресата или успешно ќе го ажурирате, се менува времето на последното ажурирање
и на обележувачот и на папката во која се наоѓа. Ова важи и кога насловот и адресата ќе останат исти по
ажурирањето. Посетата на страницата не го менува ова време. Времето на ажурирање на папката се менува и кога
ќе ја преименувате или преместите, ќе додадете ставка директно во неа или ќе отстраните ставка директно од
неа.

Ако во постара XML-датотека недостига датумот на создавање или ажурирање, WebScape ги користи датумот и
времето на последната измена на датотеката. Сите датуми се прикажуваат според локалното време и на избраниот
јазик на интерфејсот. При извоз во XML се зачувуваат датумите и бројот на посети.

## БАРАЊА
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## КОМПАЈЛИРАЊЕ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Инсталирајте ги алатките за развој на десктоп-апликации во C++. Отворете го решението во Visual Studio и
изградете го повторно. Зависностите што недостасуваат се преземаат автоматски.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ЗАЧУВАНИ ПОДАТОЦИ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Поставки
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Групи домени, поставки за сајтовите и зачувани јазичиња
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Обележувачи
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Историја на прелистување
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Историја на преземања
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Податоци за сајтовите
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Шифрирана копија на колачињата за сесијата
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Мрежен дневник

## ЛИЦЕНЦА
WebScape е достапен под [лиценцата MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
