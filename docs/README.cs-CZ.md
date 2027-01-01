# WebScape
**Čeština** · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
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

WebScape je webový prohlížeč pro Windows s panely, filtrováním obsahu a textovým režimem. Umožňuje číst kanály
RSS a Atom, procházet vzdálené adresáře a stahovat soubory.

## KLÁVESOVÉ ZKRATKY
- Ctrl+L — Otevřít adresu
- Ctrl+K / Ctrl+E — Hledat
- Ctrl+T — Nový panel
- Ctrl+W — Zavřít panel
- Ctrl+Shift+T — Obnovit zavřený panel
- Alt+Up — O úroveň výš
- F5 / Ctrl+R — Obnovit
- Ctrl+F5 — Vynutit obnovení
- Ctrl+F — Najít
- Ctrl+D — Přidat záložku
- Ctrl+Shift+B — Spravovat záložky
- Ctrl+Shift+H — Zobrazit celou historii
- Ctrl+Shift+Del — Vymazat data
- Ctrl+O — Otevřít soubor
- Ctrl+S — Uložit stránku jako
- Ctrl+P — Tisk
- Ctrl+I — Informace o stránce
- Ctrl+Shift+S — Snímek viditelné části stránky
- Ctrl+J — Stahování
- Ctrl+G — Předvolby
- F1 — Nápověda

## ZADÁVÁNÍ ADRES A VYHLEDÁVÁNÍ
Stiskněte Ctrl+L, do levého pole zadejte adresu a potvrďte ji klávesou Enter. Pokud vynecháte předponu adresy,
prohlížeč zvolí protokol podle čísla portu. Bez portu nebo při neznámém portu použije HTTPS. Rozpracovaná
adresa zůstane v poli i po kliknutí jinam. Klávesou Esc vrátíte adresu aktuální stránky. Je-li seznam adres
rozbalený, první stisk Esc jej zavře.

Vyhledávací pole vpravo vyberete pomocí Ctrl+K nebo Ctrl+E. Napište dotaz a stiskněte Enter. Výsledky se
otevřou v novém panelu. Vyhledávač změníte v nabídce Možnosti → Zvolit vyhledávač. Výběr se uloží. Dříve
zadané adresy a dotazy najdete v rozbalovacích seznamech obou polí.

Při úspěšném načtení se do historie prohlížení uloží výsledná adresa po případném přesměrování.

## PANELY A OKNA
Nový panel otevřete pomocí Ctrl+T nebo dvojklikem na volné místo na liště panelů. Odkaz otevřete v novém
panelu kliknutím s přidrženou klávesou Ctrl. Mezi panely přecházejte pomocí Ctrl+Tab a Ctrl+Shift+Tab. Pokud
se záhlaví na lištu nevejdou, posunete je kolečkem myši.

Kliknutím pravým tlačítkem na záhlaví panelu otevřete nabídku, ze které můžete zkopírovat titulek nebo adresu
stránky.

## ZOBRAZIT
**Zobrazit → Zobrazovat pouze jako text**

Tato volba platí pro aktuální doménu. Výchozí režim nastavíte v Předvolbách na kartě Obecné. Místo obrázků se
zobrazí odkazy, kterými obrázky otevřete. Běžné formuláře můžete vyplnit a odeslat. Ovládací prvky, které
vyžadují JavaScript, v textovém zobrazení nefungují. Zvuk je v tomto režimu vypnutý.

Pomocí Ctrl+M ztlumíte nebo znovu zapnete zvuk v aktuálním panelu. Ztlumení označuje MUT ve stavovém řádku.
Volba se zachová i po obnovení panelu.

**SNÍMKY OBRAZOVKY**

V nabídce Nástroje zvolte snímek viditelné části stránky (Ctrl+Shift+S), celé stránky nebo celého hlavního
okna. Při ukládání vyberte formát a umístění souboru.

## SÍŤOVÁ OCHRANA
Stavový řádek ukazuje průběh načítání a při najetí na odkaz jeho cílovou adresu. Pokud se část stránky
nenačte, v nabídce Nástroje otevřete Síťový log. V Síťových výjimkách můžete potřebnou doménu pro aktuální web
povolit nebo dřívější povolení odebrat.

Pokud se nenačítá žádný web, zkontrolujte volbu Soubor → Pracovat offline. Tato volba platí pro všechny
panely. Seznamy pravidel můžete obnovit příkazem Nástroje → Aktualizovat seznamy pravidel nyní.

## PŘEDVOLBY
Předvolby otevřete pomocí Ctrl+G. Na kartě Obecné můžete změnit jazyk, domovskou stránku a vyhledávač,
zvýraznit název aktivního panelu tučně nebo nastavit WebScape jako výchozí prohlížeč.

Na kartě Rozšíření a výjimky pro domény vyberte filtry pro všechny weby. Můžete přidat vlastní seznam pravidel
a upravit nastavení pro jednotlivé domény. Plný čtvereček znamená, že se použije nastavení nadřazené domény
nebo výchozí volba.

V Předvolbách na kartě Historie nastavíte, kolik navštívených stránek a zavřených panelů se zobrazí v nabídce
Historie.

Po změně nastavení proxy zavřete všechna okna WebScape a spusťte program znovu.

