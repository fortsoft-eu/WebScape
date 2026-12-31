# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) · **Polski** ·
[Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape to przeglądarka dla systemu Windows z kartami, filtrowaniem treści i trybem tekstowym. Pozwala też
przeglądać zdalne katalogi i pobierać pliki. Wyświetla też kanały RSS i Atom.

## OBSŁUGIWANE PROTOKOŁY
HTTP, HTTPS, Gopher, Gopher przez TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ZAKŁADKI
**Zakładki → Zarządzaj zakładkami** (Ctrl+Shift+B)

- Plik → Otwórz (Enter) · Nowa zakładka (Ctrl+N) · Nowy folder (Ctrl+Shift+N)
- Plik → Importuj (Ctrl+I) — XML · ZIP · JSON (Firefox) · Skróty
- Plik → Eksportuj (Ctrl+E) — XML · ZIP · Skróty
- Plik → Importuj folder (Ctrl+Shift+I) · Eksportuj do folderu (Ctrl+Shift+E)
- Edycja → Zmień nazwę (F2) · Przenieś · Usuń (Del) · Usuń duplikaty
- Widok → Wczytaj ponownie (F5) · Aktualizuj (Ctrl+F5) · Zatrzymaj aktualizację (Esc)

Skróty — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 ponownie wczytuje drzewo z pliku `bookmarks.xml`. Ctrl+F5 aktualizuje tytuły i adresy zaznaczonych zakładek
na podstawie danych z witryn. Esc anuluje edycję lub przeciąganie. Jeśli żadna z tych czynności nie trwa,
zatrzymuje aktualizację.

Aby otworzyć zakładkę, kliknij dwukrotnie w dowolnym miejscu jej wiersza. Dane w kolumnach „Odwiedziny” i
„Ostatnia wizyta” pochodzą z historii przeglądania w danym profilu. WebScape zapisuje je w pliku
`bookmarks.xml`, dzięki czemu pozostają dostępne po wyczyszczeniu historii. Jeśli czas ostatniej wizyty jest
nieznany, pole pozostaje puste. W przypadku folderów oba pola są puste.

Kolumny „Data dodania” i „Ostatnia aktualizacja” dotyczą zarówno zakładek, jak i folderów. Zmiana nazwy lub
adresu zakładki oraz jej pomyślna aktualizacja zmieniają czas ostatniej aktualizacji zakładki i folderu, który
ją zawiera. Dotyczy to również aktualizacji, po której tytuł i adres pozostają takie same. Samo odwiedzenie
strony nie zmienia tego czasu. Czas aktualizacji folderu zmienia się także po zmianie jego nazwy,
przeniesieniu go oraz dodaniu lub usunięciu elementu bezpośrednio w tym folderze.

Jeśli w starszym pliku XML brakuje daty utworzenia lub aktualizacji, WebScape używa daty i godziny ostatniej
modyfikacji pliku. Wszystkie daty są wyświetlane według czasu lokalnego i w wybranym języku interfejsu.
Eksport do pliku XML zachowuje daty i liczbę odwiedzin.

## WYMAGANIA
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILACJA
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Zainstaluj narzędzia do tworzenia aplikacji klasycznych w języku C++. Otwórz rozwiązanie w programie Visual
Studio i skompiluj je ponownie. Brakujące zależności zostaną pobrane automatycznie.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ZAPISANE DANE
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferencje
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupy domen, ustawienia witryn i zapisane karty
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Zakładki
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historia przeglądania
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historia pobierania
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Dane witryn
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Zaszyfrowana kopia sesyjnych plików cookie
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Dziennik sieciowy

## LICENCJA
WebScape jest dostępny na [licencji MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
