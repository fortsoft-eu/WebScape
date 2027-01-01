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

## SCORCIATOIE DA TASTIERA
- Ctrl+L — Apri indirizzo
- Ctrl+K / Ctrl+E — Cerca
- Ctrl+T — Nuova scheda
- Ctrl+W — Chiudi scheda
- Ctrl+Shift+T — Riapri scheda chiusa
- Alt+Up — Sali di un livello
- F5 / Ctrl+R — Ricarica
- Ctrl+F5 — Forza ricaricamento
- Ctrl+F — Trova
- Ctrl+D — Aggiungi scheda corrente ai segnalibri
- Ctrl+Shift+B — Gestisci segnalibri
- Ctrl+Shift+H — Visualizza la cronologia
- Ctrl+Shift+Del — Cancella dati
- Ctrl+O — Apri file
- Ctrl+S — Salva pagina con nome
- Ctrl+P — Stampa
- Ctrl+I — Informazioni sulla pagina
- Ctrl+Shift+S — Cattura area visibile
- Ctrl+J — Download
- Ctrl+G — Preferenze
- F1 — Aiuto

## INDIRIZZO E RICERCA
Digita un indirizzo a sinistra e premi Invio. Se ometti lo schema, il browser ricava il protocollo dalla porta
indicata. Se la porta manca o non è riconosciuta, usa HTTPS. Le voci precedenti sono disponibili negli elenchi
a discesa. Premi Esc per ripristinare l’indirizzo della pagina corrente. Se l’elenco è aperto, la prima
pressione di Esc lo chiude.

Scegli il motore di ricerca in Opzioni → Scegli motore di ricerca. La scelta viene salvata. Digita la ricerca
nel campo a destra e premi Invio per aprire i risultati in una nuova scheda.

Se la pagina viene caricata correttamente, la cronologia registra l’indirizzo finale dopo eventuali
reindirizzamenti.

## SCHEDE
Ctrl+T apre una scheda, Ctrl+W la chiude e Ctrl+Shift+T riapre l’ultima scheda chiusa. Puoi aprirne una anche
con un doppio clic nello spazio libero della barra. Ctrl+Tab / Ctrl+Shift+Tab cambia scheda. Tieni premuto
Ctrl quando fai clic su un collegamento per aprirlo in un’altra scheda. Nelle preferenze puoi ripristinare le
schede all’avvio.

Fai clic con il pulsante destro su una scheda per copiare il titolo o l’indirizzo della pagina.

## VISUALIZZA
**Visualizza → Mostra solo come testo**

Questo comando si applica al dominio corrente. Il modo predefinito si sceglie nelle preferenze. È possibile
compilare e inviare i moduli che non richiedono JavaScript. L’audio è disattivato. In modalità testo le
immagini appaiono come collegamenti.

Ctrl+M disattiva o riattiva l’audio della scheda corrente. MUT indica che l’audio è disattivato.

**SCHERMATE**

Nel menu Strumenti puoi catturare l’area visibile (Ctrl+Shift+S), l’intera pagina o l’intera finestra del
browser. Scegli il formato e la destinazione nella finestra di dialogo di Windows.

## PROTEZIONE DI RETE E PREFERENZE
La barra di stato mostra il caricamento, l’IP del server quando disponibile e la destinazione del collegamento
sotto il puntatore. Il registro di rete elenca le richieste bloccate. Nelle eccezioni di rete puoi autorizzare
domini per il sito corrente o rimuovere un’autorizzazione. Per consentire le connessioni tra più siti,
aggiungi i loro domini allo stesso gruppo.

- File → Lavora non in linea
- Strumenti → Aggiorna ora gli elenchi dei filtri

## PREFERENZE
Ctrl+G apre le preferenze. In Generale puoi mostrare in grassetto il titolo della scheda attiva e usare la
finestra di stampa di Windows al posto dell’anteprima.

**Estensioni e eccezioni di dominio**

