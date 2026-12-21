"""Local Windows Bluetooth bridge: performance snapshots and one configured Excel job."""
import asyncio
import struct
import sys
import time

SERVICE = "d0e53700-561b-459a-9841-7ab1002fa061"
REQUEST = "d0e53701-561b-459a-9841-7ab1002fa061"
REPLY = "d0e53702-561b-459a-9841-7ab1002fa061"
MAGIC, VERSION, PERIOD = 0xD7, 1, 5
MIB = 1 << 20
EXCEL_READ, EXCEL_RUN, EXCEL_SLOT = 0, 1, 0x40

def command(data):
    if len(data) != 6:
        raise ValueError("Solicitud invalida.")
    magic, version, key, duration, period = struct.unpack("<BBHBB", data)
    if (magic, version) != (MAGIC, VERSION) or not key:
        raise ValueError("Reloj no compatible con esta version.")
    if duration in (EXCEL_READ, EXCEL_RUN) and period == 0:
        return key, duration
    if period != PERIOD or duration not in range(5, 61, 5):
        raise ValueError("Reloj no compatible con esta version.")
    return key, duration

def excel_frame(key, status, code=0):
    if not 1<=status<=6:
        raise ValueError("Estado de Excel desconocido.")
    return struct.pack("<BBHBBBi",MAGIC,VERSION,key,0,EXCEL_SLOT,status,code)+bytes(9)

def safe_name(name):
    name = str(name).removesuffix(".exe")
    known = {"msedge":"Edge","chrome":"Chrome","pbidesktop":"Power BI","explorer":"Explorador",
             "code":"VS Code","python":"Python","pythonw":"Python","windowsterminal":"Terminal",
             "ms-teams":"Teams","teams":"Teams","excel":"Excel","system idle process":""}
    name = known.get(name.casefold(), name)
    return "".join(c if 32 <= ord(c) <= 126 else "?" for c in name).strip()

def frames(key, sequence, cpu, used_mib, total_mib, top_cpu, top_ram):
    def prefix(slot):
        return struct.pack("<BBHBB", MAGIC, VERSION, key, sequence, slot)
    assert 0 <= cpu <= 100 and 0 <= used_mib <= total_mib <= 0xffffffff and total_mib
    yield prefix(0) + struct.pack("<BII", cpu, used_mib, total_mib) + bytes(5)
    rows = [(name, min(1000, max(0, round(value * 10))))
            for name, value in top_cpu[:3]]
    rows += [("", 0)] * (3-len(rows))
    mem = [(name, min(0xffffffff, max(0, int(value)))) for name, value in top_ram[:3]]
    rows += mem + [("", 0)] * (3-len(mem))
    for slot, (name, value) in enumerate(rows, 1):
        encoded = name[:10].encode("ascii", errors="replace").ljust(10, b" ")
        yield prefix(slot) + struct.pack("<I10s", value, encoded)

class Collector:
    """Only sample after a validated watch request. Reuse data for both tabs."""
    def __init__(self, psutil, now=time.monotonic):
        self.ps = psutil
        self.now = now
        self.cores = psutil.cpu_count() or 1
        self.previous, self.at = {}, None
    def snapshot(self):
        t = self.now()
        # cpu_times is global, so the worker thread need not be the same each time.
        ct = self.ps.cpu_times()
        cur_times = (sum(ct), ct.idle + getattr(ct, "iowait", 0))
        before = getattr(self, "cpu_previous", None)
        self.cpu_previous = cur_times
        cpu = 0
        if before and cur_times[0] > before[0]:
            load = 1 - (cur_times[1]-before[1])/(cur_times[0]-before[0])
            cpu = min(100, max(0, round(load * 100)))
        mem = self.ps.virtual_memory()
        machines = {}
        by_cpu, by_ram = {}, {}
        elapsed = t-self.at if self.at is not None else 0
        for app in self.ps.process_iter(["pid", "name", "create_time", "cpu_times", "memory_info"]):
            try:
                d = app.info
                if not d.get("pid") or not d.get("name"):
                    continue
                name = safe_name(d["name"])
                if not name:
                    continue
                pid = (d["pid"], d["create_time"])
                sample = d["cpu_times"]
                if sample:
                    current = sample.user + sample.system
                    old = self.previous.get(pid)
                    machines[pid] = current
                    if old is not None and elapsed > 0:
                        by_cpu[name] = by_cpu.get(name, 0) + max(0, current-old)*100/(elapsed*self.cores)
                if d["memory_info"]:
                    by_ram[name] = by_ram.get(name, 0) + d["memory_info"].rss
            except (self.ps.NoSuchProcess, self.ps.AccessDenied):
                continue
        self.previous, self.at = machines, t
        def top(d):
            return sorted(((k,v) for k,v in d.items() if v > 0), key=lambda x:(-x[1], x[0]))[:3]
        return cpu, (mem.total-mem.available)//MIB, mem.total//MIB, top(by_cpu), [(n,v//MIB) for n,v in top(by_ram)]

