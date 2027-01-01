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
[Српски](README.sr-Cyrl-RS.md) · **Українська** · [Русский](README.ru-RU.md)

WebScape — браузер для Windows із вкладками, фільтрами вмісту та текстовим режимом. Дає змогу також
переглядати віддалені каталоги й завантажувати файли. Браузер також показує стрічки RSS і Atom.

## СПОЛУЧЕННЯ КЛАВІШ
- Ctrl+L — Відкрити адресу
- Ctrl+K / Ctrl+E — Пошук
- Ctrl+T — Нова вкладка
- Ctrl+W — Закрити вкладку
- Ctrl+Shift+T — Відкрити закриту вкладку
- Alt+Up — На рівень вище
- F5 / Ctrl+R — Оновити
- Ctrl+F5 — Примусово перезавантажити
- Ctrl+F — Знайти
- Ctrl+D — Додати цю вкладку до закладок
- Ctrl+Shift+B — Керувати закладками
- Ctrl+Shift+H — Показати всю історію
- Ctrl+Shift+Del — Очистити дані
- Ctrl+O — Відкрити файл
- Ctrl+S — Зберегти як
- Ctrl+P — Друкувати
- Ctrl+I — Інформація про сторінку
- Ctrl+Shift+S — Знімок видимої області
- Ctrl+J — Завантаження
- Ctrl+G — Налаштування
- F1 — Довідка

## АДРЕСА Й ПОШУК
Введіть адресу в лівому полі та натисніть Enter. Якщо пропустити схему, браузер визначить протокол за портом.
Якщо порт не вказано або він невідомий, використовується HTTPS. Попередні записи доступні в розкривних
списках. Esc відновлює поточну адресу. Якщо список відкритий, перше натискання Esc закриє його.

Виберіть пошукову систему в меню Параметри → Вибрати пошукову систему. Вибір зберігається. Введіть запит
праворуч і натисніть Enter, щоб відкрити результати в новій вкладці.

Після успішного завантаження сторінки в історії зберігається кінцева адреса після можливих переспрямувань.

## ВКЛАДКИ
Ctrl+T відкриває вкладку, Ctrl+W закриває її, а Ctrl+Shift+T знову відкриває останню закриту вкладку.
Утримуйте Ctrl, натискаючи посилання, щоб відкрити його в новій вкладці.

Клацніть вкладку правою кнопкою миші, щоб скопіювати заголовок або адресу сторінки.

## ВИГЛЯД
**Вигляд → Відображати лише як текст**

Вибір діє для поточного домену. Типовий режим можна вибрати в налаштуваннях. Ви можете заповнювати й надсилати
форми, які не потребують JavaScript. Звук вимкнено. У текстовому режимі замість зображень відображаються
посилання.

Ctrl+M вимикає або знову вмикає звук активної вкладки. Позначка MUT означає, що звук вимкнено.

**ЗНІМКИ ЕКРАНА**

У меню «Інструменти» можна зробити знімок видимої області (Ctrl+Shift+S), всього вмісту сторінки або всього
вікна браузера. Формат і місце збереження виберіть у діалозі Windows.

## ЗАХИСТ МЕРЕЖІ Й НАЛАШТУВАННЯ
Рядок стану показує перебіг завантаження й адресу посилання під вказівником. Журнал мережі містить заблоковані
запити. У мережевих винятках можна дозволити домени для поточного сайту. Щоб дозволити з’єднання між сайтами,
додайте їхні домени до однієї групи.

- Файл → Працювати автономно
- Інструменти → Оновити списки фільтрів зараз

## НАЛАШТУВАННЯ
Ctrl+G відкриває налаштування. У загальних налаштуваннях можна виділити назву активної вкладки жирним шрифтом
і замість попереднього перегляду використовувати вікно друку Windows.

**Розширення та винятки доменів**

Поповнена кутина успадкує настройки від батьківського домену або дефолту.

У налаштуваннях історії виберіть, скільки відвіданих сторінок і закритих вкладок показувати в меню.

Після зміни налаштувань проксі перезапустіть WebScape.

## ПІДТРИМУВАНІ ПРОТОКОЛИ
HTTP, HTTPS, Gopher, Gopher через TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Через FTP, FTPS, SFTP, FSP і WebDAV можна переглядати папки й завантажувати файли. Вміст сервера змінювати не
можна. Для TFTP введіть повний шлях до файлу. Щоб завантажити всю папку через SCP, додайте скісну риску в
кінці адреси.

