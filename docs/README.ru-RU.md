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
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · **Русский**

WebScape — браузер для Windows с вкладками, фильтрами содержимого и текстовым режимом. В нём также можно
просматривать удалённые каталоги и скачивать файлы. Браузер также отображает ленты RSS и Atom.

## ПОДДЕРЖИВАЕМЫЕ ПРОТОКОЛЫ
HTTP, HTTPS, Gopher, Gopher через TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ЗАКЛАДКИ
**Закладки → Управление закладками** (Ctrl+Shift+B)

- Файл → Открыть (Enter) · Новая закладка (Ctrl+N) · Новая папка (Ctrl+Shift+N)
- Файл → Импортировать (Ctrl+I) — XML · ZIP · JSON (Firefox) · Ярлыки
- Файл → Экспортировать (Ctrl+E) — XML · ZIP · Ярлыки
- Файл → Импортировать папку (Ctrl+Shift+I) · Экспортировать в папку (Ctrl+Shift+E)
- Правка → Переименовать (F2) · Переместить · Удалить (Del) · Удалить дубликаты
- Вид → Перезагрузить (F5) · Обновить (Ctrl+F5) · Остановить обновление (Esc)

Ярлыки — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 заново загружает дерево из файла `bookmarks.xml`. Ctrl+F5 обновляет названия и адреса выбранных закладок по
данным с сайтов. Esc отменяет текущее редактирование или перетаскивание. В остальных случаях Esc останавливает
обновление.

Чтобы открыть закладку, дважды щёлкните в любом месте её строки. Данные в столбцах «Посещения» и «Последнее
посещение» берутся из истории просмотров профиля. WebScape записывает их в файл `bookmarks.xml`, поэтому они
сохраняются и после очистки истории. Если время последнего посещения неизвестно, соответствующее поле остаётся
пустым. У папок оба поля пусты.

Столбцы «Добавлено» и «Последнее обновление» относятся и к закладкам, и к папкам. При переименовании закладки,
изменении её адреса или успешном обновлении меняется время последнего обновления и самой закладки, и папки, в
которой она находится. Это происходит, даже если после обновления название и адрес остались прежними.
Посещение страницы не меняет это время. Время обновления папки также меняется, когда вы переименовываете или
перемещаете папку, добавляете элемент непосредственно в неё или удаляете элемент непосредственно из неё.

Если в старом файле XML нет даты создания или обновления, WebScape использует дату и время последнего
изменения файла. Все даты отображаются по местному времени и на выбранном языке интерфейса. При экспорте в XML
сохраняются даты и количество посещений.

## ТРЕБОВАНИЯ
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## СБОРКА
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Установите средства разработки классических приложений на C++. Откройте решение в Visual Studio и выполните
повторную сборку. Недостающие зависимости загрузятся автоматически.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## СОХРАНЁННЫЕ ДАННЫЕ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Настройки
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Группы доменов, настройки сайтов и сохранённые вкладки
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Закладки
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — История просмотров
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — История загрузок
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Данные сайтов
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Зашифрованная копия сеансовых файлов cookie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Журнал сети

## ЛИЦЕНЗИЯ
WebScape распространяется по [лицензии MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
