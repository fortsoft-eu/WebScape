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
[Беларуская](README.be-BY.md) · **Български** · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape е браузър за Windows с раздели, филтри за съдържание и текстов режим. Позволява също преглед на
отдалечени директории и изтегляне на файлове. Браузърът показва и емисии RSS и Atom.

## ПОДДЪРЖАНИ ПРОТОКОЛИ
HTTP, HTTPS, Gopher, Gopher през TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ОТМЕТКИ
**Отметки → Управление на отметки** (Ctrl+Shift+B)

- Файл → Отваряне (Enter) · Нова отметка (Ctrl+N) · Нова папка (Ctrl+Shift+N)
- Файл → Импортиране (Ctrl+I) — XML · ZIP · JSON (Firefox) · Преки пътища
- Файл → Експортиране (Ctrl+E) — XML · ZIP · Преки пътища
- Файл → Импортиране на папка (Ctrl+Shift+I) · Експортиране в папка (Ctrl+Shift+E)
- Редактиране → Преименуване (F2) · Преместване · Изтриване (Del) · Премахване на дубликати
- Изглед → Презареждане (F5) · Актуализиране (Ctrl+F5) · Спиране на актуализирането (Esc)

Преки пътища — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 презарежда дървото от файла `bookmarks.xml`. Ctrl+F5 актуализира заглавията и адресите на избраните отметки
с данни от сайтовете. Esc отменя текущото редактиране или плъзгане. В останалите случаи спира актуализирането.

За да отворите отметка, щракнете двукратно където и да е върху нейния ред. Данните в колоните „Посещения“ и
„Последно посещение“ идват от историята на сърфирането в профила. WebScape ги записва във файла
`bookmarks.xml`, така че се запазват и след изчистване на историята. Ако часът на последното посещение е
неизвестен, съответното поле остава празно. За папките и двете полета са празни.

Колоните „Добавено“ и „Последна актуализация“ се отнасят както за отметките, така и за папките. Когато
преименувате отметка, промените адреса ѝ или я актуализирате успешно, се променя времето на последната
актуализация както на отметката, така и на папката, която я съдържа. Това важи и когато заглавието и адресът
останат същите след актуализацията. Посещението на страницата не променя това време. Времето на актуализация
на папката се променя и когато я преименувате или преместите, добавите елемент пряко в нея или премахнете
елемент пряко от нея.

Ако в по-стар XML файл липсва дата на създаване или актуализация, WebScape използва датата и часа на
последната промяна на файла. Всички дати се показват по местно време и на избрания език на интерфейса. При
експортиране в XML се запазват датите и броят на посещенията.

## ИЗИСКВАНИЯ
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## КОМПИЛИРАНЕ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Инсталирайте инструментите за разработка на настолни приложения на C++. Отворете решението във Visual Studio и
го компилирайте отново. Липсващите зависимости се изтеглят автоматично.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ЗАПАЗЕНИ ДАННИ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Настройки
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Групи домейни, настройки за сайтовете и запазени раздели
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Отметки
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — История на сърфирането
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — История на изтеглянията
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Данни за сайтовете
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Шифровано копие на сесийните бисквитки
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Мрежов дневник

## ЛИЦЕНЗ
WebScape се предлага под [лиценза MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
