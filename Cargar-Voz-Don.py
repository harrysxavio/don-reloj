"""Copy the packaged story to Don's existing microSD through its USB port."""
import argparse
import os
import re
from pathlib import Path
import struct
import sys
import time
import zlib

ROOT=Path(__file__).resolve().parent
CHUNK=1024
STATUS_PREFIX=b"DVOICE "

def clips():
    manifest=(ROOT/"firmware/main/don_voice_manifest.inc").read_text(encoding="ascii")
    checks=re.findall(r"\{([0-9]+)u,0x([0-9a-f]{8})u\}",manifest)
    if len(checks)!=7:
        raise ValueError("El ZIP esta incompleto. Extrae el paquete entero.")
    result=[]
    for scene,(size,crc) in enumerate(checks,1):
        p=ROOT/"story-sd"/"Don"/"Voz"/f"{scene:02}.wav"
        data=p.read_bytes()
        if len(data)!=int(size) or zlib.crc32(data)!=int(crc,16):
            raise ValueError(f"{p.name} no coincide con el paquete de voz. Vuelve a extraer el ZIP.")
        frames=len(data)-44
        if not 2<=frames<=960000 or frames%2:
            raise ValueError("Formato de voz no compatible.")
        header=struct.pack("<4sI4s4sIHHIIHH4sI",b"RIFF",len(data)-8,b"WAVE",b"fmt ",16,
                           1,1,16000,32000,2,16,b"data",frames)
        if data[:44]!=header:
            raise ValueError("Formato de voz no compatible.")
        result.append(data)
    return result

def expected(port,label,seconds=10):
    end=time.monotonic()+seconds
    want=STATUS_PREFIX+label.encode("ascii")
    while time.monotonic()<end:
        line=port.readline(300).rstrip(b"\r\n")
        if line==want:
            return
        if line==b"DVOICE ERROR":
            raise ValueError("El reloj no pudo guardar la voz en la microSD.")
    raise ValueError(f"No llego la confirmacion {label}. Pulsa Copiar por USB en el reloj y reintenta.")

def transfer(port,voices,display=print):
    port.write(b"DONVOICE1")
    port.flush()
    expected(port,"READY",12)
    for i,d in enumerate(voices,1):
        expected(port,f"FILE {i}",12)
        for start in range(0,len(d),CHUNK):
            block=d[start:start+CHUNK]
            if port.write(block)!=len(block):
                raise ValueError("Se interrumpio la escritura al reloj.")
            received=start+len(block)
            if received<len(d):
                expected(port,f"ACK {received}",12)
        expected(port,f"SAVED {i}",12)
        display(f"Audio {i} de {len(voices)} verificado en el reloj.",flush=True)
    expected(port,"DONE",12)

def port_valid(name):
    return bool(re.fullmatch(r"COM[1-9][0-9]*|/dev/(?:tty(?:ACM|USB)[0-9]+|serial/by-id/[a-z0-9_.:+-]+)",name,re.I))

def main():
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument("--port",help="Puerto USB que ya uso el instalador.")
    opt=args.parse_args()
    import serial
    from serial.tools import list_ports
    voices=clips()
    candidates=[p.device for p in list_ports.comports() if p.vid==0x303A and p.pid==0x1001]
    default=candidates[0] if len(candidates)==1 else ("COM3" if os.name=="nt" else "/dev/ttyACM0")
    name=opt.port or (input(f"Puerto del Waveshare [{default}]: ").strip() or default)
    if not port_valid(name):
        raise ValueError("Indica el puerto USB, por ejemplo COM3 o /dev/ttyACM0.")
    if name.lower().startswith("com"):
        name=name.upper()
    print("Cierra Miniterm u otro monitor serie antes de abrir el puerto.")
    print("En el reloj toca dos veces a Don. Abre Herramientas > Tres cerditos > Copiar por USB.")
    input("Pulsa Enter cuando el reloj diga En el PC, abre Cargar-Voz-Don.py: ")
    with serial.Serial(port=None,baudrate=115200,timeout=0.5,write_timeout=8) as port:
        port.dtr=False
        port.rts=False
        port.port=name
        port.open()
        port.reset_input_buffer()
        transfer(port,voices)
    print("Listo: voz guardada. En el reloj pulsa Probar voz.",flush=True)

if __name__=="__main__":
    try:
        main()
    except (ValueError,OSError,ImportError,KeyboardInterrupt,EOFError) as failure:
        print(f"No se completo la copia: {failure}",file=sys.stderr)
        sys.exit(1)
