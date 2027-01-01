# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · **Slovenčina** · [Dansk](README.da-DK.md) · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je webový prehliadač pre Windows s kartami, filtrovaním obsahu a textovým režimom. Umožňuje tiež
prechádzať vzdialené priečinky a sťahovať súbory. Zobrazuje aj kanály RSS a Atom.

## KLÁVESOVÉ SKRATKY
- Ctrl+L — Otvoriť adresu
- Ctrl+K / Ctrl+E — Hľadať
- Ctrl+T — Nová karta
- Ctrl+W — Zavrieť kartu
- Ctrl+Shift+T — Znovu otvoriť zatvorenú kartu
- Ctrl+N — Nové okno
- Alt+Left — Naspäť
- Alt+Right — Dopredu
- Alt+Up — Nahor o úroveň
- Ctrl+Alt+Up — Nahor o úroveň (Nová karta)
- F5 / Ctrl+R — Obnoviť
- Ctrl+F5 / Ctrl+Shift+R — Vynútiť obnovenie
- Esc — Zastaviť
- Alt+Home — Domov
- Ctrl+U — Zdrojový kód
- Ctrl+0 — Skutočná veľkosť
- F11 — Na celú obrazovku
- F12 — Vývojárske nástroje
- Ctrl+F — Hľadať
- F3 — Hľadať ďalej
- Shift+F3 — Hľadať predchádzajúce
- Ctrl+D — Pridať túto kartu medzi záložky
- Ctrl+Shift+D — Pridať všetky karty medzi záložky
- Ctrl+Shift+B — Spravovať záložky
- Ctrl+Shift+H — Zobraziť celú históriu
- Ctrl+Shift+Del — Vymazať údaje
- Ctrl+O — Otvoriť súbor
- Ctrl+S — Uložiť stránku ako
- Ctrl+P — Tlačiť
- Ctrl+I — Informácie o stránke
- Ctrl+Shift+S — Snímka viditeľnej časti stránky
- Ctrl+J — Správca sťahovania súborov
- Ctrl+G — Predvoľby
- F1 — Pomocník

## ADRESA A VYHĽADÁVANIE
Vľavo zadajte adresu a stlačte Enter. Ak vynecháte schému, prehliadač určí protokol podľa zadaného portu. Ak
port chýba alebo je neznámy, použije HTTPS. Predchádzajúce zadania nájdete v rozbaľovacích zoznamoch. Klávesom
Esc obnovíte adresu aktuálnej stránky. Ak je zoznam otvorený, prvé stlačenie Esc ho zatvorí.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

V ponuke Možnosti → Vybrať vyhľadávač vyberte vyhľadávač. Výber sa uloží. Do pravého poľa zadajte výraz a
stlačte Enter. Výsledky sa otvoria na novej karte.

Ak je aktívna karta prázdna, WebScape ju použije na výsledky vyhľadávania aj na otvorenie záložky.

Po úspešnom načítaní sa do histórie uloží výsledná adresa po prípadnom presmerovaní.

## KARTY
Ctrl+T otvorí kartu, Ctrl+W ju zavrie a Ctrl+Shift+T obnoví zatvorenú kartu. Novú kartu otvoríte aj dvojklikom
na voľné miesto na lište. Ctrl+Tab / Ctrl+Shift+Tab prepína karty. Ctrl+klik otvorí odkaz na novej karte.
Obnovenie kariet po spustení zapnete v Predvoľbách.

Kartu presuniete potiahnutím doľava alebo doprava. Prostredným tlačidlom ju zavriete. V predvoľbách môžete
zapnúť aj zatváranie dvojklikom.

Kliknutím pravým tlačidlom na kartu môžete skopírovať názov alebo adresu stránky.

## KONTAJNER
**Súbor → Nový kontajner → Pridať nový kontajner…**

Ctrl+T otvorí kartu v kontajneri Default. Odkazy zostávajú v aktuálnom kontajneri. Iný kontajner vyberiete
po kliknutí pravým tlačidlom na odkaz. Každý kontajner má vlastné prihlásenia, údaje webov, históriu a
nastavenia proxy. Záložky a pravidlá sieťovej ochrany sú spoločné. Dvojklikom na názov v stavovom riadku
otvoríte nastavenia proxy. Default sa tam nezobrazuje.

Ctrl+Shift+T obnoví poslednú kartu zatvorenú v aktuálnom kontajneri.

**Otvoriť odkaz na novej karte kontajnera** → [Kontajner]

## ZOBRAZIŤ
**Zobraziť → Zobrazovať iba ako text**

Táto voľba platí pre aktuálnu doménu. Predvolený režim nastavíte v predvoľbách. Formuláre, ktoré nevyžadujú
JavaScript, môžete vyplniť a odoslať. Zvuk je vypnutý. V textovom režime sa obrázky zobrazujú ako odkazy.

Ctrl+M stlmí alebo obnoví zvuk aktívnej karty. Stlmenie označuje skratka MUT.

