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

## CONFIGURATION REQUISE
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILATION
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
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
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
