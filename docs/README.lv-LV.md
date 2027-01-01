# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · **Latviešu** · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape ir Windows tīmekļa pārlūks ar cilnēm, satura filtriem un teksta režīmu. Tas ļauj arī pārlūkot attālo
serveru mapes un lejupielādēt failus. Tas rāda arī RSS un Atom plūsmas.

## ĪSINĀJUMTAUSTIŅI
- Ctrl+L — Atvērt vietu
- Ctrl+K / Ctrl+E — Meklēt
- Ctrl+T — Jauna cilne
- Ctrl+W — Aizvērt cilni
- Ctrl+Shift+T — Atvērt aizvērto cilni
- Alt+Up — Vienu līmeni augšup
- F5 / Ctrl+R — Pārlādēt
- Ctrl+F5 — Piespiedu pārlāde
- Ctrl+F — Atrast
- Ctrl+D — Pievienot grāmatzīmēm pašreizējo cilni
- Ctrl+Shift+B — Pārvaldīt grāmatzīmes
- Ctrl+Shift+H — Parādīt visu vēsturi
- Ctrl+Shift+Del — Notīrīt datus
- Ctrl+O — Atvērt datni
- Ctrl+S — Saglabāt lapu kā
- Ctrl+P — Drukāt
- Ctrl+I — Lapas informācija
- Ctrl+Shift+S — Uzņemt redzamo apgabalu
- Ctrl+J — Lejupielādes
- Ctrl+G — Iestatījumi
- F1 — Palīdzība

## ADRESE UN MEKLĒŠANA
Ievadiet adresi kreisajā laukā un nospiediet Enter. Ja shēma nav norādīta, pārlūks nosaka protokolu pēc porta.
Ja ports nav norādīts vai nav zināms, tiek izmantots HTTPS. Iepriekšējie ieraksti pieejami nolaižamajos
sarakstos. Esc atjauno pašreizējo adresi. Ja saraksts ir atvērts, pirmā Esc nospiešana to aizver.

Izvēlieties meklētāju izvēlnē Iespējas → Izvēlēties meklētājprogrammu. Izvēle tiek saglabāta. Ievadiet
vaicājumu labajā laukā un nospiediet Enter, lai rezultātus atvērtu jaunā cilnē.

Pēc veiksmīgas lapas ielādes vēsturē tiek saglabāta gala adrese pēc iespējamās pāradresācijas.

## CILNES
Ctrl+T atver cilni, Ctrl+W to aizver, un Ctrl+Shift+T atkal atver pēdējo aizvērto cilni. Noklikšķiniet uz
saites, turot Ctrl, lai to atvērtu jaunā cilnē.

Ar peles labo pogu noklikšķiniet uz cilnes, lai kopētu lapas nosaukumu vai adresi.

## SKATS
**Skats → Rādīt tikai kā tekstu**

Izvēle attiecas uz pašreizējo domēnu. Noklusējuma režīmu var izvēlēties iestatījumos. Var aizpildīt un nosūtīt
veidlapas, kurām nav nepieciešams JavaScript. Skaņa ir izslēgta. Teksta režīmā attēli ir redzami kā saites.

Ctrl+M izslēdz vai atkal ieslēdz aktīvās cilnes skaņu. MUT norāda, ka skaņa ir izslēgta.

**EKRĀNUZŅĒMUMI**

Izvēlnē Rīki varat uzņemt redzamo apgabalu (Ctrl+Shift+S), visu lapu vai visu pārlūkprogrammas logu. Formātu
un atrašanās vietu izvēlieties Windows dialoglodziņā.

## TĪKLA AIZSARDZĪBA UN IESTATĪJUMI
Statusa josla rāda ielādes norisi un saites adresi zem rādītāja. Tīkla žurnālā redzami bloķētie pieprasījumi.
Tīkla izņēmumos varat atļaut domēnus pašreizējai vietnei. Lai atļautu savienojumus starp vietnēm, pievienojiet
to domēnus vienai grupai.

- Fails → Strādāt nesaistē
- Rīki → Atjaunināt filtru sarakstus tūlīt

## IESTATĪJUMI
Ctrl+G atver iestatījumus. Vispārīgajos iestatījumos varat rādīt aktīvās cilnes nosaukumu treknrakstā un
priekšskatījuma vietā izmantot Windows drukas dialoglodziņu.

**Izplūdes un domēnas izņēmumi**

Izpildītajā laukā iestatījums ir pēc domēna vai iepriekšējā domēna.

Vēstures iestatījumos izvēlieties, cik apmeklēto lapu un aizvērto ciļņu rādīt izvēlnē.

Pēc starpniekservera iestatījumu maiņas restartējiet WebScape.

## ATBALSTĪTIE PROTOKOLI
HTTP, HTTPS, Gopher, Gopher ar TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Izmantojot FTP, FTPS, SFTP, FSP un WebDAV, varat pārlūkot mapes un lejupielādēt failus. Servera saturu nevar
mainīt. TFTP gadījumā ievadiet pilnu ceļu uz failu. Lai ar SCP lejupielādētu visu mapi, tās adreses beigās
pievienojiet slīpsvītru.

**Adrešu piemēri**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-PASTS · NNTP**

