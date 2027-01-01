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
- Ctrl+N — Nové okno
- Alt+Left — Zpět
- Alt+Right — Vpřed
- Alt+Up — O úroveň výš
- Ctrl+Alt+Up — O úroveň výš (Nový panel)
- F5 / Ctrl+R — Obnovit
- Ctrl+F5 / Ctrl+Shift+R — Vynutit obnovení
- Esc — Zastavit
- Alt+Home — Domů
- Ctrl+U — Zdrojový kód
- Ctrl+0 — Skutečná velikost
- F11 — Celá obrazovka
- F12 — Vývojářské nástroje
- Ctrl+F — Najít
- F3 — Najít další
- Shift+F3 — Najít předchozí
- Ctrl+D — Přidat záložku
- Ctrl+Shift+D — Přidat všechny panely do záložek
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

Zadáte-li například example, zkratka Ctrl+Enter doplní adresu na www.example.com, Shift+Enter na
www.example.net a Ctrl+Shift+Enter na www.example.org. Zadané schéma se zachová.

Vyhledávací pole vpravo vyberete pomocí Ctrl+K nebo Ctrl+E. Napište dotaz a stiskněte Enter. Vyhledávač
změníte v nabídce Možnosti → Zvolit vyhledávač. Výběr se uloží. Dříve zadané adresy a dotazy najdete v
rozbalovacích seznamech obou polí.

Při vyhledávání zůstáváte ve stejném kontejneru. Výsledky i záložky se otevírají v novém panelu. Pokud je
aktuální panel prázdný, WebScape ho použije místo nového.

Při úspěšném načtení se do historie prohlížení uloží výsledná adresa po případném přesměrování.

## PANELY A OKNA
Nový panel otevřete pomocí Ctrl+T nebo dvojklikem na volné místo na liště panelů. Odkaz otevřete v novém
panelu kliknutím s přidrženou klávesou Ctrl. Mezi panely přecházejte pomocí Ctrl+Tab a Ctrl+Shift+Tab. Pokud
se záhlaví na lištu nevejdou, posunete je kolečkem myši.

Pořadí panelů změníte přetažením záhlaví doleva nebo doprava. Panel zavřete prostředním tlačítkem myši,
aktivní panel také pomocí Ctrl+W. V Předvolbách můžete zapnout zavírání dvojklikem. Poslední zavřený panel
vrátíte na původní místo pomocí Ctrl+Shift+T.

Kliknutím pravým tlačítkem na záhlaví panelu otevřete nabídku, ze které můžete zkopírovat titulek nebo adresu
stránky.

Ctrl+N otevře další okno a Alt+F4 zavře aktuální okno. V Předvolbách můžete zvolit, zda se při příštím
spuštění obnoví otevřené panely.

## KONTEJNER
**Soubor → Nový kontejner → Přidat nový kontejner…**

Ctrl+T otevře panel v kontejneru Default. Odkazy se otevírají ve stejném kontejneru jako původní stránka.
Chcete-li odkaz otevřít v jiném kontejneru, klikněte na něj pravým tlačítkem, zvolte „Otevřít odkaz v novém
panelu kontejneru“ a vyberte kontejner. Otevřený panel nelze do jiného kontejneru přesunout.

Každý kontejner má vlastní přihlášení, data webů, historii a nastavení proxy. Záložky a pravidla síťové
ochrany jsou společné. V nastavení proxy a historie nejprve vyberte kontejner ze seznamu. Dvojklikem na jeho
název ve stavovém řádku otevřete nastavení proxy. U kontejneru Default se název nezobrazuje.

Ctrl+Shift+T obnoví poslední panel zavřený v aktuálním kontejneru.

## ZOBRAZIT
**Zobrazit → Zobrazovat pouze jako text**

Tato volba platí pro aktuální doménu. Výchozí režim nastavíte v Předvolbách na kartě Obecné. Místo obrázků se
zobrazí odkazy, kterými obrázky otevřete. Běžné formuláře můžete vyplnit a odeslat. Ovládací prvky, které
vyžadují JavaScript, v textovém zobrazení nefungují. Zvuk je v tomto režimu vypnutý.

Pomocí Ctrl+M ztlumíte nebo znovu zapnete zvuk v aktuálním panelu. Ztlumení označuje MUT ve stavovém řádku.
Volba se zachová i po obnovení panelu.

Pomocí Ctrl+Plus a Ctrl+Minus stránku zvětšíte nebo zmenšíte. Ctrl+0 obnoví skutečnou velikost. Klávesa F11
přepíná zobrazení na celou obrazovku.

Přiblížení se ukládá pro aktuální doménu. Subdomény ho přebírají, dokud pro ně nenastavíte jiné.

Zobrazit → Styl stránky
Prohlížeč si zvolený styl zapamatuje pro stránky téže domény se stejnou nabídkou stylů. Vypnutí stylů je
dočasné.

**SNÍMKY OBRAZOVKY**

V nabídce Nástroje zvolte snímek viditelné části stránky (Ctrl+Shift+S), celé stránky nebo celého hlavního
okna. Při ukládání vyberte formát a umístění souboru.

## HLEDÁNÍ TEXTU
Pomocí Ctrl+F můžete hledat na stránce, v nápovědě i ve správci záložek. Klávesou F3 přejdete na další výskyt
a pomocí Shift+F3 na předchozí. V dialogu hledání můžete rozlišovat malá a velká písmena, hledat celá slova
nebo použít regulární výraz.

