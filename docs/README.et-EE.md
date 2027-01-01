# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · **Eesti** · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape on kaartide, sisufiltrite ja tekstirežiimiga veebibrauser Windowsile. Sellega saab sirvida ka
kaugserveri kaustu ja faile alla laadida. Brauser kuvab ka RSS- ja Atomi vooge.

## KIIRKLAHVID
- Ctrl+L — Ava asukoht
- Ctrl+K / Ctrl+E — Otsi
- Ctrl+T — Uus kaart
- Ctrl+W — Sulge kaart
- Ctrl+Shift+T — Ava suletud kaart uuesti
- Ctrl+N — Uus aken
- Alt+Left — Tagasi
- Alt+Right — Edasi
- Alt+Up — Ühe taseme võrra üles
- Ctrl+Alt+Up — Ühe taseme võrra üles (Uus kaart)
- F5 / Ctrl+R — Laadi uuesti
- Ctrl+F5 / Ctrl+Shift+R — Laadi uuesti vahemäluta
- Esc — Peata
- Alt+Home — Avaleht
- Ctrl+U — Lähtekood
- Ctrl+0 — Tegelik suurus
- F11 — Täisekraani režiim
- F12 — Arendaja tööriistad
- Ctrl+F — Otsi
- F3 — Otsi järgmine
- Shift+F3 — Otsi eelmine
- Ctrl+D — Lisa praegune kaart järjehoidjasse
- Ctrl+Shift+D — Lisa kõik kaardid järjehoidjatesse
- Ctrl+Shift+B — Halda järjehoidjaid
- Ctrl+Shift+H — Näita kogu ajalugu
- Ctrl+Shift+Del — Kustuta andmed
- Ctrl+O — Ava fail
- Ctrl+S — Salvesta veebileht kui
- Ctrl+P — Prindi
- Ctrl+I — Lehe teave
- Ctrl+Shift+S — Tee ekraanipilt nähtavast alast
- Ctrl+J — Allalaadimised
- Ctrl+G — Eelistused
- F1 — Abi

## AADRESS JA VEEBIOTSING
Sisesta vasakule aadress ja vajuta Enter. Kui skeem puudub, valib brauser protokolli pordi järgi. Kui port
puudub või on tundmatu, kasutatakse HTTPS-i. Varasemad sisestused leiad rippmenüüdest. Esc taastab praeguse
aadressi. Kui loend on avatud, sulgeb esimene Esc-vajutus selle.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Vali otsingumootor menüüst Valikud → Vali otsingumootor. Valik salvestatakse. Sisesta päring parempoolsele
väljale ja vajuta Enter. Tulemused avanevad uuel kaardil.

Kui aktiivne kaart on tühi, avab WebScape sellel otsingutulemused ja järjehoidjad.

Lehe eduka laadimise korral salvestatakse ajalukku lõplik aadress pärast võimalikke ümbersuunamisi.

## KAARDID
Ctrl+T avab kaardi, Ctrl+W sulgeb selle ja Ctrl+Shift+T avab viimati suletud kaardi uuesti. Klõpsa lingil
Ctrl-klahvi all hoides, et avada see uuel kaardil.

Kaardi teisaldamiseks lohista seda vasakule või paremale. Hiire keskmine nupp sulgeb kaardi. Eelistustes saab
lubada ka sulgemise topeltklõpsuga.

Lehe pealkirja või aadressi kopeerimiseks paremklõpsake kaardil.

## KONTEINER
**Fail → Uus konteiner → Lisa uus konteiner…**

Ctrl+T avab vahekaardi konteineris Default. Lingid avanevad samas konteineris. Teise konteineri valimiseks
paremklõpsake linki. Sisselogimised, saidiandmed, ajalugu ja puhverserveri sätted on eraldi. Järjehoidjad ja
võrgukaitse reeglid on ühised. Puhverserveri seadistamiseks topeltklõpsake olekuribal nime. Default seal ei
kuvata.

Ctrl+Shift+T avab uuesti praeguses konteineris viimati suletud kaardi.

**Ava link uuel konteinerikaardil** → [Konteiner]

## VAADE
**Vaade → Kuva ainult tekstina**

See valik kehtib praeguse domeeni kohta. Vaikerežiimi saad valida eelistustes. Saad täita ja saata vorme, mis
ei vaja JavaScripti. Heli on välja lülitatud. Tekstirežiimis kuvatakse pilte linkidena.

Ctrl+M vaigistab aktiivse kaardi või taastab heli. MUT näitab, et heli on vaigistatud.

Suumitase salvestatakse praeguse domeeni jaoks. Alamdomeenid kasutavad sama taset, kui te ei määra neile muud
taset.

