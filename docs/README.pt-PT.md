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

## ATALHOS DE TECLADO
- Ctrl+L — Abrir endereço
- Ctrl+K / Ctrl+E — Pesquisar
- Ctrl+T — Novo separador
- Ctrl+W — Fechar separador
- Ctrl+Shift+T — Reabrir separador fechado
- Ctrl+N — Nova janela
- Alt+Left — Anterior
- Alt+Right — Seguinte
- Alt+Up — Subir um nível
- Ctrl+Alt+Up — Subir um nível (Novo separador)
- F5 / Ctrl+R — Recarregar
- Ctrl+F5 / Ctrl+Shift+R — Forçar recarregamento
- Esc — Parar
- Alt+Home — Início
- Ctrl+U — Código-fonte
- Ctrl+0 — Tamanho real
- F11 — Ecrã completo
- F12 — Ferramentas de programador
- Ctrl+F — Localizar
- F3 — Localizar seguinte
- Shift+F3 — Localizar anterior
- Ctrl+D — Adicionar separador atual aos marcadores
- Ctrl+Shift+D — Adicionar todos os separadores aos marcadores
- Ctrl+Shift+B — Gerir marcadores
- Ctrl+Shift+H — Mostrar todo o histórico
- Ctrl+Shift+Del — Limpar dados
- Ctrl+O — Abrir ficheiro
- Ctrl+S — Guardar página como
- Ctrl+P — Imprimir
- Ctrl+I — Informação da página
- Ctrl+Shift+S — Capturar área visível
- Ctrl+J — Transferências
- Ctrl+G — Preferências
- F1 — Ajuda

## ENDEREÇO E PESQUISA
Introduza um endereço à esquerda e prima Enter. Se omitir o esquema, o navegador determina o protocolo pela
porta indicada. Se a porta for desconhecida ou não for indicada, utiliza HTTPS. Consulte as entradas
anteriores nas listas pendentes. Prima Esc para repor o endereço da página atual. Se a lista estiver aberta, a
primeira pressão de Esc fecha a lista.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Escolha o motor de pesquisa em Opções → Escolher motor de pesquisa. A escolha fica guardada. Escreva a
pesquisa no campo à direita e prima Enter para abrir os resultados num novo separador.

Se o separador ativo estiver vazio, o WebScape utiliza-o para os resultados de pesquisa e os marcadores.

Quando a página é carregada com êxito, o histórico guarda o endereço final após eventuais redirecionamentos.

## SEPARADORES
Ctrl+T abre um separador, Ctrl+W fecha-o e Ctrl+Shift+T reabre o último separador fechado. Também pode fazer
duplo clique no espaço livre da barra. Ctrl+Tab / Ctrl+Shift+Tab muda de separador. Prima Ctrl ao clicar numa
ligação para a abrir noutro separador. As preferências permitem repor os separadores no arranque.

Arraste o separador para a esquerda ou para a direita para o mover. O botão do meio fecha-o. Pode ativar o
fecho com duplo clique nas preferências.

Clique com o botão direito num separador para copiar o título ou o endereço da página.

## CONTENTOR
**Ficheiro → Novo contentor → Adicionar novo contentor…**

Ctrl+T abre um separador em Default. As ligações ficam no contentor atual. Clique com o botão direito numa
ligação para escolher outro. As sessões, os dados dos sites, o histórico e o proxy são separados. Os
marcadores e as regras de proteção de rede são comuns. Faça duplo clique no nome na barra de estado para
configurar o proxy. Default não aparece na barra.

Ctrl+Shift+T reabre o último separador fechado no contentor atual.

**Abrir ligação num novo separador de contentor** → [Contentor]

## VER
**Ver → Mostrar apenas como texto**

Este comando aplica-se ao domínio atual. Escolha o modo predefinido nas preferências. Pode preencher e enviar
formulários que não exijam JavaScript. O som está desligado. No modo de texto, as imagens aparecem como
ligações.

