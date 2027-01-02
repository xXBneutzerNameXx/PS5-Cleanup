# PS5 Cleanup 2.1 – Todos los cambios

Solo correcciones, sin funciones nuevas.

**Corregido**
- **Juegos de tu biblioteca:** si ya habías desinstalado un juego tuyo, a veces seguía apareciendo como juego y sus restos no se podían eliminar. Ahora solo se van los restos. El juego se queda en tu biblioteca (#3640, #3643, #4215).
- **Iconos sin juego:** si la PS5 se niega a quitarlos, PS5 Cleanup ahora también puede quitar los iconos de juegos de PS5 que son tuyos.
- **Nombres correctos:** las partidas y los restos de juegos eliminados se llaman ahora como en tu biblioteca y ya no, por ejemplo, «RebelSettings» (#3646).
- **Unidades USB grandes:** las carpetas con muchos miles de archivos se analizan más rápido (#2982, #2999, #3668). También con una copia grande en la unidad, los tamaños se calculan ahora en segundos y no en minutos.
- **Trofeos de PS4:** la copia, el borrado y la restauración funcionan ahora también cuando los contadores de la PS5 no coinciden con su propia lista (#3431, #3590, #3591, #3647, #3794, #3862). Lo que marcas vuelve, aunque la PS5 ya tenga trofeos de ese juego. Funciona en cualquier orden, también mezclados con trofeos de PS5 y después de haberlos borrado todos. El resumen de tus trofeos de PS4 ya no aparece como elemento propio en la lista: PS5 Cleanup lo mantiene al día al borrar y restaurar. Si ya está dañado, pregunta después del análisis si debe repararlo. Los trofeos en sí no se modifican.
- **Algunos restos se quedaban** si en la base de datos de Sony había espacio sin usar. Ahora se van (#3674).
- **Las copias grandes,** con bastante más de mil imágenes y vídeos, se paraban a medias porque la memoria se llenaba. Ahora terminan (#3853).
- **Quedaban vídeos** aunque la PS5 había aceptado el borrado. Ahora PS5 Cleanup elimina después esos vídeos él mismo (#3818, #3820).
- **Algunos iconos y apps se quedaban** si la PS5 respondía despacio una vez (#3735), si la base de datos de Sony nombraba el juego en otro sitio más (#3224, #3870) o si la carpeta de la app ya no estaba (#2323, #2959). Ahora se van.
- **La carpeta «_tmp_sdmemory» junto a tus datos guardados** no se podía eliminar. Ahora se va, siempre que no haya ningún juego ni otra app abiertos (#4208).
- **Juegos con ps4mount:** PS5 Cleanup espera ahora lo suficiente a que ps4mount se cierre (#3473, #3916). Con PS5 Cleanup abierto como app, ps4mount nunca se podía cerrar y los juegos se quedaban. Ahora funciona (#3752, #4091).
- **Servicio de Sony ocupado:** mientras otro programa registra juegos, por ejemplo Kraken Mount, la PS5 no responde durante unos 20 segundos. PS5 Cleanup ahora espera en lugar de rendirse (#2743, #3735, #4044).
- **Juegos ocultos:** PS4Mount y Home Screen Manager a veces ocultan tus juegos instalados durante unos segundos. PS5 Cleanup ahora espera a que vuelvan y mientras tanto no elimina nada.
- **Kraken Mount:** Al eliminarlo, ahora también se eliminan sus pequeños archivos de notas sobre tus juegos instalados. Hasta ahora se quedaban y solo se podían eliminar junto con el juego.
- **Quedan menos restos:** Si un solo archivo no se puede eliminar, solo se quedan ese archivo y las carpetas en las que está. Todo lo demás se elimina. Si has marcado juegos en el almacenamiento ampliado, el SSD M.2 o un USB, ahora también se eliminan aunque otro programa tenga juegos montados. “Limpiar todo” sigue sin tocar el SSD M.2, salvo que lo incluyas expresamente. Los programas en segundo plano tienen más tiempo para cerrarse.
- **Playden:** Los juegos de GOG, Epic y EA, así como los importados, ahora se pueden eliminar igual que los de Steam. Si Playden no responde enseguida, PS5 Cleanup vuelve a preguntar en lugar de rendirse.
- **Muchísimas entradas:** PS5 Cleanup necesita ahora mucha menos memoria, también si eliminas muchísimas imágenes y videos a la vez o si la página «¿Eliminar para siempre?» queda abierta mucho tiempo (#3792, #3795).
- **Copia de imágenes y videos:** si no se puede saber a qué cuenta pertenece una captura, ahora cuenta como no guardada. Antes ponía «guardada», pero no se podía recuperar.
- **Comparación tras eliminar:** las capturas eliminadas ahora también cuentan (#3600). Ya no dice que solo fue posible en parte cuando con la última app se va también su carpeta vacía.
- **Tras recuperar una app,** en sus datos ya no pone «ya no está en la consola».

**Más claro**
- **«Limpiar todo»** ahora dice en el propio botón que también se eliminan tus juegos.
- **Tus propios juegos y partidas:** si en una carpeta hay partidas guardadas o juegos que solo tienes tú, ahora pone «desaparece para siempre», por ejemplo en RPCS3, ProsperoEden o en la carpeta de importación de Playden. Hasta ahora a veces ponía «configurar de nuevo» o «volver a descargar». Esas carpetas solo se eliminan si las marcas una a una o si limpias todo, y la última pregunta antes de eliminar las nombra.
- **Intacto a propósito:** si algo en la PS5 es distinto de lo que PS5 Cleanup conoce, no se toca. Ahora se dice con claridad y ya no suena a error.
- **Juego aún abierto o ShadowMount aún activo:** esas entradas aparecen ahora en la lista como «sin cambios» y ya no como «error».
- **Poca memoria:** si PS5 Cleanup se detiene por eso al copiar o recuperar, ahora dice por qué y qué ayuda. Si falta memoria al eliminar, la base de datos de Sony nunca queda modificada a medias.
- **Traducciones:** se han mejorado textos confusos en ocho idiomas.
- **Registro:** indica el motivo de cada rechazo. Así encuentro los errores más rápido. Además, ya tras la búsqueda muestra qué podría dar problemas más adelante. Si en los comentarios respondes «No», ahora se envía también la lista de todo lo que encontró PS5 Cleanup.
