# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · **Hrvatski** ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape je web-preglednik za Windows s karticama, filtrima sadržaja i tekstualnim načinom prikaza. Omogućuje
i pregled udaljenih mapa i preuzimanje datoteka. Prikazuje i RSS i Atom kanale.

## TIPKOVNI PREČACI
- Ctrl+L — Otvori lokaciju
- Ctrl+K / Ctrl+E — Traži
- Ctrl+T — Nova kartica
- Ctrl+W — Zatvori karticu
- Ctrl+Shift+T — Ponovno otvori zatvorenu karticu
- Ctrl+N — Novi prozor
- Alt+Left — Natrag
- Alt+Right — Naprijed
- Alt+Up — Jednu razinu gore
- Ctrl+Alt+Up — Jednu razinu gore (Nova kartica)
- F5 / Ctrl+R — Učitaj ponovo
- Ctrl+F5 / Ctrl+Shift+R — Prisilno ponovo učitaj
- Esc — Zaustavi
- Alt+Home — Početna
- Ctrl+U — Izvorni kod
- Ctrl+0 — Stvarna veličina
- F11 — Cjeloekranski prikaz
- F12 — Razvojni alati
- Ctrl+F — Pronađi
- F3 — Pronađi sljedeće
- Shift+F3 — Pronađi prethodno
- Ctrl+D — Dodaj zabilješku
- Ctrl+Shift+D — Dodaj sve kartice u zabilješke
- Ctrl+Shift+B — Upravljaj zabilješkama
- Ctrl+Shift+H — Prikaži svu povijest
- Ctrl+Shift+Del — Obriši podatke
- Ctrl+O — Otvori datoteku
- Ctrl+S — Spremi stranicu kao
- Ctrl+P — Ispiši
- Ctrl+I — Informacije o stranici
- Ctrl+Shift+S — Snimi vidljivo područje
- Ctrl+J — Preuzimanja
- Ctrl+G — Postavke
- F1 — Pomoć

## ADRESA I PRETRAŽIVANJE
Unesite adresu u lijevo polje i pritisnite Enter. Ako izostavite protokol, preglednik ga određuje prema
priključku. Ako priključak nije naveden ili nije poznat, upotrebljava HTTPS. Prethodni su unosi u padajućim
popisima. Esc vraća trenutačnu adresu. Ako je popis otvoren, prvi pritisak na Esc ga zatvara.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Odaberite tražilicu u izborniku Mogućnosti → Odaberi tražilicu. Odabir se sprema. Unesite upit u desno polje i
pritisnite Enter za otvaranje rezultata u novoj kartici.

Ako je aktivna kartica prazna, WebScape u njoj otvara rezultate pretraživanja i knjižne oznake.

Nakon uspješnog učitavanja stranice u povijest se sprema konačna adresa nakon mogućih preusmjeravanja.

## KARTICE
Ctrl+T otvara karticu, Ctrl+W je zatvara, a Ctrl+Shift+T ponovno otvara zadnju zatvorenu karticu. Držite Ctrl
dok klikate poveznicu da biste je otvorili u novoj kartici.

Karticu premjestite povlačenjem ulijevo ili udesno. Zatvorite je srednjom tipkom miša. U postavkama možete
uključiti i zatvaranje dvostrukim klikom.

Desnom tipkom miša kliknite karticu da biste kopirali naslov ili adresu stranice.

## SPREMNIK
**Datoteka → Novi spremnik → Dodaj novi spremnik…**

Ctrl+T otvara karticu u spremniku Default. Poveznice se otvaraju u istom spremniku. Desnom tipkom miša
kliknite poveznicu za odabir drugog spremnika. Prijave, podaci web-mjesta, povijest i postavke proxyja su
odvojeni. Knjižne oznake i pravila mrežne zaštite su zajednički. Dvaput kliknite naziv na traci stanja za
postavke proxyja. Default se ondje ne prikazuje.

Ctrl+Shift+T ponovno otvara posljednju karticu zatvorenu u trenutačnom spremniku.

**Otvori poveznicu u novoj kartici spremnika** → [Spremnik]

## POGLED
**Pogled → Prikaži samo kao tekst**

Ova se postavka odnosi na trenutačnu domenu. Zadani način rada odaberite u postavkama. Možete ispuniti i
poslati obrasce koji ne zahtijevaju JavaScript. Zvuk je isključen. U tekstualnom prikazu slike se pojavljuju
kao poveznice.

Ctrl+M isključuje ili ponovno uključuje zvuk aktivne kartice. MUT označava da je zvuk isključen.

Razina zumiranja sprema se za trenutačnu domenu. Poddomene nasljeđuju tu razinu ako za njih ne odaberete
drugu.

Pogled → Stil stranice
Preglednik pamti odabrani stil za stranice iste domene koje nude iste stilove. Isključivanje stilova je
privremeno.