async def stream(client, collector, key, duration, disconnected, *, sleep=asyncio.sleep, now=time.monotonic):
    begin = now()
    await asyncio.to_thread(collector.snapshot)  # baseline, not sent
    for sequence in range(1, duration//PERIOD+1):
        await sleep(max(0, begin+sequence*PERIOD-now()))
        if disconnected.is_set() or not client.is_connected:
            return
        snapshot = await asyncio.to_thread(collector.snapshot)
        if disconnected.is_set() or not client.is_connected:
            return
        for frame in frames(key, sequence, *snapshot):
            if disconnected.is_set() or not client.is_connected:
                return
            await client.write_gatt_char(REPLY, frame, response=True)
        print(f"Lectura {sequence}/{duration//PERIOD} enviada.", flush=True)

async def serve():
    from bleak import BleakClient, BleakScanner
    import psutil
    from don_excel import ExcelJob
    excel = ExcelJob()
    print("Don PC listo. En el reloj: Herramientas > Mi PC > Medir.", flush=True)
    print("Empareja antes en Mando y mouse. Ctrl+C para cerrar.", flush=True)
    def choose(_device, adv):
        return SERVICE in {s.lower() for s in adv.service_uuids}
    while True:
        try:
            device = await BleakScanner.find_device_by_filter(choose, timeout=12)
            if device is None:
                continue
            stopped = asyncio.Event()
            async with BleakClient(device, disconnected_callback=lambda _: stopped.set(),
                                   timeout=7, winrt={"use_cached_services":False}) as client:
                # One read reserves the full short session; no periodic polling.
                req = await client.read_gatt_char(REQUEST)
                key, duration = command(req)
                if duration in (EXCEL_READ, EXCEL_RUN):
                    result, code = await excel.request(run=duration==EXCEL_RUN)
                    await client.write_gatt_char(REPLY, excel_frame(key,result,code), response=True)
                else:
                    print(f"Sesion de {duration} s. Una lectura cada 5 s.", flush=True)
                    await asyncio.wait_for(stream(client, Collector(psutil), key, duration, stopped), duration+4)
            print("Sesion cerrada. El PC espera otro toque en Medir.", flush=True)
        except (OSError, ValueError, RuntimeError, asyncio.TimeoutError) as e:
            print(f"Sesion no completada: {e}. Vuelve a pulsar Medir.", flush=True)
            await asyncio.sleep(2)
        except Exception as e:
            # Bleak backends have different exception types across Windows versions.
            print(f"Bluetooth no disponible o enlace cerrado: {e}", flush=True)
            await asyncio.sleep(4)

if __name__ == "__main__":
    if sys.platform != "win32":
        sys.exit("El enlace Bluetooth de Don PC esta preparado para Windows.")
    try:
        from don_excel import WindowsLock
        with WindowsLock():
            asyncio.run(serve())
    except KeyboardInterrupt:
        print("\nDon PC cerrado.")
    except RuntimeError as e:
        sys.exit(str(e))
