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
[Hrvatski](README.hr-HR.md) · **Slovenščina** · [Crnogorski](README.cnr-Latn-ME.md) ·
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je spletni brskalnik za Windows z zavihki, filtri vsebine in besedilnim načinom. Omogoča tudi
brskanje po oddaljenih mapah in prenos datotek. Prikazuje tudi vire RSS in Atom.

## BLIŽNJICE NA TIPKOVNICI
- Ctrl+L — Odpri mesto
- Ctrl+K / Ctrl+E — Iskanje
- Ctrl+T — Nov zavihek
- Ctrl+W — Zapri zavihek
- Ctrl+Shift+T — Znova odpri zaprti zavihek
- Alt+Up — Eno raven višje
- F5 / Ctrl+R — Ponovno naloži
- Ctrl+F5 — Vsili ponovno nalaganje
- Ctrl+F — Najdi
- Ctrl+D — Dodaj trenutni zavihek med zaznamke
- Ctrl+Shift+B — Upravljanje zaznamkov
- Ctrl+Shift+H — Prikaži vso zgodovino
- Ctrl+Shift+Del — Počisti podatke
- Ctrl+O — Odpri datoteko
- Ctrl+S — Shrani stran kot
- Ctrl+P — Natisni
- Ctrl+I — Podatki o strani
- Ctrl+Shift+S — Zajemi vidno območje
- Ctrl+J — Prenosi
- Ctrl+G — Nastavitve
- F1 — Pomoč

## NASLOV IN SPLETNO ISKANJE
V levo polje vnesite naslov in pritisnite Enter. Če protokola ne navedete, ga brskalnik izbere glede na vrata.
Če vrata niso navedena ali so neznana, uporabi HTTPS. Prejšnji vnosi so na voljo na spustnih seznamih. Esc
povrne trenutni naslov. Če je seznam odprt, ga prvi pritisk na Esc zapre.

V meniju Možnosti → Izberi iskalnik izberite iskalnik. Izbira se shrani. V desno polje vnesite poizvedbo in
pritisnite Enter. Rezultati se odprejo v novem zavihku.

Po uspešnem nalaganju strani se v zgodovino shrani končni naslov po morebitnih preusmeritvah.

## ZAVIHKI
Ctrl+T odpre zavihek, Ctrl+W ga zapre, Ctrl+Shift+T pa znova odpre zadnji zaprti zavihek. S klikom ob
pritisnjeni tipki Ctrl odprete povezavo v novem zavihku.

Z desno tipko kliknite zavihek, da kopirate naslov ali spletni naslov strani.

## POGLED
**Pogled → Prikaži samo kot besedilo**

Izbira velja za trenutno domeno. Privzeti način izberite v nastavitvah. Izpolnite in pošljete lahko obrazce,
ki ne zahtevajo JavaScripta. Zvok je izklopljen. V besedilnem načinu so slike prikazane kot povezave.

Ctrl+M utiša dejavni zavihek ali znova vklopi zvok. MUT označuje, da je zvok izklopljen.

**POSNETKI ZASLONA**

V meniju Orodja lahko zajamete vidno območje (Ctrl+Shift+S), celotno stran ali celotno okno brskalnika.
Izberite obliko datoteke in mesto v pogovornem oknu sistema Windows.

## OMREŽNA ZAŠČITA IN NASTAVITVE
Vrstica stanja kaže potek nalaganja in naslov povezave pod kazalcem. Omrežni dnevnik prikazuje blokirane
zahteve. V omrežnih izjemah lahko dovolite domene za trenutno spletno mesto. Če želite dovoliti povezave med
spletnimi mesti, dodajte njihove domene v isto skupino.

- Datoteka → Nepovezan način
- Orodja → Posodobi sezname filtrov zdaj

## NASTAVITVE
Ctrl+G odpre nastavitve. V splošnih nastavitvah lahko odebelite naslov dejavnega zavihka in namesto predogleda
tiskanja uporabite pogovorno okno za tiskanje sistema Windows.

**Razširitve in izjeme domače**

Polnjeno polje podeduje nastavitve iz domene matične ali predpostavljene.

V nastavitvah zgodovine izberite, koliko obiskanih strani in zaprtih zavihkov naj bo prikazanih v meniju.

Po spremembi nastavitev posredniškega strežnika znova zaženite WebScape.

## PODPRTI PROTOKOLI
HTTP, HTTPS, Gopher, Gopher prek TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Prek FTP, FTPS, SFTP, FSP in WebDAV lahko brskate po mapah in prenašate datoteke. Vsebine strežnika ni mogoče
spreminjati. Pri TFTP vnesite celotno pot do datoteke. Če želite prek SCP prenesti celotno mapo, na konec
naslova dodajte poševnico.