**Приклади адрес**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**ПОШТА · NNTP**

Якщо ви користуєтеся IMAP або IMAPS, спочатку виберіть папку. Непрочитані листи залишаються на сервері
непрочитаними. Натисніть на лист, щоб прочитати його, як і в разі використання POP3 або POP3S. Відкрийте
статтю NNTP зі списку. Щоб завантажити вкладення, натисніть його посилання.

## ЗАВАНТАЖЕННЯ
Якщо ввести адресу файлу, вона залишиться в адресному рядку під час завантаження. Якщо почати завантаження за
посиланням, залишиться адреса сторінки.

Якщо завантаження почнеться у фоновому режимі, вікно збереження з’явиться лише після переходу на відповідну
вкладку. Під час відновлення вкладки WebScape не пропонує зберегти файл повторно, якщо в історії є запис про
завершене завантаження. Щоб завантажити файл знову, натисніть F5 на вкладці з його адресою.

Виберіть місце збереження кожного завантаження. Ctrl+J відкриває керування завантаженнями. Видалення запису
залишає файл на диску.

Зображення можна також перетягнути зі сторінки до папки в Провіднику.

## ЗАКЛАДКИ
Ctrl+D додає закладку. Закладки можна впорядкувати в папках або імпортувати з резервної копії Firefox.

**Закладки → Додати стрічку до закладок**

Виберіть одну зі стрічок RSS або Atom, які пропонує сторінка. Зміна текстового режиму не перезавантажує
відкриту стрічку.

**Закладки → Керувати закладками** (Ctrl+Shift+B)

- Файл → Відкрити (Enter) · Нова закладка (Ctrl+N) · Нова папка (Ctrl+Shift+N)
- Файл → Імпортувати (Ctrl+I) — XML · ZIP · JSON (Firefox) · Ярлики
- Файл → Експортувати (Ctrl+E) — XML · ZIP · Ярлики
- Файл → Імпортувати папку (Ctrl+Shift+I) · Експортувати до папки (Ctrl+Shift+E)
- Редагувати → Перейменувати (F2) · Перемістити · Видалити (Del) · Видалити дублікати
- Вигляд → Перезавантажити (F5) · Оновити (Ctrl+F5) · Зупинити оновлення (Esc)

Ярлики — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 перезавантажує список закладок. Ctrl+F5 оновлює назви вибраних закладок і зберігає кінцеві адреси після
переспрямувань. Звичайне відвідування сторінки не змінює адресу закладки. Esc скасовує поточне редагування або
перетягування. В інших випадках Esc зупиняє оновлення.

Щоб відкрити закладку, двічі клацніть будь-де в її рядку. Після очищення історії в закладках залишаються
кількість відвідувань і час останнього відвідування. Якщо час останнього відвідування невідомий, відповідне
поле залишається порожнім. Для папок обидва поля порожні.

Стовпці «Додано» й «Останнє оновлення» стосуються як закладок, так і папок. Коли ви перейменовуєте закладку,
змінюєте її адресу або успішно оновлюєте її, змінюється час останнього оновлення і закладки, і папки, що її
містить. Це відбувається, навіть якщо після оновлення назва й адреса залишилися без змін. Відвідування
сторінки не змінює цей час. Час оновлення папки також змінюється, коли ви перейменовуєте чи переміщуєте папку,
додаєте елемент безпосередньо до неї або видаляєте елемент безпосередньо з неї.

Якщо в старому файлі XML немає дати створення або оновлення, WebScape використовує дату й час останньої зміни
файлу. Усі дати відображаються за місцевим часом і вибраною мовою інтерфейсу. Під час експорту у формат XML
зберігаються дати й кількість відвідувань.

## ВИМОГИ
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ЗБИРАННЯ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Інсталюйте засоби розробки класичних програм мовою C++. Відкрийте рішення у Visual Studio та перебудуйте його.
Відсутні залежності завантажаться автоматично.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ЗБЕРЕЖЕНІ ДАНІ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Налаштування
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Групи доменів, налаштування сайтів і збережені вкладки
  - Історія адресного рядка · Історія пошуку
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Закладки
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Історія перегляду
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Історія завантажень
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Дані сайтів
  - `FormHistory.dat` — Збережені дані форм
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Зашифрована копія сеансових файлів cookie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Журнал мережі

## ЛІЦЕНЗІЯ
WebScape поширюється за [ліцензією MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
