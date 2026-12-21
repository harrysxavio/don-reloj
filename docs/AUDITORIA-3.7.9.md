# Don 3.7.9 · Acción local de Excel

- Incorpora el rediseño Meridiano + biblioteca Sello. El comportamiento estándar de los cuentos, sincronización, dictado, teclado, mouse y medición de Mi PC permanece.
- Mi PC > Depurar Excel envía una orden identificada a un único PC autenticado. La ruta se selecciona una vez en Windows, junto al Python y carpeta de trabajo del proyecto. El botón Ver estado no ejecuta archivos. Ejecutar requiere confirmación explícita.
- El acompañante solo lanza python.exe con el .py preconfigurado localmente. No acepta rutas, texto, comandos ni argumentos desde el reloj. No usa shell. Si una ejecución iniciada por el acompañante sigue activa, no arranca otra. El reloj recibe «en marcha» y cierra el enlace; consulta el resultado por separado.
- Pruebas: compilación ESP-IDF 5.5.5, UI LVGL, codec de la conexión autenticada, consultas sin ejecución, bloqueo de ejecución doble, estados negativos y ejecución real de un subproceso inocuo de prueba. Se verificaron los 47 recursos de los cuentos y la cadencia de Mi PC.
- No se ejecutó el script real del Monitor, no se accedió a su carpeta y no se probó el enlace físico en Windows. No se validaron dependencias particulares o rutas del usuario.
