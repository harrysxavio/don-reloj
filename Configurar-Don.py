"""Configure, build, and flash Don locally using the installed ESP-IDF."""
import argparse
import getpass
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from urllib.error import URLError
from urllib.parse import urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener
import warnings

URL = ""
ROOT = Path(__file__).resolve().parent
FIRMWARE = ROOT / "firmware"
BUILD = FIRMWARE / "build"
APP_OFFSET = 0x10000
APP_344 = ROOT / "respaldo-local" / "Don-3.4.4-local.bin"

class GoogleRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        target = urlsplit(newurl)
        if (code not in (302, 303) or req.full_url != URL or target.scheme != "https"
                or target.netloc != "script.googleusercontent.com"):
            raise ValueError("Google no devolvio la respuesta esperada. Revisa el acceso Cualquier usuario.")
        return Request(newurl, method="GET")

def request(token, action, **fields):
    data = json.dumps({"action": action, "token": token, **fields}).encode()
    req = Request(URL, data=data, headers={"Content-Type": "application/json"}, method="POST")
    with build_opener(GoogleRedirect()).open(req, timeout=30) as res:
        reply = json.loads(res.read(16001))
    if not isinstance(reply, dict):
        raise ValueError("Apps Script devolvio una respuesta desconocida.")
    return reply

def ping(token):
    reply = request(token, "ping")
    if reply.get("ok") is not True:
        if reply.get("error") == "unauthorized":
            raise ValueError("Google rechazo la clave. Revisa DON_GAS_TOKEN en Apps Script.")
        raise ValueError("Apps Script no confirmo el acceso. Revisa que desplegaste el codigo nuevo.")

def deployment_url(value):
    value = value.strip()
    if not re.fullmatch(r"https://script\.google\.com/macros/s/[A-Za-z0-9_-]+/exec", value):
        raise ValueError("Usa la URL /exec de tu propia implementacion web de Apps Script.")
    return value

def secret(prompt):
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        value = getpass.getpass(prompt).strip()
    if not re.fullmatch(r"[0-9a-f]{48}", value):
        raise ValueError("La clave debe tener 48 caracteres hexadecimales en minusculas.")
    return value

def check_list(token):
    try:
        reply = request(token, "list", offset=0, limit=1, brief=True)
        if reply.get("ok") is True and isinstance(reply.get("tasks"), list):
            message = "Sheets: la implementacion publicada permite leer tareas."
            message += (" Foco diario detectado." if isinstance(reply.get("focus_today"),str)
                        else " Para activar el foco diario, publica la version nueva del mismo Apps Script.")
            message += (" Edicion de texto disponible." if reply.get("content_edit") is True
                        else " Publica Apps Script 3.4.2 para sincronizar el nombre y la descripcion.")
        elif reply.get("error") == "invalid_request":
            message = "Sheets: la version publicada no reconoce la lista. Se puede actualizar Don, pero habra que publicar Code.gs V2."
        elif reply.get("error") == "wrong_headers":
            message = "Sheets: revisa los encabezados de Tareas. Se puede actualizar Don Voz igual."
        else:
            message = "Sheets no confirmo la lista. Don mostrara el motivo en la pantalla."
    except (OSError,ValueError):
        message = "No se pudo verificar la lista desde el PC. La actualizacion de Don puede continuar."
    print(message, flush=True)

def application_path(build):
    cfg = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))
    offset, file = cfg["app"]["offset"], cfg["app"]["file"]
    if int(offset, 0) != APP_OFFSET:
        raise ValueError("La app no esta en 0x10000. No se va a flashear.")
    p = (build / file).resolve()
    if p.parent != build.resolve() or p.name != "don_waveshare.bin" or not p.is_file():
        raise ValueError("No se encontro el binario esperado de Don.")
    return p

def recheck_image(p, expected):
    data = p.read_bytes()
    if not (1_000_000 <= len(data) <= 8_388_608) or not data.startswith(b"\xe9") or expected not in data:
        raise ValueError("El binario no es la version esperada. No se modifico el reloj.")
    return data

def check_compiled_configuration(app, token, phone_token):
    image = recheck_image(app, b"Don V3.7.10")
    expected = (URL, token, phone_token)
    if any(value and value.encode("ascii") + b"\0" not in image for value in expected):
        raise ValueError("El binario no contiene la configuracion esperada. No se modifico el reloj.")

def backup_previous():
    image = BUILD / "don_waveshare.bin"
    if APP_344.exists() or not image.exists():
        return
    try:
        data = recheck_image(image, b"Don V3.4.4")
    except ValueError:
        return
    APP_344.parent.mkdir(parents=True, exist_ok=True)
    with APP_344.open("xb") as out:
        out.write(data)
    APP_344.with_suffix(".sha256").write_text(hashlib.sha256(data).hexdigest()+"\n", encoding="ascii")
    print("Respaldo local de 3.4.4 guardado. Contiene tu clave: no lo compartas.",flush=True)

