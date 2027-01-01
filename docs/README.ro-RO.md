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
- Ctrl+N — Fereastră nouă
- Alt+Left — Înapoi
- Alt+Right — Înainte
- Alt+Up — Urcă un nivel
- Ctrl+Alt+Up — Urcă un nivel (Filă nouă)
- F5 / Ctrl+R — Reîncarcă
- Ctrl+F5 / Ctrl+Shift+R — Forțează reîncărcarea
- Esc — Oprește
- Alt+Home — Acasă
- Ctrl+U — Cod sursă
- Ctrl+0 — Mărime reală
- F11 — Ecran complet
- F12 — Instrumente pentru dezvoltatori
- Ctrl+F — Căutare
- F3 — Găsește următorul
- Shift+F3 — Găsește precedentul
- Ctrl+D — Marchează fila actuală
- Ctrl+Shift+D — Adaugă toate filele la marcaje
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

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Alege motorul de căutare din Opțiuni → Alege motorul de căutare. Opțiunea se salvează. Scrie în câmpul din
dreapta și apasă Enter pentru a deschide rezultatele într-o filă nouă.

Dacă fila activă este goală, WebScape o folosește pentru rezultatele căutării și marcaje.

După încărcarea cu succes a paginii, istoricul reține adresa finală după eventualele redirecționări.

## FILE
Ctrl+T deschide o filă, Ctrl+W o închide, iar Ctrl+Shift+T redeschide ultima filă închisă. Ține apăsată tasta
Ctrl când faci clic pe un link pentru a-l deschide într-o filă nouă.

Trage fila spre stânga sau spre dreapta pentru a o muta. Un clic cu butonul din mijloc o închide. Poți activa
închiderea prin dublu clic în preferințe.

Faceți clic dreapta pe o filă pentru a copia titlul sau adresa paginii.

## CONTAINER
**Fișier → Container nou → Adaugă un container nou…**

Ctrl+T deschide o filă în Default. Linkurile se deschid în același container. Faceți clic dreapta pe un link
pentru a alege alt container. Fiecare container are propriile sesiuni, date ale site-urilor, istoric și
setări proxy. Marcajele și regulile de protecție a rețelei sunt comune. Faceți dublu clic pe numele din bara
de stare pentru a configura proxy-ul. Default nu apare acolo.

Ctrl+Shift+T redeschide ultima filă închisă în containerul curent.

**Deschide linkul într-o filă nouă de container** → [Container]

## VIZUALIZARE
**Vizualizare → Afișează doar ca text**

Opțiunea se aplică domeniului curent. Alegeți modul implicit în preferințe. Puteți completa și trimite
formularele care nu necesită JavaScript. Sunetul este dezactivat. În modul text, imaginile apar ca linkuri.

Ctrl+M dezactivează sau reactivează sunetul filei active. MUT indică faptul că sunetul este dezactivat.

Nivelul de zoom se salvează pentru domeniul curent. Subdomeniile îl moștenesc dacă nu le atribuiți un alt
nivel.

Vizualizare → Stilul paginii
Browserul reține stilul ales pentru paginile din același domeniu care oferă aceleași stiluri. Dezactivarea
stilurilor este temporară.

**CAPTURI DE ECRAN**

În meniul Instrumente poți captura zona vizibilă (Ctrl+Shift+S), întreaga pagină sau întreaga fereastră a
browserului. Alege formatul și destinația în dialogul Windows.

## EDITARE
Ctrl+F caută în pagină, iar F3 trece la următorul rezultat.
Potrivire majuscule/minuscule · Numai cuvinte întregi · Expresie regulată

## PROTECȚIA REȚELEI ȘI PREFERINȚE
Bara de stare arată progresul încărcării și adresa linkului de sub cursor. Jurnalul de rețea listează cererile
blocate. În excepțiile de rețea poți permite domenii pentru site-ul curent.

Poți deschide linkuri și rezultate ale căutării pe alte site-uri fără să adaugi o excepție. Solicitările
paginii către alte domenii rămân blocate. Bifează această opțiune pentru a bloca și linkurile pe care le
deschizi.

**Ctrl+G → General → Blochează și navigarea către alte domenii inițiată de utilizator**

**Instrumente → Excepții de rețea**

- Cereri blocate → Permiteți domenii selectate
- Domenii permise → Adăugaţi `*` · Editarea (F2) · Îndepărtaţi excepţia

Asteriscul (`*`) permite site-ului curent să contacteze orice domeniu, inclusiv în fundal. Pentru a limita
accesul, permite numai domeniile necesare. Apasă F2 pentru a edita excepția selectată.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Grupuri de domenii**

Adăugaţi → example.org, example.net

Domeniile din același grup pot încărca conținut unele de la altele. Cu `*`, fiecare site din listă poate
încărca date de pe orice domeniu. Introdu cel puțin un nume de domeniu.

Opțiuni → Activează JavaScript · Permite cookie-urile

- Fișier → Lucrează offline
- Instrumente → Actualizează listele de filtre acum

**Instrumente → Jurnal de rețea**

- F9 — Pauză · Alt+F7 — Reîncarcă de la început · F7 — Reîncarcă sfârșitul jurnalului
- Ctrl+Shift+L — Încadrare pe rânduri · Ctrl+M — Copiază calea fișierului
- Ctrl+Shift+T — Întotdeauna deasupra · Ctrl+U — Deschide cu
- Ctrl+J — Copiază numele fișierului · Ctrl+K — Copiază calea dosarului

## PREFERINȚE
Ctrl+G deschide preferințele. În secțiunea General poți afișa titlul filei active cu caractere aldine și poți
folosi fereastra de imprimare Windows în locul previzualizării.

**Extensiuni și excepții de domeniu**

O casetă completată moșteneste setarea din domeniul principal sau de parapoartă.

Repornește WebScape după ce modifici setările proxy.

## ISTORIC
- Ctrl+Shift+H — Arată tot istoricul
- Ctrl+Shift+Del — Șterge datele
- Ctrl+Shift+T — Redeschide fila închisă
- Istoric → File închise recent → Restaurează toate filele

Ctrl+Shift+Del șterge datele selectate din toate containerele. Pentru un singur container, selectați-l în
Ctrl+G → Istoric.

Bara de stare afișează dimensiunea totală a memoriei cache pentru toate containerele. Faceți dublu clic pe
dimensiune pentru a goli doar memoria cache a containerului activ.

În setările istoricului, alegeți câte pagini vizitate și file închise să apară în meniu.

În fila Istoric poți șterge separat istoricul, cookie-urile și datele salvate în formulare. Poți dezactiva
separat sugestiile din formulare și completarea automată a adreselor și a căutărilor. Parolele nu apar în
sugestii. Dacă ștergi cookie-urile, poate fi necesar să te autentifici din nou pe anumite site-uri.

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

FAV apare în bara de stare dacă adresa completă a paginii, inclusiv protocolul și parametrii interogării,
corespunde unui marcaj.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Container · Setări proxy
  - Istoricul barei de adrese · Istoricul căutărilor
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcaje
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Istoricul de navigare
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Istoricul descărcărilor
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Datele site-urilor
  - `FormHistory.dat` — Date salvate în formulare
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Copie criptată a modulelor cookie de sesiune
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Jurnal de rețea

Default → `<id> = 0`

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
