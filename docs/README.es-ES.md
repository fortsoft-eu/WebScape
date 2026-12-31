# WebScape
[Čeština](README.cs-CZ.md) · [English (US)](../README.md) · [English (UK)](README.en-GB.md) ·
[English (Australia)](README.en-AU.md) · [Deutsch](README.de-DE.md) · [Français](README.fr-FR.md) ·
**Español** · [Italiano](README.it-IT.md) · [Português](README.pt-PT.md) · [Polski](README.pl-PL.md) ·
[Slovenčina](README.sk-SK.md) · [Dansk](README.da-DK.md) · [Suomi](README.fi-FI.md) ·
[Íslenska](README.is-IS.md) · [Norsk (bokmål)](README.nb-NO.md) · [Svenska](README.sv-SE.md) ·
[Türkçe](README.tr-TR.md) · [Eesti](README.et-EE.md) · [Gaeilge](README.ga-IE.md) ·
[Lietuvių](README.lt-LT.md) · [Latviešu](README.lv-LV.md) · [Magyar](README.hu-HU.md) ·
[Malti](README.mt-MT.md) · [Nederlands](README.nl-NL.md) · [Română](README.ro-RO.md) ·
[Ελληνικά](README.el-GR.md) · [Bosanski](README.bs-Latn-BA.md) · [Hrvatski](README.hr-HR.md) ·
[Slovenščina](README.sl-SI.md) · [Crnogorski](README.cnr-Latn-ME.md) · [Беларуская](README.be-BY.md) ·
[Български](README.bg-BG.md) · [Македонски](README.mk-MK.md) · [Српски](README.sr-Cyrl-RS.md) ·
[Українська](README.uk-UA.md) · [Русский](README.ru-RU.md)

WebScape es un navegador para Windows con pestañas, filtros de contenido y modo de texto. También permite
explorar directorios remotos y descargar archivos. También muestra fuentes RSS y Atom.

## PROTOCOLOS COMPATIBLES
HTTP, HTTPS, Gopher, Gopher sobre TLS (gophers://), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP, TFTP,
FSP, WebDAV, NNTP, POP3, POP3S, IMAP, IMAPS.

## MARCADORES
**Marcadores → Administrar marcadores** (Ctrl+Shift+B)

- Archivo → Abrir (Enter) · Nuevo marcador (Ctrl+N) · Nueva carpeta (Ctrl+Shift+N)
- Archivo → Importar (Ctrl+I) — XML · ZIP · JSON (Firefox) · Accesos directos
- Archivo → Exportar (Ctrl+E) — XML · ZIP · Accesos directos
- Archivo → Importar carpeta (Ctrl+Shift+I) · Exportar a una carpeta (Ctrl+Shift+E)
- Editar → Cambiar nombre (F2) · Mover · Eliminar (Del) · Eliminar duplicados
- Ver → Recargar (F5) · Actualizar (Ctrl+F5) · Detener actualización (Esc)

Accesos directos — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 vuelve a cargar el árbol desde `bookmarks.xml`. Ctrl+F5 actualiza los títulos y las direcciones de los
marcadores seleccionados con los datos de la web. Esc cancela la edición o el arrastre en curso. En otro caso,
detiene la actualización.

Haga doble clic en cualquier punto de la fila de un marcador para abrirlo. Los datos de las columnas «Visitas»
y «Última visita» proceden del historial de navegación del perfil. WebScape los guarda en `bookmarks.xml`, por
lo que se conservan aunque borre el historial. Si se desconoce cuándo se visitó la página por última vez, el
campo «Última visita» queda en blanco. En las carpetas, ambos campos quedan en blanco.

Las columnas «Fecha de adición» y «Última actualización» se aplican tanto a los marcadores como a las
carpetas. Al cambiar el nombre o la dirección de un marcador o al actualizarlo correctamente, cambia la fecha
de la última actualización del marcador y de la carpeta que lo contiene. Esto ocurre incluso si el título y la
dirección siguen siendo los mismos tras la actualización. Visitar la página no altera esa fecha. La fecha de
una carpeta también cambia si le cambia el nombre, la mueve o añade o elimina un elemento directamente en
ella.

Si en un archivo XML antiguo falta la fecha de creación o de actualización, WebScape utiliza la fecha y la
hora de la última modificación del archivo. Todas las fechas se muestran en hora local y en el idioma
seleccionado para la interfaz. Al exportar a XML se conservan las fechas y el número de visitas.

## REQUISITOS
- Windows 10 / Windows 11
- [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)

## COMPILACIÓN
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32)
- [WebScape.slnx](../WebScape.slnx)
- NuGet · [Microsoft.Web.WebView2](../WebScape/packages.config)
- [miniz 3.1.2](https://github.com/richgel999/miniz/releases/tag/3.1.2)
- [libssh2 1.11.1](https://libssh2.org/download/libssh2-1.11.1.tar.gz)

Instale la carga de trabajo «Desarrollo para el escritorio con C++». Abra la solución en Visual Studio y
vuelva a compilarla. Las dependencias que falten se descargarán automáticamente.

**Developer PowerShell**

```powershell
msbuild WebScape.slnx -t:Rebuild -p:Configuration=Release -p:Platform=x86
```

**Release** → `Release\WebScape.exe`

## DATOS GUARDADOS
- `HKCU\Software\FortSoft\WebScape` / `%APPDATA%\FortSoft\WebScape\settings.xml` — Preferencias
- `%APPDATA%\FortSoft\WebScape\profile.xml` — Grupos de dominios, ajustes de sitios y pestañas guardadas
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcadores
- `%APPDATA%\FortSoft\WebScape\History.sqlite` — Historial de navegación
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historial de descargas
- `%LOCALAPPDATA%\FortSoft\WebScape\EBWebView` — Datos de sitios web
- `%LOCALAPPDATA%\FortSoft\WebScape\SessionCookies.dat` — Copia cifrada de las cookies de sesión
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Registro de red

## LICENCIA
WebScape está disponible bajo la [licencia MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
