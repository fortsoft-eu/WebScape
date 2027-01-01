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

## СОЧЕТАНИЯ КЛАВИШ
- Ctrl+L — Открыть адрес
- Ctrl+K / Ctrl+E — Поиск
- Ctrl+T — Новая вкладка
- Ctrl+W — Закрыть вкладку
- Ctrl+Shift+T — Вновь открыть закрытую вкладку
- Alt+Up — На уровень выше
- F5 / Ctrl+R — Обновить
- Ctrl+F5 — Принудительно перезагрузить
- Ctrl+F — Найти
- Ctrl+D — Добавить текущую вкладку в закладки
- Ctrl+Shift+B — Управление закладками
- Ctrl+Shift+H — Показать весь журнал
- Ctrl+Shift+Del — Удалить данные
- Ctrl+O — Открыть файл
- Ctrl+S — Сохранить как
- Ctrl+P — Печать
- Ctrl+I — Информация о странице
- Ctrl+Shift+S — Снимок видимой области
- Ctrl+J — Загрузки
- Ctrl+G — Настройки
- F1 — Справка

## АДРЕС И ПОИСК
Введите адрес в левом поле и нажмите Enter. Если опустить схему, браузер определит протокол по порту. Если
порт не указан или неизвестен, используется HTTPS. Предыдущие записи доступны в раскрывающихся списках. Esc
восстанавливает текущий адрес. Если список открыт, первое нажатие Esc закрывает его.

Выберите поисковую систему в меню Параметры → Выбрать поисковую систему. Выбор сохраняется. Введите запрос
справа и нажмите Enter, чтобы открыть результаты в новой вкладке.

При успешной загрузке страницы в истории сохраняется конечный адрес после возможных перенаправлений.

## ВКЛАДКИ
Ctrl+T открывает вкладку, Ctrl+W закрывает её, а Ctrl+Shift+T снова открывает последнюю закрытую вкладку.
Чтобы открыть ссылку в новой вкладке, нажмите на неё, удерживая Ctrl.

Щёлкните вкладку правой кнопкой мыши, чтобы скопировать заголовок или адрес страницы.

## ВИД
**Вид → Показывать только как текст**

Выбор действует для текущего домена. Режим по умолчанию можно выбрать в настройках. Можно заполнять и
отправлять формы, которым не требуется JavaScript. Звук отключён. В текстовом режиме вместо изображений
отображаются ссылки.

Ctrl+M выключает или снова включает звук в активной вкладке. Индикатор MUT означает, что звук выключен.

**СНИМКИ ЭКРАНА**

В меню «Инструменты» можно сделать снимок видимой области (Ctrl+Shift+S), всей страницы или всего окна
браузера. Формат и место сохранения выберите в диалоговом окне Windows.

## ЗАЩИТА СЕТИ И НАСТРОЙКИ
Строка состояния показывает ход загрузки и адрес ссылки под указателем. В журнале сети видны заблокированные
запросы. В сетевых исключениях можно разрешить домены для текущего сайта. Чтобы разрешить соединения между
сайтами, добавьте их домены в одну группу.

- Файл → Работать автономно
- Инструменты → Обновить списки фильтров сейчас

## НАСТРОЙКИ
Ctrl+G открывает настройки. В общих настройках можно выделить заголовок активной вкладки полужирным шрифтом и
вместо предварительного просмотра использовать окно печати Windows.

**Расширения и исключения доменов**

Заполненное поле наследует настройку от родительского домена или дефолта.

В настройках истории выберите, сколько посещённых страниц и закрытых вкладок показывать в меню.

После изменения настроек прокси перезапустите WebScape.

## ПОДДЕРЖИВАЕМЫЕ ПРОТОКОЛЫ
HTTP, HTTPS, Gopher, Gopher через TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

По FTP, FTPS, SFTP, FSP и WebDAV можно просматривать папки и скачивать файлы. Изменять содержимое сервера
нельзя. Для TFTP введите полный путь к файлу. Чтобы скачать всю папку по SCP, добавьте косую черту в конце
адреса.

**Примеры адресов**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**ПОЧТА · NNTP**

При использовании IMAP или IMAPS сначала выберите папку. Непрочитанные письма останутся на сервере
непрочитанными. Щёлкните по письму, чтобы прочитать его, как и при работе с POP3 или POP3S. Откройте статью
NNTP из списка. Чтобы скачать вложение, нажмите на ссылку вложения.

## ЗАГРУЗКИ
Если ввести адрес файла, он останется в адресной строке во время скачивания. Если начать скачивание по ссылке,
останется адрес страницы.

Если скачивание началось в фоновой вкладке, окно сохранения появится только при переходе на неё. При
восстановлении вкладки WebScape не предлагает сохранить файл повторно, если в истории есть запись о
завершённой загрузке. Чтобы скачать файл ещё раз, нажмите F5 на вкладке с его адресом.

Для каждой загрузки выберите место сохранения. Ctrl+J открывает менеджер загрузок. Если удалить запись, файл
останется на диске.

Изображение также можно перетащить со страницы в папку в Проводнике.

## ЗАКЛАДКИ
Ctrl+D добавляет закладку. Закладки можно разместить по папкам или импортировать из резервной копии Firefox.

**Закладки → Добавить ленту в закладки**

Выберите одну из лент RSS или Atom, которые предлагает страница. При переключении текстового режима открытая
лента не перезагружается.

**Закладки → Управление закладками** (Ctrl+Shift+B)

- Файл → Открыть (Enter) · Новая закладка (Ctrl+N) · Новая папка (Ctrl+Shift+N)
- Файл → Импортировать (Ctrl+I) — XML · ZIP · JSON (Firefox) · Ярлыки
- Файл → Экспортировать (Ctrl+E) — XML · ZIP · Ярлыки
- Файл → Импортировать папку (Ctrl+Shift+I) · Экспортировать в папку (Ctrl+Shift+E)
- Правка → Переименовать (F2) · Переместить · Удалить (Del) · Удалить дубликаты
- Вид → Перезагрузить (F5) · Обновить (Ctrl+F5) · Остановить обновление (Esc)

Ярлыки — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 заново загружает список закладок. Ctrl+F5 обновляет названия выбранных закладок и сохраняет конечные адреса
после перенаправлений. Обычное посещение страницы не меняет адрес закладки. Esc отменяет текущее
редактирование или перетаскивание. В остальных случаях Esc останавливает обновление.

Чтобы открыть закладку, дважды щёлкните в любом месте её строки. После очистки истории у каждой закладки
сохраняются число посещений и время последнего посещения. Если время последнего посещения неизвестно,
соответствующее поле остаётся пустым. У папок оба поля пусты.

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
  - История адресной строки · История поиска
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Закладки
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — История просмотров
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — История загрузок
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Данные сайтов
  - `FormHistory.dat` — Сохранённые данные форм
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Зашифрованная копия сеансовых файлов cookie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Журнал сети

## ЛИЦЕНЗИЯ
WebScape распространяется по [лицензии MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
