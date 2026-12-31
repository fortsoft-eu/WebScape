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

## UNTERSTÜTZTE PROTOKOLLE
HTTP, HTTPS, Gopher, Gopher über TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## LESEZEICHEN
**Lesezeichen → Lesezeichen verwalten** (Ctrl+Shift+B)

- Datei → Öffnen (Enter) · Neues Lesezeichen (Ctrl+N) · Neuer Ordner (Ctrl+Shift+N)
- Datei → Importieren (Ctrl+I) — XML · ZIP · JSON (Firefox) · Verknüpfungen
- Datei → Exportieren (Ctrl+E) — XML · ZIP · Verknüpfungen
- Datei → Ordner importieren (Ctrl+Shift+I) · In Ordner exportieren (Ctrl+Shift+E)
- Bearbeiten → Umbenennen (F2) · Verschieben · Löschen (Del) · Duplikate entfernen
- Ansicht → Neu laden (F5) · Aktualisieren (Ctrl+F5) · Aktualisierung stoppen (Esc)

Verknüpfungen — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 lädt den Baum aus `bookmarks.xml` neu. Ctrl+F5 ruft die Titel und Adressen der ausgewählten Lesezeichen
erneut aus dem Web ab. Esc bricht eine laufende Bearbeitung oder einen Ziehvorgang ab. Andernfalls stoppt Esc
die Aktualisierung.

Mit einem Doppelklick an einer beliebigen Stelle in der Zeile öffnen Sie das Lesezeichen. Die Angaben in den
Spalten „Besuche“ und „Letzter Besuch“ stammen aus dem Browserverlauf des Profils. WebScape speichert sie in
`bookmarks.xml`, sodass sie beim Löschen des Verlaufs erhalten bleiben. Ist der Zeitpunkt des letzten Besuchs
unbekannt, bleibt das Feld leer. Bei Ordnern bleiben beide Felder leer.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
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
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Lesezeichen
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Browserverlauf
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Downloadverlauf
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Website-Daten
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Verschlüsselte Kopie der Sitzungscookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netzwerkprotokoll

## LIZENZ
WebScape ist unter der [MIT-Lizenz](../license.txt) verfügbar.

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