Ja izmantojat IMAP vai IMAPS, vispirms izvēlieties mapi. Nelasītās vēstules serverī paliek atzīmētas kā
nelasītas. Lai lasītu vēstuli, noklikšķiniet uz tās tāpat kā POP3 vai POP3S gadījumā. Atveriet NNTP rakstu no
saraksta. Lai lejupielādētu pielikumu, noklikšķiniet uz tā saites.

## LEJUPIELĀDES
Ja ievadāt faila adresi, lejupielādes laikā tā paliek adreses joslā. Ja lejupielādi sākat, noklikšķinot uz
saites, paliek lapas adrese.

Ja lejupielāde sākas fonā, saglabāšanas logs tiek atvērts tikai pēc attiecīgās cilnes izvēles. Atjaunojot
cilni, fails vairs nav jāsaglabā, ja lejupielāžu vēsturē šī lejupielāde ir atzīmēta kā pabeigta. Lai failu
lejupielādētu vēlreiz, cilnē ar tā adresi nospiediet F5.

Izvēlieties katras lejupielādes mērķi. Ctrl+J atver lejupielāžu pārvaldnieku. Noņemot ierakstu, fails paliek
diskā.

Varat arī ievilkt attēlu no lapas mapē failu pārlūkā.

## GRĀMATZĪMES
Ctrl+D pievieno grāmatzīmi. Grāmatzīmes var kārtot mapēs vai importēt no Firefox dublējumkopijas.

**Grāmatzīmes → Pievienot plūsmu grāmatzīmēm**

Izvēlieties kādu no lapā piedāvātajām RSS vai Atom plūsmām. Mainot teksta režīmu, atvērtā plūsma netiek
ielādēta no jauna.

**Grāmatzīmes → Pārvaldīt grāmatzīmes** (Ctrl+Shift+B)

- Fails → Atvērt (Enter) · Jauna grāmatzīme (Ctrl+N) · Jauna mape (Ctrl+Shift+N)
- Fails → Importēt (Ctrl+I) — XML · ZIP · JSON (Firefox) · Saīsnes
- Fails → Eksportēt (Ctrl+E) — XML · ZIP · Saīsnes
- Fails → Importēt mapi (Ctrl+Shift+I) · Eksportēt uz mapi (Ctrl+Shift+E)
- Labot → Pārdēvēt (F2) · Pārvietot · Dzēst (Del) · Noņemt dublikātus
- Skats → Pārlādēt (F5) · Atjaunināt (Ctrl+F5) · Apturēt atjaunināšanu (Esc)

Saīsnes — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 atkārtoti ielādē grāmatzīmju sarakstu. Ctrl+F5 atjaunina atlasīto grāmatzīmju nosaukumus un saglabā gala
adreses pēc pāradresācijas. Parasta lapas atvēršana nemaina grāmatzīmes adresi. Esc atceļ iesākto rediģēšanu
vai vilkšanu. Pretējā gadījumā Esc aptur atjaunināšanu.

Lai atvērtu grāmatzīmi, veiciet dubultklikšķi jebkurā vietā tās rindā. Notīrot vēsturi, katrai grāmatzīmei
saglabājas apmeklējumu skaits un pēdējā apmeklējuma laiks. Ja pēdējā apmeklējuma laiks nav zināms, attiecīgais
lauks paliek tukšs. Mapēm abi lauki ir tukši.

Kolonnas “Pievienots” un “Pēdējā atjaunināšana” attiecas gan uz grāmatzīmēm, gan mapēm. Pārdēvējot grāmatzīmi,
mainot tās adresi vai sekmīgi atjauninot grāmatzīmi, mainās gan grāmatzīmes, gan tās mapes pēdējās
atjaunināšanas laiks. Tas mainās arī tad, ja pēc atjaunināšanas nosaukums un adrese paliek nemainīgi. Lapas
apmeklēšana šo laiku nemaina. Mapes atjaunināšanas laiks mainās arī tad, ja mapi pārdēvējat vai pārvietojat,
pievienojat vienumu tieši šai mapei vai noņemat to tieši no šīs mapes.

Ja vecākā XML datnē trūkst izveides vai atjaunināšanas datuma, WebScape izmanto datnes pēdējo izmaiņu datumu
un laiku. Visi datumi tiek rādīti pēc vietējā laika un izvēlētajā saskarnes valodā. Eksportējot XML formātā,
tiek saglabāti datumi un apmeklējumu skaits.

## PRASĪBAS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILĒŠANA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instalējiet C++ darbvirsmas lietotņu izstrādes rīkus. Atveriet risinājumu programmā Visual Studio un
kompilējiet to no jauna. Trūkstošās atkarības tiks lejupielādētas automātiski.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## SAGLABĀTIE DATI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Iestatījumi
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domēnu grupas, vietņu iestatījumi un saglabātās cilnes
  - Adreses joslas vēsture · Meklēšanas vēsture
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Grāmatzīmes
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Pārlūkošanas vēsture
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Lejupielāžu vēsture
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Vietņu dati
  - `FormHistory.dat` — Saglabātie veidlapu dati
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrēta sesijas sīkfailu kopija
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Tīkla žurnāls

## LICENCE
WebScape ir pieejams saskaņā ar [MIT licenci](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