def first_flash_args(app):
    build = app.parent
    cfg = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))
    expected = {"0x0":"bootloader/bootloader.bin", "0x8000":"partition_table/partition-table.bin",
                "0x10000":"don_waveshare.bin"}
    if cfg.get("flash_files") != expected or cfg.get("flash_settings") != {
            "flash_mode":"dio", "flash_size":"32MB", "flash_freq":"80m"}:
        raise ValueError("La configuracion no coincide con Waveshare AMOLED 2.06. No se va a flashear.")
    boot = build / expected["0x0"]
    partitions = build / expected["0x8000"]
    if not 0 < boot.stat().st_size <= 0x8000 or not 0 < partitions.stat().st_size <= 0x1000:
        raise ValueError("El arranque o la tabla no caben en su lugar. No se va a flashear.")
    if boot.read_bytes()[:1] != b"\xe9" or partitions.read_bytes()[:2] != b"\xaa\x50":
        raise ValueError("La imagen de arranque o la tabla no es valida.")
    return ["--flash_mode", "dio", "--flash_size", "32MB", "--flash_freq", "80m",
            "0x0", str(boot), "0x8000", str(partitions), "0x10000", str(app)]


def port_and_flash(app, verb, first=False):
    default = "COM3" if os.name=="nt" else "/dev/ttyACM0"
    port = input(f"Puerto del Waveshare [{default}]: ").strip() or default
    if not re.fullmatch(r"COM[1-9][0-9]*|/dev/(?:tty(?:ACM|USB)[0-9]+|serial/by-id/[a-z0-9_.:+-]+)",port,re.I):
        raise ValueError("Puerto incorrecto. Usa COM3 o /dev/ttyACM0, segun tu terminal.")
    if port.lower().startswith("com"):
        port=port.upper()
    if first:
        args = first_flash_args(app)
        print(f"Se reemplazara el arranque, la tabla de particiones y la app en {port}.")
        print("Solo para un Waveshare ESP32-S3 AMOLED 2.06 que nunca tuvo Don. Haz respaldo primero.")
        required = "INSTALAR"
    else:
        args = ["0x10000", str(app)]
        print(f"Se escribira solo la app de Don en {port}, direccion 0x10000.")
        required = "SI"
    if input(f"Escribe {required} para {verb}: ").strip().upper() != required:
        print("No se modifico el Waveshare.")
        return False
    subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port,
                    "-b", "115200", "--before", "default_reset", "--after", "hard_reset", "--no-stub",
                    "write_flash", "--no-compress", *args], cwd=FIRMWARE, check=True)
    return port

