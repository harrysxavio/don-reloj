# Don 3.7.5 — sonido actuado, sin locución sintética
- Se cambiaron los diez efectos de los dos cuentos de la microSD. Tres cerditos,
  archivos personales de voz, ajustes y funciones de Don no cambian.
- Los tazones se pueden tocar directamente en el dibujo o con sus botones.
- El modo USB usa la lista de 26 archivos con CRC y verificación de lectura.
  Pruebas locales: compilación ESP-IDF 5.5.5, navegación/tazones con LVGL,
  reproducción PCM real con salida simulada, copia USB C/Python sobre pipes
  y confirmación de que las ilustraciones y sonidos nuevos no están en la app.
  Pendiente la prueba en Waveshare físico.
