# Auditoría de Don 3.6.0

## Cambios
- Diez efectos locales en firmware, con prueba por toque. Véase CREDITOS-SONIDOS.md.
- Perfiles por efecto con dos ejemplos. Se guardan en NVS después de verificar las dos muestras, sin cambios en las particiones.
- Los tres cerditos en seis escenas, con indicaciones y efectos. La voz neuronal en español latino se generó con Piper y se reproduce desde la tarjeta. No se incluye el modelo, ni se cambia el sintetizador para texto libre.
- Hora de Santiago visible en Inicio, en formato de 24 horas. Se aplica el [Decreto 98/2026](https://www.bcn.cl/leychile/Navegar?idNorma=1225724&idParte=10600879&idVersion=2026-07-02), cuya regla cubre hasta abril de 2029. Se usa SNTP con dos servidores. El RTC sirve de respaldo si retiene alimentación y ya recibió la hora válida.
- Google Sheets, Apps Script, partición y Don Voz del teléfono permanecen sin cambios.

## Verificación
- Compilación ESP-IDF 5.5.5: placa ESP32-S3, app en 0x10000, sin flashear físicamente.
- LVGL 410 × 502: navegación, toque, botones de al menos 44 × 44, sin superposición entre botones. Prueba de efectos, roles de cuento, elección en escena, reposo y preferencia de gestos.
- Banco de gestos: repetición, rechazo de perfiles ambiguos, persistencia y rechazo de datos inválidos.
- Reproducción WAV: PCM verificado, cancelación, error de salida, archivo faltante o truncado. 10 efectos embebidos y 7 audios de microSD, sin normalizar la prueba de micrófono.
- Reloj: transición invierno/verano y medianoche; recuperación del RTC por I²C simulado.
- Pendiente: audio, sensibilidad de gestos, lectura real de microSD, hora tras reiniciar y conexión a SNTP en la red del usuario.

## UX/UI

- Apps abre Herramientas con un toque desde Inicio. El doble toque sigue disponible.
- La lista explica que se puede probar cada sonido o editar su gesto. El entrenamiento muestra el paso 1 de 2 y 2 de 2.
- Los botones del cuento dicen lo que harán: tocar la puerta, soplar o festejar. Las capturas muestran pantallas del simulador.
