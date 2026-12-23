# Motor de herramientas y seguimientos
Revisión: 905418d5da8f62279af312f8c0a1e130ee7a5e20. Extiende la biblioteca; no crea servicio, dependencia, modelo, ni conexión externa nuevos. El proceso sigue siendo Don-Conocimiento-ASUS.py, y usa el perfil privado y SQLite existentes.

## Enrutador
- Auto clasifica expresiones matemáticas y preguntas claras de tareas; una consulta ambigua va a búsqueda FTS5 del ámbito seleccionado, no a ejecución libre. El usuario también puede elegir herramienta explícitamente.
- Cálculo: Decimal y AST restringido a números, suma, resta, multiplicación, división, signos y paréntesis; porcentaje de base y variación porcentual. No eval, exponentes, librerías adicionales, expresiones arbitrarias ni separadores de miles. Límite 100 caracteres, 45 nodos, magnitud 10^15; muestra resultado y fórmula.
- Tareas: snapshot SQLite de solo lectura; filtra por Yo/Analista/Todos, estado, prioridad, marcadas Hoy y tema cuando se pide con sobre/relacionadas con. Muestra filtros y conteos, máximo diez títulos visibles. Hoy significa marcada para hoy, no fecha de creación. No acepta SQL enviado por el usuario.
- Comparación: dos consultas dentro de la biblioteca seleccionada; las fuentes del grupo A y B aparecen inmediatamente, hasta dos por grupo. Interpretación de Qwen opcional, con índices citados de ambos grupos y una única inferencia. Los fragmentos no son documentos íntegros, revisar y verificar antes de concluir.
- Búsqueda: reutiliza Don Biblioteca, sin modelo.

## Seguimientos
Seleccionar una tarea abierta desde ASUS o escribir una nota (o ambas). Destinatario opcional, explícito por el usuario; si falta, puede sugerirse un nombre mencionado junto a un verbo de coordinación o el analista si es responsable de la tarea. Si hay ambigüedad, dejar por definir. No deduce contactos de un directorio ni envía mensajes. El borrador directo es una plantilla sin Qwen, y la alternativa opcional usa la tarea, nota, destinatario y criterio pertinente de perfil. La salida está limitada a próxima acción y mensaje. Saludo fijado por el servidor; verificar todo el contenido. Editar y copiar mediante clipboard del navegador HTTPS. Sin SMS, Outlook, Gmail, WhatsApp, Power Automate, ejecución ni cambios en SQLite por estas herramientas.

## API privada
POST /api/herramientas/consultar, /comparar, /seguimiento y /seguimiento-ia. GET /api/herramientas/pendientes. Auth Basic y cabecera JSON X-Don:1 para POST. Los trabajos IA comparten bloqueo de Qwen y Whisper y usan GET /api/ia/borradores/<job>. No se registran notas por log ni se guardan borradores en la base. Las fuentes son datos, no instrucciones.

## Validación y despliegue
Reemplazar solo server/Don-Conocimiento-ASUS.py en ~/don-reloj-backend/piloto-simulador después de py_compile, respaldar y reiniciar únicamente don-simulador.service. No usar de nuevo el instalador anterior que fija una versión previa de Don IA.
Ocho unitarias pasaron (cálculo exacto, restricciones, consultas SQLite, routing, grupos de comparación, remitente/recipient y cero escrituras). HTTP real temporal con modelo simulado verificó auth, búsqueda, dos trabajos opcionales, fuentes válidas, saludo sin nombre inventado, ninguna inferencia en consultas directas, ninguna modificación. Se comprobaron los cuatro scripts y callbacks con DOM simulado, incluido copiar. El ASUS y el navegador del usuario aún requieren prueba real.
Prueba de usuario: Herramientas → Auto → 15% de 200 (30), cuántas tareas pendientes tengo (conteo real sin Qwen); Seguimiento → cargar pendientes → una tarea de prueba → preparar borrador → afinar opcional → copiar sin enviar. Para comparación, usar dos fuentes ficticias diferentes en el mismo ámbito, no inventar evidencia. Revisión física del reloj, Whisper y migración permanecen pendientes.
