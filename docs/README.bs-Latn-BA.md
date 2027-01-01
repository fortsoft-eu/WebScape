# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · **Bosanski** · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je web preglednik za Windows s karticama, filtrima sadržaja i tekstualnim načinom prikaza. Omogućava
i pregled udaljenih direktorija i preuzimanje datoteka. Prikazuje i RSS i Atom kanale.

## PREČICE NA TASTATURI
- Ctrl+L — Otvori lokaciju
- Ctrl+K / Ctrl+E — Traži
- Ctrl+T — Nova kartica
- Ctrl+W — Zatvori karticu
- Ctrl+Shift+T — Ponovo otvori zatvorenu karticu
- Alt+Up — Jedan nivo gore
- F5 / Ctrl+R — Obnovi
- Ctrl+F5 — Prisilno ponovo učitaj
- Ctrl+F — Pronađi
- Ctrl+D — Dodaj zabilješku
- Ctrl+Shift+B — Upravljaj zabilješkama
- Ctrl+Shift+H — Prikaz cijele historije
- Ctrl+Shift+Del — Obriši podatke
- Ctrl+O — Otvori datoteku
- Ctrl+S — Spasi stranicu kao
- Ctrl+P — Štampaj
- Ctrl+I — Informacije o stranici
- Ctrl+Shift+S — Snimi vidljivo područje
- Ctrl+J — Preuzimanja
- Ctrl+G — Postavke
- F1 — Pomoć

## ADRESA I PRETRAGA
Unesite adresu u lijevo polje i pritisnite Enter. Ako izostavite protokol, preglednik ga određuje prema portu.
Ako port nedostaje ili je nepoznat, koristi HTTPS. Raniji unosi nalaze se u padajućim listama. Esc vraća
trenutnu adresu. Ako je spisak otvoren, prvi pritisak na Esc ga zatvara.

Odaberite pretraživač u meniju Opcije → Odaberi pretraživač. Izbor se pamti. U desno polje unesite upit i
pritisnite Enter da otvorite rezultate u novoj kartici.

Nakon uspješnog učitavanja stranice u historiju se upisuje konačna adresa nakon mogućih preusmjeravanja.

## KARTICE
Ctrl+T otvara karticu, Ctrl+W je zatvara, a Ctrl+Shift+T ponovo otvara posljednju zatvorenu karticu. Držite
Ctrl dok klikate na poveznicu da je otvorite u novoj kartici.

Kliknite desnim dugmetom na karticu da kopirate naslov ili adresu stranice.

## PRIKAZ
**Prikaz → Prikazuj samo kao tekst**

Ova postavka vrijedi za trenutnu domenu. Zadani način rada odaberite u postavkama. Možete popuniti i poslati
obrasce koji ne zahtijevaju JavaScript. Zvuk je isključen. U tekstualnom prikazu slike se prikazuju kao veze.

Ctrl+M isključuje ili ponovo uključuje zvuk aktivne kartice. MUT označava da je zvuk isključen.

**SNIMCI EKRANA**

U meniju Alati možete snimiti vidljivo područje (Ctrl+Shift+S), cijelu stranicu ili cijeli prozor preglednika.
Odaberite format i mjesto u dijalogu Windowsa.

## MREŽNA ZAŠTITA I POSTAVKE
Statusna traka prikazuje tok učitavanja i adresu poveznice ispod pokazivača. Mrežni dnevnik prikazuje
blokirane zahtjeve. U mrežnim izuzecima možete dozvoliti domene za trenutno web-mjesto. Da biste dozvolili
veze između web stranica, dodajte njihove domene u istu grupu.

- Datoteka → Radi offline
- Alati → Ažuriraj liste filtera sada

## POSTAVKE
Ctrl+G otvara postavke. U općim postavkama možete podebljati naslov aktivne kartice i umjesto pregleda prije
štampanja koristiti Windowsov dijalog za štampanje.

**Ekstenzije i iznimke domena**

Popunjeni okvir nasleđuje postavku iz domena matične ili preduslovne.

U postavkama historije izaberite koliko će se posjećenih stranica i zatvorenih kartica prikazati u meniju.

Nakon promjene postavki proxyja ponovo pokrenite WebScape.

