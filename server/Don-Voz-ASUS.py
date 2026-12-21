#!/usr/bin/env python3
"""Extiende el piloto Don en el ASUS con dictado local y perfiles de glosario.

Colocar junto a Simulador-Don-ASUS.py. Usa el mismo SQLite, clave y puerto.
python3 Don-Voz-ASUS.py --verificar   comprueba el binario, modelo y glosario
python3 Don-Voz-ASUS.py --crear-glosario   crea glosario.json sin sobrescribir
python3 Don-Voz-ASUS.py   ejecuta el servicio normal en 127.0.0.1:8737
"""
import array
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
import wave
from urllib.parse import unquote

BASE_PATH = Path(__file__).with_name("Simulador-Don-ASUS.py")
SPEC = importlib.util.spec_from_file_location("don_piloto", BASE_PATH)
BASE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BASE)

ROOT = Path.home() / "don-reloj-backend"
WHISPER = ROOT / "whisper-v1.9.6"
CLI = WHISPER / "build/bin/whisper-cli"
MODEL = WHISPER / "models/ggml-base-q5_1.bin"
RATE = 16000
MAX_SECONDS = 30
MAX_BYTES = 44 + RATE * 2 * MAX_SECONDS + 1024
TIMEOUT = 80
LOCK = threading.Lock()
PROFILES = {
    "chile": {
        "pistas": ["al tiro", "pega", "lucas", "comuna", "RUT", "UF", "Ñuñoa", "Huechuraba"],
        "terminos": ["al tiro", "pega", "lucas", "comuna", "RUT", "RUN", "UF", "UTM", "IVA", "SII",
                     "Isapre", "Fonasa", "boleta de honorarios", "factura electrónica", "guía de despacho",
                     "orden de compra", "municipalidad", "patente", "permiso de circulación", "micro",
                     "metro", "once", "cachái", "fome", "bacán", "pololear", "feriado", "colación",
                     "Ñuñoa", "Huechuraba", "Vitacura", "La Reina", "Providencia", "Lo Barnechea",
                     "Quilicura", "Conchalí", "Recoleta", "Chicureo", "Santiago"],
    },
    "datos": {
        "pistas": ["Databricks", "Power Automate", "Power BI", "OneDrive", "SQL", "jobs",
                   "handling unit", "Apps Script", "Google Sheets"],
        "terminos": ["Databricks", "Power Automate", "Power BI", "OneDrive", "SQL", "jobs",
                     "handling unit", "Apps Script", "Google Sheets", "GitHub", "Azure DevOps",
                     "Git", "Python", "PySpark", "Spark SQL", "pandas", "Delta Lake", "Unity Catalog",
                     "lakehouse", "data warehouse", "pipeline", "workflow", "ETL", "ELT", "notebook",
                     "API", "endpoint", "webhook", "branch", "pull request", "merge", "commit",
                     "dashboard", "semantic model", "DAX", "Power Query", "refresh", "KPI", "SLA",
                     "percentil 95", "p95", "clientReferenceId", "business manifest", "master",
                     "sorter", "A-Scan", "tracking", "data quality", "staging", "productivo",
                     "sandbox", "QA", "CSV", "Parquet", "SQLite", "Tailscale", "Whisper", "ESP32",
                     "Waveshare", "n8n", "postman", "DER", "SDR", "integración de eventos", "logística", "marketplace"],
    },
    "obra": {
        "pistas": ["radier", "cubicación", "tabiquería", "enfierradura", "escantillón",
                   "rasante", "Revit", "BIM", "OGUC", "DOM"],
        "terminos": ["radier", "cubicación", "tabiquería", "enfierradura", "escantillón", "rasante",
                     "Revit", "BIM", "OGUC", "DOM", "LGUC", "CIP", "anteproyecto", "planta",
                     "corte", "elevación", "emplazamiento", "eje", "cota", "deslinde", "adosamiento",
                     "antejardín", "cabida", "constructibilidad", "ocupación de suelo", "metraje",
                     "especificaciones técnicas", "partida", "presupuesto", "acta de obra",
                     "recepción final", "permiso de edificación", "libro de obra", "ITO", "EETT",
                     "replanteo", "trazado", "fundación corrida", "zapata", "pilote", "sobrecimiento",
                     "moldaje", "hormigón armado", "losa", "viga", "pilar", "dintel", "albañilería",
                     "tensores", "malla electrosoldada", "anclaje", "mortero", "estuco", "afinamiento",
                     "yeso cartón", "placa OSB", "perfil galvanizado", "costanera", "cercha",
                     "cubierta", "canaleta", "bajante", "hojalatería", "fieltro asfáltico",
                     "impermeabilización", "aislación térmica", "puente térmico", "membrana",
                     "termopanel", "porcelanato", "fragüe", "enlucido", "junta de dilatación",
                     "revestimiento", "instalación sanitaria", "alcantarillado", "planta eléctrica",
                     "canalización", "empalme", "SEC", "AutoCAD", "SketchUp", "IFC", "LOD",
                     "planimetría", "as-built", "escáner láser", "partida alzada"],
    },
}


