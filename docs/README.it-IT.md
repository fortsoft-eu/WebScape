# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · **Italiano** · [Português](README.pt-PT.md) · [Polski](README.pl-PL.md) ·
[Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape è un browser per Windows con schede, filtri per i contenuti e modalità testo. Permette anche di
esplorare cartelle remote e scaricare file. Visualizza anche i feed RSS e Atom.

## PROTOCOLLI SUPPORTATI
HTTP, HTTPS, Gopher, Gopher su TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## SEGNALIBRI
**Segnalibri → Gestisci segnalibri** (Ctrl+Shift+B)

- File → Apri (Enter) · Nuovo segnalibro (Ctrl+N) · Nuova cartella (Ctrl+Shift+N)
- File → Importa (Ctrl+I) — XML · ZIP · JSON (Firefox) · Collegamenti
- File → Esporta (Ctrl+E) — XML · ZIP · Collegamenti
- File → Importa cartella (Ctrl+Shift+I) · Esporta in una cartella (Ctrl+Shift+E)
- Modifica → Rinomina (F2) · Sposta · Elimina (Del) · Rimuovi duplicati
- Visualizza → Ricarica (F5) · Aggiorna (Ctrl+F5) · Interrompi aggiornamento (Esc)

Collegamenti — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 ricarica l’albero da `bookmarks.xml`. Ctrl+F5 aggiorna i titoli e gli indirizzi dei segnalibri selezionati
con i dati del Web. Esc annulla la modifica o il trascinamento in corso. In caso contrario, interrompe
l’aggiornamento.

Per aprire un segnalibro, fare doppio clic in un punto qualsiasi della sua riga. I dati delle colonne «Visite»
e «Ultima visita» provengono dalla cronologia di navigazione del profilo. WebScape li salva in `bookmarks.xml`
e li conserva anche se si cancella la cronologia. Se non si conosce l’ora dell’ultima visita, il relativo
campo rimane vuoto. Per le cartelle entrambi i campi rimangono vuoti.

Le colonne «Data di aggiunta» e «Ultimo aggiornamento» riguardano sia i segnalibri sia le cartelle. Quando si
rinomina un segnalibro, se ne modifica l’indirizzo o lo si aggiorna con successo, cambia la data dell’ultimo
aggiornamento sia del segnalibro sia della cartella che lo contiene. Questo avviene anche se il titolo e
l’indirizzo restano invariati dopo l’aggiornamento. Visitare la pagina non modifica la data. La data di una
cartella cambia anche quando la si rinomina o la si sposta oppure si aggiunge o si rimuove un elemento
direttamente al suo interno.

Se in un vecchio file XML manca la data di creazione o di aggiornamento, WebScape usa la data e l’ora
dell’ultima modifica del file. Tutte le date sono visualizzate nell’ora locale e nella lingua scelta per
l’interfaccia. L’esportazione in XML conserva le date e il numero di visite.

## REQUISITI
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILAZIONE
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installare il carico di lavoro per lo sviluppo di applicazioni desktop con C++. Apri la soluzione in Visual
Studio e ricompilala. Le dipendenze mancanti vengono scaricate automaticamente.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## DATI SALVATI
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferenze
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Gruppi di domini, impostazioni dei siti e schede salvate
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Segnalibri
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Cronologia di navigazione
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Cronologia dei download
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Dati dei siti
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Copia crittografata dei cookie di sessione
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Registro di rete

## LICENZA
WebScape è disponibile con [licenza MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
