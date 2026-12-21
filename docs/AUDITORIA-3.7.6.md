# Don 3.7.6: cuentos que responden al toque

- Tres historias, 13 escenas y 17 reacciones. Los efectos tienen una causa visible: bandera, puerta, caparazón, tazones, casas, cama, cinta o personajes. En la siesta no hay temporizador que apure al niño; tras el tercer paso puede empezar la escena de nuevo.
- 30 ilustraciones originales (288 × 170 RGB565) y 17 WAV PCM16 mono (16 kHz), 47 archivos de microSD. Se guardan en un directorio nuevo. Los audios antiguos y archivos de tareas no se sobrescriben.
- Trabajo en el dispositivo: lectura de la escena fuera del hilo gráfico, memoria PSRAM acotada a cuatro poses por página (391.680 bytes de píxeles), visual inmediata al tocar, audio transmitido por bloques. Al salir, se cancela el sonido y se libera la escena.
- Validaciones en computadora: ESP-IDF 5.5.5; LVGL real con los 17 toques, pasos de siesta y repetición; los WAV reproducidos por el motor real y casos de archivos truncados o faltantes; copia con el protocolo C/Python, verificación CRC y restauración tras fallo; el instalador verifica los archivos antes de flashear.
- No se probó un reloj físico. Luego de instalar, prueba un toque en cada cuento y verifica volumen, lectura de la microSD y capacidad de volver al menú.
