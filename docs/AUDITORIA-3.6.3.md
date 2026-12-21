# Don 3.6.3: recuperación del mando Bluetooth

- Antes, un fallo al anunciar el mando podía bloquear los reintentos hasta reiniciar el reloj. Esta versión hace hasta cinco intentos con esperas crecientes. Si ninguno pasa, muestra Reintentar en vez de quedar bloqueada. Un fallo de inicialización del controlador sigue pidiendo reiniciar, un caso distinto.
- Desconectar detiene el anuncio y termina el enlace. No elimina el PC vinculado. Se mantiene Olvidar PC separado. El PIN nuevo, temporario y de seis dígitos se muestra en el reloj y no se escribe en el log.
- El modo sigue autenticado; no se permite emparejar sin verificación ni enviar teclas sin vínculo confirmado. Solo se envían Anterior/Siguiente. 
- Validación: bucle C del firmware con errores de anuncio inyectados y desconexión simulada, controles LVGL, mapa HID, compilación ESP-IDF. No se verificó el emparejamiento en el PC físico.
- Actualización de aplicación solamente. Wi-Fi, archivos de la microSD, gestos, cola y Apps Script se conservan.
