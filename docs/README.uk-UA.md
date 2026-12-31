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

## ПІДТРИМУВАНІ ПРОТОКОЛИ
HTTP, HTTPS, Gopher, Gopher через TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ЗАКЛАДКИ
**Закладки → Керувати закладками** (Ctrl+Shift+B)

- Файл → Відкрити (Enter) · Нова закладка (Ctrl+N) · Нова папка (Ctrl+Shift+N)
- Файл → Імпортувати (Ctrl+I) — XML · ZIP · JSON (Firefox) · Ярлики
- Файл → Експортувати (Ctrl+E) — XML · ZIP · Ярлики
- Файл → Імпортувати папку (Ctrl+Shift+I) · Експортувати до папки (Ctrl+Shift+E)
- Редагувати → Перейменувати (F2) · Перемістити · Видалити (Del) · Видалити дублікати
- Вигляд → Перезавантажити (F5) · Оновити (Ctrl+F5) · Зупинити оновлення (Esc)

Ярлики — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 знову завантажує дерево з файлу `bookmarks.xml`. Ctrl+F5 оновлює назви й адреси вибраних закладок за даними
із сайтів. Esc скасовує поточне редагування або перетягування. В інших випадках Esc зупиняє оновлення.

Щоб відкрити закладку, двічі клацніть будь-де в її рядку. Дані в стовпцях «Відвідування» й «Останнє
відвідування» надходять з історії перегляду профілю. WebScape записує їх у файл `bookmarks.xml`, тому вони
зберігаються й після очищення історії. Якщо час останнього відвідування невідомий, відповідне поле залишається
порожнім. Для папок обидва поля порожні.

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
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Закладки
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Історія перегляду
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Історія завантажень
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Дані сайтів
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Зашифрована копія сеансових файлів cookie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Журнал мережі

## ЛІЦЕНЗІЯ
WebScape поширюється за [ліцензією MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
