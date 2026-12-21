# Don 3.6.6: Solo reloj

- Pulsación breve con el reloj encendido: BOOT es GPIO0, entrada con pull-up y evento de flanco; antirrebote. No se toca el cargador de arranque. Doble pulsación espaciada entra/sale. Alternativas: Más opciones > Solo reloj y mantener presionada la hora para salir.
- Solo reloj muestra hora local y batería con brillo bajo. Apaga pantalla a los 15 segundos. PWR y táctil la despiertan. Sigue el reloj local sincronizado y el RTC existente. Aún no hay suspensión profunda.
- Apagado real de Wi-Fi con esp_wifi_stop, se cierra el enlace BLE y se duerme el sensor de movimiento. El modo no ejecuta avisos, reloj regresivo con sonido, dictado ni sincronización. Los trabajadores en segundo plano pasan a esperar; no se alteran credenciales o cola duradera. Al salir, se llama a reconectar con la red guardada y se reactiva la cola. Si Wi-Fi no inicia, la interfaz sale igualmente al modo normal sin conexión.
- Entrada protegida durante edición vocal/texto y otras operaciones sensibles. No hace falta tocar Termux, Apps Script, la SD o el emparejamiento.
- Verificación: ciclo de Wi-Fi con mocks ESP-IDF, reintentos, GPIO antirrebote y desbordamiento, horario de apagado, ausencia de alerta que despierte el modo y regreso offline con cola. Se compiló el target ESP32-S3. No medimos autonomía ni pulsación BOOT en el equipo físico aún.
- Próximos experimentos físicos: medir I2S tras audio y radio; probar menor frecuencia CPU solo en Solo reloj; verificar despertar por táctil y botón antes de suspensión ligera.
