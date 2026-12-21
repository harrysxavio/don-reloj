# Don Reloj

Don convierte un **Waveshare ESP32-S3-Touch-AMOLED-2.06** (410 × 502, flash de 32 MB, PSRAM de 8 MB) en un reloj de tareas, dictado, foco diario y herramientas de bolsillo. Esta es la base **3.7.10**, con la interfaz Meridiano/Sello y tres cuentos interactivos en microSD. No es Rune-Boy ni Pixel Night.

- **Para instalar:** [paso a paso para Windows, con alternativa Linux](docs/INSTALACION.md).
- **Para cambiar algo:** [AGENTS.md](AGENTS.md) y [arquitectura y alcance](docs/PROYECTO.md).
- **Para probar:** [validación y recuperación](docs/VALIDACION.md).
- **Código:** [firmware ESP-IDF](firmware/), [Apps Script](Don-V2-Apps-Script.txt), [recursos de la microSD](story-sd/Don/) y [puente opcional de Windows](Mi-PC/).

También puedes descargar el [binario de diagnóstico sin claves](artifacts/README.md). No sirve para dictar ni sincronizar Sheets.

El firmware de uso diario se **compila** con ESP-IDF 5.5.5 y se escribe en la **flash interna** por USB. La tarjeta guarda cuentos, caché y cola; no arranca el firmware. No uses esta compilación con otra placa de nombre parecido. No publiques configuraciones ni imágenes personalizadas: una compilación configurada puede contener claves.

**Estado:** Buscar teléfono y Pulso no están integrados. El dictado necesita el puente Don Voz; no corre Whisper en el reloj. El funcionamiento en una placa real y las integraciones con servicios externos requieren validación aparte.
