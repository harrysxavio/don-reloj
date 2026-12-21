# Instalar Don 3.7.10

## 1. Antes de conectar el reloj

- Placa exacta: [Waveshare ESP32-S3-Touch-AMOLED-2.06](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06), no 1.91 ni 1.8. Usa un USB de datos.
- Para instalar con cuentos, deja la microSD puesta y respáldala primero. Conserva tu paquete anterior y su binario **en privado**. Este instalador solo realiza respaldo automático específico de 3.4.4 si detecta su binario en el mismo build; no es un respaldo general del dispositivo.
- Abre el repositorio y toca **Code → Download ZIP**. En Windows abre Descargas, clic derecho → **Extraer todo**. Elige la carpeta extraída que contiene `Configurar-Don.py`. Para usar exactamente los comandos de abajo, déjala en `C:\Users\TU_USUARIO\Don\don-reloj`. No extraigas encima de un repositorio con cambios tuyos.
- Instala [ESP-IDF para Windows](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/get-started/windows-setup.html), selecciona **5.5.5**, y abre **Open IDF Terminal**. Usa la versión fijada para conservar el SDK, esptool y configuración compatibles.

## 2. Google Sheets (puedes conservar tu conexión)

Si Sheets funciona, **no republiques**: necesitarás la URL `/exec` y la clave que ya usas. Para empezar de cero:

1. Crea una hoja de Google Sheets con pestaña `Tareas`. En `B5:H5` pon exactamente: Nombre, Descripción, Prioridad, Responsable, Fecha de creación, Estado, ID (una cabecera por celda).
2. Ve a **Extensiones → Apps Script**. En `Code.gs` pega `Don-V2-Apps-Script.txt`. En **Configuración del proyecto → Propiedades de secuencia de comandos** agrega `DON_SHEET_ID` (solo el ID entre `/d/` y `/edit`) y `DON_GAS_TOKEN` (48 caracteres hexadecimales en minúsculas). Genera la clave localmente: `python -c "import secrets; print(secrets.token_hex(24))"`. No la pegues en el chat ni en GitHub.
3. **Implementar → Nueva implementación → Aplicación web**. Ejecutar como **Yo**, acceso **Cualquier usuario** cuando tu cuenta lo permita; el código exige token para todos los POST. No compartas la hoja públicamente. Si políticas de tu cuenta bloquean esa opción, no las eludas. Copia la URL que termina en `/exec`. Si editas una implementación ya usada, publica una nueva versión de esa misma implementación para conservar la URL.
4. En una hoja existente, revisa validaciones del estado. `prepararDon34()` es opcional: en una copia permite verificar si las listas desplegables antiguas requieren agregar «En curso».

## 3. Windows: probar, compilar y cargar

Conecta el Waveshare. Cierra Miniterm/monitores serie. En la terminal de **ESP-IDF 5.5.5**, usa:

```powershell
Set-Location "$HOME\Don\don-reloj"
idf.py --version
python -m serial.tools.list_ports -v
python .\Configurar-Don.py --solo-probar
```

Si tu carpeta se llama `don-reloj-main`, cambia solo esa parte. El comando de prueba pide la URL `/exec` y la clave. Debe decir `Apps Script respondio OK` y confirmar lectura. No escribe tareas ni toca el reloj. Puedes omitir la prueba separada para no introducir datos dos veces.

- **El reloj ya tuvo Don con la partición de aplicación en `0x10000`:** usa el primer bloque. El instalador solo reemplaza la aplicación. Es el caso normal para actualizar.
- **Instalación de fábrica en la placa exacta, respaldada:** usa el segundo bloque. Escribe también el arranque y la tabla de particiones. No lo uses si no sabes qué placa o particiones tienes. No uses ambos comandos.

```powershell
python .\Configurar-Don.py --con-cuentos
```

```powershell
python .\Configurar-Don.py --primera-instalacion --con-cuentos
```

Pega URL y clave en la terminal cuando las pida. La clave no se muestra. Si ya tienes un puente Don Voz, agrega `--configurar-voz` a **ese mismo comando** y pega la clave del puente (distinta de la de Sheets). Si no, deja esa opción fuera: puedes escribir tareas a mano. La versión pública no incluye el token, configuración ni programa del teléfono.

Selecciona el COM que apareció al conectar (no siempre COM3). Lee lo que va a escribir. Solo si coincide, escribe `SI` para actualizar o `INSTALAR` para primera vez. Espera `Hash of data verified` y el regreso a Inicio. La carga a 115200 sin stub puede tardar unos minutos. No quites cable ni cierres terminal.

En Linux/Raspberry, instala y activa ESP-IDF 5.5.5 (su `export.sh`), abre la misma carpeta, y usa `python3` en lugar de `python`. El puerto suele ser `/dev/ttyACM0`; verifica con `python3 -m serial.tools.list_ports -v`. Si el sistema niega acceso al puerto, revisa permisos del grupo serie de tu distribución antes de intentar flashear. No uses sudo para compilar.

## 4. Cuentos y primera comprobación

Con USB aún conectado: doble toque en Don → **Herramientas → Cuentos → Copiar por USB**. Cuando el reloj lo indique, presiona Enter en la terminal. Espera **47 archivos verificados**. En **Ajustes → Diagnóstico** verifica `Don V3.7.10`. Abre un cuento, toca el dibujo y pulsa **Sigue**.

Si solo falló la copia, **no reinstales el firmware**. Vuelve a pulsar **Copiar por USB** en el reloj, y ejecuta:

```powershell
python .\Cargar-Cuentos-Don.py
```

Alternativa: apaga el reloj, respalda la microSD con un lector, copia la carpeta `story-sd/Don` a la raíz de la tarjeta **combinando** carpetas, no formatees ni borres archivos ajenos. Expulsa la tarjeta en Windows y regrésala al reloj apagado. `Don/Voz` incluye siete clips opcionales; no forman parte de la copia estándar de 47 archivos.

## 5. Si no aparece el puerto

Cambia a un cable de datos conocido y conecta directo a otro USB. Compara la lista de puertos antes y después y cierra cualquier monitor serie. Si el manual de tu unidad confirma el modo de descarga, con BOOT apretado pulsa y suelta RESET, luego suelta BOOT, y vuelve a listar; el COM puede cambiar. No ejecutes `erase_flash`. Si se ve `Chip stopped responding` después de `Stub running`, no vuelvas a intentar con el stub: el instalador ya usa `--no-stub`. La configuración local y el binario contienen claves; no los publiques.
