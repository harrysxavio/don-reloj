# Foco contextual en Don
Código: `3a7cebe0664028ed7c2e4225b6266dd5f57d7b39`. El perfil personal real nunca se publica en el repositorio. Este documento describe el contrato genérico.

## Perfil local
Archivo UTF-8 JSON en `~/don-reloj-backend/conocimiento/personal/perfil-don.json`, privado (0600), editable por el dueño. Máximo 64 KiB. La IA recibe solo los criterios de los contextos detectados en cada tarea, no todo el archivo. Si se indexa la biblioteca, el perfil también se puede consultar seleccionando Personal. Los ámbitos no son control de cuentas; este sigue siendo un piloto para un solo usuario.

Ejemplo ficticio:
```json
{
  "version": 1,
  "contexts": [
    {"id": "datos", "label": "Analítica", "terms": ["SQL", "KPI"], "criterion": "Calidad de la información y desbloqueo de decisiones.", "background": ["Notas de contexto, no tareas ni compromisos vigentes."]}
  ]
}
```
Los IDs permitidos: datos, obra, tecnologia, proyectos, personal. Cada contexto contiene términos (máximo 100 de 2–80 caracteres), etiqueta y un criterio corto. Se conserva libremente información de fondo para consulta doméstica, pero el ranking utiliza el criterio acotado y coincidencias léxicas de título y descripción, sin embeddings. El perfil se relee en cada consulta; no requiere reiniciar para editar. Si falta o no es válido se emplean las reglas genéricas. No deben incluirse claves, credenciales ni documentos de terceros no autorizados.

## Decisión de prioridades
Solo tareas reales, pendientes o en curso asignadas a Yo, no ya marcadas Hoy. Se puede seleccionar Todas o un contexto; coincidencias heurísticas, no clasificación infalible. Las tareas sin contexto detectado permanecen visibles en Todas. Nunca reasigna a un tercero ni crea tareas a partir del perfil.

Banda primero: fecha explícita de vencimiento verificada (YYYY-MM-DD o DD/MM/YYYY junto a una expresión de plazo, vencida/hoy/mañana) y prioridad persistida. Dentro de banda, bloqueo mencionado, fecha explícita, estado y antigüedad. No se calculan plazos relativos ni se inventan fechas. Los motivos visibles son hechos de la tarea o señales marcadas como tales (p. ej. bloqueo mencionado). Qwen recibe un máximo de seis candidatas con datos limitados y sus criterios de contexto; reordena solamente dentro de grupos comparables y limita salida a IDs numéricos. Nunca cambia la prioridad persistida. Proponer hasta tres y respetar el máximo de cinco en Hoy. La acción Revisar y elegir → Poner en Hoy conserva el flujo de confirmación anterior.

## Pruebas y límites
Cinco pruebas específicas: filtrado y términos, fecha/plazo y bloqueo, respeto de banda, perfil inválido con fallback, contexto de modelo acotado. Siete pruebas previas de extracción y foco pasaron. HTTP temporal con SQLite e IA simulada: autenticación, selección de contexto, perfil privado leído desde HOME temporal y ausencia de escrituras. Se montaron cuatro scripts y se verificó su sintaxis. No se ha medido el nuevo ranking con Qwen en el ASUS ni en el reloj. Validar tras instalar: usuario abre Foco → Todas → Sugerir, verifica mensaje de perfil activo; selecciona Trabajo y comprueba tarea de Databricks si existe, luego refina con IA y comprueba coincidencia con vencimientos y prioridades explícitas. No crear datos de trabajo ficticios sin marcar como pruebas.

La memoria describe roles, proyectos y preferencias; no es una lista de tareas ni evidencia de reglas legales, contractuales o empresariales. Se requiere revisión humana para resultados y datos sensibles. Los cambios del perfil no se sincronizan por GitHub.