# Términos de uso general. Sin nombres privados, tablas, clientes ni credenciales.
EXTRA = {
    "chile": """a la rápida|a pata|a la vuelta|al lote|apurado|avísame|buena onda|caleta|carrete|chapita|charcha|chuta|cuático|dato|de una|de repente|dejar listo|en la tarde|en un rato|filete|finiquito|gamba|harto|hacer la previa|lata|listoco|mandante|mañana en la mañana|nada que ver|ni ahí|no más|no pesca|pagar a plazo|pechuga|piola|planilla|poh|pucha|quiero cachar|quedó pendiente|raja|redondear|región|reunión de coordinación|sacar la cuenta|se pasó|taco|tal cual|tinca|tirar la talla|toda la pega|vale|ya po|zonal|AFP|AFC|Previred|ChileAtiende|ClaveÚnica|Seremi|SERNAC|Tesorería|Dirección del Trabajo|días hábiles|permiso administrativo|licencia médica|caja de compensación|convenio marco|cotización|jornada laboral|sueldo líquido|imponible|padrón|tag|Santiago Centro|Las Condes|La Florida|Maipú|Pudahuel|Lo Prado|Estación Central|San Miguel|Puente Alto|Colina|Lampa|San Bernardo|Renca|Peñalolén|Macul|Vespucio|Costanera Norte|Autopista Central|Ruta 5""",
    "datos": """análisis exploratorio|modelo semántico|medida calculada|columna calculada|tabla de hechos|tabla de dimensiones|esquema estrella|esquema copo de nieve|dimensión degenerada|tabla calendario|granularidad|clave primaria|clave foránea|idempotencia|debounce|timeout|retry|backoff|log|logging|traceback|stack trace|excepción|latencia|throughput|tasa de error|observabilidad|telemetría|métrica|regresión|prueba unitaria|prueba de integración|prueba de aceptación|caso borde|baseline|p95 por destino|lead time|tiempo de tránsito|ventana móvil|foco operativo|alerta|bitácora|desviación|percentil|outlier|normalización|enriquecimiento de datos|reconciliación|corte de datos|deduplicación|filas duplicadas|fuga de datos|integridad referencial|data lineage|data catalog|data contract|data steward|data owner|data mesh|medallion architecture|bronze|silver|gold|upsert|merge into|insert overwrite|z-order|optimize|vacuum|deep clone|shallow clone|liquid clustering|change data feed|CDC|checkpoint|backfill|reproceso|snapshot|time travel|streaming|batch|microbatch|watermark|trigger|partition pruning|job cluster|SQL warehouse|serverless|compute|cluster|autoscaling|workflows|asset bundle|service principal|managed identity|grants|external location|mount|landing zone|parquet|JSON|NDJSON|YAML|TOML|regex|UTC|timestamp|unix epoch|America Santiago|coalesce|nullif|cast|try cast|case when|row number|dense rank|group by|having|window function|left join|inner join|anti join|cross join|CTE|subconsulta|vista materializada|tabla temporal|DataFrame|groupBy|selectExpr|explode|collect list|pyspark.sql|pyspark pandas|mypy|ruff|pytest|openpyxl|venv|pip|uv|virtualenv|FastAPI|Flask|Django|REST|GraphQL|gRPC|JSON Schema|OpenAPI|OpenTelemetry|Pydantic|ORM|SQLAlchemy|PostgreSQL|DuckDB|BigQuery|Snowflake|Redshift|Microsoft Fabric|Synapse|Delta Sharing|Azure Blob Storage|ADLS|Azure Data Factory|S3|Kubernetes|container|Docker Compose|GitHub Actions|CI/CD|dev container|VS Code|PowerShell|Bash|SSH|TLS|OAuth|OpenID Connect|RBAC|CORS|HTTP|HTTPS|SSE|WebSocket|Bearer|secreto|variable de entorno|pull request draft|code review|rebase|cherry-pick|squash|roll back|feature flag|merge conflict|unit test|fixture|smoke test|test de carga|deploy|monitoreo|schema evolution|dimensión lentamente cambiante|incremental refresh|gateway|row-level security|RLS|direct query|calculation group|M query|dataflow|workspace|dataset|lakehouse shortcut|Microsoft Lists|Outlook|Power Platform|conector premium|bucles|expresión de Power Automate|Power Automate Desktop|trigger HTTP|sharepoint|Apps Script web app|JSON payload|API Gateway|Home Assistant|Ollama|llama.cpp|GGUF|cuantización|transcripción|voz a texto|prompt|inferencia|contexto|token|modelo multilingüe|agente|límite de concurrencia|ASR|TTS|RAG""",
    "obra": """arquitectura comercial|habilitación de local|habilitación interior|habilitación retail|centro comercial|shopping center|mall|tienda ancla|local esquina|local en línea|isla comercial|kiosco|pop-up store|patio de comidas|food court|food hall|tienda piloto|tienda insignia|flagship store|local en obra gruesa|shell and core|base building|fit-out|tenant fit-out|tenant coordination|manual de habilitación|manual del locatario|reglamento de habilitación|entrega de local|punto de entrega|demarcación de local|levantamiento de local|habilitación llave en mano|entrega provisoria|white box|punch list|lista de observaciones|marcha blanca|apertura comercial|habilitación nocturna|faena nocturna|continuidad operativa|plan de etapas|cierre provisorio|cierre perimetral|mantención|zona de carga y descarga|módulo de atención|counter|mesón de caja|probador|back of house|front of house|área de ventas|bodega de apoyo|línea de fachada|fachada interior|vitrina|escaparate|cenefa|letrero retroiluminado|caja de luz|branding|wayfinding|señalética|visual merchandising|merchandising|góndola|exhibidor|mobiliario retail|mueble isla|cabecera de góndola|mampara|cortina metálica|cortina enrollable|portón seccional|roller|perfilería|quiebravista|lambrín|panel compuesto|fenólico|melamina|enchape|laminado de alta presión|HPL|sistema de anclaje|baremo|detalle de encuentro|módulo de cielo|cielo falso|cielo americano|cielo registrable|cielo suspendido|cielo modular|plenum|bandeja portacables|escotilla de registro|pasada de muro|shaft|montante|junta sísmica|sello cortafuego|puerta cortafuego|resistencia al fuego|carga combustible|sectorización|detección de incendio|central de incendio|rociador|sprinkler|red húmeda|red seca|gabinete de incendio|extintor|presurización de escala|vía de evacuación|salida de emergencia|ancho de evacuación|carga de ocupación|aforo|zona segura|iluminación de emergencia|letrero salida|accesibilidad universal|ruta accesible|pavimento podotáctil|huella táctil|rampa accesible|pasamanos|radio de giro|baño accesible|transferencia lateral|mesón accesible|pendiente longitudinal|pendiente transversal|peldaño|contrahuella|nariz de peldaño|baranda|ascensor|escalera mecánica|ascensor montacargas|escalera presurizada|climatización|HVAC|UTA|fan coil|VRF|difusor|rejilla de retorno|ducto|damper|extracción forzada|ventilación mecánica|renovación de aire|campana de extracción|ducto de grasa|trampa de grasa|presión estática|louver|presión diferencial|tablero general|tablero eléctrico|circuito dedicado|corrientes débiles|alimentador|protección diferencial|puesta a tierra|luminaria de riel|luminaria embutida|iluminación de acento|temperatura de color|índice de reproducción cromática|lux|lúmenes|TE1|TC6|memoria de cálculo|matriz de riesgos|previsión de cargas|agua potable|arranque|medidor|llave de paso|desagüe|sifón|sumidero|cámara de inspección|aguas lluvias|alcantarillado interior|coordinación de especialidades|interferencia|detección de interferencias|clash detection|BIM 360|Autodesk Construction Cloud|modelo federado|familia paramétrica|plano de detalle|planta de cielos|reflected ceiling plan|set de planos|revisión de planos|control de cambios|habitable|superficie útil|superficie construida|superficie arrendable|GLA|GBA|línea oficial|límite de propiedad|expediente municipal|certificado de informaciones previas|certificado de recepción|revisor independiente|patente comercial|resolución sanitaria|SEREMI de Salud|dirección de obras municipales|aviso de obra|cambio de destino|modificación de permiso|obra menor|copropiedad inmobiliaria|plan regulador comunal|informe de mitigación|factibilidad sanitaria|factibilidad eléctrica|ordenanza local|superficie computable|presupuesto por partidas|APU|análisis de precio unitario|gastos generales|utilidad|estado de pago|avance físico|avance financiero|carta Gantt|ruta crítica|plazo de entrega|permisología|long lead|compra anticipada|contratista|subcontrato|cotización comparativa|orden de cambio|RFI|submittal|ficha técnica|muestra física|mockup|protocolo de recepción|prueba de estanqueidad|puesta en marcha|commissioning|garantía|manual de operación|auditoría de obra|as built|retail design|asset handover""",
}
for name, extras in EXTRA.items():
    current = PROFILES[name]["terminos"]
    PROFILES[name]["terminos"] = list({x.casefold(): x for x in [*extras.split("|"), *current]}.values())