## PODRŽANI PROTOKOLI
HTTP, HTTPS, Gopher, Gopher preko TLS-a (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Putem FTP-a, FTPS-a, SFTP-a, FSP-a i WebDAV-a možete pregledati fascikle i preuzimati datoteke. Pristup je
samo za čitanje. Za TFTP unesite cijelu putanju do datoteke. Za preuzimanje cijele fascikle putem SCP-a
dodajte kosu crtu na kraj adrese.

**Primjeri adresa**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**POŠTA · NNTP**

Ako koristite IMAP ili IMAPS, prvo odaberite fasciklu. Nepročitane poruke ostaju nepročitane na serveru.
Kliknite na poruku da je pročitate, kao i kod POP3 ili POP3S. Otvorite NNTP članak sa spiska. Kliknite na vezu
priloga da biste ga preuzeli.

## PREUZIMANJA
Ako upišete adresu datoteke, ona ostaje u adresnoj traci tokom preuzimanja. Ako preuzimanje pokrenete putem
veze, ostaje adresa stranice.

Ako preuzimanje počne u pozadini, dijalog za čuvanje prikazat će se tek kad odaberete tu karticu. Pri
obnavljanju kartice WebScape ne traži ponovno spremanje ako historija preuzimanja pokazuje da je preuzimanje
završeno. Za ponovno preuzimanje pritisnite F5 na kartici s adresom datoteke.

Odaberite mjesto za svaki preuzeti fajl. Ctrl+J otvara upravitelj preuzimanja. Uklanjanje zapisa ostavlja
datoteku na disku.

Sliku možete i prevući sa stranice u fasciklu u pregledniku datoteka.

## ZABILJEŠKE
Ctrl+D dodaje zabilješku. Zabilješke možete složiti u fascikle ili uvesti iz sigurnosne kopije Firefoxa.

**Zabilješke → Dodaj kanal u zabilješke**

Odaberite neki od RSS ili Atom kanala koje stranica nudi. Promjena tekstualnog prikaza ne učitava ponovo
otvoreni kanal.

**Zabilješke → Upravljaj zabilješkama** (Ctrl+Shift+B)

- Datoteka → Otvori (Enter) · Nova zabilješka (Ctrl+N) · Nova fascikla (Ctrl+Shift+N)
- Datoteka → Uvezi (Ctrl+I) — XML · ZIP · JSON (Firefox) · Prečice
- Datoteka → Izvezi (Ctrl+E) — XML · ZIP · Prečice
- Datoteka → Uvezi fasciklu (Ctrl+Shift+I) · Izvezi u fasciklu (Ctrl+Shift+E)
- Uredi → Preimenuj (F2) · Premjesti · Obriši (Del) · Ukloni duplikate
- Prikaz → Ponovo učitaj (F5) · Ažuriraj (Ctrl+F5) · Zaustavi ažuriranje (Esc)

Prečice — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 ponovo učitava spisak zabilješki. Ctrl+F5 ažurira naslove odabranih zabilješki i čuva konačne adrese nakon
preusmjeravanja. Obična posjeta stranici ne mijenja adresu zabilješke. Esc prekida uređivanje ili povlačenje
mišem. U suprotnom zaustavlja ažuriranje.

Da biste otvorili zabilješku, dvaput kliknite bilo gdje u njenom redu. Nakon brisanja historije svaka
zabilješka zadržava broj posjeta i vrijeme posljednje posjete. Ako vrijeme posljednje posjete nije poznato,
odgovarajuće polje ostaje prazno. Za fascikle su oba polja prazna.

Kolone „Dodano“ i „Posljednje ažuriranje“ odnose se i na zabilješke i na fascikle. Kad preimenujete
zabilješku, promijenite joj adresu ili je uspješno ažurirate, mijenja se vrijeme posljednjeg ažuriranja
zabilješke i fascikle u kojoj se nalazi. To vrijedi i ako naslov i adresa nakon ažuriranja ostanu isti.
Posjeta stranici ne mijenja to vrijeme. Vrijeme ažuriranja fascikle mijenja se i kad je preimenujete ili
premjestite, dodate stavku direktno u nju ili uklonite stavku direktno iz nje.

Ako u starijoj XML datoteci nedostaje datum kreiranja ili ažuriranja, WebScape koristi datum i vrijeme
posljednje izmjene datoteke. Svi datumi prikazuju se prema lokalnom vremenu i na odabranom jeziku interfejsa.
Pri izvozu u XML čuvaju se datumi i broj posjeta.

## ZAHTJEVI
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## PREVOĐENJE PROGRAMA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instalirajte alate za razvoj desktop aplikacija u jeziku C++. Otvorite rješenje u programu Visual Studio i
ponovo ga izgradite. Zavisnosti koje nedostaju preuzimaju se automatski.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SPREMLJENI PODACI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Postavke
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupe domena, postavke web lokacija i sačuvane kartice
  - Historija adresne trake · Historija pretraživanja
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Zabilješke
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historija pregledavanja
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historija preuzimanja
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Podaci web lokacija
  - `FormHistory.dat` — Sačuvani podaci obrazaca
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrirana kopija kolačića sesije
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Mrežni dnevnik

## LICENCA
WebScape je dostupan pod [licencom MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
