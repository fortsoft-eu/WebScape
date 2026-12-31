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
**Беларуская** · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape — браўзер для Windows з карткамі, фільтрамі змесціва і тэкставым рэжымам. Таксама можна праглядаць
каталогі на аддаленых серверах і спампоўваць файлы. Браўзер таксама паказвае стужкі RSS і Atom.

## ПАДТРЫМАНЫЯ ПРАТАКОЛЫ
HTTP, HTTPS, Gopher, Gopher праз TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ЗАКЛАДКІ
**Закладкі → Кіраванне закладкамі** (Ctrl+Shift+B)

- Файл → Адкрыць (Enter) · Новая закладка (Ctrl+N) · Новая папка (Ctrl+Shift+N)
- Файл → Імпартаваць (Ctrl+I) — XML · ZIP · JSON (Firefox) · Цэтлікі
- Файл → Экспартаваць (Ctrl+E) — XML · ZIP · Цэтлікі
- Файл → Імпартаваць папку (Ctrl+Shift+I) · Экспартаваць у папку (Ctrl+Shift+E)
- Праўка → Перайменаваць (F2) · Перамясціць · Выдаліць (Del) · Выдаліць дублікаты
- Прагляд → Перазагрузіць (F5) · Абнавіць (Ctrl+F5) · Спыніць абнаўленне (Esc)

Цэтлікі — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 нанова загружае дрэва з файла `bookmarks.xml`. Ctrl+F5 абнаўляе назвы і адрасы выбраных закладак паводле
звестак з сайтаў. Esc скасоўвае рэдагаванне або перацягванне. Калі ніводнае з гэтых дзеянняў не выконваецца,
Esc спыняе абнаўленне.

Каб адкрыць закладку, двойчы пстрыкніце ў любым месцы яе радка. Звесткі ў слупках «Наведванні» і «Апошняе
наведванне» паходзяць з гісторыі прагляду ў гэтым профілі. WebScape запісвае іх у файл `bookmarks.xml`, таму
яны захоўваюцца і пасля ачысткі гісторыі. Калі час апошняга наведвання невядомы, адпаведнае поле застаецца
пустым. Для папак абодва палі пустыя.

Слупкі «Дададзена» і «Апошняе абнаўленне» датычацца як закладак, так і папак. Калі вы пераймяноўваеце
закладку, змяняеце яе адрас або паспяхова абнаўляеце яе, змяняецца час апошняга абнаўлення і закладкі, і
папкі, у якой яна знаходзіцца. Гэта адбываецца, нават калі пасля абнаўлення назва і адрас засталіся ранейшымі.
Наведванне старонкі не змяняе гэты час. Час абнаўлення папкі змяняецца таксама тады, калі вы пераймяноўваеце
ці перамяшчаеце папку, дадаяце элемент непасрэдна ў яе або выдаляеце элемент непасрэдна з яе.

Калі ў старым файле XML няма даты стварэння або абнаўлення, WebScape выкарыстоўвае дату і час апошняй змены
файла. Усе даты паказваюцца паводле мясцовага часу і на выбранай мове інтэрфейсу. Пры экспарце ў XML
захоўваюцца даты і колькасць наведванняў.

## ПАТРАБАВАННІ
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ЗБОРКА
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Усталюйце сродкі распрацоўкі настольных праграм на C++. Адкрыйце рашэнне ў Visual Studio і збярыце яго нанова.
Адсутныя залежнасці будуць спампаваны аўтаматычна.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ЗАХАВАНЫЯ ДАНЫЯ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Налады
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Групы даменаў, налады сайтаў і захаваныя карткі
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Закладкі
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Гісторыя прагляду
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Гісторыя спамповак
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Даныя сайтаў
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Зашыфраваная копія файлаў cookie сеанса
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Сеткавы журнал

## ЛІЦЭНЗІЯ
WebScape даступны на ўмовах [ліцэнзіі MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
