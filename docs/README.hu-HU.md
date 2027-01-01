# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · **Magyar** ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

A WebScape egy Windowsra készült, többlapos böngésző tartalomszűréssel és szöveges móddal. Távoli könyvtárak
böngészésére és fájlok letöltésére is alkalmas. Az RSS- és Atom-hírcsatornákat is megjeleníti.

## BILLENTYŰPARANCSOK
- Ctrl+L — Webcím megnyitása
- Ctrl+K / Ctrl+E — Keresés
- Ctrl+T — Új lap
- Ctrl+W — Lap bezárása
- Ctrl+Shift+T — Bezárt lap újranyitása
- Ctrl+N — Új ablak
- Alt+Left — Vissza
- Alt+Right — Előre
- Alt+Up — Egy szinttel feljebb
- Ctrl+Alt+Up — Egy szinttel feljebb (Új lap)
- F5 / Ctrl+R — Frissítés
- Ctrl+F5 / Ctrl+Shift+R — Kényszerített újratöltés
- Esc — Leállítás
- Alt+Home — Kezdőlap
- Ctrl+U — Forráskód
- Ctrl+0 — Valódi méret
- F11 — Teljes képernyő
- F12 — Fejlesztői eszközök
- Ctrl+F — Keresés
- F3 — Következő keresése
- Shift+F3 — Előző keresése
- Ctrl+D — Jelenlegi lap könyvjelzőzése
- Ctrl+Shift+D — Minden lap könyvjelzőzése
- Ctrl+Shift+B — Könyvjelzők kezelése
- Ctrl+Shift+H — Minden előzmény megjelenítése
- Ctrl+Shift+Del — Adatok törlése
- Ctrl+O — Fájl megnyitása
- Ctrl+S — Oldal mentése
- Ctrl+P — Nyomtatás
- Ctrl+I — Oldalinformációk
- Ctrl+Shift+S — A látható terület mentése
- Ctrl+J — Letöltések
- Ctrl+G — Beállítások
- F1 — Súgó

## CÍM ÉS KERESÉS
Írja be a címet a bal oldali mezőbe, majd nyomja meg az Entert. Ha nem ad meg protokollt, a böngésző a port
alapján választ. Hiányzó vagy ismeretlen port esetén HTTPS-t használ. A korábbi bejegyzések a legördülő
listákban találhatók. Az Esc visszaállítja az aktuális címet. Ha a lista nyitva van, az Esc első lenyomása
bezárja.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Válasszon keresőt a Lehetőségek → Keresőmotor kiválasztása menüben. A program megjegyzi a választást. Írja be
a keresést a jobb oldali mezőbe, majd nyomja meg az Entert. A találatok új lapon nyílnak meg.

Ha az aktív lap üres, a WebScape ezen nyitja meg a keresési találatokat és a könyvjelzőket.

Az oldal sikeres betöltésekor az esetleges átirányítások utáni végleges cím kerül az előzményekbe.

## LAPOK
A Ctrl+T új lapot nyit, a Ctrl+W bezárja, a Ctrl+Shift+T újranyitja az utoljára bezárt lapot. A Ctrl nyomva
tartásával új lapon nyithat meg egy hivatkozást.

Húzza a lapot balra vagy jobbra az áthelyezéséhez. A középső egérgombbal bezárhatja. A beállításokban a dupla
kattintással történő bezárást is engedélyezheti.

Az oldal címének vagy webcímének másolásához kattintson a jobb gombbal a lapfülre.

## KONTÉNER
**Fájl → Új konténer → Új konténer hozzáadása…**

A Ctrl+T a Default konténerben nyit lapot. A hivatkozások az aktuális konténerben nyílnak meg. Másik
konténer választásához kattintson a jobb gombbal a hivatkozásra. A bejelentkezések, a webhelyadatok, az
előzmények és a proxybeállítások különállók. A könyvjelzők és a hálózatvédelmi szabályok közösek. A
proxybeállításokhoz kattintson duplán a névre az állapotsoron. A Default neve itt nem jelenik meg.

A Ctrl+Shift+T újra megnyitja az aktuális tárolóban legutóbb bezárt lapot.

**Hivatkozás megnyitása új konténerlapon** → [Konténer]

## NÉZET
**Nézet → Megjelenítés csak szövegként**

Ez a beállítás az aktuális tartománynévre vonatkozik. Az alapértelmezett mód a beállításokban választható ki.
A JavaScriptet nem igénylő űrlapok kitölthetők és elküldhetők. A hang ki van kapcsolva. Szöveges módban a
képek helyén hivatkozások jelennek meg.

A Ctrl+M elnémítja az aktív lapot, illetve visszakapcsolja a hangot. A némítást a MUT felirat jelzi.

A nagyítás mértékét a program az aktuális tartománynévhez menti. Az altartományok is ezt használják, ha nem
állít be hozzájuk más értéket.

Nézet → Oldalstílus
A böngésző megjegyzi a választást az azonos tartományhoz tartozó, azonos stílusokat kínáló oldalakhoz. A
stílusok kikapcsolása ideiglenes.