Vaade → Veebilehe stiil
Brauser jätab stiili meelde sama domeeni lehtedel, millel on sama stiilivalik. Stiilide väljalülitamine on
ajutine.

**EKRAANIPILDID**

Tööriistade menüüst saad jäädvustada nähtava ala (Ctrl+Shift+S), kogu lehe või terve brauseriakna. Vali
vorming ja asukoht Windowsi salvestusdialoogis.

## REDIGEERI
Ctrl+F otsib lehelt, F3 liigub järgmise vaste juurde.
Tõstutundlik · Ainult terved sõnad · Regulaaravaldis

## VÕRGUKAITSE JA EELISTUSED
Olekuriba näitab laadimise edenemist ja kursori all oleva lingi aadressi. Võrgulogis on blokeeritud päringud.
Võrguerandites saab lubada praegusele saidile vajalikke domeene.

Teiste saitide linke ja otsingutulemusi saab avada erandit lisamata. Lehe enda päringud teistele domeenidele
on endiselt blokeeritud. Kui soovite blokeerida ka enda avatavad lingid, märkige see ruut.

**Ctrl+G → Üldine → Blokeeri ka kasutaja algatatud liikumine teistele domeenidele**

**Tööriistad → Võrguerandid**

- Välja arvatud taotlused → Võta välja valitud domeenid
- Lõigustatud domeenid → Lisada `*` · Editeerida (F2) · Väljaandmine

Tärn (`*`) lubab praegusel saidil pöörduda kõigi domeenide poole, ka taustal. Juurdepääsu piiramiseks lubage
ainult vajalikud domeenid. Valitud erandi muutmiseks vajutage F2.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Domineerühmad**

Lisada → example.org, example.net

Sama rühma domeenid saavad üksteiselt sisu laadida. Kui lisate märgi `*`, saab iga loetletud sait laadida sisu
kõigilt domeenidelt. Sisestage vähemalt üks domeeninimi.

Valikud → Luba JavaScript · Luba küpsised

- Fail → Tööta võrguta
- Tööriistad → Uuenda filtriloendeid kohe

**Tööriistad → Võrgulogi**

- F9 — Peata · Alt+F7 — Laadi algusest uuesti · F7 — Laadi logi lõpp uuesti
- Ctrl+Shift+L — Reamurdmine · Ctrl+M — Kopeeri faili tee
- Ctrl+Shift+T — Alati peal · Ctrl+U — Ava rakendusega
- Ctrl+J — Kopeeri faili nimi · Ctrl+K — Kopeeri kausta tee

## EELISTUSED
Ctrl+G avab eelistused. Üldsätetes saad aktiivse kaardi pealkirja paksus kirjas kuvada ja kasutada
prindieelvaate asemel Windowsi printimisdialoogi.

**Piiranguid ja domeenide erandeid**

Täidetud lahed pärinevad seadistamisest emandomeeni või eelmudeliku domenia.

Pärast puhverserveri sätete muutmist taaskäivita WebScape.

## AJALUGU
- Ctrl+Shift+H — Näita kogu ajalugu
- Ctrl+Shift+Del — Kustuta andmed
- Ctrl+Shift+T — Ava suletud kaart uuesti
- Ajalugu → Hiljuti suletud kaardid → Taasta kõik kaardid

Ctrl+Shift+Del kustutab valitud andmed kõigist konteineritest. Ühe konteineri jaoks vali see jaotises Ctrl+G →
Ajalugu.

Olekuriba näitab kõigi konteinerite vahemälu kogumahtu. Topeltklõps mahul tühjendab ainult aktiivse konteineri
vahemälu.

Ajaloosätetes saate valida, mitu külastatud lehte ja suletud kaarti menüüs kuvatakse.

Ajaloo vahekaardil saad ajaloo, küpsised ja salvestatud vormiandmed eraldi kustutada. Vormisoovitused ning
aadresside ja otsingute automaatse lõpetamise saad eraldi välja lülitada. Paroole ei soovitata. Pärast
küpsiste kustutamist võib mõnel saidil olla vaja uuesti sisse logida.

