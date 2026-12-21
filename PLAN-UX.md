# Don 3.4: auditoría y plan de evolución

| Recorrido | Hallazgo en 3.3 | Cambio en 3.4 |
|---|---|---|
| Crear o editar sin Internet | Solo seis cambios en memoria interna. | Hasta 58 cambios en microSD y 6 internos. Copias alternas verificadas, UI local prioritaria y sincronización por ID. |
| Abrir tarea | El detalle omitía la descripción y dedicaba mucho espacio al estado. | Nombre y descripción desplazables. Selector P/C/H de 55×51 px, con texto además del color. |
| Volver del menú, Agenda y Ajustes | El regreso por gesto no era consistente y la lista podía perder su posición. | Swipe arriba contextual desde la cabecera y botón de regreso. Se preserva el desplazamiento del contenido y el gesto de sincronización. |
| Probar una alerta | El contador de reunión no indicaba cuánto faltaba para el aviso. | Aviso de revisión violeta en cinco segundos. La agenda muestra por separado «aviso en» y «reunión en». |
| Elegir qué hacer hoy | Prioridad alta mezclaba importancia con compromiso diario. | Hasta cinco tareas activas, fecha Santiago y borde amarillo. Separado de Alta/Media/Baja. |
| Fallos de Google | Una confirmación perdida podía parecer una tarea perdida. | Se conserva el cambio y su ID; panel de cola con estado, paginación, capacidad y último problema. |

**Mapa rápido:** Desde Inicio, derecha para Tareas, izquierda para Mis prioridades altas, arriba para Ajustes y abajo para Cola. Doble toque para el menú, triple para Foco. En subpantallas, desliza arriba desde la cabecera. En las listas también sirve el gesto horizontal inverso. Durante una captura activa, Detener y Cancelar protegen la grabación. El gesto no descarta el audio.

La vista previa se generó en LVGL con el código de pantalla de Don, a 410×502 px. No es una foto del dispositivo. Tacto, altavoz, batería y funcionamiento físico de SD se prueban en el reloj.

## Orden recomendado

1. **Estabilidad en el reloj.** Verificar reinicio con SD, pérdida de Wi‑Fi, recuperación, foco y tono. Medir tiempo de guardado local, tiempo de confirmación y demora visible en la lista.
2. **Alertas y energía.** Probar una jornada y medir consumo. El RTC PCF85063 permite explorar recuperación de hora sin red. Comprobar si y cómo puede despertar el reloj antes de prometer alarmas con pantalla apagada. Probar modo AMOLED tenue.
3. **Calendario de punta a punta.** Un flujo manual en Power Automate con una cita inventada. Enviar solo ID y hora UTC a un Apps Script separado, con credenciales independientes de Tareas. Don lee, muestra «Reunión en 30 min» y suena una sola vez. Repetir el mismo ID para probar que no se duplica. No pasar datos de Outlook laboral sin autorización de la empresa.
4. **UX y productividad.** Acceso visible a Foco junto con el gesto; filtros Yo / Analista / En curso; acción rápida Hecha con deshacer; estados de cola por tarea; teclado y gestos cortos. Después, evaluar un Pomodoro local.
5. **Hardware opcional.** Probar elevar la muñeca para despertar, con el IMU QMI8658. Medir falsos positivos y consumo. Mantener Wi‑Fi para sincronizar. No migrar a Bluetooth sin medir fiabilidad y mantenimiento con el Samsung.

Hardware: [Waveshare ESP32-S3 Touch AMOLED 2.06](https://www.waveshare.com/product/esp32-s3-touch-amoled-2.06.htm).