Priblíženie sa ukladá pre aktuálnu doménu. Subdomény ho preberajú, kým pre ne nenastavíte iné.

Zobraziť → Štýl stránky
Prehliadač si zvolený štýl zapamätá pre stránky rovnakej domény s rovnakou ponukou štýlov. Vypnutie štýlov je
dočasné.

**SNÍMKY OBRAZOVKY**

V ponuke Nástroje môžete uložiť viditeľnú časť stránky (Ctrl+Shift+S), celú stránku alebo celé hlavné okno.
Formát a umiestnenie vyberiete v systémovom dialógu.

## ÚPRAVY
Príkazy úprav sa vzťahujú na aktívne pole alebo stránku. Ctrl+F vyhľadá text na stránke a F3 prejde na ďalšiu
zhodu.
Rozlišovať veľkosť písmen · Iba celé slová · Regulárny výraz

## OCHRANA SIETE A PREDVOĽBY
Stavový riadok zobrazuje stav načítania, dostupnú IP adresu servera a cieľ odkazu pod kurzorom. Zablokované
požiadavky nájdete v sieťovom denníku. V okne sieťových výnimiek môžete povoliť doménu pre aktuálnu stránku
alebo výnimku odobrať.

Odkaz alebo výsledok vyhľadávania na inom webe môžete otvoriť bez pridania výnimky. Požiadavky stránky na iné
domény zostávajú blokované. Ak chcete blokovať aj vlastné prechody, začiarknite túto možnosť.

**Ctrl+G → Všeobecné → Blokovať aj prechody na iné domény vyvolané používateľom**

**Nástroje → Sieťové výnimky**

- Obmedzené žiadosti → Povolenie vybraných domén
- Povolené domény → Pridať `*` · Vytvorte (F2) · Odstraňte výnimku

Hviezdička (`*`) povolí aktuálnemu webu požiadavky na všetky domény aj na pozadí. Ak chcete prístup obmedziť,
povoľte iba potrebné domény. Vybranú výnimku upravíte klávesom F2.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Skupiny domén**

Pridať → example.org, example.net

Domény v rovnakej skupine môžu navzájom načítavať obsah. Ak pridáte aj `*`, každý uvedený web môže načítavať
obsah zo všetkých domén. Zadajte aspoň jeden názov domény.

Možnosti → Povoliť JavaScript · Povoliť súbory cookie

- Súbor → Pracovať offline
- Nástroje → Aktualizovať zoznamy filtrov teraz

**Nástroje → Sieťový denník**

- F9 — Pozastaviť · Alt+F7 — Načítať od začiatku · F7 — Načítať koniec denníka
- Ctrl+Shift+L — Zalamovať riadky · Ctrl+M — Kopírovať cestu k súboru
- Ctrl+Shift+T — Vždy navrchu · Ctrl+U — Otvoriť v programe
- Ctrl+J — Kopírovať názov súboru · Ctrl+K — Kopírovať cestu k priečinku

## PREDVOĽBY
Ctrl+G otvorí predvoľby. Na karte Všeobecné môžete zvýrazniť názov aktívnej karty tučným písmom a namiesto
ukážky tlače použiť dialóg tlače systému Windows.

**Rozšírenie a výnimky z domény**

Vyplnené políčko zdedí nastavenie z domény alebo predvoleného domény.

Po zmene nastavení proxy spustite WebScape znova.

## HISTÓRIA
- Ctrl+Shift+H — Zobraziť celú históriu
- Ctrl+Shift+Del — Vymazať údaje
- Ctrl+Shift+T — Znovu otvoriť zatvorenú kartu
- História → Nedávno zatvorené karty → Obnoviť všetky karty

V dialógovom okne Ctrl+Shift+Del vymažete vybrané údaje vo všetkých kontajneroch. Ak chcete vymazať údaje iba
v jednom kontajneri, vyberte ho v časti Ctrl+G → História.

Stavový riadok zobrazuje celkovú veľkosť vyrovnávacej pamäte všetkých kontajnerov. Dvojklikom na veľkosť
vymažete iba vyrovnávaciu pamäť aktívneho kontajnera.

V nastaveniach histórie môžete vybrať, koľko navštívených stránok a zatvorených kariet sa zobrazí v ponuke.

Na karte História môžete samostatne vymazať históriu, súbory cookie a údaje formulárov. Našepkávanie vo
formulároch a automatické dopĺňanie adries a hľadaných výrazov možno vypnúť nezávisle. Heslá sa v návrhoch
nezobrazujú. Po odstránení súborov cookie sa možno budete musieť na niektorých weboch znova prihlásiť.

## PODPOROVANÉ PROTOKOLY
HTTP, HTTPS, Gopher, Gopher cez TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Cez FTP, FTPS, SFTP, FSP a WebDAV môžete prechádzať priečinky a sťahovať súbory. Obsah na serveri nemožno
meniť. Pri TFTP zadajte celú cestu k súboru. Ak chcete cez SCP stiahnuť celý priečinok, ukončite jeho adresu
lomkou.

