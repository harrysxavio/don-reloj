# Don 3.5.0: auditoría del piloto

## Evidencia y alcance

- Compilación completa para ESP32-S3 con ESP-IDF 5.5.5, usando una configuración de Google ficticia. El archivo de la aplicación cabe en la partición factory de 8 MiB y su dirección es 0x10000. El ZIP no incluye ese binario, una clave de Google ni una copia del build.
- Navegación y diseño comprobados en LVGL RGB565 a 410 × 502. Las imágenes adjuntas son capturas del código de interfaz con datos simulados. No son fotos del dispositivo.
- La prueba táctil verifica controles de al menos 44 × 44 en las pantallas nuevas, que los botones de cada pantalla no se superponen, y recorridos con eventos táctiles reales en el simulador. Antes de cerrarla cambiamos el contraste de botones inactivos, redondeamos el flujo de volver y añadimos accesos de 1/5/15 minutos.
- La prueba del cronómetro cubre pausa, reanudación, cero y largos periodos. La del temporizador cubre el aviso único incluso al salir a Inicio. Se verifican reinicio de contador, redondeo y presets.
- Wi-Fi: prueba con driver y almacenamiento simulados. No guarda candidatos hasta asociación a la red seleccionada y obtención de IP. Simula clave fallida, red equivocada, bloqueo por búsqueda y fallo de almacenamiento.
- Validación del descriptor HID y flechas de Mando. Controles inactivos si no hay vínculo. Probados emparejamiento simulado, botones y vuelta. Compatibilidad real con Windows no verificada.
- Prueba del motor PicoTTS real en el computador: genera PCM en español sin conexión. Probados texto largo, UTF-8, detener, datos inválidos y rechazo del altavoz simulado. No se midieron volumen, latencia o pronunciación en el Waveshare físico. La única voz incluida es español de España.
- Sensor QMI8658: pruebas con bus I²C simulado para movimiento, errores, reintento, reposo y filtro de gesto. No se ha calibrado con su muñeca ni comprobado su placa física.
- Regresión: foco del día; estados y edición en el detalle; pruebas unitarias del backend de Sheets; almacenamiento, orden y reintentos de la cola; encendido, toque y reposo; pantalla de Inicio. El Apps Script y la tabla de particiones no se modificaron.
- Instalador: copia de 3.4.4 si existe, control de versión, cancelar sin escribir y comando de actualización solo en 0x10000 probados con simulación. No se ejecutó una carga física.

## Qué falta comprobar en el reloj

1. Arranque en la versión esperada y continuidad de Sheets, dictado, cola y PWR.
2. Asociación a un punto de acceso de 2,4 GHz con contraseña y reconexión a la red anterior si se equivoca.
3. Un temporizador corto mientras la pantalla está apagada, con sonido permitido.
4. El altavoz con la frase de voz, detenerla y leer una tarea con Wi-Fi apagado.
5. Emparejar Don Mando con Windows y avanzar/retroceder tres láminas; después seguir enviando tareas. Son rutas diferentes y deben convivir.
6. Escanear un QR de contacto y otro de enlace. Mover suavemente el reloj en la prueba de ejes. Armar Látigo, probar el gesto y asegurarse de que al salir no suena.
7. Si alguna prueba falla, reportar la primera que falla, la versión y el mensaje exacto. No enviar claves.
