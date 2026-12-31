# PS5 Cleanup 2.0 – Todos los cambios

**Firmware 14.xx**
- **Inicio en 14.00 a 14.42:** también ahí la ELF muestra su propia imagen en el televisor. Si la app está instalada y kstuff y ShadowMount+ están en marcha, abre la app.
- **Sin kstuff** aparece un aviso claro de lo que falta. En el navegador puedes usar PS5 Cleanup igualmente.
- **Espera tras kstuff:** en 14.xx, PS5 Cleanup espera hasta 55 s si kstuff se acaba de cargar. De lo contrario, la consola puede bloquearse.
- **ElNino** se reconoce como jailbreak y aparece en la barra de estado.
- **El firmware posterior a 14.42** aún no está probado. Ahí PS5 Cleanup solo revisa y hace copias; eliminar y restaurar llegarán con una actualización.
- **Trofeos de PS4 en 14.40 y 14.42:** eliminar, copiar y restaurar funciona también ahí (probado en 14.42). El resumen de trofeos de Sony sigue cargando.

**La nueva interfaz**
- **Igual en todas partes:** televisor, app y navegador muestran los mismos iconos. En el navegador ahora cambias el orden con un clic.
- **Iconos:** los nombres largos ocupan hasta tres líneas para que reconozcas cada juego al momento. Si no basta, el nombre se desplaza en el icono seleccionado.
- **Icono abierto:** lo que va junto es una sola fila que se abre con → y se cierra con ←, por ejemplo todos los complementos o todos los archivos de instalación de un juego.
- **Tarjeta de información:** a la izquierda ves qué contiene la fila seleccionada y qué pasa después de eliminarla, además de carpetas, origen (ShadowMount, Store, disco o fPKG), identificador y cuenta.
- **Barra de estado:** modelo, firmware, todas las unidades con su espacio libre, el emparejamiento de la unidad y el jailbreak están siempre a la vista.
- **Los programas sin icono propio** aparecen uno por uno en Multimedia, con la imagen del propio programa. Los programas de la memoria USB están juntos en un icono.
- **Payload Manager:** lo que ha descargado está en su icono. Lo que subiste tú es una fila aparte, y PS5 Cleanup vuelve a preguntar antes de eliminarlo.
- **Las copias de la base de datos de apps de Sony** que un programa como ps5-db-restore ha guardado en una carpeta aparecen una por una con su fecha. Así no desaparecen por descuido junto con otro programa.
- **Nombres correctos:** las partidas de juegos de PS5 que ya no están instalados llevan ahora el nombre de su juego. Hasta ahora a veces solo salía el identificador o incluso el nombre de otro juego.
- **Varias listas de trofeos:** si un juego tiene más de una, como DRIVECLUB y DRIVECLUB BIKES, cada una muestra su propia imagen.
- **Versión de PS4 y de PS5:** si tienes las dos versiones de un juego, están etiquetadas, también en sus imágenes y videos.
- **Archivos de instalación:** PS5 Cleanup lee en el archivo PKG si es el juego, una actualización o un complemento y lo muestra en el lugar correcto.
- **Los restos van con su juego:** carpetas de juego vacías, notas de la sincronización con la nube, ajustes para compartir y datos de juegos en discos USB estaban sueltos en «Otros». Ahora los encuentras en su juego. Si de un juego no queda nada más, sus restos están en «Otros» en una sola fila.
- **Progreso al analizar:** el porcentaje y el tiempo restante siguen el tiempo real en vez de dar saltos. Cada unidad muestra ahora su propio avance, y un contador muestra cuántos tamaños se han contado ya.

