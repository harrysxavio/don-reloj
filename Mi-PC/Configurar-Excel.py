"""Select existing local files; does not import, execute or change the script."""
import json
import sys
from pathlib import Path
from don_excel import CONFIG, validate

def main():
    if sys.platform!="win32":
        raise RuntimeError("Configura la ruta en el PC Windows que ejecutara el script.")
    try:
        from tkinter import Tk, filedialog
        root=Tk();root.withdraw();root.attributes("-topmost", True)
    except Exception:  # Fall back to typed paths if Tk is missing or cannot open.
        root=None
    def choose(title, types):
        if root:
            return filedialog.askopenfilename(parent=root,title=title,filetypes=types)
        return input(title+" (ruta completa): ").strip().strip('"')
    print("Esta configuracion no ejecuta el script ni modifica los Excel.")
    while True:
        script=choose("Elige el script .py que ya usas", [("Script Python", "*.py")])
        if not script:
            print("Cancelado. No se cambio la configuracion.");return
        p=Path(script)
        candidate=next((d/".venv"/"Scripts"/"python.exe" for d in (p.parent,*p.parents[:3])
                        if (d/".venv"/"Scripts"/"python.exe").is_file()), None)
        if candidate:
            print(f"Encontre: {candidate}")
            use=input("Es el mismo Python que usa VS Code? [s/N]: ").strip().lower()
        else:
            use=""
        python=str(candidate) if use in ("s","si","sí") else choose(
            "Elige el python.exe que usa VS Code", [("Python", "python.exe"),("Todos", "*.*")])
        if not python:
            print("Cancelado. No se cambio la configuracion.");return
        print(f"Carpeta de trabajo sugerida: {p.parent}")
        custom=input("Si VS Code usa otra carpeta de trabajo, pega su ruta. Si no, pulsa Enter: ").strip().strip('"')
        settings={"script":script,"python":python,"cwd":custom or str(p.parent)}
        _, s, d=validate(settings)
        print(f"Script: {s}\nCarpeta de trabajo: {d}")
        if input("Escribe SI para guardar estas rutas (sin ejecutar): ").strip().upper()!="SI":
            print("No se cambio la configuracion.");return
        CONFIG.parent.mkdir(exist_ok=True)
        temp=CONFIG.with_suffix(".tmp")
        temp.write_text(json.dumps(settings,ensure_ascii=False,indent=2),encoding="utf-8")
        temp.replace(CONFIG)
        if root:root.destroy()
        print("Listo. Desde Don usa primero Ver estado. No se modifico ningun Excel.")
        return

if __name__=="__main__":
    try:main()
    except (OSError, ValueError, RuntimeError) as e:sys.exit(str(e))
