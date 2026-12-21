"""Copia los tres cuentos a la microSD de Don por el cable USB."""
import argparse
import os
from pathlib import Path
import re
import struct
import sys
import time
import zlib

ROOT = Path(__file__).resolve().parent
MANIFEST = ROOT / "firmware" / "main" / "don_books_manifest.inc"
SD_FILES = ROOT / "story-sd" / "Don" / "Cuentos" / "v376"
CHUNK = 1024
BOOKS = {"cerditos": (1, 1, 1, 1, 1), "ricitos": (1, 3, 1, 1), "liebre": (1, 3, 1, 1)}
FILES = tuple(
    name for book, counts in BOOKS.items()
    for i, count in enumerate(counts, 1)
    for name in [f"{book}/{i:02d}.rgb"] +
    [f"{book}/{i:02d}{v}.{kind}" for v in "abc"[:count] for kind in ("rgb","wav")]
)


def validate(path, data):
    if path.endswith(".rgb"):
        if len(data) != 288 * 170 * 2:
            raise ValueError(f"Ilustracion incompleta: {path}.")
    elif path.endswith(".txt"):
        lines = data.decode("ascii").splitlines()
        if len(lines) != 3 or any(not s or len(s) > limit or not s.isprintable()
                                  for s, limit in zip(lines, (32, 80, 30))):
            raise ValueError(f"Texto incompatible: {path}.")
    else:
        size = len(data) - 44
        if not 2 <= size <= 256000 or size % 2:
            raise ValueError(f"Duracion de audio incompatible: {path}.")
        header = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", len(data)-8, b"WAVE",
                             b"fmt ", 16, 1, 1, 16000, 32000, 2, 16, b"data", size)
        if data[:44] != header:
            raise ValueError(f"Formato WAV incompatible: {path}.")


def assets(directory=SD_FILES):
    result = []
    for name in FILES:
        data = (directory / name).read_bytes()
        validate(name, data)
        result.append((name, data))
    return result


def manifest_source(items):
    return "".join(f'{{"{n}",{len(data)}u,0x{zlib.crc32(data):08x}u}},\n'
                   for n, data in items)


def package():
    items = assets()
    if MANIFEST.read_text(encoding="ascii") != manifest_source(items):
        raise ValueError("Los archivos no coinciden con la version del ZIP. Vuelve a extraerlo completo.")
    return items


def expect(port, label, timeout=15):
    until = time.monotonic() + timeout
    wanted = f"DBOOK {label}".encode("ascii")
    while time.monotonic() < until:
        status = port.readline(300).rstrip(b"\r\n")
        if status == wanted:
            return
        if status == b"DBOOK ERROR":
            raise ValueError("El reloj no pudo verificar la copia. La transferencia no se completo.")
    raise ValueError(f"No llego la confirmacion {label}. Pulsa Copiar por USB en el reloj y reintenta.")


def transfer(port, items, display=print):
    if port.write(b"DONBOOK2") != len(b"DONBOOK2"):
        raise ValueError("No se pudo iniciar la comunicacion USB.")
    port.flush()
    expect(port, "READY")
    for i, (name, data) in enumerate(items, 1):
        expect(port, f"FILE {i}")
        for start in range(0, len(data), CHUNK):
            block = data[start:start + CHUNK]
            if port.write(block) != len(block):
                raise ValueError("Se interrumpio la escritura al reloj.")
            received = start + len(block)
            if received < len(data):
                expect(port, f"ACK {received}")
        expect(port, f"STAGED {i}")
        display(f"{i}/{len(items)} verificados: {name}", flush=True)
    expect(port, "DONE", 35)


def port_valid(name):
    return bool(re.fullmatch(r"COM[1-9][0-9]*|/dev/(?:tty(?:ACM|USB)[0-9]+|serial/by-id/[a-z0-9_.:+-]+)", name, re.I))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--port", help="Puerto USB del Waveshare, por ejemplo COM3.")
    cli.add_argument("--solo-verificar", action="store_true", help="Revisa los archivos sin abrir el puerto USB.")
    cli.add_argument("--make-manifest", action="store_true", help=argparse.SUPPRESS)
    cli.add_argument("--from-directory", type=Path, default=SD_FILES, help=argparse.SUPPRESS)
    args = cli.parse_args()
    if args.make_manifest:
        MANIFEST.write_text(manifest_source(assets(args.from_directory)), encoding="ascii")
        return
    items = package()
    if args.solo_verificar:
        print(f"Paquete de cuentos verificado: {len(items)} archivos.", flush=True)
        return
    import serial
    from serial.tools import list_ports
    espressif = [p.device for p in list_ports.comports() if p.vid == 0x303A and p.pid == 0x1001]
    default = espressif[0] if len(espressif) == 1 else ("COM3" if os.name == "nt" else "/dev/ttyACM0")
    print("En Don: doble toque al personaje > Herramientas > Cuentos > Copiar por USB.")
    print("Deja la microSD puesta y el cable USB conectado. Cierra Miniterm.")
    name = args.port or (input(f"Pulsa Enter si el reloj ya esta listo en {default} (o escribe otro puerto): ").strip() or default)
    if not port_valid(name):
        raise ValueError("Indica el puerto USB, por ejemplo COM3.")
    if name.lower().startswith("com"):
        name = name.upper()
    with serial.Serial(port=None, baudrate=115200, timeout=0.4, write_timeout=8) as port:
        port.dtr = False
        port.rts = False
        port.port = name
        port.open()
        port.reset_input_buffer()
        transfer(port, items)
    print("Listo: los tres cuentos se guardaron en la microSD. Abrelos en Cuentos.", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, ImportError, KeyboardInterrupt, EOFError) as error:
        print(f"No se completo la copia: {error}", file=sys.stderr)
        sys.exit(1)
