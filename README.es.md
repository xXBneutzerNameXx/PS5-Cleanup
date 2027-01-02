<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Limpia tu PS5 sin reinstalar ni restablecer">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 **Español** · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 [Türkçe](README.tr.md)

**Limpia tu PS5 y déjala como recién configurada, sin reinstalar ni restablecer.**

[![Versión](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Versi%C3%B3n&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Descargas](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Descargas&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![Licencia](https://img.shields.io/badge/Licencia-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Descargar PS5 Cleanup 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Basta con un archivo: <code>ps5cleanup_v2.1.elf</code>. Opcional: la app con su propio icono, <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>Funciona en PS5, PS5 Slim y PS5 Pro con firmware 4.03 a 14.42; detalles en <a href="#compatibilidad">Compatibilidad</a>.</sub>

</div>

> [!IMPORTANT]
> **La 2.1 se mejoró el 2 de enero de 2027.** Si descargaste la 2.1 antes de las 22:00 (hora de Alemania), descárgala otra vez, por favor. PS5 Cleanup no puede ofrecerte el archivo nuevo por sí mismo, porque el número de versión no cambia.
> - Borrar muchas imágenes y vídeos a la vez es mucho más rápido y necesita mucha menos memoria.
> - Una carpeta vacía que la PS5 solo libera después de reiniciar ya no se muestra como error (#4365).
> - Se reconocen apps nuevas. Si dos apps comparten una carpeta y borras solo una de ellas, la carpeta se queda.

<div align="center">

[Resumen](#resumen) · [Cómo se usa](#uso) · [Comentarios](#comentarios) · [Comunidad](#comunidad)

<img src="bilder/2.0/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup después de analizar: lo que hay en la PS5">

<sub><b>Después de analizar:</b> lo que hay en tu PS5: Juegos, Multimedia y Más. No se ha cambiado nada.</sub>

</div>

<details>
<summary><b>📸 Más capturas</b> (seleccionar, icono abierto, copia y restauración; haz clic para desplegar)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln-en.jpg" alt="PS5 Cleanup 2.0 – Seleccionar"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet-en.jpg" alt="PS5 Cleanup 2.0 – Icono abierto"></td>
<td width="33%"><img src="bilder/2.0/backup-en.jpg" alt="PS5 Cleanup 2.0 – Copia y restauración"></td>
</tr>
<tr>
<td><b>Seleccionar:</b> cada juego y cada app es un icono con imagen, nombre y tamaño. No hay nada marcado de antemano.</td>
<td><b>Icono abierto:</b> todo lo que le pertenece en una sola página. A la izquierda: lo que se eliminará y lo que pasa después.</td>
<td><b>Copia y restauración:</b> haz copia de partidas, trofeos, imágenes, videos y apps y restaura justo lo que quieras.</td>
</tr>
</table>

<sub>Las capturas muestran la app en inglés. La app funciona en inglés, alemán, español, portugués, francés, italiano, árabe, ruso, polaco y turco; el idioma se cambia en la pantalla de inicio.</sub>

</details>

> [!WARNING]
> **Nunca elijas «Reconstruir base de datos»:** Sony elimina con eso los juegos que instalaste tú mismo desde archivos PKG (PS4 y PS5).
>
> <details>
> <summary><b>Léelo antes de empezar</b></summary>
>
> **Mejor resultado:** reinicia la PS5, carga tu jailbreak e inicia PS5 Cleanup. PS5 Cleanup cierra él mismo los programas en ejecución antes de eliminar.
>
> **Copia y restauración:** guarda una segunda copia de tus partidas importantes (la copia de seguridad propia de Sony o la nube de PS Plus) y no te fíes solo de esta copia.
>
> **Menú de reparación de Sony:** con PS5 Cleanup no necesitas «Reconstruir base de datos». Tampoco elijas nunca «Restablecer PS5» ni «Restablecer PS5 (reinstalar el software del sistema)» (en España: «Restaurar PS5»).
>
> </details>

## ¿Qué es?

**PS5 Cleanup** deja una PS5 con jailbreak como recién configurada, sin reinstalar ni restablecer el software del sistema. Funciona **directamente en la PS5** (`ps5cleanup_v2.1.elf`, con su propio icono en la pantalla de inicio; opcionalmente como app, sin PC y sin Homebrew Launcher, con el DualSense en tu TV, o en un navegador en tu teléfono o PC), lo muestra todo con nombres legibles y elimina solo lo que seleccionas: juegos sueltos, datos guardados y trofeos, o todo de una vez. Disponible en **inglés, alemán, español, portugués, francés, italiano, árabe, ruso, polaco y turco** (arranca en el idioma del sistema de tu PS5 si es uno de ellos y, si no, en inglés; Cuadrado en la pantalla de inicio cambia el idioma). Dos formas de limpiar: **Elegir yo mismo** (marcar entradas sueltas) o **Limpiar todo** (todo lo del SSD interno de una vez; el M.2 lo añades tú, y el almacenamiento ampliado y las unidades USB siempre se quedan intactos). El software del sistema, el emparejamiento de la unidad de disco, la cuenta y las licencias reales nunca se tocan, y el área Jailbreak siempre se queda. Al arrancar, el **modo de prueba** está activado: puedes verlo todo y no se elimina nada.

<a name="resumen"></a>
## Resumen

| 🧹 Limpio | 🛡️ Seguro | 🎮 En tu TV o en un navegador |
|---|---|---|
| Los iconos, las apps y los juegos los quita la propia Sony: sin iconos vacíos, sin reconstruir la base de datos | El software del sistema, las cuentas y las licencias auténticas nunca se tocan. Los juegos solo se eliminan si los seleccionas o usas «Limpiar todo». No se elimina nada hasta que confirmes | Icono propio en la pantalla de inicio y manejo con el mando, o desde un navegador en tu teléfono o PC. El ELF no necesita FTP ni unidad USB |
| **📦 Un icono por juego y app** | **🧪 Modo de prueba** | **📱 Comentarios desde la app** |
| Al abrirlo ves todo lo que le pertenece; solo se asigna con pruebas, nunca se adivina nada | La app arranca en modo de prueba: lo muestra todo como una eliminación real y no elimina nada hasta que lo desactives | Los envía la PS5 directamente si tiene internet; si no, por código QR en tu teléfono. Sin cuenta, sin contraseñas |

<details>
<summary><b>📋 Todas las funciones en detalle</b> (haz clic para desplegar)</summary>

<br>

**🎮 Manejo**

- Icono propio en la pantalla de inicio y manejo con el DualSense en tu TV, sin PC y sin Homebrew Launcher
- Control desde el navegador en tu teléfono o PC, en tu red doméstica y sin inicio de sesión: la misma app; para eliminar, en lugar de mantener ✕ marcas "He revisado lo que se eliminará" y haces clic en "Eliminar ahora"
- Resumen de un vistazo: modelo, firmware, puntos de entrada del jailbreak configurados, emparejamiento de la unidad de disco y espacio libre
- Tamaño de cada entrada directamente en la lista (se calcula en segundo plano)
- Opcionalmente como app con su propio icono en Multimedia (con ShadowMount+): basta con tocar el icono; la app lleva el ELF dentro y lo arranca sola, y siempre hay un solo icono
- Desinstalar en la app (Opciones) quita PS5 Cleanup con su icono, la app y los registros de la consola; los registros de la unidad USB se quedan
- Inglés, alemán, español, portugués, francés, italiano, árabe, ruso, polaco y turco: PS5 Cleanup arranca en el idioma del sistema de tu PS5 si es uno de ellos y, si no, en inglés; Cuadrado en la pantalla de inicio cambia el idioma
- Registro en cualquier momento en Opciones ("Guardar registro"); además, PS5 Cleanup lo guarda solo como archivo: con una unidad USB, allí nada más arrancar; si no, como muy tarde antes de eliminar, en el almacenamiento interno o en el M.2
- Como fuente propia en el Payload Manager: Settings → Manage Sources → Add Source y luego `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`; las versiones nuevas llegan solas (idea y plantilla: Strongt1me)

**🧹 Eliminación limpia**

- Basta con una pasada: antes de eliminar se cierran los programas cargados en segundo plano; el jailbreak, nanoDNS, el Payload Manager y los servidores FTP siguen en marcha salvo que precisamente ellos estén seleccionados para eliminar
- Los iconos se quitan de forma limpia con el propio servicio de desinstalación de Sony, las fotos y los videos con el servicio de eliminación de Sony, los datos guardados junto con su entrada en la lista de datos guardados de Sony
- Cada juego y archivo del M.2 aparece por separado: las carpetas en sí se quedan, y el M.2 tiene su propia confirmación
- Juegos de ShadowMount: solo el icono o el juego con el icono; antes se detiene ShadowMount+ de forma limpia
- Playden: los juegos de Steam, GOG, Epic y EA y los importados se pueden quitar uno a uno: archivos del juego, icono y entrada en la lista de juegos de Playden de una pasada, y Playden sigue instalado. Los juegos que solo quedan en la lista de Playden se quitan de ella. Sus datos guardados aparecen con imagen y nombre en Datos guardados, también los de juegos que ya no están. Los datos propios de Playden están marcados en rojo. Si Playden está abierto, PS5 Cleanup lo cierra antes
- Al final: pantalla de resultado con cada entrada; si todo se ha eliminado: ✕ Reiniciar (recomendado) o ○ Salir; si queda algo, el motivo aparece justo debajo: ✕ Reintentar, △ Informar de un problema o ○ Salir

**🔎 Reconocer y asignar**

- Un bloque por app y por juego (el icono arriba, debajo todo lo que le pertenece; solo se asigna con pruebas: ID, nombre o el propio programa de la app)
- Nombres legibles e imágenes en tres pestañas: Juegos (PS5, PS4 e ISO de PS3) con las actualizaciones y cada DLC seleccionables por separado, Multimedia (apps y programas) y Más (partidas guardadas, trofeos, otros, jailbreak)
- Apps homebrew desconocidas: sus carpetas se encuentran a partir de sus archivos de programa; lo que solo se supone nunca se marca automáticamente
- Las carpetas de colección como games, saves, roms o backups dentro de la carpeta de datos de un programa se dividen siempre que esté claro qué pertenece a qué: cada juego, partida o copia de seguridad pasa a ser una entrada propia

**🛡️ Seguridad**

- Protección del jailbreak: YouTube (Y2JB), Netflix ('N Hack), juegos Lua, jailbreak de partida de PS2, jailbreak de Ren'Py (yarpe), PS5 LiteJB y un jailbreak WebKit guardado sin conexión se detectan y nunca se marcan automáticamente; al marcarlos o al eliminarlos aparece un aviso claro
- Analizar y marcar no elimina nada; no se elimina nada hasta que confirmes (Elegir yo mismo: mantener ✕ 2 segundos; Limpiar todo: escribir `ELIMINAR`)
- Modo de prueba al arrancar: verlo todo, no eliminar nada; se desactiva en Opciones. La copia de seguridad funciona también en modo de prueba, restaurar solo cuando está desactivado

</details>

## Requisitos

- PS5 con jailbreak y un cargador de payloads o el Payload Manager
- Para el ELF: no hace falta PC, FTP ni unidad USB
- Para el control desde el navegador: un teléfono o PC en la misma red doméstica que la PS5
- Solo para la app (opcional): ShadowMount+ y copiar una vez la carpeta de la app a la PS5 por FTP o con un gestor de archivos

<a name="uso"></a>
## Cómo se usa

1. **Arrancar, de dos formas:**
   - **ELF:** carga tu jailbreak y arranca `ps5cleanup_v2.1.elf` de las [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) con tu cargador de payloads o con el Payload Manager.
   - **App (opcional):** copia la carpeta `PSCL00001` de `PS5Cleanup_App_2.1.zip` a `/data/homebrew/` en tu PS5. ShadowMount+ añade el icono en Multimedia; después basta con tocar el icono. Para actualizar, carga una vez el ELF más nuevo desde la carpeta principal de una memoria USB o con el Payload Manager y la app se actualiza sola.

   El registro va a una unidad USB conectada y, si no, a la PS5 (carpeta `/data/PS5-Cleanup-Logs`). Para usar tu teléfono o PC, abre en un navegador la dirección que aparece abajo en la pantalla de inicio.
2. ✕ = *Analizar*; luego revisa con calma lo que se encontró. La app está en **modo de prueba** y no elimina nada. Si la lista es correcta, desactiva el modo de prueba en Opciones.
3. ✕ = *Elegir yo mismo*: abre un icono con ✕ y marca lo que quieras quitar, □ = Continuar para eliminar, en la pantalla de confirmación mantén ✕ 2 segundos; o △ = *Limpiar todo*: si quieres, añade el M.2 con ✕, escribe `ELIMINAR` y △ = Limpiar.
4. Al final la pantalla de resultado muestra cada entrada. Si todo se ha eliminado: ✕ *Reiniciar* (recomendado) o ○ *Salir*. Si queda algo, el motivo aparece debajo: ✕ *Reintentar* (vuelve a analizar y marca lo que queda), △ *Informar de un problema* o ○ *Salir*. Antes de salir o reiniciar viene el comentario opcional. Después arranca tu jailbreak como siempre.

**Más fácil con el Payload Manager:** PS5 Cleanup está disponible allí como fuente propia, sin tener que descargar el ELF y copiarlo tú. En el Payload Manager ve a Settings → Manage Sources → Add Source y escribe esta dirección:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup aparece entonces en la lista con su icono y se puede arrancar enseguida. Las versiones nuevas se ofrecen solas la próxima vez que se actualizan las fuentes. Si aparece "URL unreachable", a la PS5 le falta la resolución de nombres, normalmente porque nanoDNS no está en marcha.

**Sobre la app:** cópiala por FTP o con un gestor de archivos. La app lleva el ELF dentro y lo arranca sola a través del cargador de ELF del jailbreak (puerto 9021). Si el cargador no responde, el icono muestra "PS5 Cleanup no iniciado"; entonces carga tú el ELF como siempre y la app sigue sola. Si al tocar el icono la consola muestra "CE-107750-0", falta el permiso de inicio: en tu programa FTP pon en 777 los permisos de la carpeta `PSCL00001` y de todo su contenido, o carga una vez el ELF, que los pone él solo.

> [!WARNING]
> **Nada de "Reconstruir base de datos":** "Reconstruir base de datos" de Sony (modo seguro) elimina los **juegos que instalaste tú mismo desde archivos PKG (PS4 y PS5)**; después hay que volver a instalarlos. Con PS5 Cleanup la reconstrucción no hace falta. **Nunca** elijas "Restablecer PS5" ni "Restablecer PS5 (reinstalar el software del sistema)" (en España: "Restaurar PS5").
>
> **Mejor resultado:** reinicia la PS5, carga tu jailbreak e inicia PS5 Cleanup. PS5 Cleanup cierra él mismo los programas en ejecución antes de eliminar. Si ShadowMount no se detiene a tiempo, todo lo que afecta a ShadowMount se queda intacto por seguridad. No es un error: reinicia y vuelve a eliminar.

Guía completa: [LEEME.txt](docs/LEEME.txt)

<details>
<summary><b>✨ Novedades en 2.1: solo correcciones</b> (haz clic para desplegar)</summary>

<br>

- **Trofeos de PS4:** la copia, el borrado y la restauración funcionan ahora también cuando los contadores de la PS5 no coinciden con su propia lista. Lo que marcas vuelve, aunque la PS5 ya tenga trofeos de ese juego. Funciona en cualquier orden, también mezclados con trofeos de PS5 y después de haberlos borrado todos. El resumen de tus trofeos de PS4 ya no aparece como elemento propio en la lista: PS5 Cleanup lo mantiene al día al borrar y restaurar. Si ya está dañado, pregunta después del análisis si debe repararlo. Los trofeos en sí no se modifican.
- **Algunos iconos y apps se quedaban** si la PS5 respondía despacio una vez, si la base de datos de Sony nombraba el juego en otro sitio más o si la carpeta de la app ya no estaba. Ahora se van.
- **Juegos con ps4mount:** PS5 Cleanup espera ahora lo suficiente a que ps4mount se cierre. Con PS5 Cleanup abierto como app, ps4mount nunca se podía cerrar y los juegos se quedaban. Ahora funciona.
- **Playden:** Los juegos de GOG, Epic y EA, así como los importados, ahora se pueden eliminar igual que los de Steam. Si Playden no responde enseguida, PS5 Cleanup vuelve a preguntar en lugar de rendirse.
- **Quedan menos restos:** Si un solo archivo no se puede eliminar, solo se quedan ese archivo y las carpetas en las que está. Todo lo demás se elimina. Si has marcado juegos en el almacenamiento ampliado, el SSD M.2 o un USB, ahora también se eliminan aunque otro programa tenga juegos montados. “Limpiar todo” sigue sin tocar el SSD M.2, salvo que lo incluyas expresamente. Los programas en segundo plano tienen más tiempo para cerrarse.
- **Unidades USB grandes:** las carpetas con muchos miles de archivos se analizan más rápido. También con una copia grande en la unidad, los tamaños se calculan ahora en segundos y no en minutos.
- **Nombres correctos:** las partidas y los restos de juegos eliminados se llaman ahora como en tu biblioteca y ya no, por ejemplo, «RebelSettings».

[Todos los cambios de la 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ Novedades en 2.0: firmware de 14.00 a 14.42, iconos con imagen, 4K con el chip gráfico</b> (haz clic para desplegar)</summary>

<br>

- **Firmware de 14.00 a 14.42:** PS5 Cleanup ahora revisa, elimina, hace copias y restaura también ahí: como ELF, como app y en el navegador. Hace falta kstuff; para la app, además, ShadowMount+.
- **Iconos en vez de una lista larga:** todo está en tres pestañas: Juegos, Multimedia y Más. Cada icono muestra imagen, nombre y tamaño. Al abrirlo ves en una sola página lo que le pertenece: el juego con actualizaciones y complementos, archivos de instalación, datos, imágenes y videos. Las partidas y los trofeos tienen sus propios iconos en Más.
- **Fluido y nítido en 4K:** la app dibuja ahora con el chip gráfico de la PS5. De fondo aparece la imagen del juego que tienes seleccionado.
- **Imágenes y videos uno por uno:** puedes ver cada captura con su miniatura y elegirla por separado, divididas en capturas propias y capturas de trofeos, también las capturas HDR.
- **Copias de un vistazo:** si PS5 Cleanup está instalado como app, su icono muestra de qué consola y de qué cuenta es cada copia, cuándo se hizo y cuánto ocupa. ✕ lleva directamente a restaurar.
- **Restaurar es más fácil:** ya no tienes que iniciar un juego ni ganar un trofeo para que vuelvan las partidas y los trofeos. Lo que falta lo crea PS5 Cleanup. Solo la cuenta debe seguir en la PS5.
- **Juegos abiertos:** si quieres eliminar o restaurar partidas o trofeos de un juego que sigue abierto, PS5 Cleanup te lo dice antes y lo cierra él mismo.

[Todos los cambios de la 2.0](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Versiones anteriores: [todas las releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

<a name="compatibilidad"></a>
## Compatibilidad

La versión 2.1 se probó en dos PS5 Pro (CFI-7121) con firmware 13.60 y 14.42; la 2.0, además, con 12.00 y 14.23. Según los comentarios recibidos, PS5 Cleanup funciona desde el firmware 4.03. En el firmware 14.xx hace falta kstuff; para la app, también ShadowMount+. El firmware posterior a 14.42 aún no está probado: ahí PS5 Cleanup solo revisa y hace copias; eliminar, restaurar y desinstalar llegarán con una actualización. Puedes indicar tu consola y tu firmware en [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Solución de problemas

| Qué pasa | Qué ayuda |
|---|---|
| El icono muestra "PS5 Cleanup no iniciado" | El cargador de ELF del jailbreak (puerto 9021) no responde. Vuelve a cargar el jailbreak o carga tú `ps5cleanup_v2.1.elf`; la app se conecta sola. |
| El Payload Manager dice "URL unreachable" | A la PS5 le falta la resolución de nombres, normalmente porque nanoDNS no está en marcha. |
| Una entrada se queda porque está "en uso" | Un juego o programa todavía tiene los datos abiertos, a menudo un juego en suspensión. Reinicia la PS5 y vuelve a eliminar la entrada. |
| Los juegos de Playden no se pueden eliminar | Playden está preparando un juego en ese momento. Deja que termine y elimina otra vez. |
| La página del navegador no se abre | La dirección aparece abajo a la derecha en la pantalla de inicio de PS5 Cleanup (normalmente puerto 9100, si no el siguiente libre hasta 9109). Tu teléfono o PC tiene que estar en la misma red doméstica. |
| Algunas entradas se quedan "por seguridad porque ShadowMount seguía activo" | ShadowMount no se detuvo a tiempo: no es un error. Reinicia la PS5, no cargues ShadowMount (ni Kraken Mount) y vuelve a eliminar. |
| Fotos o videos se quedan y la pantalla de resultado dice que no es un error | Sony solo elimina fotos y videos mientras PS5 Cleanup está abierto en la TV, no cuando solo funciona en segundo plano (control desde el navegador). Abre PS5 Cleanup desde su icono y elimina otra vez. |
| Una partida se queda porque su juego sigue abierto | Cierra el juego del todo (también en segundo plano) y elimina otra vez. |
| Otra cosa no funcionó | Al final, envía un comentario con "No, algo no funcionó"; el registro me muestra lo que pasó. O abre un [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Lo que el programa no toca

El software del sistema, el emparejamiento de la unidad de disco, la cuenta de usuario, la activación, las licencias reales, las apps del sistema de Sony y los ajustes del sistema. No se instala ni se restablece nada. La app para la PS5 solo cambia las bases de datos de Sony de forma puntual: las entradas de los datos guardados eliminados, la información de complementos dañada de un juego que eliminas, los iconos que una herramienta metió directamente en la lista de apps de Sony y que eliges eliminar, y las entradas de juegos cuyos archivos se eliminaron sin pasar por Sony. Cada uno de estos cambios se comprueba antes y se hace por completo o no se hace.

## Privacidad

PS5 Cleanup no guarda nada en la PS5 salvo su propio icono (y la app, si la copias), sus **registros** (unidad USB, si no en la PS5), una lista en la unidad USB con los archivos de programa ya leídos (para que el próximo análisis sea más rápido) y tu copia de seguridad, si haces una. Ningún ajuste. "Desinstalar" en la app (solo con el ELF, "Quitar" al final de la eliminación) quita todo esto de la consola; los registros, esa lista y la copia de seguridad de la unidad USB se quedan, igual que una copia de seguridad en el M.2.

<details>
<summary><b>Lo que pasa por la red</b> (haz clic para desplegar)</summary>

<br>

- **Aviso de actualización:** al arrancar, PS5 Cleanup pregunta una vez a GitHub (`api.github.com`) por la última versión. Solo se envía esa petición; como al abrir cualquier sitio web, GitHub ve la dirección de internet. Sin internet no pasa nada.
- **Obtener actualización:** solo si lo eliges en Opciones. Entonces PS5 Cleanup descarga la versión nueva de GitHub y comprueba el tamaño, la suma de comprobación y que de verdad sea PS5 Cleanup antes de guardarla. No se ejecuta automáticamente; si algo sale mal, la versión antigua se mantiene sin cambios.
- **Control desde el navegador:** la página viene de la propia PS5 y solo responde a dispositivos de la red doméstica. No va nada a internet; en el navegador no se queda nada salvo las imágenes de los iconos en su caché (10 minutos como máximo). Cuando PS5 Cleanup se cierra, la página también desaparece.
- **Pantalla de inicio y lista de nombres:** al arrancar y al cambiar de idioma, PS5 Cleanup obtiene del servidor de comentarios (`feedback.ps5cleanup.workers.dev`) los avisos para la pantalla de inicio y la lista actual de nombres de homebrew. Solo se envían la petición, los datos de versión y el código de idioma; como al abrir cualquier sitio web, el servidor ve la dirección de internet. Sin internet no pasa nada.
- **Comentarios:** ver [Comentarios](#comentarios); no sale nada sin tu "Enviar".

</details>

<a name="comentarios"></a>
## Comentarios

**Directamente desde la app:** al final (antes de "Reiniciar" o "Salir") y en Opciones, en "Enviar comentarios", PS5 Cleanup pregunta brevemente si todo funcionó. Es opcional, "Sin comentarios" siempre funciona. Con internet la PS5 lo envía directamente; sin internet muestra un código QR para tu teléfono. Sin cuenta, sin PC.

<details>
<summary><b>Qué contiene el comentario</b> (haz clic para desplegar)</summary>

<br>

Contiene versión, edición (app, ELF o navegador), idioma del sistema (solo el código), sello de compilación, número de modelo, firmware, emparejamiento de la unidad de disco, puntos de entrada del jailbreak configurados, almacenamiento conectado, ShadowMount, cifras por área, en los errores códigos de error cortos (paso, tipo de entrada, ubicación, código), tu respuesta y, si quieres, una nota corta. **Nunca se incluye: cuentas, contraseñas, direcciones IP y MAC, número de serie.** Lo principal aparece a la derecha de la pantalla en "ESTO SE ENVIARÁ"; no sale nada hasta que elijas "Enviar".

**Con internet** la PS5 envía también el **registro limpio** (sin direcciones IP, de correo y MAC, números de serie, ID de usuario ni el ID de la consola en el nombre de la carpeta de la copia de seguridad) y los nombres de los programas cargados que están en marcha (solo los nombres, sin rutas). El registro contiene nombres de juegos y apps y rutas de carpetas de tu consola, para poder seguir el rastro de un error. **Sin internet** el código QR solo lleva los datos y las cifras, sin registro; no se guarda nada hasta que toques "Enviar" en tu teléfono. Como en cualquier visita a un sitio web, el servidor ve brevemente la dirección de internet; no se guarda. La página funciona en Cloudflare en `feedback.ps5cleanup.workers.dev` ([aviso de privacidad](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en), en inglés). Si lo pides, tu comentario se borra: abre un issue en [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) e indica su número, que aparece tras enviarlo (o, aproximadamente, la hora y el modelo).

</details>

Más detalle: en [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) o en [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modelo, firmware y resultado en [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)), mejor con el **registro**. También funciona sin eliminar nada: en Opciones, "Guardar registro" lo guarda en la unidad USB, también en modo de prueba.

<a name="comunidad"></a>
### 🗳️ Comunidad de PS5 Cleanup: ¡tu opinión cuenta!

**¿Qué PS5 tienes?** ¡Ayúdame a mejorar PS5 Cleanup para los distintos modelos de consola y versiones de firmware!

[**🗳️ Vota en la encuesta**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Participa en las discusiones**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Informa de la compatibilidad**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licencia y agradecimientos

La app para la PS5 (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) está bajo GPL-3.0-or-later (c) 2026 da_Chris86; el código de la antigua versión para Windows está bajo MIT. Texto de la licencia: [LICENSE](LICENSE); componentes de terceros: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt) (en alemán e inglés).

PS5 Cleanup es gratis. Siempre lo tienes sin pagar en https://github.com/xXBneutzerNameXx/PS5-Cleanup – si pagaste por él en algún sitio, no hacía falta. Las versiones modificadas o compiladas por otros no se pueden presentar como versiones de da_Chris86 ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

Gracias a [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), a los autores de ShadowMountPlus y PS5Upload y a [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (biblioteca de códigos QR).

Gracias a todos los que ayudan con registros y comentarios, y a todos los que confían en PS5 Cleanup.

Desarrollado por da_Chris86 con Claude (Anthropic). Revisión de código independiente: Claude Code. Idea, requisitos y pruebas en la consola real: da_Chris86.

**Uso bajo tu propia responsabilidad: lo eliminado desaparece para siempre.** Haz antes una copia de las partidas guardadas, fotos, videos y todo lo que sea importante para ti. Proyecto comunitario no oficial, sin relación con Sony. PlayStation y PS5 son marcas comerciales de Sony Interactive Entertainment Inc.
