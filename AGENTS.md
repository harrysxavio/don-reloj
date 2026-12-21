# Don Reloj: instrucciones para agentes

1. Lee README.md, docs/PROYECTO.md, docs/INSTALACION.md y docs/VALIDACION.md antes de tocar el firmware. Trabaja sobre el commit vigente de este repositorio, no sobre Rune-Boy, Pixel Night ni una copia de Windows.
2. Conserva ESP-IDF 5.5.5, target esp32s3, Waveshare Touch AMOLED 2.06, 410 × 502 y la tabla de particiones salvo migración explicada y aprobada. No flashees, borres flash ni escribas en Google Sheets con datos reales para validar sin una instrucción expresa.
3. Un cambio de UI se prueba a tamaño de reloj: botón tocable, gesto que empieza en el centro, salida de cada vista, sin interferencia con scroll, teclado, touchpad o grabación. Mantén hora, mascota Don, porcentaje de batería y estado de Wi-Fi. Una captura del simulador no equivale a firmware instalado.
4. No bloquees el hilo de interfaz por red/USB. No muestres «Guardado» sin confirmación. Conserva ID, cola en SD, reconciliación y orden de dependencias al reintentar; no repitas altas ni ocultes cambios pendientes. Una tarea escrita no puede desaparecer al editarla sin red.
5. No subas token, URL de despliegue real, SSID, datos de trabajo, archivos de voz personales, build configurado ni respaldos. Usa fixtures e inicia pruebas de Apps Script con una hoja desechable. Mantén licencias y créditos; no agregues medios de origen incierto.
6. Los cuentos y sus clips grandes van en microSD. Si cambian los recursos, actualiza su contrato en el firmware y en el cargador, verifica CRC y conserva compatibilidad o documenta migración.
7. En cada entrega indica commit, ruta para probar, pruebas ejecutadas con resultado y lo pendiente en placa. No declares integración funcional por un mock o un ZIP. No implementes el backlog como efecto colateral.

El código original del avatar está separado en `firmware/main/avatar_data/` sin cambiar sus datos. No edites hexadecimales a mano. Conserva nombres/rutas públicas de instaladores para no romper las instrucciones existentes.
