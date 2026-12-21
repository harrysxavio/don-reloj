# Don 3.7.3 — Cuentos en microSD

- Se conserva Tres cerditos y el resto de funciones. Ahora se abre desde Herramientas > Cuentos.
- Ricitos y Liebre leen títulos, ilustraciones y audios solo de Don/Cuentos en la tarjeta. El firmware no enlaza sus bytes de imagen o audio. Las ilustraciones se leen en el worker, usan PSRAM temporal (unos 96 KiB por escena) y se liberan con la pantalla. Los sonidos se leen en bloques de 256 bytes.
- Pruebas reproducibles: test_tools_lvgl.py con y sin DON_TEST_SD (ruta a la raíz del pack) y test_media_audio.py con DON_TEST_SD. Biblioteca, falta de tarjeta/archivos, salida durante la carga, tres tazones, contador de pasos, regreso a biblioteca, audio completo, truncado y cancelado. 
- Las posibles narraciones personales son opcionales y externas. El pack no redistribuye los extractos de Mundo Primaria. No incluye ninguna grabación narrada.
- Prueba física pendiente: instalar con USB, colocar tarjeta, abrir las dos historias y comprobar volumen, lectura de la tarjeta y gestos de salida.