**KÉPERNYŐKÉPEK**

Az Eszközök menüben képet készíthet a látható területről (Ctrl+Shift+S), a teljes oldalról vagy a teljes
böngészőablakról. Válasszon formátumot és helyet a Windows mentési ablakában.

## SZERKESZTÉS
A Ctrl+F az oldalon keres, az F3 a következő találatra ugrik.
Kis- és nagybetűk megkülönböztetése · Csak teljes szavak · Reguláris kifejezés

## HÁLÓZATVÉDELEM ÉS BEÁLLÍTÁSOK
Az állapotsor mutatja a betöltést és a mutató alatti hivatkozás címét. A hálózati napló felsorolja a blokkolt
kéréseket. A hálózati kivételekben tartományokat engedélyezhet az aktuális webhely számára.

Kivétel hozzáadása nélkül is megnyithat más webhelyekre mutató hivatkozásokat és keresési találatokat. Az
oldal más tartományoknak küldött kérései továbbra is tiltva maradnak. Ha a megnyitott hivatkozásokat is
tiltani szeretné, jelölje be ezt a lehetőséget.

**Ctrl+G → Általános → A felhasználó által kezdeményezett átlépések tiltása más tartományokra**

**Eszközök → Hálózati kivételek**

- Megakadályozott kérelmek → Válasszott domain-ok engedélyezése
- Megengedett domain → Adja hozzá `*` · Szerkesztés (F2) · A kivétel eltávolítása

A csillag (`*`) minden tartomány elérését engedélyezi az aktuális webhelynek a háttérben is. A hozzáférés
korlátozásához csak a szükséges tartományokat engedélyezze. A kijelölt kivételt az F2 billentyűvel
szerkesztheti.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Doménycsoportok**

Adja hozzá → example.org, example.net

Az azonos csoportba tartozó tartományok betölthetnek egymástól tartalmat. A `*` hozzáadásával a felsorolt
webhelyek bármely tartományból betölthetnek tartalmat. Legalább egy tartománynevet adjon meg.

Lehetőségek → JavaScript engedélyezése · Sütik engedélyezése

- Fájl → Kapcsolat nélküli munka
- Eszközök → Szűrőlisták frissítése most

**Eszközök → Hálózati napló**

- F9 — Szüneteltetés · Alt+F7 — Újratöltés az elejétől · F7 — A napló végének újratöltése
- Ctrl+Shift+L — Sortörés · Ctrl+M — Fájl elérési útjának másolása
- Ctrl+Shift+T — Mindig felül · Ctrl+U — Társítás
- Ctrl+J — Fájlnév másolása · Ctrl+K — Mappa elérési útjának másolása

## BEÁLLÍTÁSOK
A Ctrl+G megnyitja a beállításokat. Az Általános lapon félkövérré teheti az aktív lap címét, és a nyomtatási
kép helyett a Windows nyomtatási ablakát választhatja.

**A kiterjesztések és a területek kivétel**

A betöltött doboz örökli a beállításot az anyadoménából vagy a alapértelmezettből.

A proxy beállításainak módosítása után indítsa újra a WebScape-et.

## ELŐZMÉNYEK
- Ctrl+Shift+H — Minden előzmény megjelenítése
- Ctrl+Shift+Del — Adatok törlése
- Ctrl+Shift+T — Bezárt lap újranyitása
- Előzmények → Nemrég bezárt lapok → Minden lap visszaállítása

A Ctrl+Shift+Del az összes konténerből törli a kijelölt adatokat. Egyetlen konténerhez válassza ki azt a
Ctrl+G → Előzmények lapon.

Az állapotsor az összes konténer gyorsítótárának együttes méretét mutatja. A méretre duplán kattintva csak az
aktív konténer gyorsítótára ürül ki.

Az előzmények beállításainál megadhatja, hány meglátogatott oldal és bezárt lap jelenjen meg a menüben.

Az Előzmények lapon külön törölheti az előzményeket, a sütiket és a mentett űrlapadatokat. Az
űrlapjavaslatokat és a címek, illetve keresések automatikus kiegészítését külön is kikapcsolhatja. A
javaslatok között nem jelennek meg jelszavak. A sütik törlése után egyes webhelyeken újra be kell
jelentkeznie.

