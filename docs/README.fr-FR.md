# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · **Français** ·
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

WebScape est un navigateur pour Windows avec onglets, filtrage de contenu et mode texte. Il permet aussi de
parcourir des répertoires distants et de télécharger des fichiers. Il affiche également les flux RSS et Atom.

## PROTOCOLES PRIS EN CHARGE
HTTP, HTTPS, Gopher, Gopher sur TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## MARQUE-PAGES
**Marque-pages → Organiser les marque-pages** (Ctrl+Shift+B)

- Fichier → Ouvrir (Enter) · Nouveau marque-page (Ctrl+N) · Nouveau dossier (Ctrl+Shift+N)
- Fichier → Importer (Ctrl+I) — XML · ZIP · JSON (Firefox) · Raccourcis
- Fichier → Exporter (Ctrl+E) — XML · ZIP · Raccourcis
- Fichier → Importer un dossier (Ctrl+Shift+I) · Exporter vers un dossier (Ctrl+Shift+E)
- Édition → Renommer (F2) · Déplacer · Supprimer (Del) · Supprimer les doublons
- Affichage → Recharger (F5) · Mettre à jour (Ctrl+F5) · Arrêter la mise à jour (Esc)

Raccourcis — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 recharge l’arborescence à partir de `bookmarks.xml`. Ctrl+F5 met à jour les titres et les adresses des
marque-pages sélectionnés à partir du Web. Esc annule la modification ou le glisser-déposer en cours. Sinon,
Esc arrête la mise à jour.

Double-cliquez n’importe où sur la ligne d’un marque-page pour l’ouvrir. Les données des colonnes « Visites »
et « Dernière visite » proviennent de l’historique de navigation du profil. WebScape les enregistre dans
`bookmarks.xml` et les conserve même si vous effacez l’historique. Si la date de la dernière visite est
inconnue, le champ reste vide. Pour les dossiers, les deux champs restent vides.

Les colonnes « Ajouté le » et « Dernière mise à jour » concernent les marque-pages et les dossiers. Si vous
renommez un marque-page, modifiez son adresse ou le mettez à jour avec succès, la date de dernière mise à jour
change pour le marque-page et le dossier qui le contient. C’est le cas même si le titre et l’adresse restent
identiques après la mise à jour. Consulter la page ne change pas cette date. Pour un dossier, la date change
aussi si vous le renommez, le déplacez ou ajoutez ou supprimez un élément directement dans ce dossier.

Si la date de création ou de mise à jour manque dans un ancien fichier XML, WebScape utilise la date et
l’heure de la dernière modification du fichier. Les dates s’affichent à l’heure locale et dans la langue
choisie pour l’interface. L’exportation au format XML conserve les dates et le nombre de visites.

## CONFIGURATION REQUISE
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILATION
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Installez la charge de travail « Développement Desktop en C++ ». Ouvrez la solution dans Visual Studio et
régénérez-la. Les dépendances manquantes sont téléchargées automatiquement.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## DONNÉES ENREGISTRÉES
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Préférences
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Groupes de domaines, paramètres des sites et onglets enregistrés
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marque-pages
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historique de navigation
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historique des téléchargements
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Données des sites
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Copie chiffrée des cookies de session
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Journal réseau

## LICENCE
WebScape est disponible sous [licence MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
