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

## PROTOCOALE ACCEPTATE
HTTP, HTTPS, Gopher, Gopher prin TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## MARCAJE
**Marcaje → Gestionează marcajele** (Ctrl+Shift+B)

- Fișier → Deschide (Enter) · Marcaj nou (Ctrl+N) · Dosar nou (Ctrl+Shift+N)
- Fișier → Importă (Ctrl+I) — XML · ZIP · JSON (Firefox) · Comenzi rapide
- Fișier → Exportă (Ctrl+E) — XML · ZIP · Comenzi rapide
- Fișier → Importă un dosar (Ctrl+Shift+I) · Exportă într-un dosar (Ctrl+Shift+E)
- Editare → Redenumește (F2) · Mută · Șterge (Del) · Elimină duplicatele
- Vizualizare → Reîncarcă (F5) · Actualizează (Ctrl+F5) · Oprește actualizarea (Esc)

Comenzi rapide — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 reîncarcă arborele din `bookmarks.xml`. Ctrl+F5 actualizează titlurile și adresele marcajelor selectate cu
date de pe web. Esc anulează editarea sau tragerea în curs. În caz contrar, oprește actualizarea.

Faceți dublu clic oriunde pe rândul unui marcaj pentru a-l deschide. Datele din coloanele „Vizite” și „Ultima
vizită” provin din istoricul de navigare al profilului. WebScape le salvează în `bookmarks.xml`, astfel încât
se păstrează și după ștergerea istoricului. Dacă nu se cunoaște momentul ultimei vizite, câmpul respectiv
rămâne necompletat. Pentru dosare, ambele câmpuri sunt goale.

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
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcaje
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Istoricul de navigare
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Istoricul descărcărilor
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Datele site-urilor
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Copie criptată a modulelor cookie de sesiune
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Jurnal de rețea

## LICENȚĂ
WebScape este disponibil sub [licența MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
