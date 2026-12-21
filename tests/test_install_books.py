"""Verify preflight happens before build/flash and no second flash on USB failure."""
import importlib.util
import os
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

p=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("installer",p/"Configurar-Don.py")
m=importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as name:
    temp=Path(name)
    m.ROOT=m.FIRMWARE=m.BUILD=temp
    (temp/"main").mkdir()
    (temp/"tools").mkdir()
    (temp/"tools"/"idf.py").touch()
    serial_app=temp/"don_waveshare.bin"
    serial_app.write_bytes(b"\xe9"+bytes(1_000_000)+b"Don V3.7.10\0https://script.google.com/macros/s/TEST/exec\0"+b"0"*48+b"\0")
    m.secret=lambda _: "0"*48
    m.ping=lambda _: None
    m.check_list=lambda _: None
    m.backup_previous=lambda: None
    m.application_path=lambda _: serial_app
    order=[]
    def flash(_,*args,**kwargs):
        order.append("flash")
        return "COM3"
    m.port_and_flash=flash
    def ask(message):
        assert "pulsa Enter" in message
        order.append("armed")
        return ""
    def external(preflight=0,copy=0):
        def run(argv,**kwargs):
            if "--solo-verificar" in argv:
                order.append("verify");return SimpleNamespace(returncode=preflight)
            if argv[-1]=="build":
                assert "DON_TOKEN" in (temp/"main"/"don_config.h").read_text()
                order.append("build");return SimpleNamespace(returncode=0)
            assert argv[-2:]==["--port","COM3"]
            assert not (temp/"main"/"don_config.h").exists()
            order.append("copy");return SimpleNamespace(returncode=copy)
        return run
    with patch.object(sys,"argv",["Configurar-Don.py","--con-cuentos","--url","https://script.google.com/macros/s/TEST/exec"]),patch.dict(os.environ,{"IDF_PATH":name}),patch("builtins.input",side_effect=ask):
        with patch.object(m.subprocess,"run",side_effect=external(preflight=1)):
            try:m.main()
            except ValueError as e:assert "No se modifico" in str(e)
            else:raise AssertionError("bad pack accepted")
        assert order==["verify"];order.clear()
        with patch.object(m.subprocess,"run",side_effect=external(copy=1)):
            try:m.main()
            except SystemExit as e:assert e.code==1
            else:raise AssertionError("failed copy reported as success")
        assert order==["verify","build","flash","armed","copy"];order.clear()
        with patch.object(m.subprocess,"run",side_effect=external()):
            m.main()
        assert order==["verify","build","flash","armed","copy"]
print("Combined installer preflight, progress, and recovery without reflash PASS")
