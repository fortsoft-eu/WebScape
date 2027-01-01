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

## ПРЕЧИЦЕ НА ТАСТАТУРИ
- Ctrl+L — Отвори адресу
- Ctrl+K / Ctrl+E — Претражи
- Ctrl+T — Нови језичак
- Ctrl+W — Затвори језичак
- Ctrl+Shift+T — Поново отвори затворени језичак
- Alt+Up — Један ниво навише
- F5 / Ctrl+R — Поново учитај
- Ctrl+F5 — Присилно поново учитај
- Ctrl+F — Пронађи
- Ctrl+D — Обележи тренутни језичак
- Ctrl+Shift+B — Управљај обележивачима
- Ctrl+Shift+H — Преглед целог историјата
- Ctrl+Shift+Del — Обриши податке
- Ctrl+O — Отвори датотеку
- Ctrl+S — Сачувај страну као
- Ctrl+P — Одштампај
- Ctrl+I — Подаци о страници
- Ctrl+Shift+S — Сними видљиву област
- Ctrl+J — Преузимања
- Ctrl+G — Подешавања
- F1 — Помоћ

## АДРЕСА И ПРЕТРАГА
Унесите адресу у лево поље и притисните Enter. Ако изоставите протокол, прегледач га одређује према порту. Ако
порт није наведен или је непознат, користи HTTPS. Ранији уноси су у падајућим списковима. Esc враћа тренутну
адресу. Ако је списак отворен, први притисак на Esc га затвара.

Изаберите претраживач у менију Опције → Изабери претраживач. Избор се памти. Унесите упит у десно поље и
притисните Enter да отворите резултате у новом језичку.

После успешног учитавања странице у историји се чува крајња адреса после могућих преусмеравања.

## ЈЕЗИЧЦИ
Ctrl+T отвара језичак, Ctrl+W га затвара, а Ctrl+Shift+T поново отвара последњи затворени језичак. Држите Ctrl
док кликћете на везу да бисте је отворили у новом језичку.

Кликните десним тастером миша на језичак да бисте копирали наслов или адресу странице.

## ПРИКАЗ
**Приказ → Приказуј само као текст**

Избор важи за тренутни домен. Подразумевани режим изаберите у подешавањима. Можете попунити и послати обрасце
који не захтевају JavaScript. Звук је искључен. У текстуалном режиму слике се приказују као везе.

Ctrl+M искључује или поново укључује звук активног језичка. MUT означава да је звук искључен.

**СНИМЦИ ЕКРАНА**

У менију Алатке можете да снимите видљиву област (Ctrl+Shift+S), целу страницу или цео прозор прегледача.
Изаберите формат и место у дијалогу Windows-а.

## МРЕЖНА ЗАШТИТА И ПОДЕШАВАЊА
Статусна трака приказује учитавање и адресу везе испод показивача. Мрежни дневник приказује блокиране захтеве.
У мрежним изузецима можете да дозволите домене за тренутни сајт. Да бисте дозволили везе између сајтова,
додајте њихове домене у исту групу.

- Датотека → Рад ван мреже
- Алатке → Ажурирај спискове филтера сада

## ПОДЕШАВАЊА
Ctrl+G отвара подешавања. У општим подешавањима можете подебљати наслов активног језичка и уместо прегледа пре
штампања користити прозор за штампање система Windows.

**Дополневи и изузеци домена**

Пополне кутије наслеђују поставке од матичне домене или дефолта.

У подешавањима историје изаберите колико ће се посећених страница и затворених језичака приказати у менију.

Након промене подешавања посредничког сервера поново покрените WebScape.

## ПОДРЖАНИ ПРОТОКОЛИ
HTTP, HTTPS, Gopher, Gopher преко TLS-а (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Преко FTP-а, FTPS-а, SFTP-а, FSP-а и WebDAV-а можете прегледати фасцикле и преузимати датотеке. Приступ је
само за читање. За TFTP унесите целу путању до датотеке. За преузимање целе фасцикле преко SCP-а додајте косу
црту на крај адресе.

**Примери адреса**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**ПОШТА · NNTP**

Ако користите IMAP или IMAPS, прво изаберите фасциклу. Непрочитане поруке остају непрочитане на серверу.
Кликните на поруку да бисте је прочитали, као и код POP3 или POP3S. Отворите чланак из списка у групи NNTP.
Кликните на везу прилога да бисте га преузели.

## ПРЕУЗИМАЊА
Ако унесете адресу датотеке, она остаје у траци за адресу током преузимања. Ако преузимање покренете преко
везе, остаје адреса странице.

Ако преузимање почне у позадини, прозор за чување приказаће се тек кад изаберете тај језичак. При враћању
језичка WebScape не тражи поновно чување ако је преузимање у историји означено као завршено. За поновно
преузимање притисните F5 у језичку са адресом датотеке.

Изаберите одредиште за свако преузимање. Ctrl+J отвара управљач преузимањима. Уклањање записа оставља датотеку
на диску.

Слику можете и превући са странице у фасциклу у истраживачу датотека.

## ОБЕЛЕЖИВАЧИ
Ctrl+D додаје обележивач. Обележиваче можете да распоредите у фасцикле или увезете из резервне копије
Firefox-а.

**Обележивачи → Додај канал у обележиваче**

Изаберите неки од RSS или Atom канала које страница нуди. Промена текстуалног режима не учитава поново
отворени канал.

**Обележивачи → Управљај обележивачима** (Ctrl+Shift+B)

- Датотека → Отвори (Enter) · Нови обележивач (Ctrl+N) · Нова фасцикла (Ctrl+Shift+N)
- Датотека → Увези (Ctrl+I) — XML · ZIP · JSON (Firefox) · Пречице
- Датотека → Извези (Ctrl+E) — XML · ZIP · Пречице
- Датотека → Увези фасциклу (Ctrl+Shift+I) · Извези у фасциклу (Ctrl+Shift+E)
- Уређивање → Преименуј (F2) · Премести · Избриши (Del) · Уклони дупликате
- Приказ → Поново учитај (F5) · Ажурирај (Ctrl+F5) · Заустави ажурирање (Esc)

Пречице — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 поново учитава списак обележивача. Ctrl+F5 ажурира наслове изабраних обележивача и чува крајње адресе после
преусмеравања. Обична посета страници не мења адресу обележивача. Esc отказује уређивање или превлачење које
је у току. У супротном зауставља ажурирање.

Да бисте отворили обележивач, двапут кликните било где у његовом реду. После брисања историје сваки обележивач
задржава број посета и време последње посете. Ако време последње посете није познато, одговарајуће поље остаје
празно. За фасцикле су оба поља празна.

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
  - Историја траке за адресу · Историја претраге
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Обележивачи
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Историја прегледања
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Историја преузимања
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Подаци сајтова
  - `FormHistory.dat` — Сачувани подаци образаца
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Шифрована копија колачића сесије
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Мрежни дневник

## ЛИЦЕНЦА
WebScape је доступан под [лиценцом MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