Una casella riempita eredita l'impostazione dal dominio madre o dalla predefinita.

Nelle preferenze della cronologia puoi scegliere quante pagine visitate e schede chiuse visualizzare nel menu.

Riavvia WebScape dopo aver cambiato le impostazioni del proxy.

## PROTOCOLLI SUPPORTATI
HTTP, HTTPS, Gopher, Gopher su TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Con FTP, FTPS, SFTP, FSP e WebDAV puoi esplorare le cartelle e scaricare i file. L’accesso è in sola lettura.
Per TFTP, inserisci il percorso completo del file. Per scaricare un’intera cartella tramite SCP, termina
l’indirizzo con una barra.

**Esempi di indirizzi**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**POSTA · NNTP**

Con IMAP o IMAPS, selezionare prima una cartella. Sul server i messaggi non letti rimangono tali. Come con
POP3 o POP3S, fare clic sul messaggio per leggerlo. Apri un articolo NNTP dall’elenco. Fai clic sul link di un
allegato per scaricarlo.

## DOWNLOAD
Se inserisci l’indirizzo di un file, questo rimane nella barra degli indirizzi durante il download. Se avvii
il download da un link, rimane l’indirizzo della pagina.

Se il download parte in secondo piano, la finestra di salvataggio appare quando selezioni la scheda
interessata. Al ripristino della scheda, WebScape non chiede di salvare di nuovo il file se la cronologia
indica che il download è stato completato. Per scaricarlo di nuovo, premi F5 nella scheda con il suo
indirizzo.

Scegli la destinazione di ogni download. Ctrl+J apre la gestione dei download. Rimuovere una voce lascia il
file sul disco.

Puoi anche trascinare un’immagine dalla pagina in una cartella di Esplora file.

## SEGNALIBRI
Ctrl+D aggiunge un segnalibro. Il gestore dei segnalibri consente di organizzarli in cartelle e importare un
backup di Firefox.

**Segnalibri → Aggiungi un feed ai segnalibri**

Scegli uno dei feed RSS o Atom della pagina. Cambiando la modalità testo il feed aperto non viene ricaricato.

**Segnalibri → Gestisci segnalibri** (Ctrl+Shift+B)

- File → Apri (Enter) · Nuovo segnalibro (Ctrl+N) · Nuova cartella (Ctrl+Shift+N)
- File → Importa (Ctrl+I) — XML · ZIP · JSON (Firefox) · Collegamenti
- File → Esporta (Ctrl+E) — XML · ZIP · Collegamenti
- File → Importa cartella (Ctrl+Shift+I) · Esporta in una cartella (Ctrl+Shift+E)
- Modifica → Rinomina (F2) · Sposta · Elimina (Del) · Rimuovi duplicati
- Visualizza → Ricarica (F5) · Aggiorna (Ctrl+F5) · Interrompi aggiornamento (Esc)

Collegamenti — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 ricarica l’elenco dei segnalibri. Ctrl+F5 aggiorna i titoli dei segnalibri selezionati e salva gli
indirizzi finali dopo i reindirizzamenti. La semplice visita di una pagina non cambia l’indirizzo salvato. Esc
annulla la modifica o il trascinamento in corso. In caso contrario, interrompe l’aggiornamento.

Per aprire un segnalibro, fare doppio clic in un punto qualsiasi della sua riga. Cancellando la cronologia si
conservano il numero di visite e la data dell’ultima visita di ciascun segnalibro. Se non si conosce l’ora
dell’ultima visita, il relativo campo rimane vuoto. Per le cartelle entrambi i campi rimangono vuoti.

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
  - Cronologia della barra degli indirizzi · Cronologia delle ricerche
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Segnalibri
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Cronologia di navigazione
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Cronologia dei download
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Dati dei siti
  - `FormHistory.dat` — Dati dei moduli salvati
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Copia crittografata dei cookie di sessione
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Registro di rete

## LICENZA
WebScape è disponibile con [licenza MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
