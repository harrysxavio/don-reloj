# Don · diseño para aprobar

**Dirección aprobada: Meridiano con Cuentos de Sello.** Este documento conserva la guía original de diseño. Parte de Don 3.7.7 y del panel Waveshare AMOLED de 410 × 502 px. Los datos de las láminas son ejemplos; no se midió un PC real. La versión 3.7.8 incorpora esa combinación.

## La decisión de diseño

Hoy compiten la cara, la hora y tres botones en Inicio. Herramientas mezcla tarjetas con detalle y botones sin descripción; cuesta ver qué abrir primero. En Mi PC se tarda en asociar los procesos con sus cifras. En Cuentos el marco tiene más peso que la acción.

La propuesta conserva la personalidad de Don y simplifica la jerarquía: hora en Inicio, lista en Herramientas, medición en Mi PC y dibujo en Cuentos. Don conserva sombrero, traje y expresión seria; la ilustración se reinterpreta como tinta plana para no parecer un avatar genérico.

| Dirección | A qué se parece | Lo que ganamos | Lo que se cede |
|---|---|---|---|
| A · Meridiano | Un reloj editorial con buenos márgenes | Lectura rápida y una lista sobria para uso diario | La identidad del personaje queda más discreta |
| B · Instrumento | Un tablero analógico reinterpretado | Cifras fuertes y lectura inmediata de CPU y RAM | Se siente más técnico fuera de las herramientas |
| C · Sello | Un reloj de bolsillo con personalidad | Carácter propio y una biblioteca de cuentos cálida | Los títulos serif requieren más cuidado cuando son largos |

**Criterio recomendado:** arrancar con Meridiano, y llevar a Cuentos la calidez de Sello sin cambiar la navegación. No hacer tres interfaces en una; el color del cuento viene de la ilustración y las demás pantallas mantienen la misma gramática.

## Lenguaje visual

```yaml
colors:
  meridianoSurface: "#0C151C"
  meridianoText: "#EEF4F2"
  meridianoAction: "#A9DAC6"
  instrumentoSurface: "#0D100F"
  instrumentoText: "#F0F0E5"
  instrumentoAction: "#D6E796"
  selloSurface: "#181217"
  selloText: "#F6ECE2"
  selloAction: "#EDCBA3"
typography:
  body:
    fontFamily: "Lato"
    fontSize: 20px
    fontWeight: 400
  numeric:
    fontFamily: "DejaVu Sans Mono"
    fontSize: 18px
    fontWeight: 400
  editorialTitle:
    fontFamily: "Lato"
    fontSize: 30px
    fontWeight: 800
  classicTitle:
    fontFamily: "DejaVu Serif"
    fontSize: 30px
    fontWeight: 400
spacing:
  pageInset: 34px
  itemGap: 10px
  mainActionHeight: 68px
```

- Un fondo mate, un nivel de superficie y un acento principal. Sin degradados luminosos, sombras exageradas, piel fotorealista en la mascota ni cajas redondeadas por reflejo.
- Iconos de una familia y sin emojis como controles. El estado no depende solo del color. Los nombres van a la izquierda y las cifras alineadas a la derecha.
- Objetivos táctiles reales: 68 px para la acción primaria en los ejemplos; 56 como mínimo para controles secundarios. Para un niño, toda la ilustración de la liebre recibe el toque. Donde hay tres tazones se distinguen las tres zonas, sin exigir tocar un detalle diminuto.
- 410 × 502 son píxeles reales, no dp. Antes de implementar se comprueba alcance del pulgar, borde curvo, lectura física y targets de adulto/niño en el equipo.

## Navegación: conservar lo que ya aprendiste

1. Inicio muestra la hora de Chile, batería, Wi‑Fi, Don y **Nueva tarea**. Un botón de menú discreto ofrece entrada visible. Doble toque en Don abre su menú y triple toque mantiene Foco.
2. Izquierda: Mis prioridades. Derecha: Tareas. Arriba desde Inicio: Ajustes. Abajo desde Inicio: Cola. En las listas, deslizar hacia abajo pide sincronizar y muestra el estado de la copia.
3. Volver visible dentro de herramientas y cuentos, además del gesto de regreso. Ninguna acción necesaria exige memorizar un gesto. Cronómetro y temporizador conservan acceso en el menú rápido.
4. Menú principal agrupa Hoy, Herramientas y Más opciones. Dentro de Herramientas, Cuentos, Mi PC, Mando, Sonidos y Mi QR tienen nombres explícitos.

