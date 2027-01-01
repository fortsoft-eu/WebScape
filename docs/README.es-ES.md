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

## ATAJOS DE TECLADO
- Ctrl+L — Abrir dirección
- Ctrl+K / Ctrl+E — Buscar
- Ctrl+T — Nueva pestaña
- Ctrl+W — Cerrar pestaña
- Ctrl+Shift+T — Reabrir pestaña cerrada
- Ctrl+N — Nueva ventana
- Alt+Left — Anterior
- Alt+Right — Siguiente
- Alt+Up — Subir un nivel
- Ctrl+Alt+Up — Subir un nivel (Nueva pestaña)
- F5 / Ctrl+R — Recargar
- Ctrl+F5 / Ctrl+Shift+R — Forzar recarga
- Esc — Detener
- Alt+Home — Inicio
- Ctrl+U — Código fuente
- Ctrl+0 — Tamaño real
- F11 — Pantalla completa
- F12 — Herramientas de desarrollo
- Ctrl+F — Buscar
- F3 — Buscar siguiente
- Shift+F3 — Buscar anterior
- Ctrl+D — Añadir pestaña actual a marcadores
- Ctrl+Shift+D — Añadir todas las pestañas abiertas a marcadores
- Ctrl+Shift+B — Administrar marcadores
- Ctrl+Shift+H — Mostrar todo el historial
- Ctrl+Shift+Del — Borrar datos
- Ctrl+O — Abrir archivo
- Ctrl+S — Guardar como
- Ctrl+P — Imprimir
- Ctrl+I — Información de la página
- Ctrl+Shift+S — Capturar zona visible
- Ctrl+J — Descargas
- Ctrl+G — Preferencias
- F1 — Ayuda

## DIRECCIÓN Y BÚSQUEDA
Escriba una dirección en el campo izquierdo y pulse Intro. Si omite el esquema, el navegador deduce el
protocolo del puerto indicado. Si el puerto falta o es desconocido, utiliza HTTPS. Puede recuperar las
entradas anteriores de las listas desplegables. Pulse Esc para recuperar la dirección de la página actual. Si
la lista está abierta, la primera pulsación de Esc la cierra.

example + Ctrl+Enter → www.example.com

example + Shift+Enter → www.example.net

example + Ctrl+Shift+Enter → www.example.org

Elija un buscador en Opciones → Elegir buscador. La elección se guarda. Escriba la consulta a la derecha y
pulse Intro para abrir los resultados en otra pestaña.

Si la pestaña activa está vacía, WebScape la usa para los resultados de búsqueda y los marcadores.

Cuando la página se carga correctamente, el historial guarda la dirección final tras las posibles
redirecciones.

## PESTAÑAS
Ctrl+T abre una pestaña, Ctrl+W la cierra y Ctrl+Shift+T reabre la última pestaña cerrada. También puede abrir
una pestaña haciendo doble clic en un espacio libre de la barra. Ctrl+Tab / Ctrl+Shift+Tab cambia de pestaña.
Mantenga Ctrl al pulsar un enlace para abrirlo en otra pestaña. En Preferencias puede restaurar las pestañas
al iniciar.

Arrastre una pestaña a la izquierda o a la derecha para moverla. El botón central la cierra. En Preferencias
puede activar el cierre con doble clic.

Haga clic con el botón derecho en una pestaña para copiar el título o la dirección de la página.

## CONTENEDOR
**Archivo → Nuevo contenedor → Añadir nuevo contenedor…**

Ctrl+T abre una pestaña en Default. Los enlaces permanecen en el contenedor actual. Haga clic con el botón
derecho en un enlace para elegir otro. Cada contenedor tiene sus propias sesiones, datos de sitios,
historial y proxy. Los marcadores y las reglas de protección de red son comunes. Haga doble clic en el
nombre de la barra de estado para configurar el proxy. Default no aparece en ella.

Ctrl+Shift+T vuelve a abrir la última pestaña cerrada en el contenedor actual.

**Abrir enlace en nueva pestaña de contenedor** → [Contenedor]

## VER
**Ver → Mostrar solo como texto**

Esta opción se aplica al dominio actual. El modo predeterminado se elige en las preferencias. Puede rellenar y
enviar formularios que no requieran JavaScript. El sonido está desactivado. En el modo de texto, las imágenes
aparecen como enlaces.

Ctrl+M silencia la pestaña activa o vuelve a activar el sonido. MUT indica que está silenciada.

El nivel de zoom se guarda para el dominio actual. Los subdominios lo heredan a menos que les asigne otro
nivel.

Ver → Estilo de página
El navegador recuerda el estilo elegido para las páginas del mismo dominio que ofrecen los mismos estilos. La
desactivación de estilos es temporal.

**CAPTURAS DE PANTALLA**

En el menú Herramientas puede capturar la zona visible (Ctrl+Shift+S), la página completa o toda la ventana
del navegador. Elija el formato y la ubicación en el cuadro de diálogo de Windows.

