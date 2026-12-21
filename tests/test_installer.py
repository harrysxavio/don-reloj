"""Test safe local backup and the esptool command without touching hardware."""
import importlib.util, tempfile, json
from pathlib import Path
from unittest.mock import patch
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('don_installer',root/"Configurar-Don.py")
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as d:
    p=Path(d)
    m.BUILD=p/"build";m.BUILD.mkdir()
    m.FIRMWARE=p;m.APP_344=p/"respaldo-local"/"Don-3.4.4-local.bin"
    image=m.BUILD/"don_waveshare.bin"
    def fake(v):return b"\xe9"+b"\x00"*1_000_000+b"Don V"+v.encode()
    image.write_bytes(fake("3.4.4"))
    m.backup_previous();m.backup_previous()
    assert m.APP_344.read_bytes()==image.read_bytes()
    assert m.APP_344.with_suffix(".sha256").is_file()
    image.write_bytes(fake("3.6.6"))
    try:m.recheck_image(image,b"Don V3.4.4")
    except ValueError:pass
    else:raise AssertionError("wrong version accepted")
    assert m.recheck_image(image,b"Don V3.6.6")
    with patch('builtins.input',side_effect=['COM3','NO']),patch.object(m.subprocess,'run') as run:
        assert not m.port_and_flash(image,'actualizar') and not run.called
    with patch('builtins.input',side_effect=['COM3','SI']),patch.object(m.subprocess,'run') as run:
        assert m.port_and_flash(image,'actualizar')
        args=run.call_args.args[0]
        assert args[-3:]==['--no-compress','0x10000',str(image)]
        assert '--no-stub' in args and '115200' in args and 'erase_flash' not in args
    with patch('builtins.input',side_effect=['/dev/ttyACM1','SI']),patch.object(m.subprocess,'run') as run:
        assert m.port_and_flash(image,'actualizar')=="/dev/ttyACM1"
        assert "/dev/ttyACM1" in run.call_args.args[0]
    (m.BUILD/"bootloader").mkdir()
    boot=m.BUILD/"bootloader/bootloader.bin";boot.write_bytes(b"\xe9mock")
    (m.BUILD/"partition_table").mkdir()
    table=m.BUILD/"partition_table/partition-table.bin"; table.write_bytes(b"\xaa\x50mock")
    metadata={"flash_files":{"0x0":"bootloader/bootloader.bin", "0x8000":"partition_table/partition-table.bin",
                              "0x10000":"don_waveshare.bin"},
              "flash_settings":{"flash_mode":"dio","flash_size":"32MB","flash_freq":"80m"}}
    config=m.BUILD/"flasher_args.json";config.write_text(json.dumps(metadata))
    with patch('builtins.input',side_effect=['COM3','SI']),patch.object(m.subprocess,'run') as run:
        assert not m.port_and_flash(image,'instalar',first=True) and not run.called
    with patch('builtins.input',side_effect=['COM3','INSTALAR']),patch.object(m.subprocess,'run') as run:
        assert m.port_and_flash(image,'instalar',first=True)
        args=run.call_args.args[0]
        assert args[-6:]==['0x0',str(boot),'0x8000',str(table),'0x10000',str(image)]
        assert 'erase_flash' not in args
    metadata['flash_files']['0x9000']='nvs.bin';config.write_text(json.dumps(metadata))
    with patch('builtins.input',side_effect=['COM3','INSTALAR']),patch.object(m.subprocess,'run') as run:
        try:m.port_and_flash(image,'instalar',first=True)
        except ValueError:assert not run.called
        else:raise AssertionError('unexpected partition accepted')
    print("Backups, validation, cancellation, app-only update and guarded first flash passed (no hardware)")