## SÍŤOVÁ OCHRANA
Stavový řádek ukazuje průběh načítání. Když ukážete na odkaz, zobrazí se jeho cílová adresa. Pokud na stránce
něco chybí, zkontrolujte zamítnuté požadavky v nabídce Nástroje → Síťový log.

Odkazy na jiné weby, včetně výsledků vyhledávání, můžete ve výchozím nastavení otevřít bez výjimky. Požadavky
samotné stránky na jiné domény zůstávají blokované. Chcete-li blokovat i přechody po kliknutí, zaškrtněte tuto
volbu.

**Ctrl+G → Obecné → Blokovat i přechody na jiné domény vyvolané uživatelem**

**Nástroje → Síťové výjimky**

Vyberte potřebné domény na kartě Zamítnuté požadavky a povolte je. Na kartě Povolené domény můžete výjimku
upravit klávesou F2 nebo ji odebrat. Tlačítko Přidat `*` povolí aktuálnímu webu požadavky na všechny domény, a
to i na pozadí.

Pravidlo `example.org` platí jen pro uvedenou doménu. Pravidlo `*.example.org` zahrnuje i její subdomény,
například `img.example.org`.

**Ctrl+G → Skupiny domén**

Vytvořte pojmenovanou skupinu a postupně do ní přidejte domény, například example.org a example.net.

Domény ve stejné skupině si mohou navzájem načítat obsah. Přidáte-li do skupiny i `*`, každý uvedený web smí
načítat obsah ze všech domén. Samotná `*` nestačí.

Možnosti → Povolit JavaScript · Povolit cookies

Pokud se nenačítá žádný web, zkontrolujte volbu Soubor → Pracovat offline. Tato volba platí pro všechny
panely. Seznamy pravidel můžete obnovit příkazem Nástroje → Aktualizovat seznamy pravidel nyní.

**Nástroje → Síťový log**

- F9 — Pozastavit · Alt+F7 — Načíst od začátku · F7 — Načíst konec logu
- Ctrl+Shift+L — Zalamovat řádky · Ctrl+M — Kopírovat cestu k souboru
- Ctrl+Shift+T — Vždy nahoře · Ctrl+U — Otevřít v programu
- Ctrl+J — Kopírovat název souboru · Ctrl+K — Kopírovat cestu ke složce
- F8 vymaže pouze zobrazený text. Soubor vyprázdníte příkazem Nástroje → Vyprázdnit soubor logu.

## PŘEDVOLBY
Předvolby otevřete pomocí Ctrl+G. Na kartě Obecné můžete změnit jazyk, domovskou stránku a vyhledávač,
zvýraznit název aktivního panelu tučně nebo nastavit WebScape jako výchozí prohlížeč.

Na kartě Rozšíření a výjimky pro domény vyberte filtry pro všechny weby. Můžete přidat vlastní seznam pravidel
a upravit nastavení pro jednotlivé domény. Plný čtvereček znamená, že se použije nastavení nadřazené domény
nebo výchozí volba.

Po změně nastavení proxy zavřete všechna okna WebScape a spusťte program znovu.

## HISTORIE
- Ctrl+Shift+H — Zobrazit celou historii
- Ctrl+Shift+Del — Vymazat data
- Ctrl+Shift+T — Obnovit zavřený panel
- Historie → Naposledy zavřené panely → Obnovit všechny panely

Stiskněte Ctrl+Shift+Del a zaškrtněte, co chcete smazat. Po potvrzení se vybraná data smažou ve všech
kontejnerech. Pro smazání dat v jediném kontejneru ho vyberte v Předvolbách (Ctrl+G) na kartě Historie.

Stavový řádek vpravo dole ukazuje celkovou velikost mezipaměti všech kontejnerů. Dvojklikem na velikost
vymažete jen mezipaměť aktivního kontejneru.

V Předvolbách na kartě Historie nastavíte, kolik navštívených stránek a zavřených panelů se zobrazí v nabídce
Historie.

Na kartě Historie můžete samostatně vymazat historii adres, vyhledávání, stahování a prohlížení, mezipaměť,
cookies i uložené údaje formulářů. Po odstranění cookies může být nutné se na některých webech znovu
přihlásit.

Automatické doplňování adres a dotazů i našeptávání ve formulářích můžete vypnout každé zvlášť. Hesla se v
návrzích nezobrazují.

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

Ctrl+P otevře náhled tisku. Na kartě Obecné v Předvolbách můžete místo náhledu zvolit systémový dialog tisku.

## ZÁLOŽKY
Aktuální stránku přidáte do záložek pomocí Ctrl+D. Pokud se celá adresa stránky včetně schématu a dotazu
shoduje s uloženou záložkou, ve stavovém řádku se zobrazí FAV.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Nainstalujte sadu nástrojů pro vývoj desktopových aplikací v C++ a Node.js. Ověřte, že je příkaz `node`
dostupný v prostředí sestavení. Otevřete řešení ve Visual Studiu a zvolte Sestavit → Znovu sestavit řešení.
Chybějící balíčky se stáhnou při sestavení.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## ULOŽENÁ DATA
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Předvolby
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Skupiny domén, nastavení webů a uložené panely
  - Kontejnery a jejich nastavení proxy
  - Historie adresního řádku · Historie vyhledávání
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Záložky
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Historie prohlížení
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historie stahování
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Data webů
  - `FormHistory.dat` — Historie našeptávání formulářů
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Šifrovaná kopie relačních cookies
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Síťový log

Kontejner Default má identifikátor `0`. Ostatní identifikátory najdete v souboru `profile.xml`. Přihlášení a
historie se ukládají pro každý kontejner zvlášť.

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