## EDICIÓN
Los comandos de edición actúan sobre el campo activo o la página. Ctrl+F busca en la página y F3 pasa a la
coincidencia siguiente.
Distinguir mayúsculas · Palabras completas · Expresión regular

## PROTECCIÓN DE RED Y PREFERENCIAS
La barra de estado muestra el progreso, la IP del servidor cuando está disponible y el destino del enlace
señalado. Consulte las solicitudes bloqueadas en el registro de red. En las excepciones de red puede permitir
dominios para el sitio actual o retirar permisos.

Puede abrir enlaces y resultados de búsqueda de otros sitios sin añadir excepciones. Las solicitudes de la
página a otros dominios siguen bloqueadas. Para bloquear también los enlaces que abra, marque esta opción.

**Ctrl+G → General → Bloquear también la navegación a otros dominios iniciada por el usuario**

**Herramientas → Excepciones de red**

- Solicitudes bloqueadas → Permitir los dominios seleccionados
- Dominio permitido → Añadir `*` · Edición (F2) · Eliminar la excepción

El asterisco (`*`) permite al sitio actual acceder a cualquier dominio, incluso en segundo plano. Para limitar
el acceso, permita solo los dominios necesarios. Pulse F2 para editar la excepción seleccionada.

- `example.org` → `example.org`
- `*.example.org` → `example.org`, `img.example.org`, …

**Ctrl+G → Grupos de dominio**

Añadir → example.org, example.net

Los dominios de un grupo pueden cargar contenido entre sí. Con `*`, cada sitio de la lista puede cargar
contenido de cualquier dominio. Indique al menos un nombre de dominio.

Opciones → Habilitar JavaScript · Permitir cookies

- Archivo → Trabajar sin conexión
- Herramientas → Actualizar las listas de filtros ahora

**Herramientas → Registro de red**

- F9 — Pausar · Alt+F7 — Recargar desde el inicio · F7 — Recargar el final del registro
- Ctrl+Shift+L — Ajuste de línea · Ctrl+M — Copiar ruta del archivo
- Ctrl+Shift+T — Siempre visible · Ctrl+U — Abrir con
- Ctrl+J — Copiar nombre de archivo · Ctrl+K — Copiar ruta de la carpeta

## PREFERENCIAS
Ctrl+G abre las preferencias. En General puede mostrar el título de la pestaña activa en negrita y usar el
cuadro de impresión de Windows en lugar de la vista previa.

**Extensiones y excepciones de dominio**

Una casilla llena hereda la configuración del dominio principal o el predeterminado.

Reinicie WebScape después de cambiar la configuración del proxy.

## HISTORIAL
- Ctrl+Shift+H — Mostrar todo el historial
- Ctrl+Shift+Del — Borrar datos
- Ctrl+Shift+T — Reabrir pestaña cerrada
- Historial → Pestañas cerradas recientemente → Restaurar todas las pestañas

Ctrl+Shift+Del permite borrar los datos seleccionados en todos los contenedores. Para borrar los de uno solo,
selecciónelo en Ctrl+G → Historial.

La barra de estado muestra el tamaño total de la caché de todos los contenedores. Haga doble clic en el tamaño
para vaciar solo la caché del contenedor activo.

En las preferencias del historial, elija cuántas páginas visitadas y pestañas cerradas aparecen en el menú.

En Historial puede borrar por separado el historial, las cookies y los datos de formularios. También puede
desactivar por separado las sugerencias de formularios y el autocompletado de direcciones y búsquedas. No se
sugieren contraseñas. Si borra las cookies, es posible que tenga que volver a iniciar sesión en algunos
sitios.

## PROTOCOLOS COMPATIBLES
HTTP, HTTPS, Gopher, Gopher sobre TLS (`gophers://`), Gemini, Nex, Spartan, Finger, FTP, FTPS, SFTP, SCP,
TFTP, FSP, WebDAV, WebDAV (TLS), NNTP, POP3, POP3S, IMAP, IMAPS.

Con FTP, FTPS, SFTP, FSP y WebDAV puede explorar carpetas y descargar archivos. El acceso es de solo lectura.
Para TFTP, escriba la ruta completa del archivo. Para descargar una carpeta entera por SCP, termine su
dirección con una barra diagonal.

**Ejemplos de direcciones**

- `gemini://example.org/` · `nex://example.org/` · `spartan://example.org/` · `finger://example.org/alex`
- `ftp://example.org/` · `ftps://example.org/` · `sftp://example.org/` · `fsp://example.org/`
- `webdav://example.org/docs/` · `dav://example.org/docs/`
- `webdavs://example.org/docs/` · `davs://example.org/docs/`
- `scp://example.org/docs/file.txt` · `scp://example.org/docs/` · `tftp://example.org/file.bin`
- `imaps://example.org/` · `pop3s://example.org/` · `nntp://example.org/`

**CORREO · NNTP**