def glossary_file(db):
    return db.with_name("glosario.json")

def get_glossary(file):
    if not file.exists():
        return PROFILES
    if file.stat().st_size > 65536:
        raise ValueError("Glosario excede 64 KB")
    data = json.loads(file.read_text(encoding="utf-8"))
    if not isinstance(data, dict) or set(data) != set(PROFILES):
        raise ValueError("El glosario requiere los perfiles chile, datos y obra")
    for section in data.values():
        if not isinstance(section, dict) or set(section) != {"pistas", "terminos"}:
            raise ValueError("Cada perfil requiere dos listas: pistas y terminos")
        for field, max_items in (("pistas", 12), ("terminos", 500)):
            values = section[field]
            if not isinstance(values, list) or len(values) > max_items or any(
                not isinstance(x, str) or not x.strip() or len(x) > 55 or any(ord(c) < 32 for c in x) for x in values
            ):
                raise ValueError("Términos del glosario inválidos")
    return data

def get_prompt(db, profile, use_glossary, chosen=()):
    if not use_glossary:
        return ""
    data = get_glossary(glossary_file(db))
    words = (data["chile"]["pistas"][:3] + data[profile]["pistas"]) if profile != "chile" else data["chile"]["pistas"]
    if not isinstance(chosen, (list, tuple)) or len(chosen) > 4 or any(not isinstance(x,str) or len(x)>55 for x in chosen):
        raise BASE.Reject(400, "Puedes seleccionar hasta cuatro términos conocidos")
    available={x.casefold():x for x in data[profile]["terminos"]+data["chile"]["terminos"]}
    if any(x.casefold() not in available for x in chosen):
        raise BASE.Reject(400, "Elige los términos desde las sugerencias del glosario")
    words=[available[x.casefold()] for x in chosen]+words
    result=[]
    for word in dict.fromkeys(words):
        if len(", ".join(result+[word]))<=260:
            result.append(word)
    return ", ".join(result)

