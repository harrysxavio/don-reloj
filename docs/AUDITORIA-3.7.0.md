# Don 3.7.0 · revisión de interfaz

La revisión comparó Don 3.6.6 y 3.7.0 con las vistas de LVGL a 410 × 502. No fue una prueba en el reloj físico. La captura anterior de Inicio reproduce el avatar y la hora; no es evidencia de sus botones. Los datos de demostración en las capturas no son datos del usuario.

| Paso | Lo observado | Cambio |
|---|---|---|
| 1. Inicio | Hora y personaje compartían la misma placa. Ajustes no tenía una entrada visible. | Personaje sobre un dial tenue, hora sobre fondo limpio, nueva tarea como acción principal y engranaje. La cola se puede abrir al tocar el contador. |
| 2. Ajustes → Volver | Los controles de red, audio y diagnóstico se mostraban juntos. Se volvía mediante gesto. | Tres grupos, controles alineados y botón Volver, además del gesto. |
| 3. Doble toque → Menú de Don | Dos acciones tenían idéntico énfasis y el menú no explicaba lo que había dentro. | Filas con título y descripción breve: foco, herramientas y más opciones. No se añadió un botón Apps en Inicio. |
| 4. Herramientas → Función → Volver | Los botones solo indicaban el nombre; Mando tenía énfasis aunque las otras herramientas fueran igual de relevantes. | Cuatro destinos del mismo nivel. Cada fila explica qué hace. Se comprobó la entrada a mando, cuento, sonidos y QR. |
| 5. Nueva tarea → Dictado | En pantallas con varias acciones, el progreso era solo texto y Volver/Descartar eran más pequeños. | Cinco marcas de avance y controles inferiores de 44 px. Se conserva el procesamiento en Android. |

## Validación

- Compilación ESP-IDF para el ESP32-S3. El paquete distribuido lleva fuentes, no un binario con configuración ajena.
- Pantallas LVGL con toques simulados y comprobación de límites y solapamiento de botones. También: detalle de tarea (lápiz, estado, guardar y volver), cronómetro, temporizador, narración, sonidos, cursor, micrófono y pantalla en reposo.
- Pendiente en hardware: legibilidad al sol, comodidad al deslizar en la muñeca, reconexión real y consumo medido. Esta versión no cambia los algoritmos de batería ni micrófono.
- Google Apps Script y el formato de la cola permanecen sin cambios. No instala Muse ni requiere registro en Muse.
