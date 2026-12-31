# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · **Íslenska** · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape er vafri fyrir Windows með flipum, efnissíum og textaham. Einnig er hægt að skoða möppur á fjarlægum
þjónum og sækja skrár. Vafrinn birtir einnig RSS- og Atom-strauma.

## SAMSKIPTAREGLUR
HTTP, HTTPS, Gopher, Gopher yfir TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## BÓKAMERKI
**Bókamerki → Sýsla með bókamerki** (Ctrl+Shift+B)

- Skrá → Opna (Enter) · Nýtt bókamerki (Ctrl+N) · Ný mappa (Ctrl+Shift+N)
- Skrá → Flytja inn (Ctrl+I) — XML · ZIP · JSON (Firefox) · Flýtileiðir
- Skrá → Flytja út (Ctrl+E) — XML · ZIP · Flýtileiðir
- Skrá → Flytja inn möppu (Ctrl+Shift+I) · Flytja út í möppu (Ctrl+Shift+E)
- Breyta → Endurnefna (F2) · Færa · Eyða (Del) · Fjarlægja tvítekningar
- Skoða → Endurhlaða (F5) · Uppfæra (Ctrl+F5) · Stöðva uppfærslu (Esc)

Flýtileiðir — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 endurhleður tréð úr `bookmarks.xml`. Ctrl+F5 uppfærir heiti og vistföng valinna bókamerkja með gögnum af
vefnum. Esc hættir við breytingu eða drátt sem stendur yfir. Annars stöðvar Esc uppfærsluna.

Tvísmelltu hvar sem er á línu bókamerkis til að opna það. Upplýsingarnar í dálkunum Heimsóknir og Síðasta
heimsókn koma úr vafraferli notandasniðsins. WebScape vistar þær í skránni `bookmarks.xml` svo þær haldast
þótt þú hreinsir ferilinn. Ef ekki er vitað hvenær síðan var síðast heimsótt er reiturinn auður. Báðir
reitirnir eru auðir fyrir möppur.

Dálkarnir Bætt við og Síðast uppfært eiga bæði við um bókamerki og möppur. Þegar þú breytir heiti eða
vistfangi bókamerkis eða uppfærir það með góðum árangri breytist tími síðustu uppfærslu bæði fyrir bókamerkið
og möppuna sem það er í. Þetta á líka við þótt heiti og vistfang haldist óbreytt við uppfærsluna. Tíminn
breytist ekki þegar þú heimsækir síðuna. Tími síðustu uppfærslu möppu breytist einnig þegar þú endurnefnir
hana, færir hana, bætir atriði beint í hana eða fjarlægir atriði beint úr henni.

Ef stofn- eða uppfærsludagsetningu vantar í eldri XML-skrá notar WebScape tímann þegar skránni var síðast
breytt. Allar dagsetningar og tímasetningar birtast miðað við staðartíma og á því tungumáli sem valið er fyrir
viðmótið. Dagsetningar og fjöldi heimsókna varðveitast við útflutning í XML.

## KERFISKRÖFUR
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## ÞÝÐING FORRITSINS
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Settu upp verkfæri til að þróa skjáborðsforrit í C++. Opnaðu lausnina í Visual Studio og byggðu hana aftur.
Þau söfn sem vantar eru sótt sjálfkrafa.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## VISTUÐ GÖGN
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Stillingar
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Lénahópar, stillingar vefsvæða og vistaðir flipar
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Bókamerki
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Vafraferill
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Niðurhalsferill
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Gögn vefsvæða
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Dulkóðað afrit af setuvafrakökum
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Netskrá

## LEYFI
WebScape er í boði samkvæmt [MIT-leyfinu](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
