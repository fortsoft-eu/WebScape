# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · **Română** ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape este un browser pentru Windows cu file, filtre de conținut și mod text. Permite și navigarea în
directoare de pe servere la distanță și descărcarea fișierelor. Afișează și fluxuri RSS și Atom.

## COMENZI RAPIDE DE LA TASTATURĂ
- Ctrl+L — Deschide o adresă
- Ctrl+K / Ctrl+E — Caută
- Ctrl+T — Filă nouă
- Ctrl+W — Închide fila
- Ctrl+Shift+T — Redeschide fila închisă
- Alt+Up — Urcă un nivel
- F5 / Ctrl+R — Reîncarcă
- Ctrl+F5 — Forțează reîncărcarea
- Ctrl+F — Căutare
- Ctrl+D — Marchează fila actuală
- Ctrl+Shift+B — Gestionează marcajele
- Ctrl+Shift+H — Arată tot istoricul
- Ctrl+Shift+Del — Șterge datele
- Ctrl+O — Deschide un fișier
- Ctrl+S — Salvează pagina ca
- Ctrl+P — Printează
- Ctrl+I — Informații despre pagină
- Ctrl+Shift+S — Capturează zona vizibilă
- Ctrl+J — Descărcări
- Ctrl+G — Preferințe
- F1 — Ajutor

## ADRESĂ ȘI CĂUTARE
Introdu o adresă în câmpul din stânga și apasă Enter. Dacă omiteți schema, browserul alege protocolul în
funcție de port. Dacă portul lipsește sau este necunoscut, folosește HTTPS. Intrările anterioare se găsesc în
listele derulante. Esc restabilește adresa curentă. Dacă lista este deschisă, prima apăsare a tastei Esc o
închide.

Alege motorul de căutare din Opțiuni → Alege motorul de căutare. Opțiunea se salvează. Scrie în câmpul din
dreapta și apasă Enter pentru a deschide rezultatele într-o filă nouă.

După încărcarea cu succes a paginii, istoricul reține adresa finală după eventualele redirecționări.

## FILE
Ctrl+T deschide o filă, Ctrl+W o închide, iar Ctrl+Shift+T redeschide ultima filă închisă. Ține apăsată tasta
Ctrl când faci clic pe un link pentru a-l deschide într-o filă nouă.

Faceți clic dreapta pe o filă pentru a copia titlul sau adresa paginii.

## VIZUALIZARE
**Vizualizare → Afișează doar ca text**

Opțiunea se aplică domeniului curent. Alegeți modul implicit în preferințe. Puteți completa și trimite
formularele care nu necesită JavaScript. Sunetul este dezactivat. În modul text, imaginile apar ca linkuri.

Ctrl+M dezactivează sau reactivează sunetul filei active. MUT indică faptul că sunetul este dezactivat.

**CAPTURI DE ECRAN**

În meniul Instrumente poți captura zona vizibilă (Ctrl+Shift+S), întreaga pagină sau întreaga fereastră a
browserului. Alege formatul și destinația în dialogul Windows.

## PROTECȚIA REȚELEI ȘI PREFERINȚE
Bara de stare arată progresul încărcării și adresa linkului de sub cursor. Jurnalul de rețea listează cererile
blocate. În excepțiile de rețea poți permite domenii pentru site-ul curent. Pentru a permite conexiuni între
site-uri, adaugă domeniile lor în același grup.

- Fișier → Lucrează offline
- Instrumente → Actualizează listele de filtre acum

## PREFERINȚE
Ctrl+G deschide preferințele. În secțiunea General poți afișa titlul filei active cu caractere aldine și poți
folosi fereastra de imprimare Windows în locul previzualizării.

**Extensiuni și excepții de domeniu**

O casetă completată moșteneste setarea din domeniul principal sau de parapoartă.

În setările istoricului, alegeți câte pagini vizitate și file închise să apară în meniu.

Repornește WebScape după ce modifici setările proxy.

## PROTOCOALE ACCEPTATE
HTTP, HTTPS, Gopher, Gopher prin TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Prin FTP, FTPS, SFTP, FSP și WebDAV puteți răsfoi dosare și descărca fișiere. Accesul este doar pentru citire.
Pentru TFTP, introduceți calea completă a fișierului. Pentru a descărca un dosar întreg prin SCP, terminați
adresa cu o bară oblică.

**Exemple de adrese**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-MAIL · NNTP**