## TÁMOGATOTT PROTOKOLLOK
HTTP, HTTPS, Gopher, Gopher TLS-kapcsolaton (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP,
SCP, TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

FTP, FTPS, SFTP, FSP és WebDAV használatával mappákat böngészhet és fájlokat tölthet le. A kiszolgáló tartalma
nem módosítható. TFTP esetén adja meg a fájl teljes elérési útját. Teljes mappa SCP-n keresztüli letöltéséhez
írjon perjelet a cím végére.

**Példák címekre**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**LEVELEZÉS · NNTP**

IMAP vagy IMAPS használatakor először válasszon mappát. Az olvasatlan levelek a kiszolgálón olvasatlanok
maradnak. A levél megnyitásához kattintson rá, akárcsak POP3 vagy POP3S esetén. Nyissa meg az NNTP-cikket a
listából. A melléklet letöltéséhez kattintson a hivatkozására.

## LETÖLTÉSEK
Ha közvetlenül írja be egy fájl címét, az a letöltés alatt a címsorban marad. Ha hivatkozásról indítja a
letöltést, az oldal címe marad látható.

Ha a letöltés a háttérben indul, a mentési ablak csak a lap kiválasztásakor jelenik meg. A lap
visszaállításakor a WebScape nem kér újra mentést, ha a letöltési előzményekben a letöltés befejezettként
szerepel. Az újbóli letöltéshez nyomja meg az F5 billentyűt a fájl címét mutató lapon.

Válasszon célmappát minden letöltéshez. A Ctrl+J megnyitja a letöltéskezelőt. Egy bejegyzés eltávolítása után
a fájl megmarad.

A képet az oldalról a Fájlkezelő egyik mappájába is húzhatja.

## KÖNYVJELZŐK
A Ctrl+D könyvjelzőt ad hozzá. A könyvjelzőket mappákba rendezheti, vagy importálhatja a Firefox mentéséből.

Az állapotsoron a FAV jelzés látható, ha az oldal teljes címe a protokollal és a lekérdezéssel együtt
megegyezik egy könyvjelző címével.

**Könyvjelzők → Hírcsatorna hozzáadása a könyvjelzőkhöz**

Válasszon az oldal RSS- vagy Atom-hírcsatornái közül. A szöveges mód váltásakor a megnyitott hírcsatorna nem
töltődik újra.

**Könyvjelzők → Könyvjelzők kezelése** (Ctrl+Shift+B)

- Fájl → Megnyitás (Enter) · Új könyvjelző (Ctrl+N) · Új mappa (Ctrl+Shift+N)
- Fájl → Importálás (Ctrl+I) — XML · ZIP · JSON (Firefox) · Parancsikonok
- Fájl → Exportálás (Ctrl+E) — XML · ZIP · Parancsikonok
- Fájl → Mappa importálása (Ctrl+Shift+I) · Exportálás mappába (Ctrl+Shift+E)
- Szerkesztés → Átnevezés (F2) · Áthelyezés · Törlés (Del) · Ismétlődések eltávolítása
- Nézet → Újratöltés (F5) · Frissítés (Ctrl+F5) · Frissítés leállítása (Esc)

Parancsikonok — .url, .website, .lnk, .webloc, .inetloc, .desktop

Az F5 újratölti a könyvjelzők listáját. A Ctrl+F5 frissíti a kijelölt könyvjelzők nevét, és átirányítás után
menti a végleges webcímeket. Az oldal egyszerű megnyitása nem módosítja a könyvjelző címét. Az Esc megszakítja
a folyamatban lévő szerkesztést vagy húzást. Egyébként leállítja a frissítést.

A könyvjelző megnyitásához kattintson duplán a sor bármely pontjára. Az előzmények törlésekor a könyvjelzőknél
megmarad a látogatások száma és az utolsó látogatás ideje. Ha az utolsó látogatás időpontja ismeretlen, a
megfelelő mező üres marad. A mappáknál mindkét mező üres.

A Hozzáadva és az Utolsó frissítés oszlop a könyvjelzőkre és a mappákra is vonatkozik. A könyvjelző
átnevezése, webcímének módosítása vagy sikeres frissítése a könyvjelző és az azt tartalmazó mappa utolsó
frissítési időpontját is módosítja. Ez akkor is megtörténik, ha a frissítés során a cím és a webcím
változatlan marad. Az oldal meglátogatása nem módosítja ezt az időpontot. A mappa frissítési időpontja akkor
is változik, ha átnevezi vagy áthelyezi a mappát, közvetlenül hozzáad egy elemet a mappához, vagy közvetlenül
belőle távolít el egy elemet.

Ha egy régebbi XML-fájlból hiányzik a létrehozás vagy a frissítés dátuma, a WebScape a fájl utolsó
módosításának időpontját használja. Minden dátum helyi idő szerint, a kezelőfelület kiválasztott nyelvén
jelenik meg. Az XML-formátumú exportálás megőrzi a dátumokat és a látogatások számát.

## KÖVETELMÉNYEK
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## FORDÍTÁS
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Telepítse a C++ asztali alkalmazások fejlesztéséhez szükséges eszközöket. Nyissa meg a megoldást a Visual
Studióban, majd fordítsa újra. A hiányzó függőségek automatikusan letöltődnek.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## TÁROLT ADATOK
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Beállítások
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Tartománycsoportok, webhelybeállítások és mentett lapok
  - Konténer · Proxybeállítások
  - Címsor előzményei · Keresési előzmények
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Könyvjelzők
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Böngészési előzmények
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Letöltési előzmények
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Webhelyadatok
  - `FormHistory.dat` — Mentett űrlapadatok
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — A munkamenetsütik titkosított másolata
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Hálózati napló

Default → `<id> = 0`

## LICENC
A WebScape az [MIT-licenc](../license.txt) feltételeivel érhető el.

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
