"""Test exact deployment URL and reject user-controlled redirect destinations."""
import importlib.util
from pathlib import Path
from urllib.request import Request

spec = importlib.util.spec_from_file_location(
    "don_installer", Path(__file__).resolve().parents[1] / "Configurar-Don.py"
)
installer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(installer)
url = "https://script.google.com/macros/s/TEST-123/exec"
assert installer.deployment_url(" " + url + " ") == url
for bad in (url.replace("https:", "http:"), url.replace(".com/", ".com.example/"),
            url.replace("/exec", "/dev"), url + "?test=1", url + "\nInjected"):
    try:
        installer.deployment_url(bad)
    except ValueError:
        continue
    raise AssertionError(bad)
installer.URL = url
req = Request(url, data=b'{"example":"no credential"}', method="POST")
redirect = installer.GoogleRedirect()
got = redirect.redirect_request(req, None, 302, "", {}, "https://script.googleusercontent.com/macros/echo?x=1")
assert got.get_method() == "GET" and got.data is None
for bad in ("https://example.com/", "http://script.googleusercontent.com/", "https://script.googleusercontent.com.example/"):
    try:
        redirect.redirect_request(req, None, 302, "", {}, bad)
    except ValueError:
        continue
    raise AssertionError(bad)
print("Exact Apps Script URLs and redirect allowlist PASS")

# A stale diagnostic binary must never reach device flashing.
from tempfile import TemporaryDirectory
with TemporaryDirectory() as tmp:
    image = Path(tmp) / "don_waveshare.bin"
    header = b"\xe9" + bytes(1_000_000) + b"Don V3.7.10\0"
    sheets, phone = "1" * 48, "2" * 48
    image.write_bytes(header)
    try:
        installer.check_compiled_configuration(image, sheets, None)
    except ValueError as error:
        assert "No se modifico el reloj" in str(error)
    else:
        raise AssertionError("credential-free image accepted for configured flash")
    image.write_bytes(header + url.encode() + b"\0" + sheets.encode() + b"\0" + phone.encode() + b"\0")
    installer.check_compiled_configuration(image, sheets, phone)