def valid_wav(data):
    if len(data) < 44 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise BASE.Reject(415, "Se requiere un audio WAV")
    try:
        with wave.open(io.BytesIO(data), "rb") as f:
            if (f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getcomptype()) != (1, 2, RATE, "NONE"):
                raise BASE.Reject(415, "El WAV debe ser mono, PCM 16 bits y 16 kHz")
            n = f.getnframes()
            if not RATE // 2 <= n <= RATE * MAX_SECONDS:
                raise BASE.Reject(422, "Graba entre medio segundo y 30 segundos")
            pcm = f.readframes(n)
            if len(pcm) != n * 2:
                raise BASE.Reject(422, "Grabación incompleta")
    except (wave.Error, EOFError, ValueError):
        raise BASE.Reject(415, "El archivo WAV es inválido")
    samples = array.array("h", pcm)
    if sys.byteorder != "little":
        samples.byteswap()
    if not any(abs(x) >= 120 for x in samples):
        raise BASE.Reject(422, "No se detectó voz o la grabación está demasiado baja")
    return n / RATE

def whisper_ready():
    return CLI.is_file() and os.access(CLI, os.X_OK) and MODEL.is_file() and MODEL.stat().st_size >= 50_000_000

def transcribe(data, db, profile, use_glossary, chosen=()):
    elapsed_audio = valid_wav(data)
    if not whisper_ready():
        raise BASE.Reject(503, "No encuentro Whisper Base en el ASUS")
    try:
        prompt = get_prompt(db, profile, use_glossary, chosen)
    except (ValueError, OSError):
        raise BASE.Reject(503, "El glosario no se pudo leer; prueba sin glosario")
    if not LOCK.acquire(blocking=False):
        raise BASE.Reject(429, "El ASUS está transcribiendo otro audio; intenta de nuevo")
    started = time.monotonic()
    try:
        with tempfile.TemporaryDirectory(prefix="don-voz-") as temp:
            src, out = Path(temp) / "audio.wav", Path(temp) / "resultado"
            src.write_bytes(data)
            command = [str(CLI), "-ng", "-t", "2", "-l", "es", "-m", str(MODEL), "-f", str(src), "-oj", "-of", str(out)]
            if prompt:
                command += ["--prompt", prompt]
            try:
                subprocess.run(command, check=True, timeout=TIMEOUT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                with out.with_suffix(".json").open(encoding="utf-8") as f:
                    payload = json.load(f)
                txt = " ".join(x["text"].strip() for x in payload["transcription"] if x["text"].strip())
            except subprocess.TimeoutExpired:
                raise BASE.Reject(504, "Whisper tardó demasiado; prueba una grabación más corta")
            except (OSError, subprocess.CalledProcessError, ValueError, TypeError, KeyError, AttributeError):
                raise BASE.Reject(502, "Whisper no pudo devolver la transcripción")
        if not txt:
            raise BASE.Reject(422, "No salió texto; prueba hablar más cerca del micrófono")
        return {"texto": txt, "segundos": round(time.monotonic()-started, 1),
                "audio_s": round(elapsed_audio, 1), "perfil": profile,
                "glosario": bool(prompt), "pistas": prompt, "modelo": "base-q5_1"}
    finally:
        LOCK.release()

WORKLET = b"""
class DonPCM extends AudioWorkletProcessor {
  constructor(){super();this.buf=new Float32Array(1024);this.pos=0;
    this.port.onmessage=()=>{
      if(this.pos)this.port.postMessage(this.buf.slice(0,this.pos));
      this.pos=0;this.port.postMessage('fin');
    };}
  process(inputs){
    const channel=inputs[0]?.[0];
    if(channel)for(const v of channel){
      this.buf[this.pos++]=v;
      if(this.pos===this.buf.length){this.port.postMessage(this.buf,[this.buf.buffer]);this.buf=new Float32Array(1024);this.pos=0;}
    }
    return true;
  }
}
registerProcessor('don-pcm',DonPCM);
"""

PANEL = """
<details id="voicePanel" style="margin:0 4px 12px">
<summary style="padding:12px 4px;color:var(--acid);cursor:pointer;font-weight:700">Dictar una tarea</summary>
<section aria-label="Grabador de voz" style="display:grid;gap:9px;padding:10px;border:1px solid var(--rim);border-radius:14px">
<div class="split"><label>Vocabulario<select id="vp"><option value="chile">Chile</option><option value="datos">Datos</option><option value="obra">Obra</option></select></label>
<label>Comparación<select id="vg"><option value="1">Con glosario</option><option value="0">Sin glosario</option></select></label></div>
<details><summary class="mut">Elegir términos de este audio (opcional)</summary>
<div class="row"><label style="flex:1">Busca un término<input id="vquery" list="voptions" autocomplete="off" maxlength="55"></label><button id="vadd" type="button">Agregar</button></div>
<datalist id="voptions"></datalist><div class="row" id="vchips" style="flex-wrap:wrap"></div></details>
<div class="row"><button id="vr" class="primary" type="button">Grabar</button><button id="vs" type="button" disabled>Detener</button><button id="vc" type="button" disabled>Descartar</button></div>
<meter id="vm" min="0" max="1" value="0" aria-label="Nivel del micrófono" style="width:100%"></meter>
<p id="vstatus" class="mut" aria-live="polite">Hasta 30 s. Nada se envía hasta que toques Transcribir.</p>
<audio id="vaudio" controls hidden style="width:100%"></audio>
<button id="vsend" type="button" disabled>Transcribir en el ASUS</button>
<p id="vcompare" class="mut" aria-live="polite"></p>
<div id="vresult" hidden><label>Texto editable<textarea id="vtext" rows="3"></textarea></label>
<div class="row" style="margin-top:8px;flex-wrap:wrap"><button id="vt" type="button">Usar como título</button><button id="vd" type="button">Usar como descripción</button></div></div>
</section></details>
"""
VOICE_JS = r"""
(() => {
const v = id => document.getElementById(id), status = msg => v('vstatus').textContent = msg;
const LIMIT = 30, OUT = 16000, validProfiles = ['chile','datos','obra'];
try { const p = localStorage.getItem('don.voice.profile'); if (validProfiles.includes(p)) v('vp').value=p; } catch {}
let glossary={}, chosen=[];
const options=()=>[...new Map([...(glossary.chile||[]),...(glossary[v('vp').value]||[])].map(x=>[x.toLocaleLowerCase('es-CL'),x])).values()];
function chips(){
 v('vchips').replaceChildren();
 for(const term of chosen){const b=document.createElement('button');b.type='button';b.textContent='Quitar '+term;b.onclick=()=>{chosen=chosen.filter(x=>x!==term);chips();};v('vchips').append(b);}
}
function optionsUI(){
 v('voptions').replaceChildren(...options().map(term=>{const op=document.createElement('option');op.value=term;return op;}));
}
v('voicePanel').addEventListener('toggle',async()=>{
 if(!v('voicePanel').open||Object.keys(glossary).length)return;
 try{const r=await fetch('/api/glosario',{cache:'no-store',credentials:'same-origin'});if(!r.ok)throw new Error();glossary=await r.json();optionsUI();}
 catch{v('vquery').placeholder='Catálogo no disponible';}
});
v('vadd').onclick=()=>{
 const q=v('vquery').value.trim().toLocaleLowerCase('es-CL'),term=options().find(x=>x.toLocaleLowerCase('es-CL')===q);
 if(!term){status('Elige un término de la lista de sugerencias.');return;}
 if(chosen.includes(term))return;
 if(chosen.length>=4){status('Elige hasta cuatro términos por audio.');return;}
 chosen.push(term);v('vquery').value='';chips();
};
v('vp').onchange = () => {chosen=[];chips();optionsUI();try {localStorage.setItem('don.voice.profile',v('vp').value)} catch {}};
let phase='idle', stream=null, ctx=null, source=null, node=null, parts=[], captured=0, sampleRate=0, blob=null, playerURL=null, timer=null, flush=null;
let peaks=0, lastPaint=0, request=null;
function setPhase(x){phase=x;v('vr').disabled=x!=='idle'&&x!=='ready';v('vs').disabled=x!=='recording';v('vc').disabled=x==='idle'||x==='starting';v('vsend').disabled=x!=='ready'||!blob;}
function stopTracks(s){s?.getTracks().forEach(t=>t.stop());}
function release(){
 clearTimeout(timer);clearTimeout(flush);timer=flush=null;
 source?.disconnect();node?.disconnect();if(node)node.port.onmessage=null;
 stopTracks(stream);ctx?.close().catch(()=>{});stream=ctx=source=node=null;v('vm').value=0;
}
function cleanAudio(){
 if(playerURL){URL.revokeObjectURL(playerURL);playerURL=null;}
 const a=v('vaudio');a.pause();a.removeAttribute('src');a.hidden=true;
 blob=null;v('vresult').hidden=true;v('vtext').value='';v('vcompare').textContent='';
}
function makeWav(blocks,total,rate){
 const src=new Float32Array(total);let off=0;for(const b of blocks){src.set(b,off);off+=b.length;}
 const size=Math.min(OUT*LIMIT,Math.floor(total*OUT/rate)), buf=new ArrayBuffer(44+size*2), d=new DataView(buf);
 const str=(at,s)=>{for(let i=0;i<s.length;i++)d.setUint8(at+i,s.charCodeAt(i));};
 const i16=(a,b)=>d.setUint16(a,b,true), i32=(a,b)=>d.setUint32(a,b,true);
 str(0,'RIFF');i32(4,36+size*2);str(8,'WAVE');str(12,'fmt ');i32(16,16);i16(20,1);i16(22,1);i32(24,OUT);i32(28,OUT*2);i16(32,2);i16(34,16);str(36,'data');i32(40,size*2);
 for(let i=0;i<size;i++){
   const lo=Math.floor(i*rate/OUT),hi=Math.min(total,Math.max(lo+1,Math.floor((i+1)*rate/OUT)));
   let sum=0;for(let j=lo;j<hi;j++)sum+=src[j];
   const x=Math.max(-1,Math.min(1,sum/(hi-lo)));d.setInt16(44+i*2,Math.round(x*(x<0?32768:32767)),true);
 }
 return new Blob([buf],{type:'audio/wav'});
}
function finish(){
 if(phase!=='stopping')return;
 release();
 if(captured/sampleRate<.5){parts=[];captured=0;setPhase('idle');status('La grabación fue muy corta. Intenta de nuevo.');return;}
 blob=makeWav(parts,captured,sampleRate);parts=[];captured=0;setPhase('ready');playerURL=URL.createObjectURL(blob);
 v('vaudio').src=playerURL;v('vaudio').hidden=false;
 status('Audio listo. Puedes escucharlo o enviarlo a Whisper.');
}
function stop(){
 if(phase!=='recording')return;
 setPhase('stopping');clearTimeout(timer);source?.disconnect();stopTracks(stream);
 node.port.postMessage('vaciar');flush=setTimeout(finish,320);
}
v('vs').onclick=stop;
v('vr').onclick=async()=>{
 if(!navigator.mediaDevices?.getUserMedia||!window.AudioContext){status('Abre Don por HTTPS en Chrome y permite el micrófono.');return;}
 cleanAudio();parts=[];captured=0;peaks=0;lastPaint=0;setPhase('starting');status('Solicitando acceso al micrófono…');
 try{
  ctx=new AudioContext();
  const ctxLocal=ctx;
  const resume=ctxLocal.resume();resume.catch(()=>{});
  const got=await navigator.mediaDevices.getUserMedia({audio:{channelCount:1,echoCancellation:true,noiseSuppression:true,autoGainControl:true},video:false});
  if(ctx!==ctxLocal){stopTracks(got);return}
  stream=got;
  await resume;
  await ctxLocal.audioWorklet.addModule('/voz-worklet.js');
  if(ctx!==ctxLocal)return;
  sampleRate=ctx.sampleRate;node=new AudioWorkletNode(ctx,'don-pcm',{channelCount:1,channelCountMode:'explicit'});source=ctx.createMediaStreamSource(stream);
  const silent=ctx.createGain();silent.gain.value=0;source.connect(node);node.connect(silent);silent.connect(ctx.destination);
  node.port.onmessage=({data})=>{
    if(data==='fin'){finish();return;}
    if(phase!=='recording'&&phase!=='stopping')return;
    const n=Math.max(0,Math.min(data.length,Math.round(sampleRate*LIMIT)-captured));
    if(n){const b=n===data.length?data:data.slice(0,n);parts.push(b);captured+=n;
      for(let i=0;i<n;i++)peaks=Math.max(peaks,Math.abs(b[i]));}
    const now=performance.now();
    if(phase==='recording'&&now-lastPaint>100){v('vm').value=Math.min(1,peaks*2);peaks=0;lastPaint=now;status('Grabando · '+Math.min(LIMIT,Math.floor(captured/sampleRate))+' s');}
    if(captured>=sampleRate*LIMIT)stop();
  };
  setPhase('recording');status('Grabando · 0 s');timer=setTimeout(stop,LIMIT*1000);
 }catch(e){release();parts=[];setPhase('idle');status(e.name==='NotAllowedError'?'Permite el micrófono para esta página en Chrome.':'No pude iniciar el micrófono. Vuelve a intentarlo en Chrome.');}
};
v('vc').onclick=()=>{
 request?.abort();request=null;release();cleanAudio();parts=[];setPhase('idle');status('Descartado. Puedes volver a grabar.');
};
v('vsend').onclick=async()=>{
 if(!blob||phase!=='ready')return;
 if(!s.online){status('Pulsa Reconectar antes de enviar el audio.');return;}
 const token=new AbortController();request=token;
 const fallback=setTimeout(()=>token.abort(),90000);
 setPhase('sending');status('Enviando audio al ASUS…');
 const sent=setTimeout(()=>{if(request===token)status('Esperando la transcripción del ASUS…')},550);
 try{
  const res=await fetch('/api/transcribir',{method:'POST',credentials:'same-origin',cache:'no-store',
   headers:{'Content-Type':'audio/wav','X-Don':'1','X-Don-Perfil':v('vp').value,'X-Don-Glosario':v('vg').value,'X-Don-Terminos':encodeURIComponent(JSON.stringify(chosen))},
   body:blob,signal:token.signal});
  const data=await res.json();
  if(request!==token)return;
  if(!res.ok||typeof data.texto!=='string')throw new Error(data.error||'No se recibió texto válido.');
  v('vtext').value=data.texto;v('vresult').hidden=false;
  v('vcompare').textContent=(data.glosario?'Con':'Sin')+' glosario · '+data.segundos+' s en el ASUS · '+data.audio_s+' s de audio.';
  status('Transcripción lista. Revísala antes de pasarla a la tarea.');
 }catch(e){if(request===token)status(e.name==='AbortError'?'Se agotó la espera. El audio sigue aquí para reintentar.':e.message||'No se pudo transcribir.');}
 finally{clearTimeout(sent);clearTimeout(fallback);if(request===token){request=null;setPhase('ready');}}
};
function use(part){
 const t=v('vtext').value.trim();if(!t){status('Primero revisa y completa el texto.');return;}
 const max=part==='title'?160:800;
 if(t.length>max){status(part==='title'?'El texto supera 160 caracteres. Acórtalo o úsalo como descripción.':'La descripción supera 800 caracteres. Acórtala antes de continuar.');return;}
 if(page!=='new'&&page!=='edit'){back=page;selected=null;setPage('new');}
 const field=document.forms.taskform.elements.namedItem(part);
 if(field.value.trim()&&field.value.trim()!==t&&!window.confirm('¿Reemplazar el texto que ya escribiste en este campo?'))return;
 field.value=t;v('voicePanel').open=false;field.scrollIntoView({block:'center'});field.focus();
}
v('vt').onclick=()=>use('title');v('vd').onclick=()=>use('desc');
window.addEventListener('pagehide',()=>{request?.abort();request=null;release();cleanAudio();parts=[];setPhase('idle');status('Toca Grabar cuando quieras dictar.');});
setPhase('idle');
})();
"""

def html_with_voice(html):
    page = html.decode("utf-8")
    a = "</header><section"
    b = "</script></body>"
    if page.count(a) != 1 or page.count(b) != 1 or "don.reloj.asus.v1" not in page:
        raise RuntimeError("Este complemento requiere el piloto ASUS compatible")
    page = page.replace(a, "</header>"+PANEL+"<section", 1)
    return page.replace(b, "</script>\n<script>"+VOICE_JS+b, 1).encode("utf-8")

def mount():
    BASE.HTML = html_with_voice(BASE.HTML)
    original = BASE.make_handler

    def make_handler(db, key):
        class VoiceHandler(original(db, key)):
            def send_header(self, name, value):
                if name == "Content-Security-Policy":
                    value = value.replace("script-src 'unsafe-inline'", "script-src 'self' 'unsafe-inline'; media-src blob:")
                return super().send_header(name, value)
            def do_GET(self):
                if self.path not in ("/voz-worklet.js", "/api/glosario"):
                    return super().do_GET()
                if not self.verify():
                    return
                if self.path == "/voz-worklet.js":
                    return self.send_content(200, WORKLET, "text/javascript; charset=utf-8")
                try:
                    glossary=get_glossary(glossary_file(db))
                except (ValueError,OSError):
                    return self.reply(503, {"error":"No pude leer el glosario editable"})
                self.reply(200, {k:s["terminos"] for k,s in glossary.items()})
            def do_POST(self):
                if self.path != "/api/transcribir":
                    return super().do_POST()
                if not self.verify():
                    self.close_connection = True
                    return
                if self.headers.get_content_type() != "audio/wav" or self.headers.get("X-Don") != "1":
                    return self.reply(415, {"error": "Solo se acepta WAV enviado desde Don"})
                p = self.headers.get("X-Don-Perfil", "chile")
                g = self.headers.get("X-Don-Glosario", "1")
                try:
                    if p not in PROFILES or g not in ("0", "1"):
                        raise BASE.Reject(400, "Perfil de voz inválido")
                    try:
                        size = int(self.headers.get("Content-Length", "0"))
                    except ValueError:
                        raise BASE.Reject(400, "Longitud de audio inválida")
                    if not 44 <= size <= MAX_BYTES:
                        raise BASE.Reject(413, "El audio supera el tamaño permitido")
                    if LOCK.locked():
                        raise BASE.Reject(429, "El ASUS está transcribiendo otro audio; intenta de nuevo")
                    raw_terms = self.headers.get("X-Don-Terminos","%5B%5D")
                    try:
                        if len(raw_terms)>1500:
                            raise ValueError
                        chosen=json.loads(unquote(raw_terms))
                    except (ValueError,RecursionError):
                        raise BASE.Reject(400, "Términos inválidos")
                    out = transcribe(self.rfile.read(size), db, p, g == "1", chosen)
                except BASE.Reject as e:
                    return self.reply(e.status, {"error": e.error})
                except TimeoutError:
                    return self.reply(408, {"error": "No terminó de llegar el audio"})
                self.reply(200, out)
        return VoiceHandler

    BASE.make_handler = make_handler

def main():
    if sys.argv[1:] in (["--verificar"], ["--crear-glosario"]):
        os.umask(0o077)
        file = BASE.DEFAULT_DIR / "glosario.json"
        if sys.argv[1:] == ["--crear-glosario"]:
            file.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
            try:
                with file.open("x", encoding="utf-8") as f:
                    json.dump(PROFILES, f, indent=2, ensure_ascii=False)
                    f.write("\n")
            except FileExistsError:
                pass
            print("Glosario editable:", file)
            return
        html_with_voice(BASE.HTML)
        data = get_glossary(file)
        if not whisper_ready():
            raise SystemExit(f"Falta el binario ejecutable {CLI} o el modelo {MODEL}")
        try:
            check = subprocess.run([str(CLI), "--help"], capture_output=True, text=True, timeout=8)
            help_text = check.stdout + check.stderr
            if any(flag not in help_text for flag in ("--output-json", "--output-file", "--prompt")):
                raise RuntimeError("No se reconocen las opciones del CLI")
        except (OSError, subprocess.TimeoutExpired, RuntimeError) as e:
            raise SystemExit(f"No pude verificar Whisper: {e}")
        print("Don Voz listo: Whisper Base, interfaz y",sum(len(x["terminos"]) for x in data.values()),"términos.")
        return
    mount()
    BASE.main()

if __name__ == "__main__":
    main()