## PODPOROVANÉ PROTOKOLY
HTTP, HTTPS, Gopher, Gopher přes TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Přes FTP, FTPS, SFTP, FSP a WebDAV můžete procházet složky a stahovat soubory. Obsah na serveru nelze měnit. U
TFTP zadejte celou cestu k souboru. Chcete-li přes SCP stáhnout celou složku, ukončete její adresu lomítkem.

**Příklady adres**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**POŠTA A DISKUSNÍ SKUPINY**

U IMAP a IMAPS nejprve vyberte složku. Otevřením zprávy ji na serveru neoznačíte jako přečtenou. Zprávu POP3
nebo POP3S či příspěvek v diskusní skupině NNTP otevřete přímo ze seznamu. Zpět na seznam se vrátíte pomocí
Alt+Left. Přílohu stáhnete kliknutím na její odkaz.

## STAHOVÁNÍ
Když zadáte adresu souboru přímo, zůstane při stahování v adresním řádku. Pokud stahování spustíte odkazem na
stránce, zůstane v něm adresa stránky.

Pokud stahování začne na jiném panelu, dialog pro uložení se zobrazí až po přepnutí na tento panel. Při obnově
panelu se nabídka uložení neopakuje, pokud je v historii stahování záznam o dokončeném stažení. Chcete-li
soubor stáhnout znovu, stiskněte v panelu s jeho adresou F5.

Ctrl+J otevře správce stahování. Vybraný soubor otevřete klávesou Enter. Klávesou Del odeberete záznam ze
seznamu. Soubor zůstane na disku. V nabídce po kliknutí pravým tlačítkem můžete také otevřít složku se
souborem, pozastavit stahování nebo v něm pokračovat.

Kliknutím pravým tlačítkem na obrázek otevřete nabídku s příkazy Uložit obrázek jako, Kopírovat obrázek a
Kopírovat adresu obrázku. Obrázek můžete také přetáhnout ze stránky do složky v Průzkumníku souborů.

## ZÁLOŽKY
Aktuální stránku přidáte do záložek pomocí Ctrl+D. Záložka vybraná z nabídky Záložky se otevře v novém panelu.
Pokud se celá adresa stránky včetně schématu a dotazu shoduje s uloženou záložkou, ve stavovém řádku se
zobrazí FAV.

**Záložky → Přidat kanál do záložek**

Vyberte některý z kanálů RSS nebo Atom, které stránka nabízí. Přepnutí textového režimu otevřený kanál znovu
nenačte.

**Záložky → Spravovat záložky** (Ctrl+Shift+B)

- Soubor → Otevřít (Enter) · Nová záložka (Ctrl+N) · Nová složka (Ctrl+Shift+N)
- Soubor → Importovat (Ctrl+I) — XML · ZIP · JSON (Firefox) · Zástupci
- Soubor → Exportovat (Ctrl+E) — XML · ZIP · Zástupci
- Soubor → Importovat složku (Ctrl+Shift+I) · Exportovat do složky (Ctrl+Shift+E)
- Úpravy → Přejmenovat (F2) · Přesunout · Odstranit (Del) · Odstranit duplicity
- Zobrazit → Znovu načíst (F5) · Aktualizovat (Ctrl+F5) · Zastavit aktualizaci (Esc)

Zástupci — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 znovu načte seznam záložek. Ctrl+F5 aktualizuje názvy vybraných záložek a po přesměrování uloží cílové
adresy. Při běžném otevření stránky se adresa záložky nezmění. Esc zruší probíhající úpravu nebo přetažení.
Pokud není co rušit, zastaví aktualizaci.

Záložku otevřete dvojklikem kamkoli na její řádek. Počet návštěv a čas poslední návštěvy zůstanou u záložky i
po vymazání historie. Pokud čas poslední návštěvy není znám, zůstane příslušné pole prázdné. U složek jsou obě
pole prázdná.

Sloupce Přidáno a Poslední aktualizace se vztahují na záložky i složky. Při přejmenování záložky, změně její
adresy nebo úspěšné aktualizaci se změní čas poslední aktualizace záložky i složky, která ji obsahuje. Platí
to i tehdy, když se při aktualizaci název ani adresa nezmění. Samotná návštěva stránky nemá na tento čas vliv.
U složky se čas změní také při jejím přejmenování nebo přesunutí a při přidání či odebrání položky přímo v
této složce.

Pokud ve starším souboru XML chybí datum vytvoření nebo poslední aktualizace, použije se datum a čas poslední
změny souboru. Všechna data se zobrazují v místním čase a ve zvoleném jazyce rozhraní. Při exportu do XML se
data i počty návštěv zachovají.

## POŽADAVKY
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## SESTAVENÍ
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Nainstalujte podporu vývoje desktopových aplikací v C++. Ve Visual Studiu otevřete řešení a zvolte Znovu
sestavit řešení. Chybějící závislosti se stáhnou automaticky.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ULOŽENÁ DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Předvolby
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupiny domén, nastavení webů a uložené panely
  - Historie adresního řádku · Historie vyhledávání
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Záložky
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historie prohlížení
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historie stahování
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Data webů
  - `FormHistory.dat` — Historie našeptávání formulářů
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Šifrovaná kopie relačních cookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Síťový log

## LICENCE
WebScape je dostupný pod [licencí MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
