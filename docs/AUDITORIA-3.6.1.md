# Don 3.6.1: copia de narración a microSD por USB

- Los siete WAV del cuento y su muestra vienen en el ZIP, no en la imagen de la app. Don abre 01–07 desde /Don/Voz de la microSD; deja intacta la carpeta anterior /Don/Cerditos. No se incluye ningún modelo de voz.
- En Apps > Tres cerditos > Copiar por USB se habilita temporalmente la entrada. El instalador con --con-voz flashea la app y abre después el copiador. Se puede repetir solo la copia con Cargar-Voz-Don.py. Admite COM de Windows y /dev/ttyACM* o /dev/ttyUSB* en Raspberry/Linux.
- El copiador verifica formato y CRC32 de las siete pistas. El receptor limita la escritura a esos siete nombres y valida CRC antes de reemplazar cada archivo. Una copia corrupta se rechaza sin sobrescribir la pista anterior. No usa un endpoint de red ni cambia el acceso a Sheets.
- El ensayo incluye código C del reloj y cliente Python real comunicándose por tuberías, bytes iguales al original, rechazo de corrupción y preservación de otros archivos. Se compiló para ESP32-S3 y se probó la interfaz en LVGL. No se probó una transferencia física por COM en Windows o Raspberry.
- Plan B: copia manual de story-sd/Don a la raíz de la tarjeta. El firmware no necesita reinstalarse para el plan B si ya es 3.6.1.