**SNIMKE ZASLONA**

U izborniku Alati možete snimiti vidljivo područje (Ctrl+Shift+S), cijelu stranicu ili cijeli prozor
preglednika. Odaberite format i mjesto u dijaloškom okviru sustava Windows.

## UREĐIVANJE
Ctrl+F traži na stranici, a F3 prelazi na sljedeći rezultat.
Razlikuj velika i mala slova · Samo cijele riječi · Regularni izraz

## MREŽNA ZAŠTITA I POSTAVKE
Traka stanja prikazuje tijek učitavanja i adresu poveznice ispod pokazivača. Mrežni zapisnik prikazuje
blokirane zahtjeve. U mrežnim iznimkama možete dopustiti domene za trenutačnu stranicu.

Poveznice i rezultate pretraživanja na drugim web-mjestima možete otvoriti bez dodavanja iznimke. Zahtjevi
stranice prema drugim domenama ostaju blokirani. Označite ovu mogućnost da biste blokirali i poveznice koje
sami otvarate.

**Ctrl+G → Općenito → Blokiraj i prelaske na druge domene koje pokrene korisnik**

**Alati → Mrežne iznimke**

- Zabranjene zahtjeve → Dozvolite odabrane domene
- Dozvoli domene → Dodavanje `*` · Editiranje (F2) · Uklonite iznimku

Zvjezdica (`*`) dopušta trenutačnom web-mjestu pristup svim domenama, čak i u pozadini. Da biste ograničili
pristup, dopustite samo potrebne domene. Pritisnite F2 za uređivanje odabrane iznimke.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Grupa domena**

Dodavanje → example.org, example.net

Domene u istoj grupi mogu međusobno učitavati sadržaj. Ako dodate `*`, svako navedeno web-mjesto može
učitavati sadržaj sa svih domena. Unesite barem jedan naziv domene.

Mogućnosti → Omogući JavaScript · Dopusti kolačiće

- Datoteka → Izvanmrežni rad
- Alati → Ažuriraj popise filtara sada

**Alati → Mrežni zapisnik**

- F9 — Pauziraj · Alt+F7 — Ponovno učitaj od početka · F7 — Ponovno učitaj kraj zapisnika
- Ctrl+Shift+L — Prelamanje redaka · Ctrl+M — Kopiraj put datoteke
- Ctrl+Shift+T — Uvijek na vrhu · Ctrl+U — Otvori pomoću
- Ctrl+J — Kopiraj naziv datoteke · Ctrl+K — Kopiraj put mape

## POSTAVKE
Ctrl+G otvara postavke. U općim postavkama možete podebljati naslov aktivne kartice i umjesto pretpregleda
ispisa koristiti dijaloški okvir za ispis u sustavu Windows.

**Iznimke domena**

Popunjeni okvir naslijedi postavku iz matične domene ili podrazumevano.

Nakon promjene postavki proxyja ponovno pokrenite WebScape.

## POVIJEST
- Ctrl+Shift+H — Prikaži svu povijest
- Ctrl+Shift+Del — Obriši podatke
- Ctrl+Shift+T — Ponovno otvori zatvorenu karticu
- Povijest → Nedavno zatvorene kartice → Vrati sve kartice

Ctrl+Shift+Del briše odabrane podatke u svim spremnicima. Za samo jedan spremnik odaberite ga pod Ctrl+G →
Povijest.

Traka stanja prikazuje ukupnu veličinu predmemorije svih spremnika. Dvoklikom na veličinu brišete samo
predmemoriju aktivnog spremnika.

U postavkama povijesti odaberite koliko će se posjećenih stranica i zatvorenih kartica prikazivati u
izborniku.

Na kartici Povijest možete zasebno izbrisati povijest, kolačiće i podatke iz obrazaca. Prijedloge u obrascima
i automatsko dovršavanje adresa i upita možete isključiti neovisno jedno o drugom. Lozinke se ne prikazuju u
prijedlozima. Nakon brisanja kolačića možda ćete se morati ponovno prijaviti na neka web-mjesta.