Pentru IMAP sau IMAPS, alegeți mai întâi un dosar. Mesajele necitite rămân marcate ca necitite pe server.
Faceți clic pe mesaj pentru a-l citi, la fel ca în cazul POP3 sau POP3S. Deschideți un articol NNTP din listă.
Faceți clic pe linkul unui atașament pentru a-l descărca.

## DESCĂRCĂRI
Dacă introduceți adresa unui fișier, aceasta rămâne în bara de adrese în timpul descărcării. Dacă porniți
descărcarea dintr-un link, rămâne adresa paginii.

Dacă descărcarea începe în fundal, dialogul de salvare apare când selectați fila respectivă. La restaurarea
filei, WebScape nu mai solicită salvarea fișierului dacă istoricul indică o descărcare finalizată de la acea
adresă. Pentru a descărca din nou fișierul, apăsați F5 în fila cu adresa acestuia.

Alege destinația fiecărui fișier descărcat. Ctrl+J deschide managerul de descărcări. Eliminarea unei intrări
păstrează fișierul pe disc.

Puteți și să glisați o imagine din pagină într-un dosar din Explorer.

## MARCAJE
Ctrl+D adaugă un marcaj. Poți organiza marcajele în dosare sau importa o copie de siguranță Firefox.

**Marcaje → Adaugă un flux la marcaje**

Alegeți unul dintre fluxurile RSS sau Atom oferite de pagină. Schimbarea modului text nu reîncarcă fluxul
deschis.

**Marcaje → Gestionează marcajele** (Ctrl+Shift+B)

- Fișier → Deschide (Enter) · Marcaj nou (Ctrl+N) · Dosar nou (Ctrl+Shift+N)
- Fișier → Importă (Ctrl+I) — XML · ZIP · JSON (Firefox) · Comenzi rapide
- Fișier → Exportă (Ctrl+E) — XML · ZIP · Comenzi rapide
- Fișier → Importă un dosar (Ctrl+Shift+I) · Exportă într-un dosar (Ctrl+Shift+E)
- Editare → Redenumește (F2) · Mută · Șterge (Del) · Elimină duplicatele
- Vizualizare → Reîncarcă (F5) · Actualizează (Ctrl+F5) · Oprește actualizarea (Esc)

Comenzi rapide — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 reîncarcă lista de marcaje. Ctrl+F5 actualizează titlurile marcajelor selectate și salvează adresele finale
după redirecționări. Simpla vizitare a paginii nu schimbă adresa marcajului. Esc anulează editarea sau
tragerea în curs. În caz contrar, oprește actualizarea.

Faceți dublu clic oriunde pe rândul unui marcaj pentru a-l deschide. Ștergerea istoricului păstrează numărul
de vizite și data ultimei vizite pentru fiecare marcaj. Dacă nu se cunoaște momentul ultimei vizite, câmpul
respectiv rămâne necompletat. Pentru dosare, ambele câmpuri sunt goale.

Coloanele „Data adăugării” și „Ultima actualizare” se aplică atât marcajelor, cât și dosarelor. Când
redenumiți un marcaj, îi schimbați adresa sau îl actualizați cu succes, se modifică data ultimei actualizări
atât pentru marcaj, cât și pentru dosarul în care se află. Acest lucru se întâmplă chiar dacă titlul și adresa
rămân neschimbate după actualizare. Vizitarea paginii nu modifică această dată. Data unui dosar se schimbă și
când îl redenumiți, îl mutați sau adăugați ori eliminați un element direct în acel dosar.

Dacă într-un fișier XML mai vechi lipsește data creării sau a actualizării, WebScape folosește data și ora
ultimei modificări a fișierului. Toate datele sunt afișate la ora locală și în limba aleasă pentru interfață.
La exportul în format XML se păstrează datele și numărul de vizite.

## CERINȚE
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILARE
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instalați instrumentele pentru dezvoltarea aplicațiilor desktop în C++. Deschide soluția în Visual Studio și
recompileaz-o. Dependențele lipsă se descarcă automat.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## DATE SALVATE
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferințe
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupuri de domenii, setări pentru site-uri și file salvate
  - Istoricul barei de adrese · Istoricul căutărilor
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcaje
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Istoricul de navigare
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Istoricul descărcărilor
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Datele site-urilor
  - `FormHistory.dat` — Date salvate în formulare
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Copie criptată a modulelor cookie de sesiune
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Jurnal de rețea

## LICENȚĂ
WebScape este disponibil sub [licența MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
