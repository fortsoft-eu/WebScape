# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) ·
[Polski](README.pl-PL.md) · [Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) ·
[Suomi](README.fi-FI.md) · [Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) ·
[Svenska](README.sv-SE.md) · **Türkçe** · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape, Windows için sekmeli bir web tarayıcısıdır. İçerik filtreleme ve metin modu sunar. Uzak dizinlere
göz atabilir ve dosya indirebilirsiniz. RSS ve Atom akışlarını da görüntüler.

## DESTEKLENEN PROTOKOLLER
HTTP, HTTPS, Gopher, TLS üzerinden Gopher (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## YER İMLERİ
**Yer imleri → Yer imlerini yönet** (Ctrl+Shift+B)

- Dosya → Aç (Enter) · Yeni yer imi (Ctrl+N) · Yeni klasör (Ctrl+Shift+N)
- Dosya → İçe aktar (Ctrl+I) — XML · ZIP · JSON (Firefox) · Kısayollar
- Dosya → Dışa aktar (Ctrl+E) — XML · ZIP · Kısayollar
- Dosya → Klasör içe aktar (Ctrl+Shift+I) · Klasöre dışa aktar (Ctrl+Shift+E)
- Düzen → Yeniden adlandır (F2) · Taşı · Sil (Del) · Yinelenenleri kaldır
- Görünüm → Yeniden yükle (F5) · Güncelle (Ctrl+F5) · Güncellemeyi durdur (Esc)

Kısayollar — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5, ağacı `bookmarks.xml` dosyasından yeniden yükler. Ctrl+F5, seçili yer imlerinin başlıklarını ve
adreslerini web’den alınan bilgilerle günceller. Esc, devam eden düzenleme veya sürükleme işlemini iptal eder.
Böyle bir işlem yoksa güncellemeyi durdurur.

Bir yer imini açmak için satırında herhangi bir yere çift tıklayın. Ziyaretler ve Son ziyaret sütunlarındaki
bilgiler profilin tarama geçmişinden alınır. WebScape bu bilgileri `bookmarks.xml` dosyasına kaydettiği için
geçmişi temizlediğinizde de bilgiler korunur. Son ziyaretin zamanı bilinmiyorsa Son ziyaret alanı boş kalır.
Klasörlerde her iki alan da boştur.

Eklenme tarihi ve Son güncelleme sütunları hem yer imleri hem de klasörler için geçerlidir. Bir yer iminin
adını veya adresini değiştirdiğinizde ya da yer imini başarıyla güncellediğinizde hem yer iminin hem de
bulunduğu klasörün son güncelleme zamanı değişir. Güncelleme sonucunda başlık ve adres aynı kalsa bile bu
zaman değişir. Sayfayı ziyaret etmek güncelleme zamanını etkilemez. Bir klasörü yeniden adlandırdığınızda veya
taşıdığınızda, doğrudan o klasöre bir öğe eklediğinizde ya da klasörden bir öğe kaldırdığınızda da klasörün
güncelleme zamanı değişir.

Eski bir XML dosyasında oluşturulma veya güncelleme tarihi eksikse WebScape dosyanın son değiştirilme zamanını
kullanır. Tüm tarihler yerel saate göre ve seçilen arayüz dilinde gösterilir. XML biçiminde dışa aktarma
işlemi tarihleri ve ziyaret sayılarını korur.

## GEREKSİNİMLER
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## DERLEME
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

C++ ile masaüstü geliştirme iş yükünü yükleyin. Çözümü Visual Studio’da açıp yeniden derleyin. Eksik
bağımlılıklar otomatik olarak indirilir.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## KAYITLI VERİLER
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Tercihler
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Etki alanı grupları, site ayarları ve kayıtlı sekmeler
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Yer imleri
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Tarama geçmişi
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — İndirme geçmişi
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Site verileri
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Oturum çerezlerinin şifreli kopyası
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Ağ Günlüğü

## LİSANS
WebScape, [MIT Lisansı](../license.txt) altında sunulur.

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
