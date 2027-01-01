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

## RACCOURCIS CLAVIER
- Ctrl+L — Ouvrir une adresse
- Ctrl+K / Ctrl+E — Rechercher
- Ctrl+T — Nouvel onglet
- Ctrl+W — Fermer l’onglet
- Ctrl+Shift+T — Rouvrir l’onglet fermé
- Ctrl+N — Nouvelle fenêtre
- Alt+Left — Page précédente
- Alt+Right — Page suivante
- Alt+Up — Remonter d’un niveau
- Ctrl+Alt+Up — Remonter d’un niveau (Nouvel onglet)
- F5 / Ctrl+R — Actualiser
- Ctrl+F5 / Ctrl+Shift+R — Forcer l’actualisation
- Esc — Arrêter
- Alt+Home — Accueil
- Ctrl+U — Code source
- Ctrl+0 — Taille réelle
- F11 — Plein écran
- F12 — Outils de développement
- Ctrl+F — Rechercher
- F3 — Suivant
- Shift+F3 — Précédent
- Ctrl+D — Ajouter un marque-page
- Ctrl+Shift+D — Marquer tous les onglets
- Ctrl+Shift+B — Organiser les marque-pages
- Ctrl+Shift+H — Afficher l’historique
- Ctrl+Shift+Del — Effacer les données
- Ctrl+O — Ouvrir un fichier
- Ctrl+S — Enregistrer sous
- Ctrl+P — Imprimer
- Ctrl+I — Informations sur la page
- Ctrl+Shift+S — Capturer la zone visible
- Ctrl+J — Téléchargements
- Ctrl+G — Préférences
- F1 — Aide

## ADRESSE ET RECHERCHE
Saisissez une adresse à gauche et appuyez sur Entrée. Sans protocole explicite, le navigateur le déduit du
port saisi. Si le port est absent ou inconnu, il utilise HTTPS. Les listes déroulantes donnent accès aux
saisies précédentes. Appuyez sur Échap pour rétablir l’adresse de la page. Si la liste est ouverte, le premier
appui sur Échap la ferme.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Choisissez un moteur de recherche dans Options → Choisir le moteur de recherche. Ce choix est mémorisé.
Saisissez votre recherche à droite et appuyez sur Entrée pour ouvrir les résultats dans un nouvel onglet.

Si l’onglet actif est vide, WebScape l’utilise pour les résultats de recherche et les marque-pages.

Une fois la page chargée, l’historique retient l’adresse finale après les éventuelles redirections.

## ONGLETS
Ctrl+T ouvre un onglet, Ctrl+W le ferme et Ctrl+Shift+T rouvre le dernier onglet fermé. Un double-clic dans la
partie libre de la barre d’onglets ouvre aussi un onglet. Ctrl+Tab / Ctrl+Shift+Tab change d’onglet. Maintenez
Ctrl en cliquant pour ouvrir un lien dans un nouvel onglet. Les préférences permettent de restaurer les
onglets au démarrage.

Faites glisser un onglet vers la gauche ou la droite pour le déplacer. Un clic du milieu le ferme. Vous pouvez
aussi activer la fermeture par double-clic dans les préférences.

Faites un clic droit sur un onglet pour copier le titre ou l’adresse de la page.

## CONTENEUR
**Fichier → Nouveau conteneur → Ajouter un conteneur…**

Ctrl+T ouvre un onglet dans Default. Les liens restent dans le conteneur actif. Un clic droit sur un lien
permet de choisir un autre conteneur. Les connexions, les données des sites, l’historique et le proxy sont
distincts. Les marque-pages et les règles de protection réseau sont communs. Double-cliquez sur le nom dans
la barre d’état pour régler le proxy. Default n’y apparaît pas.

Ctrl+Shift+T rouvre le dernier onglet fermé dans le conteneur actuel.

**Ouvrir le lien dans un nouvel onglet conteneur** → [Conteneur]

## AFFICHAGE
**Affichage → Afficher en texte seul**

Cette commande s’applique au domaine actuel. Choisissez le mode par défaut dans les préférences. Vous pouvez
remplir et envoyer les formulaires qui ne nécessitent pas JavaScript. Le son est coupé. En mode texte, les
images sont remplacées par des liens.