## TOETATUD PROTOKOLLID
HTTP, HTTPS, Gopher, Gopher üle TLS-i (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

FTP, FTPS-i, SFTP, FSP ja WebDAV-i kaudu saate sirvida kaustu ja laadida alla faile. Serveri sisu muuta ei
saa. TFTP puhul sisestage faili täielik tee. Terve kausta allalaadimiseks SCP kaudu lisage aadressi lõppu
kaldkriips.

**Aadresside näited**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-POST · NNTP**

IMAP-i või IMAPS-i kasutamisel valige esmalt kaust. Lugemata kirjad jäävad serveris lugemata kirjadeks. Kirja
lugemiseks klõpsake sellel nagu POP3 või POP3S puhul. Avage loendist NNTP-artikkel. Manuse allalaadimiseks
klõpsake selle lingil.

## ALLALAADIMISED
Kui sisestate faili aadressi, jääb see allalaadimise ajal aadressiribale. Lingi kaudu allalaadimisel jääb
sinna lehe aadress.

Kui allalaadimine algab taustal, ilmub salvestusaken alles vastava kaardi valimisel. Kaardi taastamisel ei
küsita uuesti salvestuskohta, kui allalaadimiste ajaloos on sellelt aadressilt lõpetatud allalaadimine. Faili
uuesti allalaadimiseks vajutage faili aadressiga kaardil F5.

Vali iga allalaadimise sihtkoht. Ctrl+J avab allalaadimiste halduri. Kirje eemaldamisel jääb fail kettale.

Pildi saate lohistada ka lehelt File Exploreri kausta.

## JÄRJEHOIDJAD
Ctrl+D lisab järjehoidja. Järjehoidjaid saab kaustadesse paigutada ja Firefoxi varukoopiast importida.

Olekuribal kuvatakse FAV, kui lehe täielik aadress koos protokolli ja päringuga vastab järjehoidjale.

**Järjehoidjad → Lisa voog järjehoidjatesse**

Vali üks lehe pakutavatest RSS- või Atomi voogudest. Tekstirežiimi muutmine ei laadi avatud voogu uuesti.

**Järjehoidjad → Halda järjehoidjaid** (Ctrl+Shift+B)

- Fail → Ava (Enter) · Uus järjehoidja (Ctrl+N) · Uus kaust (Ctrl+Shift+N)
- Fail → Impordi (Ctrl+I) — XML · ZIP · JSON (Firefox) · Otseteed
- Fail → Ekspordi (Ctrl+E) — XML · ZIP · Otseteed
- Fail → Impordi kaust (Ctrl+Shift+I) · Ekspordi kausta (Ctrl+Shift+E)
- Redigeerimine → Nimeta ümber (F2) · Teisalda · Kustuta (Del) · Eemalda duplikaadid
- Vaade → Laadi uuesti (F5) · Uuenda (Ctrl+F5) · Peata uuendamine (Esc)

Otseteed — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 laadib järjehoidjate loendi uuesti. Ctrl+F5 uuendab valitud järjehoidjate pealkirju ja salvestab
ümbersuunamiste järel lõplikud aadressid. Lehe tavapärane avamine ei muuda järjehoidja aadressi. Esc tühistab
poolelioleva muutmise või lohistamise. Muul juhul peatab Esc uuendamise.

Järjehoidja avamiseks tee topeltklõps selle rea mis tahes kohas. Ajaloo kustutamisel säilivad iga järjehoidja
külastuste arv ja viimase külastuse aeg. Kui viimase külastuse aeg pole teada, jääb vastav väli tühjaks.
Kaustade puhul on mõlemad väljad tühjad.

Veerud „Lisatud“ ja „Viimati uuendatud“ kehtivad nii järjehoidjate kui ka kaustade kohta. Kui muudad
järjehoidja nime või aadressi või uuendad järjehoidjat edukalt, muutub nii järjehoidja kui ka seda sisaldava
kausta viimase uuendamise aeg. See kehtib ka siis, kui pealkiri ja aadress jäävad uuendamisel samaks. Lehe
külastamine uuendamise aega ei muuda. Kausta uuendamise aeg muutub ka siis, kui muudad kausta nime, teisaldad
kausta, lisad üksuse otse sellesse kausta või eemaldad üksuse otse sellest kaustast.

Kui vanemas XML-failis puudub loomise või uuendamise kuupäev, kasutab WebScape faili viimase muutmise aega.
Kõik kuupäevad kuvatakse kohaliku aja järgi ja valitud kasutajaliidese keeles. XML-vormingusse eksportimisel
säilivad kuupäevad ja külastuste arvud.

## SÜSTEEMINÕUDED
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILEERIMINE
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Paigaldage C++ töölauarakenduste arendustööriistad. Ava lahendus Visual Studios ja kompileeri see uuesti.
Puuduvad sõltuvused laaditakse automaatselt alla.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SALVESTATUD ANDMED
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Eelistused
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domeenirühmad, saitide sätted ja salvestatud kaardid
  - Konteiner · Puhverserveri sätted
  - Aadressiriba ajalugu · Otsinguajalugu
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Järjehoidjad
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Sirvimisajalugu
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Allalaadimiste ajalugu
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Saitide andmed
  - `FormHistory.dat` — Salvestatud vormiandmed
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Seansiküpsiste krüptitud koopia
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Võrgulogi

Default → `<id> = 0`

## LITSENTS
WebScape on saadaval [MIT-litsentsiga](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