**Copia y restauración**
- **Carpetas que faltan:** si en la PS5 faltan las carpetas de partidas o trofeos, PS5 Cleanup ahora las crea. Antes tenías que iniciar el juego una vez. Tus propias carpetas del SSD M.2 se copian, pero, como en la 1.9, no se ofrecen para restaurar. Si las necesitas, cópialas tú desde la unidad.
- **Todo o nada:** una partida, un conjunto de trofeos o una captura vuelve completo, o todo queda como estaba. Aunque canceles a mitad, no queda nada a medias.
- **Ver lo que vuelve:** las capturas que ya no están en la PS5 muestran su miniatura de la copia. Los juegos y las listas de trofeos también toman su imagen de ahí.
- **La cuenta correcta:** las capturas vuelven a la cuenta a la que pertenecen. Si la cuenta de una copia no está en la consola, no vuelve nada de esa cuenta, y la página lo dice. **Si alguna vez reinstalas una PS5:** haz antes también la copia de seguridad propia de Sony y restáurala primero. Sin ella, tu cuenta recibe un número interno nuevo y PS5 Cleanup 2.0 no puede restaurar los datos de esa cuenta.
- **Nombre e ID de cuenta en la copia:** cada cuenta se guarda ahora con su nombre y su ID de cuenta, también en el formato para el uso a distancia. Así, tras configurar de nuevo la consola, sabes cuál era de quién. PS5 Cleanup solo lee el ID de cuenta y nunca lo cambia.
- **Aviso de copia:** si está guardado exactamente ese estado, al eliminar se indica que puedes restaurarlo.
- **Las copias de la 1.9** se pueden seguir usando. Para las imágenes y los videos, todas las cuentas de la copia deben seguir en la PS5. Si la copia no tiene partidas ni trofeos, sus imágenes y videos no vuelven: haz una copia nueva con la 2.0.

**Privacidad**
- **Registros:** el número interno de tu cuenta y el identificador de tu consola ya no aparecen en el archivo de registro. El nombre y el ID de cuenta nunca estuvieron ahí.
- **Nombre e ID de cuenta:** solo están en tu pantalla y en tu copia. Quien tenga tu unidad puede leerlos ahí.

**Mejorado**
- **Análisis más rápido:** varias unidades se leen a la vez, y la mayoría de los archivos de programa solo una vez.
- **App cerrada desde el menú PS:** PS5 Cleanup termina entonces correctamente y la próxima vez empieza desde el principio en vez de seguir donde estaba.
- **Los tamaños** aparecen ahora también en las filas bloqueadas.
- **Los comentarios** se pueden enviar ahora también después de copiar y restaurar.
- **Las instalaciones en curso** no se tocan.
- **Nuevas apps reconocidas**, por ejemplo Prospero Horizon, PartyLink y BuzzCast. En Prospero Horizon, los mundos de Minecraft del perfil principal aparecen uno por uno.
- **Siempre gratis:** en las opciones está ahora la dirección de esta página. Aquí PS5 Cleanup es siempre gratuito. Si pagaste por él en algún sitio, no hacía falta.

**Corregido**
- **Una carpeta ilegible** detenía hasta ahora también todo lo demás. Ahora solo se queda esa carpeta y el resto se elimina (#3005).
- **Juego abierto y trofeos:** se podían eliminar los trofeos con el juego aún abierto, y la partida se quedaba. Ahora el juego se cierra antes.
- **Un icono muerto se quedaba** porque otros títulos tenían los mismos datos de paquete (#2910).
- **Juegos ocultos:** si habías ocultado un juego en la biblioteca, tras eliminarlo quedaba un icono muerto. Ahora desaparece.
- **Juego de ShadowMount en marcha:** PS5 Cleanup lo cierra ahora antes de detener ShadowMount. Si el juego sigue montado aun así, la página de resultados dice el motivo real (#3200).
- **La app no se abría sin kstuff** y nada decía por qué. Ahora PS5 Cleanup lo avisa antes (#3122).
- **«Analizar de nuevo»** mostraba por un momento el porcentaje de la vez anterior.
- **Singular y plural** de imágenes y videos son ahora correctos en todos los idiomas (#2859).
- **Memoria:** analizar varias veces seguidas ocupaba cada vez más memoria. Eso se acabó.

Probado en PS5 Pro con firmware 12.00, 13.60, 14.23 y 14.42.
