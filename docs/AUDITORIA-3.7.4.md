# Don 3.7.4 — audio con sentido y copia por USB

- El ZIP contiene ambos cuentos, sus 26 recursos de ejecución y la herramienta de copia.
- El instalador verifica tamaño, formato y CRC antes de flashear cuando se usa --con-cuentos.
- El modo de copia se habilita desde Cuentos. Cada archivo aprobado por el firmware se escribe temporalmente, se relee, se valida y se activa al completar el lote. No se aceptan rutas del PC.
- Los diez WAV enlazan diálogo con acción. La salida «Uno, dos, tres, fuera» se verificó también con transcripción.
- Pruebas: test_voice_usb.py, test_media_audio.py y test_tools_lvgl.py con los recursos definitivos. Faltan la transferencia y escucha en un Waveshare físico.
