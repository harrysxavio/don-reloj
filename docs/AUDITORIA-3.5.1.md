# Don 3.5.1: prueba de micrófono con escucha
- Ruta: Ajustes > Pruebas del reloj > Micrófono.
- Captura explícita de cuatro segundos con la onda real. Al acabar ofrece escuchar, volver a grabar o salir. No hay audio en vivo por el altavoz para evitar acople.
- La prueba usa el mismo ADC, ganancia, mezcla y formato que el dictado. No normaliza el nivel. El altavoz usa el volumen seleccionado.
- Las muestras existen solo en la memoria temporal. No se escriben en SD, NVS ni Google Sheets y no se pasan a Whisper. Al volver o repetir se descarta la toma.
- Pruebas: compilación ESP-IDF 5.5.5 para ESP32-S3; prueba de ida y vuelta con códec simulado para verificar PCM, cierre en fallo, volumen cero y cancelación; prueba de pantallas y toques de LVGL.
- Pendiente: grabación, escucha y calidad acústica en el Waveshare físico. El códec simulado no demuestra la fidelidad del micrófono o del altavoz.
- Este cambio no modifica el backend, las particiones ni el modelo de dictado. Para el resto de las funciones, consulta la auditoría 3.5.0.