Ctrl+M desativa ou reativa o som do separador atual. MUT indica que o som está desativado.

O nível de zoom é guardado para o domínio atual. Os subdomínios herdam esse nível, a menos que defina outro
para eles.

Ver → Estilo de página
O navegador memoriza o estilo escolhido para páginas do mesmo domínio com a mesma lista de estilos. A
desativação dos estilos é temporária.

**CAPTURAS DE ECRÃ**

No menu Ferramentas pode capturar a área visível (Ctrl+Shift+S), a página inteira ou toda a janela do
navegador. Escolha o formato e a localização na caixa de diálogo do Windows.

## EDITAR
Os comandos de edição atuam no campo ativo ou na página. Ctrl+F pesquisa na página e F3 passa à ocorrência
seguinte.
Distinguir maiúsculas · Palavras inteiras · Expressão regular

## PROTEÇÃO DE REDE E PREFERÊNCIAS
A barra de estado mostra o carregamento, o IP do servidor quando disponível e o destino da ligação apontada. O
registo de rede lista os pedidos bloqueados. Nas exceções de rede pode autorizar domínios para o sítio atual
ou revogar uma permissão.

Pode abrir ligações e resultados de pesquisa noutros sites sem adicionar exceções. Os pedidos da página a
outros domínios continuam bloqueados. Para bloquear também as ligações que abre, selecione esta opção.

**Ctrl+G → Geral → Bloquear também a navegação para outros domínios iniciada pelo utilizador**

**Ferramentas → Exceções de rede**

- Pedidos bloqueados → Permitir domínios selecionados
- Domínios autorizados → Adicionar `*` · Edição (F2) · Eliminar a exceção

O asterisco (`*`) permite que o site atual contacte qualquer domínio, mesmo em segundo plano. Para limitar o
acesso, autorize apenas os domínios necessários. Prima F2 para editar a exceção selecionada.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Grupos de domínio**

Adicionar → example.org, example.net

Os domínios de um grupo podem carregar conteúdos uns dos outros. Com `*`, cada site da lista pode carregar
conteúdos de qualquer domínio. Indique pelo menos um nome de domínio.

Opções → Ativar JavaScript · Permitir cookies

- Ficheiro → Trabalhar em modo desligado
- Ferramentas → Atualizar as listas de filtros agora

**Ferramentas → Registo de rede**

- F9 — Pausar · Alt+F7 — Recarregar desde o início · F7 — Recarregar o fim do registo
- Ctrl+Shift+L — Moldar texto · Ctrl+M — Copiar caminho do ficheiro
- Ctrl+Shift+T — Sempre visível · Ctrl+U — Abrir com
- Ctrl+J — Copiar nome do ficheiro · Ctrl+K — Copiar caminho da pasta

## PREFERÊNCIAS
Ctrl+G abre as preferências. Em Geral pode apresentar o título do separador ativo a negrito e usar a janela de
impressão do Windows em vez da pré-visualização.

**Extenções e exceções de domínio**

Uma caixa preenchida herda a configuração do domínio principal ou o padrão.

Reinicie o WebScape depois de alterar as definições do proxy.

## HISTÓRICO
- Ctrl+Shift+H — Mostrar todo o histórico
- Ctrl+Shift+Del — Limpar dados
- Ctrl+Shift+T — Reabrir separador fechado
- Histórico → Separadores fechados recentemente → Restaurar todos os separadores

Ctrl+Shift+Del permite eliminar os dados selecionados em todos os contentores. Para um só contentor,
selecione-o em Ctrl+G → Histórico.

A barra de estado mostra o tamanho total da cache de todos os contentores. Faça duplo clique no tamanho para
limpar apenas a cache do contentor ativo.

Nas preferências do histórico, escolha quantas páginas visitadas e quantos separadores fechados aparecem no
menu.

