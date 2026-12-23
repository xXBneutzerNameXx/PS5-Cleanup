# PS5 Cleanup 1.9 – Todos los cambios


**Copia y restauración**
- **Una página, dos pestañas:** copiar y restaurar se ven como la lista al limpiar: con imágenes de icono, un bloque por juego o app y casillas. El panel táctil abre la página en casi cualquier pantalla (no durante el análisis ni la eliminación ni en la página de resultados) y cambia de pestaña; □ marca o desmarca todo en la pestaña. Al abrirla no hay nada marcado.
- **Qué se copia:** partidas guardadas, trofeos (PS4 y PS5), imágenes y videos, apps y homebrew con sus datos, también el homebrew que la PS5 muestra en Juegos (como carpeta del programa) y los iconos de herramientas. No se copian los juegos en sí, las cachés, los archivos de bloqueo ni el propio PS5 Cleanup; la entrada del jailbreak solo si la marcas.
- **Dónde:** en la carpeta `PS5-Cleanup-Sicherung` de la unidad USB o el M.2, separada por consola; si están las dos, PS5 Cleanup pregunta. La copia se guarda en archivos con partes de menos de 4 GB, así que funciona también en FAT32. El almacenamiento ampliado no es destino; sin unidad USB ni M.2 aparece un aviso en lugar de una página vacía.
- **Solo lo que ha cambiado:** lo ya copiado no se vuelve a copiar. El botón muestra antes lo que va a pasar (por ejemplo 13 elementos · 2,1 GB) y el espacio libre, o que no alcanza.
- **Partidas guardadas con «Estado anterior»:** en las partidas guardadas, la copia conserva también el estado anterior. Al restaurar, → cambia entre el estado más reciente y el anterior.
- **Progreso:** una página propia con porcentaje, GB, velocidad y tiempo restante. Cancelar funciona al instante, incluso en mitad de un archivo grande.
- **Restaurar:** lo que falta se añade y lo que difiere se reemplaza (lo que marques); lo más nuevo en la PS5 solo tras preguntar, los trofeos existentes nunca. La cabecera de un bloque indica el estado de la copia y cuántas partes faltan o son distintas. Tras «Limpiar todo» la página se abre directamente en Restaurar.
- **Anotado de nuevo:** PS5 Cleanup vuelve a anotar las partidas y capturas restauradas en las listas de Sony: aparecen de nuevo con su juego y en la Galería multimedia. Las apps se reinstalan con el instalador de Sony y los iconos de herramientas se vuelven a registrar.
- **Con imágenes de icono:** al restaurar, también los trofeos y las imágenes y videos muestran el icono de su juego; en juegos eliminados, a través de partidas o capturas del mismo juego en la copia. Si en la PS5 falta la imagen de una app, se toma de la copia.
- **Restaurar trofeos:** los juegos de PS4 se vuelven a anotar en los totales de trofeos de la cuenta. Unos totales existentes se completan, nunca se reemplazan; solo unos vacíos, que la PS5 creó tras eliminar, se reemplazan por los de la copia. Los trofeos de PS5 solo vuelven junto con su lista. Si algo no cuadra, todo queda como estaba.
- **Después de restaurar,** PS5 Cleanup pregunta si la PS5 debe reiniciarse ahora o más tarde.
- **Seguro aunque algo falle:** PS5 Cleanup detecta la próxima vez una copia o restauración interrumpida; lo restaurado a medias queda pendiente y la copia anterior se conserva. Si se desconecta la unidad o la PS5 entra en reposo, la página dice qué pasó y qué hacer. Si queda poca memoria, PS5 Cleanup se detiene limpiamente. Durante la copia y la restauración, PS5 Cleanup mantiene despierta la PS5, como ELF y como app.
- **La copia está protegida:** «Limpiar todo» nunca la elimina; en la lista aparece bloqueada. Solo se elimina con «Eliminar copia» en las Opciones: en la unidad USB y el M.2, después de que lo confirmes y solo si existe una copia.
- **Copia de una versión más nueva:** si una copia la hizo una versión más nueva de PS5 Cleanup, PS5 Cleanup te indica que primero debes actualizar y deja la copia sin cambios.
- **En el modo de prueba** no se restaura nada. En el registro que se envía, el identificador de la consola aparece oculto.
- **Copia y restauración en el navegador:** la lista ahora se desplaza con la rueda del ratón y la barra de desplazamiento.

