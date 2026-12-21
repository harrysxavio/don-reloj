# Don Voz: piloto ASUS

El complemento se instala junto a `Simulador-Don-ASUS.py` del piloto 47b7c54. Mantiene el mismo listener privado en Tailscale Serve, clave y base SQLite. No usa API externa, FFmpeg, Apps Script ni el micrófono del reloj. No ejecuta ni guarda tareas automáticamente. Sin secretos ni datos de trabajo en el repositorio.

## Activación en Ubuntu

1. Pon `Don-Voz-ASUS.py` de [la revisión d986f92](/harrysxavio/don-reloj/blob/d986f9223660ac5ecbb4b4928a2cb7ad51272c0b/server/Don-Voz-ASUS.py) junto al piloto, en `~/don-reloj-backend/piloto-simulador`.
2. En esa carpeta, `python3 Don-Voz-ASUS.py --verificar` comprueba el CLI de Whisper 1.9.6 y el modelo Base Q5 multilingüe. `python3 Don-Voz-ASUS.py --crear-glosario` materializa los perfiles editables en `glosario.json`, sin sobreescribir una edición anterior.
3. Crea `~/.config/systemd/user/don-simulador.service.d/50-don-voz.conf` con:

```ini
[Service]
ExecStart=
ExecStart=/usr/bin/python3 %h/don-reloj-backend/piloto-simulador/Don-Voz-ASUS.py
```

4. Ejecuta `systemctl --user daemon-reload` y `systemctl --user restart don-simulador.service`. Verifica `systemctl --user status don-simulador.service --no-pager`. Abre el mismo enlace HTTPS privado con Tailscale activado y recarga Chrome.

## Prueba

- Abre **Dictar una tarea**. Elige Chile, Datos u Obra. Puedes elegir hasta cuatro términos sugeridos para ese audio; no es necesario escoger términos para usar el perfil.
- Graba desde Chrome. **Detener** conserva la grabación para escucharla. **Transcribir en el ASUS** es lo único que la envía. El piloto admite entre 0,5 y 30 s.
- Compara la misma grabación con y sin glosario. Revisa marcas, nombres, números y tiempo. El texto es editable antes de pasarlo al título o a la descripción. Guardar sigue siendo un paso separado.
- Usa muestras no sensibles. Perfiles iniciales: 132 entradas de Chile, 309 de datos/programación, 353 de obra (arquitectura, habilitación comercial, retail, malls, instalaciones y normativa). Los términos son vocabulario, no asesoría normativa. `pistas` son las palabras de apoyo del perfil, `terminos` es el catálogo de sugerencias; no se manda el catálogo entero al modelo.
- El servidor admite una transcripción a la vez con dos hilos y borra sus temporales al terminar. La latencia con audio real y el permiso de micrófono del teléfono requieren una prueba en el entorno del usuario.

## Volver al piloto anterior

Mueve únicamente `50-don-voz.conf` fuera de la carpeta de overrides y repite `daemon-reload` y `restart`. Conserva `Simulador-Don-ASUS.py`, la base y el glosario. No uses `tailscale serve reset`: afectaría otros servicios.

Validación de la revisión: sintaxis Python/JavaScript, conversión PCM 48→16 kHz, API HTTP autenticada, selección de glosario y comparación A/B con transcriptor de prueba, límite de concurrencia, descarte de silencio y temporales, y ausencia de escritura automática en SQLite. No validado aún con un micrófono Android real.
