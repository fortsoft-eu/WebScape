# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · [Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) ·
[Gaeilge](README.ga-IE.md) · **Lietuvių** · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

„WebScape“ yra „Windows“ naršyklė su kortelėmis, turinio filtrais ir teksto režimu. Taip pat galima naršyti
nuotolinius aplankus ir atsisiųsti failus. Taip pat rodomi RSS ir „Atom“ sklaidos kanalai.

## PALAIKOMI PROTOKOLAI
HTTP, HTTPS, Gopher, Gopher per TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## ADRESYNAS
**Adresynas → Tvarkyti adresyną** (Ctrl+Shift+B)

- Failas → Atverti (Enter) · Naujas adresyno įrašas (Ctrl+N) · Naujas aplankas (Ctrl+Shift+N)
- Failas → Importuoti (Ctrl+I) — XML · ZIP · JSON (Firefox) · Nuorodos
- Failas → Eksportuoti (Ctrl+E) — XML · ZIP · Nuorodos
- Failas → Importuoti aplanką (Ctrl+Shift+I) · Eksportuoti į aplanką (Ctrl+Shift+E)
- Taisa → Pervadinti (F2) · Perkelti · Pašalinti (Del) · Pašalinti dublikatus
- Rodymas → Įkelti iš naujo (F5) · Atnaujinti (Ctrl+F5) · Stabdyti atnaujinimą (Esc)

Nuorodos — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 iš naujo įkelia medį iš failo `bookmarks.xml`. Ctrl+F5 pagal svetainių duomenis atnaujina pažymėtų adresyno
įrašų pavadinimus ir adresus. Esc atšaukia vykstantį redagavimą arba vilkimą. Kitu atveju Esc sustabdo
atnaujinimą.

Norėdami atverti adresyno įrašą, dukart spustelėkite bet kurią jo eilutės vietą. Stulpelių „Apsilankymai“ ir
„Paskutinis apsilankymas“ duomenys gaunami iš profilio naršymo istorijos. WebScape juos įrašo į failą
`bookmarks.xml`, todėl jie išlieka ir išvalius istoriją. Jei paskutinio apsilankymo laikas nežinomas,
atitinkamas laukas lieka tuščias. Aplankų eilutėse abu laukai tušti.

Stulpeliai „Pridėta“ ir „Paskutinis naujinimas“ taikomi ir adresyno įrašams, ir aplankams. Pervadinus adresyno
įrašą, pakeitus jo adresą arba sėkmingai jį atnaujinus, pasikeičia ir įrašo, ir aplanko, kuriame jis yra,
paskutinio naujinimo laikas. Taip nutinka net tada, kai atnaujinus įrašą pavadinimas ir adresas nepasikeičia.
Apsilankius puslapyje naujinimo laikas nesikeičia. Aplanko naujinimo laikas taip pat pasikeičia jį pervadinus
ar perkėlus, pridėjus elementą tiesiai į šį aplanką arba pašalinus elementą tiesiai iš jo.

Jei senesniame XML faile trūksta sukūrimo arba naujinimo datos, WebScape naudoja paskutinio failo keitimo datą
ir laiką. Visos datos rodomos vietos laiku ir pasirinkta sąsajos kalba. Eksportuojant į XML išsaugomos datos
ir apsilankymų skaičius.

## REIKALAVIMAI
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## KOMPILIAVIMAS
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Įdiekite C++ darbalaukio programų kūrimo įrankius. Atverkite sprendimą „Visual Studio“ ir sukompiliuokite jį
iš naujo. Trūkstamos priklausomybės atsisiunčiamos automatiškai.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ĮRAŠYTI DUOMENYS
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Nuostatos
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Domenų grupės, svetainių nuostatos ir įrašytos kortelės
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Adresynas
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Naršymo istorija
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Atsiuntimų istorija
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Svetainių duomenys
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Užšifruota seanso slapukų kopija
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Tinklo žurnalas

## LICENCIJA
„WebScape“ platinamas pagal [MIT licenciją](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