Em Histórico pode apagar separadamente o histórico, os cookies e os dados de formulários. Pode desativar em
separado as sugestões nos formulários e o preenchimento automático de endereços e pesquisas. As sugestões não
incluem palavras-passe. Se apagar os cookies, poderá ter de voltar a iniciar sessão em alguns sites.

## PROTOCOLOS SUPORTADOS
HTTP, HTTPS, Gopher, Gopher sobre TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Com FTP, FTPS, SFTP, FSP e WebDAV pode percorrer pastas e transferir ficheiros. O acesso é só de leitura. Para
TFTP, introduza o caminho completo do ficheiro. Para transferir uma pasta inteira por SCP, termine o endereço
com uma barra.

**Exemplos de endereços**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**CORREIO · NNTP**

Com IMAP ou IMAPS, escolha primeiro uma pasta. As mensagens não lidas mantêm esse estado no servidor. Clique
na mensagem para a ler, tal como com POP3 ou POP3S. Abra um artigo NNTP na lista. Clique na ligação de um
anexo para o transferir.

## TRANSFERÊNCIAS
Se introduzir o endereço de um ficheiro, este permanece na barra de endereços durante a transferência. Se
iniciar a transferência através de uma ligação, mantém-se o endereço da página.

Se a transferência começar em segundo plano, a janela para guardar o ficheiro só aparece ao selecionar o
separador. Ao restaurar o separador, o WebScape não volta a pedir para guardar o ficheiro se o histórico
indicar que a transferência foi concluída. Para o transferir novamente, prima F5 no separador com o respetivo
endereço.

Escolha um destino para cada transferência. Ctrl+J abre o gestor de transferências. Remover um registo mantém
o ficheiro no disco.

Também pode arrastar uma imagem da página para uma pasta no Explorador de Ficheiros.

## MARCADORES
Ctrl+D adiciona um marcador. Pode organizar marcadores em pastas e importar uma cópia de segurança do Firefox.

A barra de estado mostra FAV quando o endereço completo da página, incluindo o esquema e os parâmetros da
consulta, corresponde a um marcador.

**Marcadores → Adicionar um canal aos marcadores**

Escolha um dos canais RSS ou Atom da página. A mudança do modo de texto não recarrega o canal aberto.

**Marcadores → Gerir marcadores** (Ctrl+Shift+B)

- Ficheiro → Abrir (Enter) · Novo marcador (Ctrl+N) · Nova pasta (Ctrl+Shift+N)
- Ficheiro → Importar (Ctrl+I) — XML · ZIP · JSON (Firefox) · Atalhos
- Ficheiro → Exportar (Ctrl+E) — XML · ZIP · Atalhos
- Ficheiro → Importar pasta (Ctrl+Shift+I) · Exportar para pasta (Ctrl+Shift+E)
- Editar → Mudar o nome (F2) · Mover · Apagar (Del) · Remover duplicados
- Ver → Recarregar (F5) · Atualizar (Ctrl+F5) · Parar atualização (Esc)

Atalhos — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 recarrega a lista de marcadores. Ctrl+F5 atualiza os títulos dos marcadores selecionados e guarda os
endereços finais após os redirecionamentos. Visitar uma página não altera o endereço guardado. Esc cancela a
edição ou o arrastamento em curso. Caso contrário, para a atualização.

Faça duplo clique em qualquer ponto da linha de um marcador para o abrir. Ao limpar o histórico, cada marcador
mantém o número de visitas e a data da última visita. Se não se souber quando ocorreu a última visita, o
respetivo campo fica em branco. Nas pastas, ambos os campos ficam em branco.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Contentor · Definições de proxy
  - Histórico da barra de endereços · Histórico de pesquisas
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcadores
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Histórico de navegação
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Histórico de transferências
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Dados dos sites
  - `FormHistory.dat` — Dados de formulários guardados
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Cópia encriptada dos cookies de sessão
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Registo de rede

Default → `<id> = 0`

## LICENÇA
O WebScape está disponível sob a [licença MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
