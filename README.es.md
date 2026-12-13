<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Limpia tu PS5 sin reinstalar ni restablecer">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 **Español** · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md)

**Limpia tu PS5 como recién configurada, sin reinstalar y sin restablecer.**

[![Versión](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Versi%C3%B3n&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Descargas](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Descargas&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![Licencia](https://img.shields.io/badge/Licencia-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Descargar PS5 Cleanup 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Basta con un archivo: <code>ps5cleanup_v1.8.elf</code>. Opcional: la app con su propio icono, <code>PS5Cleanup_App_1.8.zip</code>.</sub>

<sub>Funciona en PS5, PS5 Slim y PS5 Pro con firmware 4.03 a 13.60; detalles en <a href="#compatibilidad">Compatibilidad</a>.</sub>

</div>

<div align="center">

[Resumen](#resumen) · [Cómo se usa](#uso) · [Comentarios](#comentarios) · [Comunidad](#comunidad)

<img src="bilder/1.8/ergebnis-es.jpg" width="100%" alt="PS5 Cleanup después de analizar: lo que hay en la PS5">

<sub><b>Después de analizar:</b> lo que hay en tu PS5, por áreas: juegos, apps, datos guardados, trofeos, fotos y videos. No se ha cambiado nada.</sub>

</div>

<details>
<summary><b>📸 Más capturas</b> (seleccionar, limpiar todo, listo; haz clic para desplegar)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/1.1/auswahl-en.jpg" alt="Seleccionar entradas en PS5 Cleanup"></td>
<td width="33%"><img src="bilder/1.1/alles-bereinigen-en.jpg" alt="Limpiar todo: lo que se libera en cada unidad"></td>
<td width="33%"><img src="bilder/1.1/fertig-en.jpg" alt="Pantalla final con comentarios"></td>
</tr>
<tr>
<td><b>Seleccionar:</b> cada entrada con su icono, unidad y tamaño. A la derecha: lo que se eliminará y lo que pasa después. No hay nada marcado de antemano.</td>
<td><b>Limpiar todo:</b> lo que se libera en cada unidad, con un aviso claro cuando también se eliminan los juegos del M.2. No se elimina nada hasta que escribes ELIMINAR.</td>
<td><b>Listo:</b> lo que se eliminó, el registro en la unidad USB y los comentarios por código QR.</td>
</tr>
</table>

<sub>Las capturas muestran la app en inglés. La app funciona en inglés, alemán, español, portugués, francés e italiano; el idioma se cambia en la pantalla de inicio.</sub>

</details>

## ¿Qué es?

**PS5 Cleanup** deja una PS5 con jailbreak como recién configurada, sin reinstalar ni restablecer el software del sistema. Funciona **directamente en la PS5** (`ps5cleanup_v1.8.elf`, con su propio icono en la pantalla de inicio; opcionalmente como app, sin PC y sin Homebrew Launcher, con el DualSense en tu TV, o en un navegador en tu teléfono o PC), lo muestra todo con nombres legibles y elimina solo lo que seleccionas: juegos sueltos, datos guardados y trofeos, o todo de una vez. Disponible en **inglés, alemán, español, portugués, francés e italiano** (arranca en el idioma del sistema de tu PS5 si es uno de ellos y si no en inglés; Cuadrado en la pantalla de inicio cambia el idioma).

<a name="resumen"></a>
## Resumen

| 🧹 Limpio | 🛡️ Seguro | 🎮 En tu TV o en un navegador |
|---|---|---|
| Los iconos, las apps y los juegos los quita la propia Sony: sin iconos vacíos, sin reconstruir la base de datos | Los puntos de entrada del jailbreak y los juegos de PS4 están protegidos. No se elimina nada hasta que confirmas | Icono propio en la pantalla de inicio, se maneja con el mando o en un navegador en tu teléfono o PC. El ELF no necesita FTP ni unidad USB |
| **📦 Un bloque por app** | **🧪 Modo de prueba** | **📱 Comentarios desde la app** |
| El icono arriba y debajo todo lo que le pertenece; solo se asigna con pruebas, nunca se adivina nada | La app arranca en modo de prueba: lo muestra todo como una eliminación real y no elimina nada hasta que lo desactivas | Los envía la PS5 directamente si tiene internet; si no, por código QR en tu teléfono. Sin cuenta, sin contraseñas |

<details>
<summary><b>📋 Todas las funciones en detalle</b> (haz clic para desplegar)</summary>

<br>

**🎮 Manejo**

- Con el DualSense en tu TV o en un navegador en tu teléfono o PC (red doméstica, sin inicio de sesión)
- Panel con modelo, firmware, puntos de entrada del jailbreak, emparejamiento de la unidad de disco y espacio libre
- Tamaño de cada entrada en la lista
- Opcionalmente como app con su propio icono en Multimedia (con ShadowMount+): basta con tocar el icono; la app lleva el ELF dentro y lo arranca sola, y siempre hay un solo icono
- Desinstalar en la app (Opciones) quita PS5 Cleanup con su icono, la app y los registros de la consola; los registros de la unidad USB se quedan
- Inglés, alemán, español, portugués, francés e italiano: Cuadrado en la pantalla de inicio cambia el idioma
- Registro en cualquier momento en Opciones ("Guardar registro"); al eliminar también se guarda solo como archivo. El registro está en inglés
- Como fuente propia en el Payload Manager: Settings → Manage Sources → Add Source y luego `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`; las versiones nuevas llegan solas (idea y plantilla: Strongt1me)

**🧹 Eliminación limpia**

- Basta con una pasada: antes de eliminar se cierran los programas cargados en segundo plano; el jailbreak, nanoDNS, el Payload Manager y los servidores FTP siguen en marcha salvo que estén seleccionados precisamente ellos
- Los iconos se quitan con el servicio de desinstalación de Sony, las fotos y los videos con el servicio de eliminación de Sony, los datos guardados junto con su entrada en la lista de datos guardados
- Cada juego y archivo del M.2 aparece por separado (las carpetas se quedan)
- Juegos de ShadowMount: solo el icono o el juego con el icono; antes se detiene ShadowMount+ de forma limpia
- Playden: los juegos de Steam se pueden quitar uno a uno: archivos del juego, icono y entrada en la lista de juegos de Playden de una pasada, y Playden sigue instalado. Los juegos que solo quedan en la lista de Playden se quitan de ella. Sus datos guardados aparecen con imagen y nombre en Datos guardados, también los de juegos que ya no están. Los datos propios de Playden están marcados en rojo. Para esto Playden tiene que estar cerrado
- Al final: pantalla de resultado con cada entrada; si queda algo, el motivo aparece justo debajo. Luego reiniciar (recomendado) o salir

**🔎 Reconocer y asignar**

- Un bloque por app y por juego (el icono arriba, debajo todo lo que le pertenece; solo se asigna con pruebas: ID, nombre o el propio programa de la app)
- Nombres legibles e imágenes de los iconos en 7 áreas; juegos (PS5, PS4 e ISO de PS3) con la actualización y cada DLC por separado
- Apps homebrew desconocidas: sus carpetas se encuentran a partir de sus archivos de programa; lo que solo se supone nunca se marca automáticamente

**🛡️ Seguridad**

- Detección y protección del jailbreak (YouTube/Y2JB, Netflix 'N Hack, juegos Lua, jailbreak de partida de PS2, PS5 LiteJB, jailbreak WebKit sin conexión)
- Analizar y marcar no elimina nada; no se elimina nada hasta que confirmas (Elegir yo mismo: mantener ✕ 2 segundos; Limpiar todo: escribir `ELIMINAR`)
- Modo de prueba al arrancar: verlo todo, no eliminar nada; se desactiva en Opciones

</details>

## Requisitos

- PS5 con jailbreak y un cargador de payloads o el Payload Manager
- Para el ELF: no hace falta PC, FTP ni unidad USB
- Para el control desde el navegador: un teléfono o PC en la misma red doméstica que la PS5
- Solo para la app (opcional): ShadowMount+ y copiar una vez la carpeta de la app a la PS5 por FTP o con un gestor de archivos

<a name="uso"></a>
## Cómo se usa

1. **Arrancar, de dos formas:**
   - **ELF:** carga tu jailbreak y arranca `ps5cleanup_v1.8.elf` de las [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) con tu cargador de payloads o con el Payload Manager.
   - **App (opcional):** copia la carpeta `PSCL00001` de `PS5Cleanup_App_1.8.zip` a `/data/homebrew/` en tu PS5. ShadowMount+ añade el icono en Multimedia; después basta con tocar el icono. Para actualizar, carga una vez el ELF más nuevo desde la carpeta principal de una memoria USB o con el Payload Manager y la app se actualiza sola.

   El registro va a una unidad USB conectada y si no a la PS5 (carpeta `/data/PS5-Cleanup-Logs`). Para usar tu teléfono o PC, abre en un navegador la dirección que aparece abajo en la pantalla de inicio.
2. *Analizar* y revisar lo que se encontró. La app está en **modo de prueba** y no elimina nada. Si la lista es correcta, desactiva el modo de prueba en Opciones.
3. ✕ = *Elegir yo mismo*: marca entradas, □ = Continuar a eliminar, mantén ✕ 2 segundos para confirmar; o △ = *Limpiar todo*: elige las unidades y escribe `ELIMINAR`.
4. Al final la pantalla de resultado muestra cada entrada y, si queda algo, el motivo. Luego ✕ *Reiniciar* (recomendado) o ○ *Salir*; antes viene el comentario opcional. Después arranca tu jailbreak como siempre.

**Más fácil con el Payload Manager:** PS5 Cleanup está disponible allí como fuente propia, sin tener que descargar el ELF y copiarlo tú. En el Payload Manager ve a Settings → Manage Sources → Add Source y escribe esta dirección:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup aparece entonces en la lista con su icono y se puede arrancar enseguida. Las versiones nuevas se ofrecen solas la próxima vez que se actualizan las fuentes. Si aparece "URL unreachable", a la PS5 le falta la resolución de nombres, normalmente porque nanoDNS no está en marcha.

**Sobre la app:** cópiala por FTP o con un gestor de archivos. La app lleva el ELF dentro y lo arranca sola a través del cargador de ELF del jailbreak (puerto 9021). Si el cargador no responde, el icono muestra "PS5 Cleanup no iniciado"; entonces carga tú el ELF como siempre y la app sigue sola.

> [!WARNING]
> **Nada de "Reconstruir base de datos":** "Reconstruir base de datos" de Sony (modo seguro) elimina los **juegos que instalaste tú mismo desde archivos PKG (PS4 y PS5)**; después hay que volver a instalarlos. Con PS5 Cleanup la reconstrucción no hace falta. **Nunca** elijas "Restablecer PS5" ni "Restablecer PS5 (reinstalar el software del sistema)" (en España: "Restaurar PS5").
>
> **Mejor resultado:** reinicia la PS5, carga solo tu jailbreak e inicia PS5 Cleanup – sin ShadowMount, Kraken Mount ni otros payloads de tu autoloader. Si ShadowMount no se detiene a tiempo, todo lo que afecta a ShadowMount se queda intacto por seguridad: no es un error, reinicia y vuelve a eliminar.

Guía completa: [LEEME.txt](docs/LEEME.txt)

<details>
<summary><b>✨ Novedades en 1.8: juegos antiguos atascados limpiados, juegos abiertos cerrados antes, los backports se van con su juego</b> (haz clic para desplegar)</summary>

<br>

- **Nuevo:** un juego o una app que sigue abierto se cierra antes de eliminarlo; se detecta una actualización del sistema descargada (PS5 Cleanup avisa e indica la forma propia de Sony para eliminarla); los restos sin nombre reciben su nombre de la lista oficial de juegos o de los catálogos de ProsperoStore y JobeesLair; el recuadro «Novedades en …» llega actualizado desde el servidor; los archivos de programa que una app deja en otro sitio aparecen con esa app.
- **Mejorado:** el navegador se ve igual que el televisor; los restos antiguos dicen desde cuándo están ahí; nexHEN y HyperHEN siguen funcionando al eliminar; la lista de inicio del autoloader aparece en Otros; si ShadowMount no se detiene a tiempo, el final dice claramente que no es un error y qué hacer (#1468); con ps4mount, el registro dice paso a paso qué hacer cuando PS5 Cleanup funciona como app (#1637); la lectura de los programas se detiene tras 60 segundos en un almacenamiento lento (#1391); el motivo de lo que se queda aparece completo en la entrada; klogsrv sigue funcionando al eliminar.
- **Corregido:** apagado brusco de la PS5 al salir de la ELF, volver a ella y salir otra vez (desde la 1.1); los juegos antiguos que figuraban como compra en otro juego se quedaban atascados (#1443); un backport se quedaba tras eliminar su juego; ahora se va con su juego; las carpetas con archivos de actualización sobrantes contaban como juego; las carpetas de herramientas y colecciones a veces se asignaban a un juego (#1363, #1372); con una carpeta de juego vacía que deja Sony, PS5 Cleanup ya no espera 5 minutos por juego (#1498, #1277); se quedaban juegos de PS4 y PS5 cuyo número también figuraba en la tabla de contenido adicional de Sony – ahora se quita el icono (#1585, #1670); un icono se quedaba con «el juego se está ejecutando» aunque el juego estaba cerrado (#1736); una tienda se quedaba con «Device busy» si PS5 Cleanup funcionaba como app (#1630, #1647, #1368).

[Todos los cambios de la 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.8)

</details>

Versiones anteriores: [todas las releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

<a name="compatibilidad"></a>
## Compatibilidad

Según los comentarios de los usuarios, PS5 Cleanup funciona en PS5, PS5 Slim y PS5 Pro con firmware 4.03 a 13.60. Se desarrolla y se prueba en una PS5 Pro (CFI-7021) con firmware 12.00 y en una segunda PS5 Pro (CFI-7121) con firmware 13.60. Puedes indicar tu consola y tu firmware en [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Solución de problemas

| Qué pasa | Qué ayuda |
|---|---|
| El icono muestra "PS5 Cleanup no iniciado" | El cargador de ELF del jailbreak (puerto 9021) no responde. Vuelve a cargar el jailbreak o carga tú `ps5cleanup_v1.8.elf`; la app se conecta sola. |
| El Payload Manager dice "URL unreachable" | A la PS5 le falta la resolución de nombres, normalmente porque nanoDNS no está en marcha. |
| Una entrada se queda porque está "en uso" | Un juego o programa todavía tiene los datos abiertos, a menudo un juego en suspensión. Reinicia la PS5 y vuelve a eliminar la entrada. |
| Los juegos de Playden no se pueden eliminar | Para esto Playden tiene que estar cerrado. |
| La página del navegador no se abre | La dirección aparece abajo en la pantalla de inicio de PS5 Cleanup (normalmente puerto 9100, si no el siguiente libre hasta 9109). Tu teléfono o PC tiene que estar en la misma red doméstica. |
| Algunas entradas se quedan «por seguridad porque ShadowMount seguía activo» | ShadowMount no se detuvo a tiempo: no es un error. Reinicia la PS5, no cargues ShadowMount (ni Kraken Mount) y vuelve a eliminar. |
| Otra cosa no funcionó | Envía un comentario con 👎 al final; el registro me muestra lo que pasó. O abre un [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Lo que el programa no toca

El software del sistema, el emparejamiento de la unidad de disco, la cuenta de usuario, la activación y las licencias reales, las apps del sistema de Sony. No se instala ni se restablece nada. La app para la PS5 solo cambia las bases de datos de Sony de forma puntual: las entradas de los datos guardados eliminados, la información de complementos dañada de un juego que eliminas y los iconos que una herramienta metió directamente en la lista de apps de Sony y que eliges eliminar. Cada uno de estos cambios se comprueba antes y se hace por completo o no se hace.

## Privacidad

PS5 Cleanup no guarda nada en la PS5 salvo su propio icono (y la app, si la copias) y sus **registros** (unidad USB, si no en la PS5): ni ajustes, ni listas, ningún dato se conserva entre dos arranques. "Desinstalar" en la app (con el ELF solo, "Quitar" al final de la eliminación) lo quita todo de nuevo; los registros de la unidad USB se quedan.

<details>
<summary><b>Lo que pasa por la red</b> (haz clic para desplegar)</summary>

<br>

- **Aviso de actualización:** al arrancar, PS5 Cleanup pregunta una vez a GitHub (`api.github.com`) por la última versión. Solo se envía esa petición; como al abrir cualquier sitio web, GitHub ve la dirección de internet. Sin internet no pasa nada.
- **Obtener actualización:** solo si lo eliges en Opciones. Entonces PS5 Cleanup descarga la versión nueva de GitHub y comprueba el tamaño, la suma de comprobación y que de verdad sea PS5 Cleanup antes de guardarla. No se ejecuta automáticamente; si algo sale mal, la versión antigua se mantiene sin cambios.
- **Control desde el navegador:** la página viene de la propia PS5 y solo responde a dispositivos de la red doméstica. No va nada a internet; en el navegador no se queda nada salvo las imágenes de los iconos en su caché (10 minutos como máximo). Cuando PS5 Cleanup se cierra, la página también desaparece.
- **Comentarios:** ver [Comentarios](#comentarios); no sale nada sin tu "Enviar".

</details>

<a name="comentarios"></a>
## Comentarios

**Directamente desde la app:** al final (antes de "Reiniciar" o "Salir") y en Opciones, en "Dar mi opinión", PS5 Cleanup pregunta brevemente si todo funcionó. Es opcional, "Sin comentarios" siempre funciona. Con internet la PS5 lo envía directamente; sin internet muestra un código QR para tu teléfono. Sin cuenta, sin PC.

<details>
<summary><b>Qué contiene el comentario</b> (haz clic para desplegar)</summary>

<br>

Contiene versión, edición (app, ELF o navegador), idioma del sistema (solo el código), sello de compilación, número de modelo, firmware, emparejamiento de la unidad, puntos de entrada del jailbreak, almacenamiento conectado, ShadowMount, cifras por área, en los errores códigos de error cortos (paso, tipo de entrada, ubicación, código), tu respuesta y, si quieres, una nota corta. **Nunca se incluye: cuentas, contraseñas, direcciones IP y MAC, número de serie.** Lo principal aparece a la derecha de la pantalla en "ESTO SE ENVIARÁ"; no sale nada hasta que eliges "Enviar".

**Con internet** la PS5 envía también el **registro limpio** (sin direcciones IP, de correo y MAC, números de serie ni ID de usuario). Contiene nombres de juegos y apps y rutas de carpetas de tu consola, para poder seguir el rastro de un error. **Sin internet** el código QR solo lleva los datos y las cifras, sin registro; no se guarda nada hasta que tocas "Enviar" en tu teléfono. Como en cualquier visita a un sitio web, el servidor ve brevemente la dirección de internet; no se guarda. La página funciona en Cloudflare en `feedback.ps5cleanup.workers.dev` ([aviso de privacidad](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en), en inglés). Si lo pides, tu comentario se borra: abre un issue en [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) e indica su número, que aparece tras enviarlo (o, aproximadamente, la hora y el modelo).

</details>

Más detalle: en [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues), en [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modelo, firmware y resultado en [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) o en psxtools.de, mejor con el **registro**. También funciona sin eliminar nada: en Opciones, "Guardar registro" lo guarda en la unidad USB, también en modo de prueba.

<a name="comunidad"></a>
### 🗳️ Comunidad de PS5 Cleanup: ¡tu opinión cuenta!

**¿Qué PS5 tienes?** ¡Ayúdame a mejorar PS5 Cleanup para los distintos modelos de consola y versiones de firmware!

[**🗳️ Vota en la encuesta**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Participa en las discusiones**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Informa de la compatibilidad**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licencia y agradecimientos

La app para la PS5 (`1.8/`, `ps5cleanup_v1.8.elf`, `PS5Cleanup_App_1.8.zip`) está bajo GPL-3.0-or-later (c) 2026 da_Chris86; el código de la antigua versión para Windows está bajo MIT. Texto de la licencia: [LICENSE](LICENSE); componentes de terceros: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt) (en alemán e inglés).

Gracias a [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), a los autores de ShadowMountPlus y PS5Upload y a [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (biblioteca de códigos QR).

Gracias a todos los que ayudan con registros y comentarios, y a todos los que confían en PS5 Cleanup.

Desarrollado por da_Chris86 con Claude (Anthropic). Revisión de código independiente: Claude Code. Idea, requisitos y pruebas en la consola real: da_Chris86.

**Uso bajo tu propia responsabilidad: lo eliminado desaparece para siempre.** Haz antes una copia de las partidas guardadas, fotos, videos y todo lo que sea importante para ti. Proyecto comunitario no oficial, sin relación con Sony. PlayStation y PS5 son marcas comerciales de Sony Interactive Entertainment Inc.