## Estados clave a diseñar después de elegir

| Área | Experiencia deseada |
|---|---|
| Dictado | Onda del micrófono mientras recibe audio, contador y Detener. Revisar, reenviar, reemplazar o escribir sin perder el borrador. Distinguir audio recibido, transcripción y envío a Sheets. |
| Tareas | Mostrar la copia microSD enseguida. Diferenciar guardada localmente, pendiente de confirmación y sincronizada. Título y descripción son protagonistas del detalle; estado y lápiz quedan abajo. |
| Foco | Solo tus prioridades del día, con fecha y contador de selección. El color distingue, pero «Alta», «Media» y «Baja» siguen escritos. Las hechas no aparecen en la lista habitual. |
| Mi PC | Inactivo → buscando por Bluetooth → en vivo (lectura 2 de 4) → medición terminada o sin conexión. La última cifra nunca simula estar en vivo. Mantener el botón Detener hasta que termine la sesión. |
| Cuentos | Imagen grande, gesto con efecto inmediato, una sola pista corta, «Sigue» separado de la ilustración y salida visible. Respeto del ritmo: no pasar de escena automáticamente ni esconder un botón detrás del sonido. |
| Ajustes | Secciones por intención (Pantalla y batería, Sonido y micrófono, Conexiones, Alertas). Wi-Fi: primero redes cercanas; SSID manual queda como alternativa. Pruebas visibles con resultado y opción para repetir. |
| Alertas | Identificar «Revisión de prioridades», «Evento próximo» y «Error» con título, icono y tono distintos. Aceptar, posponer o cerrar sin ir a otra pantalla. |
| Solo reloj | Hora y batería sobre fondo casi negro. Sin ondas, gráficos, red ni animación continua por esta vista. No asumir un cambio de autonomía sin medición física. |

## Movimiento

El arrastre empieza donde pones el dedo y el contenido lo acompaña cuanto sea seguro. Si no superas el umbral, vuelve a su posición. Las animaciones se reservan para confirmar cambios: llegada de datos y respuesta dentro del cuento. Sin animación continua de Don en Inicio. Mantener un modo sin deslizamiento o transiciones animadas como alternativa.

## Filtro de aprobación antes de programar

- Hora y estado de «Mi PC» legibles con una mirada a 35–45 cm.
- Medir, detener, salir de un cuento y volver sin apuntar a un icono minúsculo.
- En la siesta, el dedo puede tocar el dibujo fácilmente sin pasar de página.
- En Inicio, una acción primaria. En Dictado y Mi PC, no confundir un estado con un botón.
- Revisar textos acentuados, nombres largos, brillo bajo y en luz exterior. Validar contraste de todos los estados y targets en pantalla física.
- No tocar sincronización, credenciales, Apps Script, permisos Bluetooth, cola o microSD como efecto colateral del rediseño.

## Referencias de trabajo

- [Apple HIG · Designing for watchOS](https://developer.apple.com/design/human-interface-guidelines/designing-for-watchos): acciones breves y lectura de una mirada.
- [Android · Wear OS app quality](https://developer.android.com/develop/adaptive-apps/quality-guidelines/wear-app-quality): tamaño táctil como criterio, no conversión directa de dp a píxeles.
- [Android · Wear OS Design for wearables](https://developer.android.com/design/ui/wear/guides/get-started/design-for-wearables): jerarquía, lenguaje corto y una acción clara.
- [W3C · Contraste de texto](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html) y [contraste no textual](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html): objetivos de diseño, no una certificación.
- [Google Labs · formato DESIGN.md](https://github.com/google-labs-code/design.md): tokens que puede consumir un agente y el criterio humano que explica cómo aplicarlos.
- [Waveshare · ESP32-S3 Touch AMOLED 2.06](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06): panel de destino.
