"""Local, explicitly configured launcher. Does not receive paths over Bluetooth."""
import asyncio
import json
import os
from pathlib import Path

PROFILE = Path(os.environ.get("LOCALAPPDATA", Path.home())) / "DonPC"
CONFIG = PROFILE / "excel.json"
NEEDS_SETUP, CONFIGURED, RUNNING, DONE, FAILED, LAUNCH_ERROR = range(1, 7)

def validate(value):
    if not isinstance(value, dict) or set(value) != {"script", "python", "cwd"}:
        raise ValueError("Configuracion de Excel no valida.")
    paths = [Path(value[k]).expanduser() for k in ("python","script","cwd")]
    exe, script, cwd = paths
    if not all(p.is_absolute() for p in paths):
        raise ValueError("Usa rutas completas.")
    if script.suffix.lower() != ".py" or not script.is_file():
        raise ValueError("Selecciona el archivo .py que ya usas.")
    if exe.name.lower() not in {"python.exe","python3.exe"} or not exe.is_file():
        raise ValueError("Selecciona el python.exe de VS Code.")
    if not cwd.is_dir():
        raise ValueError("La carpeta de trabajo no existe.")
    if os.name == "nt" and any(str(p).startswith("\\\\") for p in paths):
        raise ValueError("Usa la carpeta de OneDrive sincronizada en el PC, no una ruta de red.")
    return exe, script, cwd

def load(path=CONFIG):
    return validate(json.loads(path.read_text(encoding="utf-8")))

class ExcelJob:
    def __init__(self, config=CONFIG, process=asyncio.create_subprocess_exec):
        self.config, self.process = config, process
        self.current = None
        self.prev = None
        self.watcher = None
        self.launching = False

    async def request(self, run):
        if self.current is not None or self.launching:
            return RUNNING, 0
        if not run and self.prev:
            return self.prev
        try:
            exe, script, cwd = load(self.config)
        except (OSError, ValueError, TypeError):
            return NEEDS_SETUP, 0
        if not run:
            return CONFIGURED, 0
        self.launching = True
        try:
            # A fixed executable and a fixed local script. Never shell=True,
            # no interpolation, and no arguments supplied by the watch.
            print("Iniciando el script local de Excel...", flush=True)
            self.current = await self.process(str(exe), str(script), cwd=str(cwd),
                                             creationflags=0x200 if os.name=="nt" else 0)
        except (OSError, ValueError) as e:
            print(f"No se pudo iniciar: {e}", flush=True)
            self.prev = (LAUNCH_ERROR, 0)
            return self.prev
        finally:
            self.launching = False
        self.watcher = asyncio.create_task(self.finish(self.current))
        return RUNNING, 0

    async def finish(self, child):
        try:
            code = await child.wait()
        except OSError as e:
            print(f"No se pudo consultar el proceso: {e}", flush=True)
            self.prev = (LAUNCH_ERROR, 0)
        else:
            if code > 0x7fffffff:
                code -= 0x100000000  # Windows unsigned exit code -> signed on wire
            self.prev = (DONE if code == 0 else FAILED, code)
            print(f"Script de Excel terminado. Codigo de salida: {code}.", flush=True)
        finally:
            self.current = None

class WindowsLock:
    """Keep two relay windows from triggering two copies of a local job."""
    def __enter__(self):
        import msvcrt
        PROFILE.mkdir(exist_ok=True)
        self.file = (PROFILE / "relay.lock").open("a+b")
        try:
            self.file.seek(0)
            msvcrt.locking(self.file.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError:
            self.file.close()
            raise RuntimeError("Don PC ya esta abierto. Usa la otra ventana.") from None
        return self
    def __exit__(self,*exc):
        self.file.close()