def main():
    global URL
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--solo-probar", action="store_true", help="Comprueba Apps Script sin escribir una fila.")
    parser.add_argument("--volver-344", action="store_true", help="Reinstala la copia local de Don 3.4.4; no borra ajustes.")
    parser.add_argument("--con-voz",action="store_true",help="Tras la carga, copia el cuento a la microSD por USB.")
    parser.add_argument("--con-cuentos",action="store_true",help="Actualiza Don y copia los tres cuentos a la microSD por USB.")
    parser.add_argument("--primera-instalacion",action="store_true",
                        help="Instala arranque, particiones y app; solo si el reloj nunca tuvo Don.")
    parser.add_argument("--url", help="URL /exec de tu Apps Script; tambien se puede pegar cuando se solicite.")
    parser.add_argument("--configurar-voz", action="store_true", help="Pide el token local del puente Don Voz (opcional).")
    args = parser.parse_args()
    if args.primera_instalacion and (args.solo_probar or args.volver_344):
        parser.error("--primera-instalacion no se puede combinar con esa opcion.")
    if sum((args.solo_probar,args.volver_344,args.con_voz,args.con_cuentos))>1:
        parser.error("Elige una sola opcion.")
    if args.volver_344:
        if not APP_344.is_file() or not APP_344.with_suffix(".sha256").is_file():
            raise ValueError("No hay copia local 3.4.4. Usa su ZIP anterior y Configurar-Don.py.")
        data = recheck_image(APP_344, b"Don V3.4.4")
        if hashlib.sha256(data).hexdigest() != APP_344.with_suffix(".sha256").read_text(encoding="ascii").strip():
            raise ValueError("La copia 3.4.4 no coincide con su sello. No se modifico el reloj.")
        if port_and_flash(APP_344, "volver a 3.4.4"):
            print("Copia 3.4.4 enviada. Confirma la version en Ajustes > Diagnostico.")
        return
    if args.con_cuentos:
        rc = subprocess.run([sys.executable,str(ROOT/"Cargar-Cuentos-Don.py"),"--solo-verificar"],cwd=ROOT,check=False)
        if rc.returncode:
            raise ValueError("Vuelve a extraer el ZIP completo. No se modifico el reloj.")
    idf = None
    if not args.solo_probar:
        idf_path = os.environ.get("IDF_PATH")
        if not idf_path:
            raise ValueError("Abre ESP-IDF Installation Manager > v5.5.5 > Open IDF Terminal.")
        idf = Path(idf_path) / "tools" / "idf.py"
        if not idf.is_file():
            raise ValueError("La terminal no tiene un ESP-IDF valido.")
        header = FIRMWARE / "main" / "don_config.h"
        if header.exists():
            raise ValueError("Ya hay un don_config.h en esta carpeta. Usa una copia nueva del ZIP.")
    URL = deployment_url(args.url or os.environ.get("DON_API_URL") or input("URL /exec de Apps Script: "))
    token = secret("Pega DON_GAS_TOKEN y pulsa Enter (no se muestra): ")
    ping(token)
    print("Apps Script respondio OK. No se escribio ninguna fila.", flush=True)
    check_list(token)
    if args.solo_probar:
        return
    backup_previous()
    phone_header = FIRMWARE / "main" / "don_phone_pairing.h"
    phone_created = False
    phone_token = None
    if args.configurar_voz:
        if phone_header.exists():
            raise ValueError("Ya existe don_phone_pairing.h local; no se reemplazara.")
        phone_token = secret("Pega el token de tu puente Don Voz (no se muestra): ")
        with phone_header.open("x", encoding="ascii") as out:
            out.write(f'#pragma once\n#define DON_PHONE_TOKEN "{phone_token}"\n')
        phone_created = True
    try:
        with header.open("x", encoding="ascii") as out:
            out.write(f'#pragma once\n#define DON_API_URL "{URL}"\n#define DON_TOKEN "{token}"\n')
    except OSError:
        if phone_created:
            phone_header.unlink(missing_ok=True)
        raise
    try:
        print("Compilando Don para el ESP32-S3. La primera compilacion puede tardar.", flush=True)
        subprocess.run([sys.executable, str(idf), "reconfigure", "build"], cwd=FIRMWARE, check=True)
    finally:
        header.unlink(missing_ok=True)
        if phone_created:
            phone_header.unlink(missing_ok=True)
    app = application_path(BUILD)
    check_compiled_configuration(app, token, phone_token)
    port=port_and_flash(app, "instalar Don" if args.primera_instalacion else "actualizar", first=args.primera_instalacion)
    if port:
        print("Don actualizado. No compartas build ni respaldo-local: contienen la clave.",flush=True)
        if args.con_cuentos:
            print("Espera a que Don vuelva a Inicio. No desconectes el cable.",flush=True)
            print("En el reloj: doble toque a Don > Herramientas > Cuentos > Copiar por USB.",flush=True)
            input("Cuando el reloj diga que continues en el PC, pulsa Enter aqui. ")
            rc=subprocess.run([sys.executable,str(ROOT/"Cargar-Cuentos-Don.py"),"--port",port],cwd=ROOT,check=False)
            if rc.returncode:
                print("Firmware actualizado. La copia quedo pendiente; no vuelvas a flashear.")
                print(r"En el reloj vuelve a pulsar Copiar por USB. En el PC ejecuta python .\Cargar-Cuentos-Don.py.")
                sys.exit(rc.returncode)
        elif args.con_voz:
            print("Espera a que el reloj vuelva a Inicio.",flush=True)
            rc=subprocess.run([sys.executable,str(ROOT/"Cargar-Voz-Don.py"),"--port",port],cwd=ROOT,check=False)
            if rc.returncode:
                print("El firmware ya se actualizo. Solo la copia de voz quedo pendiente.")
                print("Para repetir sin volver a flashear, ejecuta Cargar-Voz-Don.py.")
                sys.exit(rc.returncode)
        else:
            print(r"Para los cuentos nuevos usa Cuentos > Copiar por USB y python .\Cargar-Cuentos-Don.py.")

if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, TypeError, subprocess.CalledProcessError,
            getpass.GetPassWarning, KeyboardInterrupt, EOFError) as exc:
        if isinstance(exc, (getpass.GetPassWarning, KeyboardInterrupt, EOFError)):
            message = "Usa una terminal interactiva. El proceso se detuvo."
        elif isinstance(exc, subprocess.CalledProcessError):
            message = "Fallo la compilacion o la carga. Revisa las ultimas lineas de la terminal."
        elif isinstance(exc, (URLError, TimeoutError, json.JSONDecodeError)):
            message = "No se confirmo la conexion con Apps Script. Revisa Internet, el URL y el acceso."
        elif isinstance(exc, OSError):
            message = "No se pudo abrir un archivo del paquete o de ESP-IDF."
        else:
            message = str(exc)
        print(f"Don se detuvo: {message}", file=sys.stderr)
        sys.exit(1)

