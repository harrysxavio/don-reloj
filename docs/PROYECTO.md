# Qué es Don y cómo se mantiene

Don es un asistente de bolsillo. El objetivo es anotar algo, saber si quedó guardado y volver a lo importante sin sacar el teléfono. Los cuentos y herramientas van detrás del doble toque a la mascota; no compiten con el reloj, las tareas ni las prioridades.

## Mapa del código

| Zona | Archivos y contratos |
| --- | --- |
| Interfaz | `firmware/main/main.c` enlaza pantallas, gestos y trabajo asíncrono. Las vistas están en `don_*_ui.inc`. Tema, avatar y visuales en `don_theme.h`, `don_avatar.c` y `don_meridiano_face.h`. |
| Placa y batería | `don_display.c`, `don_io.c`, `don_imu.c` y `don_clock_rtc.c`: pantalla/táctil, alimentación, audio, movimiento y RTC. PWR suspende la pantalla; BOOT corto alterna Solo reloj, que detiene red, avisos y herramientas; no es suspensión profunda. Hora Santiago con RTC y sincronización por red. |
| Tareas | `don_outbox.c`, `don_task_cache.c`, `don_sync.c`: pantalla muestra primero datos locales; envíos por orden y confirmación por ID. `Don-V2-Apps-Script.txt` valida, deduplica y persiste en la pestaña Tareas. Foco diario depende de fecha Santiago; no cambia la prioridad base. |
| Audio y dictado | `don_io.c`, `don_wav.c`, `don_wire.c`, `don_voice_draft.h`. Prueba local de micrófono/escucha sin teléfono. El dictado usa la puerta de enlace del Wi-Fi, por ejemplo el propio teléfono si comparte hotspot, con HTTP local puerto 8765 y `X-Don-Token`. Requiere un puente compatible: `GET /health`, `POST /voice/<id>/start` WAV, `GET /voice/<id>` para estado y `POST /voice/<id>/cancel`. No exponer este servicio a Internet. PicoTTS habla en el reloj; Whisper transcribe fuera de él. |
| Cuentos | `story-sd/Don/Cuentos/v376`, `don_books_manifest.inc`, `don_books_ui.inc`, `don_voice_usb.c`, `Cargar-Cuentos-Don.py`. El contenido va en SD, ruta y CRC deben coincidir. PicoTTS y el firmware no sustituyen el diseño de sonido de las historias. |
| Bluetooth | `don_ble_mando.c`, `don_pc_proto.h`, `Mi-PC/`. Mando y mousepad como HID; Mi PC requiere el puente Python en Windows. Solo mide al pedirlo, cada cinco segundos por una duración elegida, y luego se desconecta. El botón Excel usa únicamente el script configurado localmente; no presupone que tenga acceso a OneDrive o a rutas de trabajo. |
| Construcción | `firmware/sdkconfig` corresponde a ESP-IDF 5.5.5. `sdkconfig.defaults` y `dependencies.lock` se versionan. `partitions.csv` fija el layout. No usar `fullclean` sobre el único respaldo disponible. |

## UX y límites

Derecha: Tareas; izquierda: Mis prioridades; abajo en Inicio: cola; abajo en una lista: revalidar mostrando caché; doble toque a Don: herramientas. Usar botones amplios, salida visible donde el gesto no sea obvio y contraste alto. El dictado debe mostrar grabación, fin, envío y errores sin bloquear otras acciones; si falla, dejar escribir y reintentar. Mostrar P/C/H y nombre/descripción sin texto redundante.

Incluido en esta base: temporizadores, avisos, escaneo Wi-Fi, diagnóstico, cuentos, sonidos, gestos, mando, Mi PC y entrada Excel opcional. **Pendiente, no prometido:** Buscar teléfono (requiere un receptor Android y confirmación de sonido/vibración con pantalla bloqueada), el rediseño Pulso, Outlook/Power Automate extremo a extremo y servidor autónomo de IA. No basar cambios de tareas ni firmware en un demo de eventos.

## Dependencias y créditos

No se otorga una licencia global por publicar este repositorio. Conserva las condiciones de cada componente: avisos de PicoTTS/SVOX en `firmware/components/don_picotts/`, fuentes y Waveshare en `firmware/LICENSE-*`, y `CREDITOS-*.md` para el audio. El efecto del lobo atribuido en 3.7.2 es no comercial (CC BY-NC 4.0). No redistribuyas audios ni derivados en términos incompatibles.