Con IMAP o IMAPS, elija primero una carpeta. Los mensajes sin leer conservan ese estado en el servidor. Haga
clic en el mensaje para leerlo, igual que con POP3 o POP3S. Abra un artículo NNTP desde la lista. Haga clic en
el enlace de un adjunto para descargarlo.

## DESCARGAS
Si escribe la dirección de un archivo, esta permanece en la barra de direcciones durante la descarga. Si
descarga el archivo desde un enlace, se mantiene la dirección de la página.

Si la descarga se inicia en segundo plano, el diálogo para guardar el archivo aparece al seleccionar la
pestaña correspondiente. Al restaurar una pestaña, WebScape no vuelve a pedir que guarde el archivo si el
historial indica que la descarga se completó. Para descargarlo de nuevo, pulse F5 en la pestaña que muestra su
dirección.

Elija dónde guardar cada descarga. Ctrl+J abre el gestor de descargas. Al quitar una entrada, el archivo
permanece en el disco.

También puede arrastrar una imagen de la página a una carpeta del Explorador de archivos.

## MARCADORES
Ctrl+D añade un marcador. El administrador permite organizarlos en carpetas e importar una copia de Firefox.

La barra de estado muestra FAV si la dirección completa de la página, incluidos el esquema y los parámetros de
consulta, coincide con un marcador.

**Marcadores → Añadir un canal a marcadores**

Elija uno de los canales RSS o Atom de la página. Cambiar el modo de texto no recarga el canal abierto.

**Marcadores → Administrar marcadores** (Ctrl+Shift+B)

- Archivo → Abrir (Enter) · Nuevo marcador (Ctrl+N) · Nueva carpeta (Ctrl+Shift+N)
- Archivo → Importar (Ctrl+I) — XML · ZIP · JSON (Firefox) · Accesos directos
- Archivo → Exportar (Ctrl+E) — XML · ZIP · Accesos directos
- Archivo → Importar carpeta (Ctrl+Shift+I) · Exportar a una carpeta (Ctrl+Shift+E)
- Editar → Cambiar nombre (F2) · Mover · Eliminar (Del) · Eliminar duplicados
- Ver → Recargar (F5) · Actualizar (Ctrl+F5) · Detener actualización (Esc)

Accesos directos — .url, .website, .lnk, .webloc, .inetloc, .desktop

F5 vuelve a cargar la lista de marcadores. Ctrl+F5 actualiza los títulos de los marcadores seleccionados y
guarda las direcciones finales tras las redirecciones. Visitar una página no cambia la dirección guardada. Esc
cancela la edición o el arrastre en curso. En otro caso, detiene la actualización.

Haga doble clic en cualquier punto de la fila de un marcador para abrirlo. Al borrar el historial se conservan
el número de visitas y la fecha de la última visita de cada marcador. Si se desconoce cuándo se visitó la
página por última vez, el campo «Última visita» queda en blanco. En las carpetas, ambos campos quedan en
blanco.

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
- Visual Studio 2026 · C++20 · MSVC v145 · Windows SDK · x86 (Win32) · Node.js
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
  - Contenedor · Configuración del proxy
  - Historial de la barra de direcciones · Historial de búsquedas
- `%APPDATA%\FortSoft\WebScape\bookmarks.xml` — Marcadores
- `%APPDATA%\FortSoft\WebScape\C\<id>\History.sqlite` — Historial de navegación
- `%APPDATA%\FortSoft\WebScape\downloads.xml` — Historial de descargas
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\EBWebView` — Datos de sitios web
  - `FormHistory.dat` — Datos de formularios guardados
- `%LOCALAPPDATA%\FortSoft\WebScape\C\<id>\Cookies.xml` — Copia cifrada de las cookies de sesión
- `%LOCALAPPDATA%\FortSoft\WebScape\Network.log` — Registro de red

Default → `<id> = 0`

## LICENCIA
WebScape está disponible bajo la [licencia MIT](../license.txt).

- [uBlock Origin](../WebScape/Blocker/source.txt) · [GPL-3.0-or-later](../WebScape/Blocker/ubo/LICENSE.txt)
- [Public Suffix List](../WebScape/Resources/PublicSuffixList.txt) · [MPL 2.0](https://mozilla.org/MPL/2.0/)
- [miniz](https://github.com/richgel999/miniz) · [MIT](../license.txt)
- [libssh2](https://libssh2.org/) · [BSD 3-Clause](../license.txt)
- [libwebp](https://github.com/webmproject/libwebp) · [BSD 3-Clause](../license.txt)
- [Microsoft WebView2 Loader](../WebScape/packages.config) · [BSD 3-Clause](../license.txt)
- [PS-SFTA](https://github.com/DanysysTeam/PS-SFTA) · [MIT](../license.txt)
- [UserChoiceLatestHash](https://github.com/cssxn/UserChoiceLatestHash) · [MIT](../license.txt)

Copyright © Petr Červinka — FortSoft 2026
