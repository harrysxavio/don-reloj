#!/usr/bin/env python3
"""Don Reloj: piloto táctil con SQLite real. Python 3; sin dependencias.

Ejecuta python3 Simulador-Don-ASUS.py desde el ASUS. Deja la consola abierta.
En otra conexión SSH revisa tailscale serve status y tailscale funnel status.
Si 9443 está libre y no expuesto, publica únicamente dentro de la tailnet:
  sudo tailscale serve --bg --https=9443 http://127.0.0.1:8737
Abre la URL que imprime Serve con Tailscale activado. Usuario HTTP: don.
La contraseña aparece en la consola la primera vez; --clave la vuelve a mostrar.
Al terminar, desactiva solo ese listener: sudo tailscale serve --https=9443 off
No usar en datos reales: piloto para un navegador activo a la vez, sin fusión de
ediciones concurrentes. Una base separada; no conecta con Sheets ni usa Whisper.
"""
import argparse
import base64
import datetime
import gzip
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import re
import secrets
import sqlite3
from zoneinfo import ZoneInfo

HTML = gzip.decompress(base64.b64decode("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"))
DEFAULT_DIR=Path.home()/"don-reloj-backend"/"piloto-simulador"
ID=re.compile(r"^[A-Za-z0-9_-]{1,80}$")
FIELDS={"id","title","desc","priority","owner","status","created","focusDate"}

class Reject(Exception):
    def __init__(self,status,error): self.status=status; self.error=error

def normalize(op):
    if not isinstance(op,dict) or not isinstance(op.get("id"),str) or not ID.fullmatch(op["id"]):
        raise Reject(400,"Operación inválida")
    t=op.get("task")
    if not isinstance(t,dict) or not set(t)<=FIELDS or not isinstance(t.get("id"),str) or not ID.fullmatch(t["id"]):
        raise Reject(400,"Tarea inválida")
    title=t.get("title"); desc=t.get("desc"); created=t.get("created")
    if not isinstance(title,str) or not 1<=len(title.strip())<=160 or not isinstance(desc,str) or len(desc)>800:
        raise Reject(400,"Título o descripción inválidos")
    if t.get("priority") not in ("high","medium","low") or t.get("owner") not in ("me","analyst") or t.get("status") not in ("pending","doing","done"):
        raise Reject(400,"Prioridad, responsable o estado inválido")
    if type(created) is not int or not 0<=created<=4102444800000:
        raise Reject(400,"Fecha de creación inválida")
    day=t.get("focusDate")
    if day is not None:
        try:
            if datetime.date.fromisoformat(day).isoformat()!=day: raise ValueError
        except (ValueError,TypeError):
            raise Reject(400,"Fecha de foco inválida")
        if t["owner"]!="me": raise Reject(400,"El foco es solo para mis tareas")
    t={**t,"title":title.strip(),"focusDate":day}
    return op["id"],t

def init(path):
    with sqlite3.connect(path) as c:
        c.executescript("""
        PRAGMA journal_mode=WAL;
        CREATE TABLE IF NOT EXISTS tasks(id TEXT PRIMARY KEY, payload TEXT NOT NULL, revision INTEGER NOT NULL);
        CREATE TABLE IF NOT EXISTS operations(id TEXT PRIMARY KEY, body TEXT NOT NULL);
        """)

def snapshot(c):
    rows=list(c.execute("SELECT payload,revision FROM tasks ORDER BY revision DESC"))
    return {"tasks":[json.loads(row[0]) for row in rows],"revision":rows[0][1] if rows else 0}

def apply(path,op):
    key,t=normalize(op)
    body=json.dumps(t,sort_keys=True,ensure_ascii=False)
    with sqlite3.connect(path,timeout=5) as c:
        c.execute("BEGIN IMMEDIATE")
        seen=c.execute("SELECT body FROM operations WHERE id=?",(key,)).fetchone()
        if seen and seen[0]!=body:
            raise Reject(409,"ID de operación reutilizado con otro contenido")
        if not seen:
            old=snapshot(c)
            day=datetime.datetime.now(ZoneInfo("America/Santiago")).date().isoformat()
            if t["focusDate"]==day and t["status"]!="done":
                others=sum(x["id"]!=t["id"] and x["focusDate"]==day and x["status"]!="done" and x["owner"]=="me" for x in old["tasks"])
                if others>=5: raise Reject(409,"Máximo de cinco prioridades para hoy")
            c.execute("INSERT INTO tasks VALUES(?,?,?) ON CONFLICT(id) DO UPDATE SET payload=excluded.payload,revision=excluded.revision",(t["id"],body,old["revision"]+1))
            c.execute("INSERT INTO operations VALUES(?,?)",(key,body))
        out={**snapshot(c),"confirmed":key}
    return out

