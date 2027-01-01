# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · **Deutsch** · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · [Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) ·
[Hrvatski](README.hr-HR.md) · [Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) ·
[Беларуская](README.be-BY.md) · [Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) ·
[Српски](README.sr-Cyrl-RS.md) · [Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape ist ein Webbrowser für Windows mit Tabs, Inhaltsfiltern und einem Textmodus. Sie können auch
entfernte Verzeichnisse durchsuchen und Dateien herunterladen. Auch RSS- und Atom-Feeds lassen sich anzeigen.

## TASTENKOMBINATIONEN
- Ctrl+L — Adresse öffnen
- Ctrl+K / Ctrl+E — Suchen
- Ctrl+T — Neuer Tab
- Ctrl+W — Tab schließen
- Ctrl+Shift+T — Geschlossenen Tab wieder öffnen
- Ctrl+N — Neues Fenster
- Alt+Left — Zurück
- Alt+Right — Vor
- Alt+Up — Eine Ebene nach oben
- Ctrl+Alt+Up — Eine Ebene nach oben (Neuer Tab)
- F5 / Ctrl+R — Neu laden
- Ctrl+F5 / Ctrl+Shift+R — Neuladen erzwingen
- Esc — Stopp
- Alt+Home — Startseite
- Ctrl+U — Quelltext
- Ctrl+0 — Tatsächliche Größe
- F11 — Vollbild
- F12 — Entwicklertools
- Ctrl+F — Suchen
- F3 — Weitersuchen
- Shift+F3 — Rückwärts weitersuchen
- Ctrl+D — Aktuellen Tab als Lesezeichen hinzufügen
- Ctrl+Shift+D — Lesezeichen für alle Tabs hinzufügen
- Ctrl+Shift+B — Lesezeichen verwalten
- Ctrl+Shift+H — Gesamte Chronik anzeigen
- Ctrl+Shift+Del — Daten löschen
- Ctrl+O — Datei öffnen
- Ctrl+S — Seite speichern unter
- Ctrl+P — Drucken
- Ctrl+I — Seiteninformationen
- Ctrl+Shift+S — Sichtbaren Bereich aufnehmen
- Ctrl+J — Downloads
- Ctrl+G — Einstellungen
- F1 — Hilfe

## ADRESSE UND WEBSUCHE
Geben Sie links eine Adresse ein und drücken Sie Enter. Ohne Schema bestimmt der angegebene Port das
Protokoll. Fehlt der Port oder ist er unbekannt, wird HTTPS verwendet. In den Auswahllisten stehen frühere
Eingaben. Mit Esc stellen Sie die Adresse der aktuellen Seite wieder her. Ist die Liste geöffnet, schließt der
erste Druck auf Esc die Liste.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Wählen Sie unter Optionen → Suchmaschine auswählen eine Suchmaschine. Die Auswahl wird gespeichert. Geben Sie
rechts den Suchbegriff ein und drücken Sie Enter. Die Ergebnisse erscheinen in einem neuen Tab.

Ist der aktive Tab leer, verwendet WebScape ihn für Suchergebnisse und Lesezeichen.

Wenn eine Seite erfolgreich geladen wurde, enthält die Chronik die endgültige Adresse nach möglichen
Weiterleitungen.

## TABS
Ctrl+T öffnet einen Tab, Ctrl+W schließt ihn und Ctrl+Shift+T öffnet den letzten geschlossenen Tab erneut. Ein
Doppelklick auf die freie Fläche der Tableiste öffnet ebenfalls einen Tab. Mit Ctrl+Tab / Ctrl+Shift+Tab
wechseln Sie zwischen Tabs. Halten Sie beim Anklicken eines Links Ctrl gedrückt, wenn er in einem neuen Tab
geöffnet werden soll. In den Einstellungen können Sie offene Tabs beim nächsten Start wiederherstellen lassen.

Ziehen Sie einen Tab nach links oder rechts, um ihn zu verschieben. Ein Mittelklick schließt ihn. In den
Einstellungen können Sie das Schließen per Doppelklick aktivieren.

Klicken Sie mit der rechten Maustaste auf einen Tab, um den Titel oder die Adresse der Seite zu kopieren.

## CONTAINER
**Datei → Neuer Container → Neuen Container hinzufügen…**

Ctrl+T öffnet einen Tab in Default. Links bleiben im aktuellen Container. Über das Kontextmenü eines Links
wählen Sie einen anderen Container. Anmeldungen, Website-Daten, Chronik und Proxy-Einstellungen sind
getrennt. Lesezeichen und Netzwerkschutzregeln gelten für alle Container. Ein Doppelklick auf den Namen in
der Statusleiste öffnet die Proxy-Einstellungen. Default wird dort nicht angezeigt.

Ctrl+Shift+T öffnet den im aktuellen Container zuletzt geschlossenen Tab erneut.

**Link in neuem Container-Tab öffnen** → [Container]

## ANSICHT
**Ansicht → Nur als Text anzeigen**

Der Befehl gilt für die aktuelle Domain. Den Standard legen Sie in den Einstellungen fest. Formulare ohne
JavaScript lassen sich ausfüllen und absenden. Der Ton ist ausgeschaltet. Im Textmodus erscheinen Bilder als
Links.

Ctrl+M schaltet den Ton im aktuellen Tab aus oder wieder ein. MUT kennzeichnet einen stummgeschalteten Tab.

Die Zoomstufe wird für die aktuelle Domain gespeichert. Subdomains übernehmen sie, sofern Sie für diese keine
andere Zoomstufe festlegen.

Ansicht → Webseiten-Stil
Der Browser merkt sich den gewählten Stil für Seiten derselben Domain mit derselben Stilauswahl. Das
Abschalten der Stile gilt nur vorübergehend.

**BILDSCHIRMFOTOS**

Im Menü Extras können Sie den sichtbaren Bereich (Ctrl+Shift+S), die gesamte Seite oder das ganze
Browserfenster aufnehmen. Wählen Sie Format und Speicherort im Windows-Dialog.

## BEARBEITEN
Die Bearbeitungsbefehle wirken im aktiven Eingabefeld oder auf der Webseite. Ctrl+F sucht auf der Seite, F3
springt zum nächsten Treffer.
Groß-/Kleinschreibung beachten · Nur ganze Wörter · Regulärer Ausdruck

## NETZWERKSCHUTZ UND EINSTELLUNGEN
Die Statusleiste zeigt den Ladevorgang, die verfügbare IP-Adresse des Servers und das Ziel des Links unter dem
Mauszeiger. Das Netzwerkprotokoll listet blockierte Anfragen auf. In den Netzwerkausnahmen können Sie für die
aktuelle Website Domains zulassen oder eine Ausnahme entfernen.

Sie können Links und Suchergebnisse auf anderen Websites ohne Ausnahme öffnen. Anfragen der Seite an andere
Domains bleiben gesperrt. Um auch selbst aufgerufene Links zu sperren, aktivieren Sie diese Option.

**Ctrl+G → Allgemein → Auch vom Benutzer ausgelöste Wechsel zu anderen Domains blockieren**

**Extras → Netzwerkausnahmen**

- Verbotene Anfragen → Erlaubt ausgewählte Domains
- Erlaubte Domains → Hinzufügen `*` · Bearbeiten (F2) · Entfernen Sie die Ausnahme

Mit einem Sternchen (`*`) darf die aktuelle Website auch im Hintergrund auf alle Domains zugreifen. Erlauben
Sie bei Bedarf nur einzelne Domains. Mit F2 bearbeiten Sie die ausgewählte Ausnahme.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Domänengruppen**

Hinzufügen → example.org, example.net

Domains derselben Gruppe können Inhalte voneinander laden. Mit `*` darf jede aufgeführte Website Inhalte von
allen Domains laden. Geben Sie mindestens eine Domain an.

Optionen → JavaScript aktivieren · Cookies aktivieren

- Datei → Offline arbeiten
- Extras → Filterlisten jetzt aktualisieren

**Extras → Netzwerkprotokoll**

- F9 — Pausieren · Alt+F7 — Vom Anfang neu laden · F7 — Protokollende neu laden
- Ctrl+Shift+L — Zeilenumbruch · Ctrl+M — Dateipfad kopieren
- Ctrl+Shift+T — Immer im Vordergrund · Ctrl+U — Öffnen mit
- Ctrl+J — Dateinamen kopieren · Ctrl+K — Ordnerpfad kopieren

## EINSTELLUNGEN
Mit Ctrl+G öffnen Sie die Einstellungen. Unter Allgemein können Sie den Titel des aktiven Tabs fett anzeigen
und statt der Druckvorschau den Druckdialog von Windows verwenden.

**Erweiterungen und Ausnahmen von Domains**

Ein ausgefülltes Feld erbt die Einstellung von der Hauptdomäne oder der Standard-Domain.

Starten Sie WebScape nach einer Änderung der Proxy-Einstellungen neu.

## VERLAUF
- Ctrl+Shift+H — Gesamte Chronik anzeigen
- Ctrl+Shift+Del — Daten löschen
- Ctrl+Shift+T — Geschlossenen Tab wieder öffnen
- Verlauf → Kürzlich geschlossene Tabs → Alle Tabs wiederherstellen

Mit Ctrl+Shift+Del löschen Sie die ausgewählten Daten in allen Containern. Einen einzelnen Container wählen
Sie unter Ctrl+G → Verlauf aus.

Die Statusleiste zeigt die gesamte Cachegröße aller Container. Ein Doppelklick auf die Größe leert nur den
Cache des aktiven Containers.

Unter Einstellungen → Verlauf legen Sie fest, wie viele besuchte Seiten und geschlossene Tabs im Menü
erscheinen.

Im Bereich Verlauf können Sie den Verlauf, Cookies und gespeicherte Formulareinträge getrennt löschen.
Vorschläge für Formulare und die automatische Vervollständigung von Adressen und Suchanfragen lassen sich
getrennt ausschalten. Die Vorschläge in Formularen enthalten keine Passwörter. Wenn Sie Cookies löschen,
müssen Sie sich auf manchen Websites erneut anmelden.

## UNTERSTÜTZTE PROTOKOLLE
HTTP, HTTPS, Gopher, Gopher über TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Über FTP, FTPS, SFTP, FSP und WebDAV können Sie Ordner durchsuchen und Dateien herunterladen. Der Zugriff ist
schreibgeschützt. Geben Sie bei TFTP den vollständigen Dateipfad an. Um einen ganzen Ordner über SCP
herunterzuladen, schließen Sie seine Adresse mit einem Schrägstrich ab.

**Adressbeispiele**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**E-MAIL · NNTP**

Wählen Sie bei IMAP oder IMAPS zuerst einen Ordner. Ungelesene Nachrichten bleiben auf dem Server ungelesen.
Öffnen Sie die Nachricht wie bei POP3 oder POP3S mit einem Klick. Öffnen Sie einen NNTP-Beitrag aus der Liste.
Klicken Sie zum Herunterladen eines Anhangs auf dessen Link.

## DOWNLOADS
Wenn Sie eine Dateiadresse eingeben, bleibt sie beim Herunterladen in der Adressleiste. Bei einem Download
über einen Link bleibt dort die Adresse der Seite stehen.

Bei Downloads im Hintergrund erscheint der Speicherdialog erst beim Wechsel zum betreffenden Tab. Beim
Wiederherstellen eines Tabs entfällt die Nachfrage, wenn die Download-Chronik für diese Adresse einen
abgeschlossenen Download enthält. Mit F5 im Tab mit der Dateiadresse laden Sie die Datei erneut herunter.

Beim Herunterladen wählen Sie den Zielordner. Ctrl+J öffnet die Download-Verwaltung. Wenn Sie einen Eintrag
entfernen, bleibt die Datei auf dem Datenträger.

Sie können ein Bild auch von der Seite in einen Ordner im Explorer ziehen.

## LESEZEICHEN
Mit Ctrl+D legen Sie ein Lesezeichen an. In der Lesezeichenverwaltung können Sie Ordner anlegen und eine
Firefox-Lesezeichensicherung importieren.

FAV erscheint in der Statusleiste, wenn die vollständige Adresse der aktuellen Seite einschließlich Schema und
Abfrage mit einem Lesezeichen übereinstimmt.

**Lesezeichen → Feed als Lesezeichen hinzufügen**

Wählen Sie einen der angebotenen RSS- oder Atom-Feeds. Ein Wechsel des Textmodus lädt den geöffneten Feed
nicht neu.

**Lesezeichen → Lesezeichen verwalten** (Ctrl+Shift+B)

- Datei → Öffnen (Enter) · Neues Lesezeichen (Ctrl+N) · Neuer Ordner (Ctrl+Shift+N)
- Datei → Importieren (Ctrl+I) — XML · ZIP · JSON (Firefox) · Verknüpfungen
- Datei → Exportieren (Ctrl+E) — XML · ZIP · Verknüpfungen
- Datei → Ordner importieren (Ctrl+Shift+I) · In Ordner exportieren (Ctrl+Shift+E)
- Bearbeiten → Umbenennen (F2) · Verschieben · Löschen (Del) · Duplikate entfernen
- Ansicht → Neu laden (F5) · Aktualisieren (Ctrl+F5) · Aktualisierung stoppen (Esc)

Verknüpfungen — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 lädt die Lesezeichenliste neu. Ctrl+F5 aktualisiert die Titel der ausgewählten Lesezeichen und speichert
nach Weiterleitungen die Zieladressen. Das normale Öffnen einer Seite ändert die Lesezeichenadresse nicht. Esc
bricht eine laufende Bearbeitung oder einen Ziehvorgang ab. Andernfalls stoppt Esc die Aktualisierung.

Mit einem Doppelklick an einer beliebigen Stelle in der Zeile öffnen Sie das Lesezeichen. Beim Löschen der
Chronik bleiben die Anzahl der Besuche und der Zeitpunkt des letzten Besuchs im Lesezeichen erhalten. Ist der
Zeitpunkt des letzten Besuchs unbekannt, bleibt das Feld leer. Bei Ordnern bleiben beide Felder leer.

Die Spalten „Hinzugefügt“ und „Zuletzt aktualisiert“ gelten für Lesezeichen und Ordner. Wenn Sie ein
Lesezeichen umbenennen, seine Adresse ändern oder es erfolgreich aktualisieren, ändert sich der Zeitpunkt der
letzten Aktualisierung für das Lesezeichen und den Ordner, in dem es liegt. Das gilt auch dann, wenn Titel und
Adresse bei der Aktualisierung gleich bleiben. Ein Besuch der Seite ändert diesen Zeitpunkt nicht. Bei einem
Ordner ändert er sich auch, wenn Sie den Ordner umbenennen oder verschieben oder direkt darin einen Eintrag
hinzufügen oder entfernen.

Fehlt in einer älteren XML-Datei das Erstellungs- oder Aktualisierungsdatum, verwendet WebScape den Zeitpunkt
der letzten Dateiänderung. Alle Zeitangaben erscheinen in Ortszeit und in der gewählten Sprache der
Benutzeroberfläche. Beim XML-Export bleiben Datumsangaben und Besuchszahlen erhalten.

## VORAUSSETZUNGEN
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILIERUNG
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installieren Sie die Workload „Desktopentwicklung mit C++“. Öffnen Sie die Projektmappe in Visual Studio und
erstellen Sie sie neu. Fehlende Abhängigkeiten werden automatisch heruntergeladen.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## GESPEICHERTE DATEN
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Einstellungen
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domänengruppen, Website-Einstellungen und gespeicherte Tabs
  - Container · Proxy-Einstellungen
  - Verlauf der Adressleiste · Suchverlauf
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Lesezeichen
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Browserverlauf
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Downloadverlauf
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Website-Daten
  - `FormHistory.dat` — Gespeicherte Formulareinträge
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Verschlüsselte Kopie der Sitzungscookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netzwerkprotokoll

Default → `<id> = 0`

## LIZENZ
WebScape ist unter der [MIT-Lizenz](../license.txt) verfügbar.

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