## PODRŽANI PROTOKOLI
HTTP, HTTPS, Gopher, Gopher preko TLS-a (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Putem FTP-a, FTPS-a, SFTP-a, FSP-a i WebDAV-a možete pregledavati mape i preuzimati datoteke. Pristup je samo
za čitanje. Za TFTP unesite cijelu putanju do datoteke. Za preuzimanje cijele mape putem SCP-a dodajte kosu
crtu na kraj adrese.

**Primjeri adresa**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**POŠTA · NNTP**

Ako upotrebljavate IMAP ili IMAPS, najprije odaberite mapu. Nepročitane poruke ostaju nepročitane na
poslužitelju. Kliknite na poruku da biste je pročitali, kao i uz POP3 ili POP3S. Otvorite članak NNTP-a s
popisa. Kliknite poveznicu privitka da biste ga preuzeli.

## PREUZIMANJA
Ako upišete adresu datoteke, ona ostaje u adresnoj traci tijekom preuzimanja. Ako preuzimanje pokrenete putem
poveznice, ostaje adresa stranice.

Ako preuzimanje počne u pozadini, dijaloški okvir za spremanje prikazuje se tek kad odaberete tu karticu. Pri
vraćanju kartice WebScape ne traži ponovno spremanje ako je preuzimanje u povijesti označeno kao dovršeno. Za
ponovno preuzimanje pritisnite F5 na kartici s adresom datoteke.

Odaberite odredište za svako preuzimanje. Ctrl+J otvara upravitelj preuzimanja. Uklanjanjem zapisa datoteka
ostaje na disku.

Sliku možete i povući sa stranice u mapu u Eksploreru za datoteke.

## ZABILJEŠKE
Ctrl+D dodaje zabilješku. Zabilješke možete složiti u mape ili uvesti sigurnosnu kopiju iz Firefoxa.

FAV se prikazuje na traci stanja kada cijela adresa stranice, uključujući protokol i upit, odgovara
zabilješci.

**Zabilješke → Dodaj kanal u zabilješke**

Odaberite jedan od RSS ili Atom kanala koje stranica nudi. Promjena tekstualnog prikaza ne učitava ponovno
otvoreni kanal.

**Zabilješke → Upravljaj zabilješkama** (Ctrl+Shift+B)

- Datoteka → Otvori (Enter) · Nova zabilješka (Ctrl+N) · Nova mapa (Ctrl+Shift+N)
- Datoteka → Uvezi (Ctrl+I) — XML · ZIP · JSON (Firefox) · Prečaci
- Datoteka → Izvezi (Ctrl+E) — XML · ZIP · Prečaci
- Datoteka → Uvezi mapu (Ctrl+Shift+I) · Izvezi u mapu (Ctrl+Shift+E)
- Uredi → Preimenuj (F2) · Premjesti · Izbriši (Del) · Ukloni duplikate
- Pogled → Ponovno učitaj (F5) · Ažuriraj (Ctrl+F5) · Zaustavi ažuriranje (Esc)

Prečaci — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 ponovno učitava popis zabilješki. Ctrl+F5 ažurira naslove odabranih zabilješki i sprema konačne adrese
nakon preusmjeravanja. Uobičajen posjet stranici ne mijenja adresu zabilješke. Esc prekida uređivanje ili
povlačenje mišem. Inače zaustavlja ažuriranje.

Da biste otvorili zabilješku, dvaput kliknite bilo gdje u njezinu retku. Nakon brisanja povijesti svaka
zabilješka zadržava broj posjeta i vrijeme posljednjeg posjeta. Ako vrijeme posljednjeg posjeta nije poznato,
odgovarajuće polje ostaje prazno. Za mape su oba polja prazna.

Stupci „Dodano” i „Posljednje ažuriranje” odnose se na zabilješke i mape. Kad preimenujete zabilješku,
promijenite joj adresu ili je uspješno ažurirate, mijenja se vrijeme posljednjeg ažuriranja zabilješke i mape
u kojoj se nalazi. To vrijedi i ako naslov i adresa nakon ažuriranja ostanu isti. Posjet stranici ne mijenja
to vrijeme. Vrijeme ažuriranja mape mijenja se i kad je preimenujete ili premjestite, dodate stavku izravno u
nju ili uklonite stavku izravno iz nje.

Ako u starijoj XML datoteci nedostaje datum stvaranja ili ažuriranja, WebScape upotrebljava datum i vrijeme
posljednje izmjene datoteke. Svi se datumi prikazuju prema lokalnom vremenu i na odabranom jeziku sučelja. Pri
izvozu u XML čuvaju se datumi i broj posjeta.

## ZAHTJEVI
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## PREVOĐENJE PROGRAMA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instalirajte alate za razvoj aplikacija za stolna računala u jeziku C++. Otvorite rješenje u programu Visual
Studio i ponovno ga izgradite. Ovisnosti koje nedostaju preuzimaju se automatski.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SPREMLJENI PODACI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Postavke
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupe domena, postavke web-mjesta i spremljene kartice
  - Spremnik · Postavke proxyja
  - Povijest adresne trake · Povijest pretraživanja
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Zabilješke
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Povijest pregledavanja
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Povijest preuzimanja
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Podaci web-mjesta
  - `FormHistory.dat` — Spremljeni podaci obrazaca
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Šifrirana kopija kolačića sesije
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Mrežni zapisnik

Default → `<id> = 0`

## LICENCIJA
WebScape je dostupan pod [licencijom MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