Ctrl+M coupe ou rétablit le son de l’onglet actif. MUT indique que le son est coupé.

Le niveau de zoom est enregistré pour le domaine actuel. Les sous-domaines en héritent, sauf si vous leur
attribuez un autre niveau de zoom.

Affichage → Style de la page
Le navigateur mémorise le style choisi pour les pages du même domaine qui proposent les mêmes styles. La
désactivation des styles est temporaire.

**CAPTURES D’ÉCRAN**

Dans le menu Outils, capturez la zone visible (Ctrl+Shift+S), la page entière ou toute la fenêtre du
navigateur. Choisissez le format et l’emplacement dans la boîte de dialogue Windows.

## ÉDITION
Les commandes d’édition agissent sur le champ actif ou la page. Ctrl+F recherche du texte dans la page et F3
passe au résultat suivant.
Respecter la casse · Mots entiers · Expression régulière

## PROTECTION RÉSEAU ET PRÉFÉRENCES
La barre d’état indique la progression et, selon les données disponibles, l’adresse IP du serveur ou la
destination du lien pointé. Le journal réseau répertorie les requêtes bloquées. Dans les exceptions réseau,
vous pouvez autoriser un domaine pour le site courant ou révoquer une autorisation.

Vous pouvez suivre un lien ou ouvrir un résultat de recherche sur un autre site sans ajouter d’exception. Les
requêtes de la page vers d’autres domaines restent bloquées. Pour bloquer aussi les liens que vous suivez,
cochez cette option.

**Ctrl+G → Général → Bloquer aussi la navigation vers d’autres domaines à l’initiative de l’utilisateur**

**Outils → Exceptions réseau**

- Les demandes bloquées → Permettre les domaines sélectionnés
- Domaines autorisés → Ajouter `*` · Modifier (F2) · Supprimer l'exception

Un astérisque (`*`) autorise le site actuel à contacter tous les domaines, même en arrière-plan. Pour limiter
l’accès, autorisez seulement les domaines nécessaires. Appuyez sur F2 pour modifier l’exception sélectionnée.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Groupe de domaine**

Ajouter → example.org, example.net

Les domaines d’un groupe peuvent charger du contenu les uns des autres. Avec `*`, chaque site indiqué peut
charger du contenu de tous les domaines. Indiquez au moins un nom de domaine.

Options → Activer JavaScript · Autoriser les cookies

- Fichier → Travailler hors connexion
- Outils → Actualiser les listes de filtres maintenant

**Outils → Journal réseau**

- F9 — Mettre en pause · Alt+F7 — Recharger depuis le début · F7 — Recharger la fin du journal
- Ctrl+Shift+L — Retour à la ligne automatique · Ctrl+M — Copier le chemin du fichier
- Ctrl+Shift+T — Toujours au premier plan · Ctrl+U — Ouvrir avec
- Ctrl+J — Copier le nom du fichier · Ctrl+K — Copier le chemin du dossier

## PRÉFÉRENCES
Ctrl+G ouvre les préférences. Dans Général, vous pouvez afficher le titre de l’onglet actif en gras et
remplacer l’aperçu avant impression par la boîte de dialogue d’impression de Windows.

**Extensions et exceptions de domaine**

Une case remplie hérite du paramètre du domaine parent ou du domaine par défaut.

Après avoir modifié les paramètres du proxy, redémarrez WebScape.

## HISTORIQUE
- Ctrl+Shift+H — Afficher l’historique
- Ctrl+Shift+Del — Effacer les données
- Ctrl+Shift+T — Rouvrir l’onglet fermé
- Historique → Onglets récemment fermés → Restaurer tous les onglets

Ctrl+Shift+Del permet d’effacer les données sélectionnées dans tous les conteneurs. Pour un seul conteneur,
sélectionnez-le sous Ctrl+G → Historique.

La barre d’état indique la taille totale du cache de tous les conteneurs. Un double-clic sur la taille vide
uniquement le cache du conteneur actif.

Dans les préférences de l’historique, choisissez le nombre de pages visitées et d’onglets fermés à afficher
dans le menu.

