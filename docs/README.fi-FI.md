# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) · **Suomi** ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape on Windows-selain, jossa on välilehdet, sisällönsuodatus ja tekstitila. Sillä voi myös selata
palvelinten hakemistoja ja ladata tiedostoja. Selain näyttää myös RSS- ja Atom-syötteet.

## TUETUT YHTEYSKÄYTÄNNÖT
HTTP, HTTPS, Gopher, Gopher TLS-yhteydellä (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## KIRJANMERKIT
**Kirjanmerkit → Järjestele kirjanmerkkejä** (Ctrl+Shift+B)

- Tiedosto → Avaa (Enter) · Uusi kirjanmerkki (Ctrl+N) · Uusi kansio (Ctrl+Shift+N)
- Tiedosto → Tuo (Ctrl+I) — XML · ZIP · JSON (Firefox) · Pikakuvakkeet
- Tiedosto → Vie (Ctrl+E) — XML · ZIP · Pikakuvakkeet
- Tiedosto → Tuo kansio (Ctrl+Shift+I) · Vie kansioon (Ctrl+Shift+E)
- Muokkaa → Nimeä uudelleen (F2) · Siirrä · Poista (Del) · Poista kaksoiskappaleet
- Näytä → Lataa uudelleen (F5) · Päivitä (Ctrl+F5) · Pysäytä päivitys (Esc)

Pikakuvakkeet — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 lataa puun uudelleen `bookmarks.xml`-tiedostosta. Ctrl+F5 päivittää valittujen kirjanmerkkien otsikot ja
osoitteet verkosta. Esc peruuttaa meneillään olevan muokkauksen tai vetämisen. Muussa tapauksessa Esc
pysäyttää päivityksen.

Avaa kirjanmerkki kaksoisnapsauttamalla mitä tahansa kohtaa sen rivillä. Käynnit- ja Viimeisin käynti
-sarakkeiden tiedot ovat peräisin profiilin selaushistoriasta. WebScape tallentaa ne
`bookmarks.xml`-tiedostoon, joten ne säilyvät, vaikka tyhjennät selaushistorian. Jos viimeisimmän käynnin
ajankohtaa ei tiedetä, kenttä jää tyhjäksi. Kansioiden kohdalla molemmat kentät ovat tyhjiä.

Lisätty- ja Päivitetty viimeksi -sarakkeet koskevat sekä kirjanmerkkejä että kansioita. Kun nimeät
kirjanmerkin uudelleen, muutat sen osoitetta tai päivität sen onnistuneesti, sekä kirjanmerkin että sen
sisältävän kansion päivitysaika muuttuu. Näin käy myös silloin, kun otsikko ja osoite säilyvät päivityksessä
ennallaan. Pelkkä käynti sivulla ei muuta päivitysaikaa. Kansion päivitysaika muuttuu myös, kun nimeät kansion
uudelleen, siirrät sen, lisäät kohteen suoraan kansioon tai poistat kohteen suoraan kansiosta.

Jos vanhasta XML-tiedostosta puuttuu luonti- tai päivitysaika, WebScape käyttää tiedoston viimeisintä
muokkausaikaa. Päivämäärät ja kellonajat näkyvät paikallisessa ajassa ja valitulla käyttöliittymän kielellä.
Vienti XML-muotoon säilyttää päivämäärät ja käyntimäärät.

## JÄRJESTELMÄVAATIMUKSET
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KÄÄNTÄMINEN
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Asenna C++-työpöytäsovellusten kehitystyökalut. Avaa ratkaisu Visual Studiossa ja käännä se uudelleen.
Puuttuvat riippuvuudet ladataan automaattisesti.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## TALLENNETUT TIEDOT
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Asetukset
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Verkkotunnusryhmät, sivustokohtaiset asetukset ja tallennetut
  välilehdet
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Kirjanmerkit
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Selaushistoria
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Lataushistoria
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Sivustotiedot
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Istuntoevästeiden salattu kopio
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Verkkoloki

## LISENSSI
WebScape on saatavilla [MIT-lisenssillä](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