**Trofeos**
- **Trofeos de PS4 – el resumen ya no cargaba:** hasta la 1.8 incluida, eliminar trofeos de PS4 podía dañar el resumen de trofeos de la PS5 (no se puede cargar), y un juego de PS4 podía colgarse al iniciar – los totales de trofeos de la cuenta todavía incluían el juego. La 1.9 quita un solo juego de PS4 de los totales de trofeos al eliminarlo y resta sus trofeos, aunque se hayan conseguido algunos; si algo no cuadra, PS5 Cleanup no cambia nada. La lista de un juego de PS4 con progreso solo se elimina junto con el progreso.
- **Avisos según el juego y el estado de los trofeos:** si un juego de PS4 puede eliminarse solo o únicamente junto con todos los trofeos de PS4 de la cuenta, el recuadro lo dice ahora para esa cuenta. En las listas de trofeos indica si el juego sigue ahí y si la lista puede irse sola o solo con tu progreso; la lista de un juego de PS4 instalado se queda mientras el juego esté.
- **Los trofeos de PS4 de una cuenta van juntos:** si marcas los totales de trofeos, se marca también el progreso de todos los juegos de PS4 de esa cuenta; el último juego de PS4 de una cuenta solo se elimina junto con los totales de trofeos.
- **Trofeos de PS5:** si se eliminaba la lista de un juego de PS5 sin su progreso, la PS5 ya no podía cargar ningún trofeo. Ahora la lista solo se elimina junto con el progreso.
- **Los trofeos de un juego en el almacenamiento ampliado** pertenecen ahora a ese juego.
- **Detenido en mitad de los trofeos de PS4 de una cuenta:** las partes restantes de esa cuenta se terminan de eliminar para que nada quede a medias.