Dans Historique, vous pouvez effacer séparément l’historique, les cookies et les données de formulaire. Vous
pouvez aussi désactiver séparément les suggestions de formulaire et la saisie automatique des adresses et des
recherches. Les mots de passe ne figurent pas dans les suggestions. Si vous supprimez les cookies, certains
sites vous demanderont de vous reconnecter.

## PROTOCOLES PRIS EN CHARGE
HTTP, HTTPS, Gopher, Gopher sur TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

FTP, FTPS, SFTP, FSP et WebDAV permettent de parcourir les dossiers et de télécharger les fichiers en lecture
seule. Pour TFTP, saisissez le chemin complet du fichier. Pour télécharger tout un dossier par SCP, terminez
son adresse par une barre oblique.

**Exemples d’adresses**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**COURRIER · NNTP**

Avec IMAP ou IMAPS, choisissez d’abord un dossier. Les messages non lus restent marqués comme non lus sur le
serveur. Comme avec POP3 ou POP3S, cliquez sur le message pour le lire. Ouvrez un article NNTP dans la liste.
Cliquez sur le lien d’une pièce jointe pour la télécharger.

## TÉLÉCHARGEMENTS
Si vous saisissez l’adresse d’un fichier, elle reste affichée pendant le téléchargement. Si vous cliquez sur
un lien de téléchargement, la barre d’adresse conserve l’adresse de la page.

Pour un téléchargement en arrière-plan, la boîte de dialogue d’enregistrement attend que vous sélectionniez
l’onglet concerné. À la restauration de l’onglet, WebScape ne propose plus d’enregistrer le fichier si
l’historique indique un téléchargement terminé à cette adresse. Pour le télécharger à nouveau, appuyez sur F5
dans l’onglet qui affiche son adresse.

Choisissez la destination de chaque téléchargement. Ctrl+J ouvre le gestionnaire. Supprimer une entrée
conserve le fichier sur le disque.

Vous pouvez aussi faire glisser une image de la page vers un dossier de l’Explorateur de fichiers.

## MARQUE-PAGES
Ctrl+D ajoute un marque-page. Le gestionnaire permet de classer les marque-pages dans des dossiers et
d’importer une sauvegarde Firefox.

La barre d’état affiche FAV si l’adresse complète de la page, y compris le protocole et les paramètres de
requête, correspond à un marque-page.

**Marque-pages → Ajouter un flux aux marque-pages**

Choisissez l’un des flux RSS ou Atom proposés par la page. Le changement de mode texte ne recharge pas le flux
ouvert.

**Marque-pages → Organiser les marque-pages** (Ctrl+Shift+B)

- Fichier → Ouvrir (Enter) · Nouveau marque-page (Ctrl+N) · Nouveau dossier (Ctrl+Shift+N)
- Fichier → Importer (Ctrl+I) — XML · ZIP · JSON (Firefox) · Raccourcis
- Fichier → Exporter (Ctrl+E) — XML · ZIP · Raccourcis
- Fichier → Importer un dossier (Ctrl+Shift+I) · Exporter vers un dossier (Ctrl+Shift+E)
- Édition → Renommer (F2) · Déplacer · Supprimer (Del) · Supprimer les doublons
- Affichage → Recharger (F5) · Mettre à jour (Ctrl+F5) · Arrêter la mise à jour (Esc)

Raccourcis — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 recharge la liste des marque-pages. Ctrl+F5 actualise les titres des marque-pages sélectionnés et
enregistre les adresses finales après redirection. Une simple visite ne modifie pas l’adresse enregistrée. Esc
annule la modification ou le glisser-déposer en cours. Sinon, Esc arrête la mise à jour.

Double-cliquez n’importe où sur la ligne d’un marque-page pour l’ouvrir. L’effacement de l’historique conserve
le nombre de visites et la date de la dernière visite de chaque marque-page. Si la date de la dernière visite
est inconnue, le champ reste vide. Pour les dossiers, les deux champs restent vides.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Conteneur · Paramètres du proxy
  - Historique de la barre d’adresse · Historique des recherches
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marque-pages
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Historique de navigation
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historique des téléchargements
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Données des sites
  - `FormHistory.dat` — Données de formulaire enregistrées
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Copie chiffrée des cookies de session
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Journal réseau

Default → `<id> = 0`

## LICENCE
WebScape est disponible sous [licence MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
