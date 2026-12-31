# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
[Español](README.es-ES.md) · [Italiano](README.it-IT.md) · **Português** · [Polski](README.pl-PL.md) ·
[Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

O WebScape é um navegador para Windows com separadores, filtros de conteúdo e modo de texto. Também permite
explorar pastas remotas e transferir ficheiros. Também apresenta feeds RSS e Atom.

## PROTOCOLOS SUPORTADOS
HTTP, HTTPS, Gopher, Gopher sobre TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## MARCADORES
**Marcadores → Gerir marcadores** (Ctrl+Shift+B)

- Ficheiro → Abrir (Enter) · Novo marcador (Ctrl+N) · Nova pasta (Ctrl+Shift+N)
- Ficheiro → Importar (Ctrl+I) — XML · ZIP · JSON (Firefox) · Atalhos
- Ficheiro → Exportar (Ctrl+E) — XML · ZIP · Atalhos
- Ficheiro → Importar pasta (Ctrl+Shift+I) · Exportar para pasta (Ctrl+Shift+E)
- Editar → Mudar o nome (F2) · Mover · Apagar (Del) · Remover duplicados
- Ver → Recarregar (F5) · Atualizar (Ctrl+F5) · Parar atualização (Esc)

Atalhos — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 recarrega a árvore a partir de `bookmarks.xml`. Ctrl+F5 atualiza os títulos e os endereços dos marcadores
selecionados com dados da Web. Esc cancela a edição ou o arrastamento em curso. Caso contrário, para a
atualização.

Faça duplo clique em qualquer ponto da linha de um marcador para o abrir. Os dados das colunas «Visitas» e
«Última visita» provêm do histórico de navegação do perfil. O WebScape guarda-os em `bookmarks.xml`, pelo que
se mantêm mesmo que limpe o histórico. Se não se souber quando ocorreu a última visita, o respetivo campo fica
em branco. Nas pastas, ambos os campos ficam em branco.

As colunas «Data de adição» e «Última atualização» aplicam-se aos marcadores e às pastas. Se mudar o nome ou o
endereço de um marcador ou se o atualizar com êxito, a data da última atualização muda tanto para o marcador
como para a pasta que o contém. Isto acontece mesmo que o título e o endereço se mantenham após a atualização.
Visitar a página não altera essa data. A data de uma pasta também muda se lhe mudar o nome, a mover ou
adicionar ou remover um item diretamente nessa pasta.

Se faltar a data de criação ou de atualização num ficheiro XML antigo, o WebScape utiliza a data e a hora da
última alteração do ficheiro. Todas as datas são apresentadas à hora local e no idioma escolhido para a
interface. A exportação para XML preserva as datas e o número de visitas.

## REQUISITOS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILAÇÃO
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instale as ferramentas de desenvolvimento de aplicações de ambiente de trabalho em C++. Abra a solução no
Visual Studio e recompile-a. As dependências em falta são transferidas automaticamente.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## DADOS GUARDADOS
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferências
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupos de domínios, definições dos sites e separadores guardados
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcadores
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Histórico de navegação
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Histórico de transferências
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Dados dos sites
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Cópia encriptada dos cookies de sessão
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Registo de rede

## LICENÇA
O WebScape está disponível sob a [licença MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
