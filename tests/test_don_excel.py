"""Launch the configured program with fake subprocesses; never edit spreadsheets."""
import asyncio
import json
import sys
import tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"Mi-PC"))
import don_excel as m

class Child:
    def __init__(self):self.promise=asyncio.Event();self.code=0
    async def wait(self):
        await self.promise.wait()
        return self.code
async def main():
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)
        config=path/"excel.json"
        calls=[];child=Child()
        async def process(*args, **kwargs):
            calls.append((args,kwargs));return child
        j=m.ExcelJob(config,process)
        assert await j.request(False)==(m.NEEDS_SETUP,0) and not calls
        dummy=path/"Python.exe";dummy.touch()
        s=path/"Está tal cual & así.py";s.write_text("# no ejecutar")
        config.write_text(json.dumps({"python":str(dummy),"script":str(s),"cwd":str(path)}))
        assert await j.request(False)==(m.CONFIGURED,0) and not calls
        assert await j.request(True)==(m.RUNNING,0) and len(calls)==1
        args, kwargs=calls[0]
        assert args==(str(dummy),str(s)) and kwargs["cwd"]==str(path) and "shell" not in kwargs
        assert await j.request(False)==(m.RUNNING,0)
        assert await j.request(True)==(m.RUNNING,0) and len(calls)==1
        child.code=9;child.promise.set();await j.watcher
        assert await j.request(False)==(m.FAILED,9) and len(calls)==1
        child=Child();await j.request(True);child.promise.set();await j.watcher
        assert await j.request(False)==(m.DONE,0) and len(calls)==2
        bad=m.ExcelJob(config,failed_launch)
        assert await bad.request(True)==(m.LAUNCH_ERROR,0)
        assert await bad.request(False)==(m.LAUNCH_ERROR,0)
        try:m.validate({"script":"../test.py","python":str(dummy),"cwd":str(path)})
        except ValueError:pass
        else:raise AssertionError("Relative path accepted")
async def failed_launch(*args,**kwargs):
    raise OSError("fake failure")
asyncio.run(main())
print("Status NEVER launches; fixed configuration, duplicate guard, errors and exit code PASS.")

if sys.platform.startswith("linux"):
    async def controlled_process():
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)
            exe=path/"python.exe";exe.symlink_to(sys.executable)
            fixture=path/"Un script con espacios.py"
            fixture.write_text("from pathlib import Path\nPath('executed.txt').write_text('solo prueba')\n")
            cfg=path/"local.json"
            cfg.write_text(json.dumps({"python":str(exe),"script":str(fixture),"cwd":str(path)}))
            j=m.ExcelJob(cfg)
            assert await j.request(False)==(m.CONFIGURED,0)
            assert not (path/"executed.txt").exists()
            assert await j.request(True)==(m.RUNNING,0)
            await j.watcher
            assert await j.request(False)==(m.DONE,0)
            assert (path/"executed.txt").read_text()=="solo prueba"
    asyncio.run(controlled_process())
    print("Real harmless subprocess: exact Python, script with spaces and configured cwd PASS.")
