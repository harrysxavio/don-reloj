# Validación y recuperación

## Pruebas locales sin reloj ni cuentas

Desde la raíz del repositorio, con Python 3 y Node:

```powershell
python Cargar-Cuentos-Don.py --solo-verificar
python tests/test_installer.py
python tests/test_install_books.py
node --test tests/test_task_text.gs.cjs
```

Los tests simulan instalación y no requieren COM, claves ni acceso a Sheets. Los tests LVGL tienen requisitos específicos descritos en su cabecera; no son una prueba de hardware. Nunca ejecutes el instalador de producción con credenciales en CI.

Para compilar firmware de diagnóstico **sin configuraciones personales**, confirma que no existan los headers ignorados `don_config.h` y `don_phone_pairing.h`. Desde la terminal ESP-IDF 5.5.5:

```powershell
Set-Location firmware
idf.py -B build-sin-claves build
```

El directorio local esperado es `firmware/build-sin-claves`: `don_waveshare.bin`, `bootloader/bootloader.bin`, `partition_table/partition-table.bin` y `flasher_args.json`. Esa imagen no conecta con tu Sheet ni habilita el dictado. Para uso diario, usa el instalador de la guía en una terminal local. No subas su salida configurada.

## Pasada en el Waveshare antes de dar por lista una versión

1. Placa y versión correctas en Diagnóstico; Inicio, hora, PWR y toque; Solo reloj con BOOT corto, volver y comprobar conexión.
2. Con una **hoja de prueba**: alta, edición, fecha y un solo ID. Apaga red, encola dos cambios, navega de vuelta, vuelve a conectar y confirma que se guarda una sola vez. Reinicia sin perder cola. Desliza abajo y verifica estados visibles de sincronización.
3. Ajustes: escaneo Wi-Fi, prueba de micrófono y vuelta a escuchar. Dictado con puente y luego con puente apagado: se ve el progreso; al fallar se puede cancelar o escribir. No basta con que el Wi-Fi esté azul.
4. Cuentos: verifica USB y abre los tres; audio al tocar, avance y salida. Usa volumen bajo al probar con niños. La microSD no contiene sistema operativo.
5. Mi PC, si se usa: 20 segundos deben dar cuatro muestras y cortar sin seguir consultando; valida desconexión y controles. Prueba Excel primero con un script inofensivo local sin documentos de producción.
6. Guarda commit/build, placa, resultados, y un clip si se cambia UX; no marques flasheado si solo hubo compilación. Para volver, usa el paquete anterior verificado y el procedimiento que corresponde a su tabla de particiones; `--volver-344` solo para el respaldo 3.4.4 validado por el instalador. No cargar un `.bin` desconocido ni borrar la flash.

En este repositorio las pruebas locales y la compilación no sustituyen la verificación de audio, Bluetooth, USB y Sheets en el equipo real.
