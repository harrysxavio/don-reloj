#!/usr/bin/env python3
"""Static USB HID report descriptor check; not a Bluetooth/Windows emulator."""
from pathlib import Path
import re

SRC = Path(__file__).resolve().parents[1] / "firmware" / "main" / "don_ble_mando.c"
code = SRC.read_text(encoding="utf-8")
desc = re.search(r"static const uint8_t map\[\] = \{(.+?)\};", code, re.S)[1]
data = bytes(int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", desc))
assert data[:6] == bytes.fromhex("05010906a101"), "A keyboard application collection must open the map"
assert data[-1] == 0xC0, "The collection must be closed"
cursor = size = count = 0
id_ = None
bits = {}
while cursor < len(data):
    opcode = data[cursor]
    cursor += 1
    nbytes = (0, 1, 2, 4)[opcode & 3]
    assert opcode != 0xFE
    val = int.from_bytes(data[cursor:cursor+nbytes], "little")
    cursor += nbytes
    tag = opcode & 0xFC
    if tag == 0x74: size = val
    if tag == 0x94: count = val
    if tag == 0x84: id_ = val
    if tag in (0x80, 0x90, 0xB0):
        bits[id_, tag] = bits.get((id_, tag), 0) + size * count
assert cursor == len(data)
assert bits == {(1, 0x80): 64, (1, 0x90): 8, (2, 0x80): 32}, bits
assert re.search(r"#define REPORT_LEN 8\b", code)
assert re.search(r"#define KEY_RIGHT 0x4f\b", code)
assert re.search(r"#define KEY_LEFT 0x50\b", code)
assert set(re.findall(r"send_report\(([^)]*)\)", code)) == {"unsigned key", "k", "0"}
assert re.search(r"if \(k == KEY_LEFT \|\| k == KEY_RIGHT\) \{\s*if \(send_report\(k\)\)", code)
assert "mouse_ref[] = {2,1}" in code
assert data.count(bytes.fromhex("0501090201")) == 0
assert bytes.fromhex("05010902a1018502") in data
assert bytes.fromhex("05010930093109381581257f750895038106") in data
print("OK: report #2 mouse with three signed relatives;", end=" ")
print("OK: HID keyboard map, 8-byte input and 1-byte output, and only left/right/neutral report call sites.")