**Príklady adries**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**POŠTA · NNTP**

Pri IMAP a IMAPS najprv vyberte priečinok. Neprečítané správy zostanú na serveri neprečítané. Správu otvoríte
kliknutím rovnako ako pri POP3 a POP3S. Príspevok v skupine NNTP otvorte zo zoznamu. Prílohu stiahnete
kliknutím na jej odkaz.

## SPRÁVCA SŤAHOVANIA SÚBOROV
Ak zadáte adresu súboru priamo, počas sťahovania zostane v riadku s adresou. Ak sťahovanie spustíte odkazom,
zostane v ňom adresa stránky.

Ak sa sťahovanie začne na karte na pozadí, dialóg na uloženie sa zobrazí až po prepnutí na túto kartu. Pri
obnovení karty sa ponuka uloženia nezopakuje, ak je v histórii sťahovania záznam o dokončenom stiahnutí. Súbor
stiahnete znova stlačením F5 na karte s jeho adresou.

Pri sťahovaní vyberiete cieľový priečinok. Ctrl+J zobrazí správcu sťahovania. Odobratie záznamu ponechá súbor
na disku.

Obrázok môžete tiež presunúť myšou zo stránky do priečinka v Prieskumníkovi.

## ZÁLOŽKY
Ctrl+D pridá záložku. V správe záložiek môžete vytvárať priečinky a importovať zálohu Firefoxu.

FAV sa zobrazí v stavovom riadku, ak sa celá adresa stránky vrátane schémy a parametrov dopytu zhoduje so
záložkou.

**Záložky → Pridať kanál do záložiek**

Vyberte niektorý z kanálov RSS alebo Atom, ktoré stránka ponúka. Prepnutie textového režimu otvorený kanál
znova nenačíta.

**Záložky → Spravovať záložky** (Ctrl+Shift+B)

- Súbor → Otvoriť (Enter) · Nová záložka (Ctrl+N) · Nový priečinok (Ctrl+Shift+N)
- Súbor → Importovať (Ctrl+I) — XML · ZIP · JSON (Firefox) · Odkazy
- Súbor → Exportovať (Ctrl+E) — XML · ZIP · Odkazy
- Súbor → Importovať priečinok (Ctrl+Shift+I) · Exportovať do priečinka (Ctrl+Shift+E)
- Upraviť → Premenovať (F2) · Presunúť · Odstrániť (Del) · Odstrániť duplicity
- Zobraziť → Znovu načítať (F5) · Aktualizovať (Ctrl+F5) · Zastaviť aktualizáciu (Esc)

Odkazy — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 znova načíta zoznam záložiek. Ctrl+F5 aktualizuje názvy vybraných záložiek a po presmerovaní uloží cieľové
adresy. Bežné otvorenie stránky nemení adresu záložky. Esc zruší prebiehajúcu úpravu alebo presúvanie myšou.
Inak zastaví aktualizáciu.

Záložku otvoríte dvojitým kliknutím kdekoľvek na jej riadku. Počet návštev a čas poslednej návštevy zostanú
pri záložke aj po vymazaní histórie. Ak čas poslednej návštevy nie je známy, príslušné pole zostane prázdne.
Pri priečinkoch sú obe polia prázdne.

Stĺpce Pridané a Posledná aktualizácia sa vzťahujú na záložky aj priečinky. Pri premenovaní záložky, zmene jej
adresy alebo úspešnej aktualizácii sa zmení čas poslednej aktualizácie záložky aj priečinka, ktorý ju
obsahuje. Platí to aj vtedy, keď sa pri aktualizácii nezmení názov ani adresa. Samotná návšteva stránky tento
čas nezmení. Pri priečinku sa čas zmení aj vtedy, keď ho premenujete alebo presuniete, pridáte položku priamo
doň alebo ju z neho odstránite.

Ak v staršom súbore XML chýba dátum vytvorenia alebo poslednej aktualizácie, použije sa dátum a čas poslednej
zmeny súboru. Všetky dátumy sa zobrazujú v miestnom čase a vo vybratom jazyku rozhrania. Pri exporte do XML sa
dátumy aj počty návštev zachovajú.

## POŽIADAVKY
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ZOSTAVENIE
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Nainštalujte podporu vývoja počítačových aplikácií v C++. Otvorte riešenie vo Visual Studiu a znovu ho
zostavte. Chýbajúce závislosti sa stiahnu automaticky.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ULOŽENÉ ÚDAJE
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Predvoľby
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupiny domén, nastavenia webov a uložené karty
  - Kontajner · Nastavenia proxy
  - História panela s adresou · História vyhľadávania
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Záložky
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — História prehliadania
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — História sťahovania
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Údaje webov
  - `FormHistory.dat` — História našepkávania vo formulároch
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Šifrovaná kópia súborov cookie relácie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Sieťový denník

Default → `<id> = 0`

## LICENCIA
WebScape je dostupný pod [licenciou MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
