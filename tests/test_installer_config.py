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