**Primeri naslovov**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**POŠTA · NNTP**

Če uporabljate IMAP ali IMAPS, najprej izberite mapo. Neprebrana sporočila ostanejo na strežniku neprebrana.
Sporočilo odprete s klikom, tako kot pri POP3 ali POP3S. Odprite članek NNTP s seznama. Priponko prenesete s
klikom na njeno povezavo.

## PRENOSI
Če vnesete naslov datoteke, med prenosom ostane v naslovni vrstici. Če prenos začnete prek povezave, ostane
naslov strani.

Če se prenos začne v ozadju, se pogovorno okno za shranjevanje prikaže šele ob izbiri zavihka. Ko obnovite
zavihek, vas WebScape ne vpraša znova za shranjevanje, če je prenos v zgodovini označen kot končan. Za ponovni
prenos pritisnite F5 na zavihku z naslovom datoteke.

Za vsak prenos izberite cilj. Ctrl+J odpre upravitelja prenosov. Odstranitev vnosa ohrani datoteko na disku.

Sliko lahko s strani povlečete tudi v mapo v Raziskovalcu.

## ZAZNAMKI
Ctrl+D doda zaznamek. Zaznamke lahko uredite v mape ali uvozite varnostno kopijo iz Firefoxa.

**Zaznamki → Dodaj vir med zaznamke**

Izberite enega od virov RSS ali Atom, ki jih ponuja stran. Ob preklopu besedilnega načina se odprti vir ne
naloži znova.

**Zaznamki → Upravljanje zaznamkov** (Ctrl+Shift+B)

- Datoteka → Odpri (Enter) · Nov zaznamek (Ctrl+N) · Nova mapa (Ctrl+Shift+N)
- Datoteka → Uvozi (Ctrl+I) — XML · ZIP · JSON (Firefox) · Bližnjice
- Datoteka → Izvozi (Ctrl+E) — XML · ZIP · Bližnjice
- Datoteka → Uvozi mapo (Ctrl+Shift+I) · Izvozi v mapo (Ctrl+Shift+E)
- Uredi → Preimenuj (F2) · Premakni · Izbriši (Del) · Odstrani dvojnike
- Pogled → Znova naloži (F5) · Posodobi (Ctrl+F5) · Ustavi posodabljanje (Esc)

Bližnjice — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 znova naloži seznam zaznamkov. Ctrl+F5 posodobi naslove izbranih zaznamkov in shrani končne spletne naslove
po preusmeritvah. Običajen obisk strani ne spremeni spletnega naslova zaznamka. Esc prekliče urejanje ali
vlečenje z miško. Sicer ustavi posodabljanje.

Zaznamek odprete tako, da dvokliknete kjer koli v njegovi vrstici. Po brisanju zgodovine se pri vsakem
zaznamku ohranita število obiskov in čas zadnjega obiska. Če čas zadnjega obiska ni znan, ostane ustrezno
polje prazno. Pri mapah sta obe polji prazni.

Stolpca »Dodano« in »Zadnja posodobitev« veljata za zaznamke in mape. Ko zaznamek preimenujete, spremenite
njegov spletni naslov ali ga uspešno posodobite, se spremeni čas zadnje posodobitve zaznamka in mape, v kateri
je. To velja tudi, če naslov in spletni naslov po posodobitvi ostaneta enaka. Obisk strani ne spremeni časa
posodobitve. Čas posodobitve mape se spremeni tudi, ko mapo preimenujete ali premaknete, dodate element
neposredno vanjo ali ga odstranite neposredno iz nje.

Če v starejši datoteki XML manjka datum nastanka ali posodobitve, WebScape uporabi datum in čas zadnje
spremembe datoteke. Vsi datumi so prikazani po lokalnem času in v izbranem jeziku vmesnika. Pri izvozu v XML
se ohranijo datumi in število obiskov.

## ZAHTEVE
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## PREVAJANJE PROGRAMA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Namestite orodja za razvoj namiznih programov v jeziku C++. Odprite rešitev v programu Visual Studio in jo
znova prevedite. Manjkajoče odvisnosti se prenesejo samodejno.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SHRANJENI PODATKI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Nastavitve
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupine domen, nastavitve spletnih mest in shranjeni zavihki
  - Zgodovina naslovne vrstice · Zgodovina iskanja
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Zaznamki
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Zgodovina brskanja
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Zgodovina prenosov
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Podatki spletnih mest
  - `FormHistory.dat` — Shranjeni podatki obrazcev
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrirana kopija sejnih piškotkov
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Omrežni dnevnik

## LICENCA
WebScape je na voljo pod [licenco MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
