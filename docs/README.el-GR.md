# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · [Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) ·
[Magyar](README.hu-HU.md) · [Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) ·
[Română](README.ro-RO.md) · **Ελληνικά** · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

Το WebScape είναι ένα πρόγραμμα περιήγησης για Windows με καρτέλες, φίλτρα περιεχομένου και λειτουργία
κειμένου. Επιτρέπει επίσης την περιήγηση σε απομακρυσμένους καταλόγους και τη λήψη αρχείων. Εμφανίζει επίσης
ροές RSS και Atom.

## ΥΠΟΣΤΗΡΙΖΟΜΕΝΑ ΠΡΩΤΟΚΟΛΛΑ
HTTP, HTTPS, Gopher, Gopher μέσω TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ΣΕΛΙΔΟΔΕΙΚΤΕΣ
**Σελιδοδείκτες → Διαχείριση σελιδοδεικτών** (Ctrl+Shift+B)

- Αρχείο → Άνοιγμα (Enter) · Νέος σελιδοδείκτης (Ctrl+N) · Νέος φάκελος (Ctrl+Shift+N)
- Αρχείο → Εισαγωγή (Ctrl+I) — XML · ZIP · JSON (Firefox) · Συντομεύσεις
- Αρχείο → Εξαγωγή (Ctrl+E) — XML · ZIP · Συντομεύσεις
- Αρχείο → Εισαγωγή φακέλου (Ctrl+Shift+I) · Εξαγωγή σε φάκελο (Ctrl+Shift+E)
- Επεξεργασία → Μετονομασία (F2) · Μετακίνηση · Διαγραφή (Del) · Κατάργηση διπλοτύπων
- Προβολή → Επαναφόρτωση (F5) · Ενημέρωση (Ctrl+F5) · Διακοπή ενημέρωσης (Esc)

Συντομεύσεις — .url, .website, .lnk, .webloc, .inetloc, .desktop

Το F5 φορτώνει ξανά το δέντρο από το αρχείο `bookmarks.xml`. Το Ctrl+F5 ενημερώνει τους τίτλους και τις
διευθύνσεις των επιλεγμένων σελιδοδεικτών με στοιχεία από τον ιστό. Το Esc ακυρώνει την επεξεργασία ή τη
μεταφορά με το ποντίκι. Διαφορετικά, διακόπτει την ενημέρωση.

Κάντε διπλό κλικ οπουδήποτε στη γραμμή ενός σελιδοδείκτη για να τον ανοίξετε. Τα στοιχεία στις στήλες
«Επισκέψεις» και «Τελευταία επίσκεψη» προέρχονται από το ιστορικό περιήγησης του προφίλ. Το WebScape τα
αποθηκεύει στο αρχείο `bookmarks.xml`, οπότε διατηρούνται ακόμη και αν διαγράψετε το ιστορικό. Αν ο χρόνος της
τελευταίας επίσκεψης είναι άγνωστος, το αντίστοιχο πεδίο παραμένει κενό. Για τους φακέλους και τα δύο πεδία
είναι κενά.

Οι στήλες «Προστέθηκε» και «Τελευταία ενημέρωση» ισχύουν τόσο για τους σελιδοδείκτες όσο και για τους
φακέλους. Όταν μετονομάζετε έναν σελιδοδείκτη, αλλάζετε τη διεύθυνσή του ή τον ενημερώνετε με επιτυχία,
αλλάζει ο χρόνος της τελευταίας ενημέρωσης τόσο για τον σελιδοδείκτη όσο και για τον φάκελο που τον περιέχει.
Αυτό ισχύει ακόμη και αν ο τίτλος και η διεύθυνση παραμείνουν ίδια μετά την ενημέρωση. Η επίσκεψη στη σελίδα
δεν αλλάζει τον χρόνο ενημέρωσης. Ο χρόνος ενημέρωσης ενός φακέλου αλλάζει επίσης όταν τον μετονομάζετε, τον
μετακινείτε ή προσθέτετε ή αφαιρείτε ένα στοιχείο απευθείας σε αυτόν τον φάκελο.

Αν σε παλαιότερο αρχείο XML λείπει η ημερομηνία δημιουργίας ή ενημέρωσης, το WebScape χρησιμοποιεί την
ημερομηνία και την ώρα της τελευταίας τροποποίησης του αρχείου. Όλες οι ημερομηνίες εμφανίζονται σε τοπική ώρα
και στη γλώσσα που επιλέξατε για το περιβάλλον χρήστη. Κατά την εξαγωγή σε XML διατηρούνται οι ημερομηνίες και
ο αριθμός των επισκέψεων.

## ΑΠΑΙΤΗΣΕΙΣ
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ΜΕΤΑΓΛΩΤΤΙΣΗ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Εγκαταστήστε τα εργαλεία ανάπτυξης εφαρμογών επιφάνειας εργασίας με C++. Ανοίξτε τη λύση στο Visual Studio και
μεταγλωττίστε την ξανά. Οι εξαρτήσεις που λείπουν λαμβάνονται αυτόματα.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ΑΠΟΘΗΚΕΥΜΕΝΑ ΔΕΔΟΜΕΝΑ
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Προτιμήσεις
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Ομάδες τομέων, ρυθμίσεις ιστοτόπων και αποθηκευμένες καρτέλες
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Σελιδοδείκτες
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Ιστορικό περιήγησης
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Ιστορικό λήψεων
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Δεδομένα ιστοτόπων
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Κρυπτογραφημένο αντίγραφο των cookie συνεδρίας
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Αρχείο καταγραφής δικτύου

## ΆΔΕΙΑ ΧΡΗΣΗΣ
Το WebScape διατίθεται με την [άδεια MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
