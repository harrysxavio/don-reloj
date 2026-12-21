# Don 3.6.4: cuento suave y control táctil del PC

- La conexión vive en Ajustes > Bluetooth. Solo tras conectarse ofrece Abrir controles. Presentación y Mousepad son pantallas separadas, sin emparejar/olvidar junto a Siguiente y Anterior.
- El mousepad interpreta posición relativa por Bluetooth LE; toque corto = clic izquierdo. Clic derecho tiene botón propio. Arrastre largo no hace clic ni cambia de pantalla si empezó dentro del recuadro. Volver, salir o apagar limpia el movimiento pendiente. No implementa arrastrar archivos ni rueda en la interfaz.
- El perfil HID autenticado agrega mouse sin retirar teclado. El PC sigue mostrando Don Mando. Si ya había vínculo, olvídalo una vez en reloj y Windows para que Windows cargue el perfil nuevo. Solo se emiten entradas con una acción táctil explícita.
- El cuento tiene cinco efectos más suaves exclusivos: dos oincs, dos soplos, puerta, ladrillo y cierre de caja musical. Los WAV de la narradora en microSD están igual. Los sonidos generales y el entrenamiento de gestos no cambiaron.
- Pruebas: interfaz LVGL con recorrido separación/configuración/presentación y puntero, taps y swipe reales simulados; umbral de movimiento; descriptor y bucle BLE; reproducción PCM de ambos juegos de efectos y narración; instalador app-only. Falta prueba de audio en altavoz y conexión con Windows físicos.