def make_handler(path,key):
    auth="Basic "+base64.b64encode(("don:"+key).encode()).decode()
    class Handler(BaseHTTPRequestHandler):
        def setup(self):
            super().setup()
            self.connection.settimeout(10)
        def log_message(self,*args):
            pass
        def send_content(self,status,payload,kind,challenge=False):
            self.send_response(status)
            self.send_header("Content-Type",kind)
            self.send_header("Content-Length",str(len(payload)))
            self.send_header("Cache-Control","no-store")
            self.send_header("Referrer-Policy","no-referrer")
            self.send_header("X-Content-Type-Options","nosniff")
            self.send_header("Content-Security-Policy","default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'")
            if challenge: self.send_header("WWW-Authenticate",'Basic realm="Don ASUS", charset="UTF-8"')
            self.end_headers()
            self.wfile.write(payload)
        def reply(self,status,obj,challenge=False):
            self.send_content(status,json.dumps(obj,ensure_ascii=False).encode(),"application/json; charset=utf-8",challenge)
        def verify(self):
            hdr=self.headers.get("Authorization","").encode()
            if secrets.compare_digest(auth.encode(),hdr): return True
            self.reply(401,{"error":"Usa el usuario don y la clave del piloto"},True)
            return False
        def do_GET(self):
            if not self.verify(): return
            if self.path=="/":
                return self.send_content(200,HTML,"text/html; charset=utf-8")
            if self.path=="/api/tasks":
                with sqlite3.connect(path) as c: out=snapshot(c)
                return self.reply(200,out)
            self.reply(404,{"error":"No encontrado"})
        def do_POST(self):
            if not self.verify(): return
            if self.path!="/api/sync":
                return self.reply(404,{"error":"No encontrado"})
            if self.headers.get_content_type()!="application/json" or self.headers.get("X-Don")!="1":
                return self.reply(415,{"error":"Se requiere JSON de Don"})
            try:
                length=int(self.headers.get("Content-Length","0"))
                if not 1<=length<=8192: raise Reject(413,"Tamaño inválido")
                out=apply(path,json.loads(self.rfile.read(length)))
            except Reject as e: return self.reply(e.status,{"error":e.error})
            except (ValueError,UnicodeError,RecursionError): return self.reply(400,{"error":"JSON inválido"})
            except sqlite3.Error: return self.reply(503,{"error":"No se pudo confirmar SQLite"})
            self.reply(200,out)
    return Handler

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--directorio",type=Path,default=DEFAULT_DIR)
    p.add_argument("--puerto",type=int,default=8737)
    p.add_argument("--listar",action="store_true")
    p.add_argument("--clave",action="store_true")
    a=p.parse_args()
    os.umask(0o077)
    a.directorio.mkdir(parents=True,exist_ok=True,mode=0o700)
    db=a.directorio/"piloto.sqlite3"; secret=a.directorio/"clave"
    init(db)
    if a.listar:
        with sqlite3.connect(db) as c: print(json.dumps(snapshot(c),ensure_ascii=False,indent=2))
        return
    candidate=secrets.token_urlsafe(18)
    created=False
    try:
        with secret.open("x") as f: f.write(candidate+"\n")
        created=True
    except FileExistsError: pass
    key=secret.read_text().strip()
    if len(key)<24: raise SystemExit("Clave del piloto inválida; no se inició el servicio")
    if a.clave or created: print("Usuario: don | Clave del piloto:",key,flush=True)
    if a.clave: return
    with ThreadingHTTPServer(("127.0.0.1",a.puerto),make_handler(db,key)) as httpd:
        print(f"Don listo en http://127.0.0.1:{a.puerto} | SQLite: {db}",flush=True)
        try: httpd.serve_forever()
        except KeyboardInterrupt: pass

if __name__=="__main__": main()
