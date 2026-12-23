# Don IA: extracción fundamentada y foco diario

## Objetivo
Mantener el piloto privado en ASUS: SQLite es la fuente de verdad, Qwen local es una ayuda opcional. No requiere dependencias nuevas, nube, embeddings ni migración de datos. No cambia firmware, Tailscale ni Whisper.

## Decisiones
- La nota es información, no instrucciones del sistema. Qwen genera título y una cita literal breve de cada acción. Python verifica que la cita está en la nota original y deriva etiquetas conservadoras (Yo, Analista, alta/media/baja explícita). Ante evidencia ausente, compartida o ambigua deja campos por elegir. Si no se verifica la cita, presenta la nota original para revisión. No garantiza comprensión perfecta; el usuario sigue confirmando cada borrador.
- El foco usa la base real: excluye tareas hechas, del analista y ya marcadas hoy (America/Santiago); ordena por prioridad, en curso y antigüedad. Recupera hasta 6 candidatas, propone hasta 3 sin sobrepasar las 5 restantes permitidas; si hay menos, muestra menos. No inventa fechas de vencimiento ni estima duración.
- GET /api/ia/foco devuelve el contexto y propuesta por reglas en tiempo inmediato. POST /api/ia/foco inicia un trabajo opcional con Qwen; comparte el bloqueo de voz e IA. Se envían títulos y descripciones acotados, estado y prioridad; la salida es solo el orden de índices. Los índices inválidos/repetidos se descartan y las plazas restantes usan el orden por reglas. Los motivos visibles son datos verificables de SQLite, no texto alucinado.
- Ambos endpoints son autenticados y de solo lectura sobre las tareas. Revisar y elegir abre el detalle existente y permite marcar Hoy con el flujo de confirmación/cola existente. No se guarda por generar ni afinar.
- El tiempo se separa en carga de modelo y generación. Se conserva el proceso bajo demanda, sin RAM residente adicional. El rendimiento real debe medirse en ASUS; no se prometen segundos.

## Instalación
Desde el ASUS, en `~/don-reloj-backend/piloto-simulador`, descarga únicamente `server/Don-IA-ASUS.py` de la revisión `b82b8e3694a04f463f61c36ca08c5d6dedecce53` a un archivo temporal, comprueba con `python3 -m py_compile`, respalda el fichero anterior, reemplaza y reinicia `systemctl --user restart don-simulador.service`. Comprueba `systemctl --user is-active don-simulador.service` y recarga el HTTPS privado existente. No cambies los otros archivos ni publiques el puerto a Internet. Para rollback, restaura el respaldo de Don-IA-ASUS.py y reinicia el mismo servicio.

## Verificación
En un checkout, desde `server/`: `python3 test_don_ia.py`. Siete pruebas cubren el fallo observado, citas inventadas, negación, evidencia compartida, esquema compacto, recuperación SQLite y orden de índices. Se ejecutó además una prueba HTTP con SQLite temporal e inferencia simulada, autenticación, lectura sin cambios y guardado explícito, y prueba de callbacks JavaScript con DOM simulado. Chromium completo no estuvo disponible en el entorno de pruebas. No equivalen a inferencia real ni al reloj.

Aceptación en ASUS: Usar ejemplo -> Proponer tareas. Esperar 3: Databricks alta/Yo; indicadores prioridad por elegir/Analista; cubicación ambos por elegir. Registrar carga y generación. Foco -> Sugerir foco -> Afinar con IA -> Revisar y elegir: verificar orden, que no se modifique nada antes de marcar, y que al marcar se vea en Hoy. No transfiere ni elimina datos de prueba previos. Mantener el piloto separado del Sheets de producción. El RAG de documentos, seguimiento inteligente y el dispositivo físico son etapas posteriores.