**Nuevo**
- **Árabe, ruso, polaco, turco:** los textos en el televisor, en la app y en el navegador; el registro sigue en inglés. La fuente incluye ahora el cirílico; las letras árabes se unen y se escriben de derecha a izquierda (#1709, #1638, #1961).
- **Carpetas de colección divididas:** carpetas como `games`, `saves`, `roms` o `backups` dentro de la carpeta de datos de un programa se dividen en sus elementos. Lo que pertenece claramente a un solo elemento, como su copia en la nube, va con él. Lo que podría pertenecer a más de uno, y las carpetas de colección con enlaces o con muchísimos elementos, se quedan con el programa por seguridad.
- **Asignación a partir de los comentarios recibidos:** nombres que aparecían a menudo en «Otros» en los registros recibidos pertenecen ahora a su programa, reconocidos por los propios archivos del programa.
- **Reconocido por la propia carpeta:** si un programa deja huellas reconocibles en su carpeta, PS5 Cleanup le asigna la carpeta, incluso sin el archivo del programa.
- **«Limpiar todo»** solo ofrece el M.2 como unidad adicional; el almacenamiento ampliado y las unidades USB nunca se tocan.
- **«Limpiar todo» y juegos en el almacenamiento ampliado:** los juegos en sí se quedan. Su información e imágenes de icono en el SSD interno ahora se eliminan también; PS5 Cleanup lo avisa, y sin PSN puede faltar después la imagen del icono.
- **Caché de imágenes de la tienda e información de juegos en unidades USB:** aviso al marcarlos uno a uno; sin PSN, después pueden faltar imágenes de iconos (GitHub #9).
- **Nuevos iconos de las secciones** en la vista general.
- **Total sobre la lista:** encima de cada lista aparece el total de su pestaña.
- **PS5NAS** (`/data/ps5share`) pertenece a su icono; la línea nombra la caja fuerte de contraseñas.

**Mejorado**
- **Registro para buscar errores:** el registro ahora también anota cada pregunta con la respuesta elegida, lo que no se pudo leer al revisar (con la respuesta de la PS5), los permisos al iniciar y, en la copia y la restauración, cada entrada elegida con su estado – así los problemas se pueden rastrear sin preguntar.
- **Registro:** un firmware posterior a 13.60 se indica expresamente; si no se pudo leer todo, se nombra el primer archivo afectado con el motivo; se enumeran los archivos del área del sistema que no son de fábrica.
- **Análisis más rápido:** con una unidad USB, PS5 Cleanup guarda una lista de notas de los archivos de programa que ya leyó y solo vuelve a leer los cambiados; los tamaños se cuentan con varios hilos. La vista general aparece cuando los tamaños están contados (como mucho 30 s; el resto se cuenta en segundo plano).
- **Juegos en el almacenamiento ampliado:** su información de icono del SSD interno aparece ahora en el bloque del juego.
- **Imágenes y videos sin la app:** el servicio de Sony solo los elimina dentro de una app. Si la app está cerrada (control desde el navegador o solo el ELF), PS5 Cleanup ahora la abre por sí mismo y luego elimina. Si no se puede abrir, la página de resultados dice por qué y qué hacer.
- **Partida de un juego en ejecución:** una partida no se puede eliminar mientras su juego está abierto (también en segundo plano). La página de resultados lo dice ahora en lugar de pedir el registro.
- **Juego todavía en parte presente:** si Sony todavía está eliminando un juego grande en segundo plano, la página de resultados ahora dice que no es un error y que vuelvas a revisar en unos minutos (#2409).
- **Página de resultados:** las filas con imágenes y videos aparecen como en la lista (juego y parte).
- **Recuadro «Novedades en …»:** solo llega del servidor, así nunca muestra una versión antigua.
- **Registro tras el modo de reposo:** si la unidad USB desapareció un momento al despertar, el archivo de registro se vuelve a abrir y continúa.
- **Los títulos en todos los idiomas** se escriben bien en mayúsculas (polaco, turco, ruso) y los tamaños de menos de 1 KB están traducidos.
- **«PS5 Cleanup»** nunca se parte en dos líneas.
- **Polaco y ruso:** las palabras tras los números van en la forma correcta.
- **Navegador:** los nombres demasiado largos se desplazan en la fila marcada como en el televisor en lugar de cortarse; la barra inferior se hace más pequeña en lugar de desplazarse.
- **Más datos asignados:** los ajustes de nexHEN y los iconos de su toolbox forman un solo bloque; las carpetas de datos de Ghost Play, Ghost Launcher, WheelPad, SmashStation Ultimate, BarrelRollPS64, Mariachii, Disc Dumper, EarthRitu y otras pertenecen ahora a su app.
- **Más datos asignados:** Super Odyssey (su propio juego y el archivo de claves prod.keys – marcado en rojo, se pierde para siempre al eliminarlo), Ghost VR (mods e inicio de sesión) y PS5 Volume Bridge ahora pertenecen a su app.
- **Aún más asignado:** Kodi (PS5MC) con complementos y biblioteca multimedia (marcado en rojo), garlic-worker, VIVR y ps5-mvfg, PKG Folderizer, PS5Upload, trophies360 y otros.
- **Juego que solo quedaba en la base de datos de apps de Sony:** si un juego solo figuraba allí y su grupo de juego nombraba una versión no instalada, todo se quedaba. 1.9 elimina esa entrada cuando ningún usuario la tiene ya (#2181).
- **Apps en carpetas con número de versión en el nombre**, como Home Screen Manager o PS5 PC Game Launcher, ahora pertenecen a su icono en lugar de «Otros» (#2514).
- **Muchísimas entradas:** con más de 3.000 entradas la vista de la app se quedaba sin memoria y se volvía a conectar. 1.9 obtiene más memoria del sistema para ello (#2592).
- **Error de inicio 0x80020008:** PS5 Cleanup comprueba si la interfaz funciona de todos modos; si no, lo intenta una vez más y dice cómo seguir; el código queda en el registro.

**Corregido**
- **Memoria USB colgada:** un archivo de programa en una memoria USB lenta o dañada podía detener el análisis durante minutos (#2031, #2162). Ahora cuenta como no legible a los 20 s.
- **Modo de reposo durante el análisis:** después podían aparecer 0 bytes en todo lo de la unidad USB. Ahora, al despertar, PS5 Cleanup espera hasta 30 s a la unidad y vuelve a analizar; si no vuelve, lo indica el registro.
- **«No se pudo abrir el teclado»** al presionar △ en el navegador en «Limpiar todo» antes de escribir bien ELIMINAR. Ahora solo pide escribir la palabra.
- **Una carpeta de programa con una carpeta de copias dentro** avisaba de copias de seguridad en su entrada de ajustes, aunque las copias ya eran una entrada propia.
- **Navegador y televisor:** cuando un nombre necesita tres líneas, el texto de debajo empieza más abajo en lugar de tocarlo.
- **Una app con un ID que empieza por FAKE78** (como Playmuth) aparecía en el bloque de Playden. Ahora allí solo aparecen las apps que de verdad pertenecen a Playden.
- **Archivo con caracteres de control en el nombre:** si la carpeta de datos de una app contenía un archivo así, PS5 Cleanup se detenía por seguridad. 1.9 lo elimina junto con la carpeta de la app e indica el motivo en el registro (#2308).
- **Fallo al iniciar:** si kstuff se acababa de cargar, cambiar a la app podía hacer que la consola fallara. En ese caso PS5 Cleanup ahora espera hasta 20 s.
- **Licencia falsa que quedaba:** si un juego solo tenía un icono de ShadowMount y un archivo de juego en el SSD interno, su licencia falsa quedaba tras «Limpiar todo». Ahora se elimina con el archivo de juego.
- **Restos tras «Limpiar todo»:** quedaban datos de Kraken Mount y una caché de homebrew. Ahora PS5 Cleanup encuentra ambos.
- **La caché web de la interfaz del ELF** aparecía en Otros. Ahora pertenece a PS5 Cleanup y se elimina al desinstalar.
- **Fallo poco frecuente de la interfaz al dibujar** (desde 1.4) corregido.
