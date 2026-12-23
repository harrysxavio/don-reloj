#!/usr/bin/env bash
# Actualiza solo las extensiones de Don; no toca otras unidades, claves, modelos ni SQLite de tareas.
set -Eeuo pipefail
umask 077
base="$HOME/don-reloj-backend/piloto-simulador"
conf="$HOME/.config/systemd/user/don-simulador.service.d/70-don-conocimiento.conf"
cd "$base"
for file in Simulador-Don-ASUS.py Don-Voz-ASUS.py Don-IA-ASUS.py; do
  test -f "$file" || { echo "Falta $file. Instala primero el piloto Don."; exit 1; }
done
systemctl --user is-active --quiet don-simulador.service || { echo "El piloto debe estar activo antes de actualizar."; exit 1; }
stage="$(mktemp -d "$base/.biblioteca-update-XXXXXX")"
backup="$base/respaldo-biblioteca-$(date +%Y%m%d-%H%M%S)-${stage##*-}"
mkdir -p "$backup"
changed=0
rollback(){
  local rc=$?
  trap - EXIT
  if [ "$rc" -ne 0 ] && [ "$changed" -eq 1 ]; then
    echo "No se confirmó la actualización. Restaurando solo Don."
    cp -p "$backup/Don-IA-ASUS.py" "$base/Don-IA-ASUS.py"
    if [ -f "$backup/Don-Conocimiento-ASUS.py" ]; then cp -p "$backup/Don-Conocimiento-ASUS.py" "$base/Don-Conocimiento-ASUS.py"; else rm -f "$base/Don-Conocimiento-ASUS.py"; fi
    if [ -f "$backup/70-don-conocimiento.conf" ]; then cp -p "$backup/70-don-conocimiento.conf" "$conf"; else rm -f "$conf"; fi
    systemctl --user daemon-reload || true
    systemctl --user restart don-simulador.service || true
  fi
  rm -rf "$stage"
  exit "$rc"
}
trap rollback EXIT
curl -fsSL 'https://raw.githubusercontent.com/harrysxavio/don-reloj/b82b8e3694a04f463f61c36ca08c5d6dedecce53/server/Don-IA-ASUS.py' -o "$stage/Don-IA-ASUS.py"
curl -fsSL 'https://raw.githubusercontent.com/harrysxavio/don-reloj/33273ff16c4429881600dc9f4bbc823b646dbdc4/server/Don-Conocimiento-ASUS.py' -o "$stage/Don-Conocimiento-ASUS.py"
python3 -m py_compile "$stage/Don-IA-ASUS.py" "$stage/Don-Conocimiento-ASUS.py"
python3 "$stage/Don-Conocimiento-ASUS.py" --verificar
cp -p Don-IA-ASUS.py "$backup/"
if [ -f Don-Conocimiento-ASUS.py ]; then cp -p Don-Conocimiento-ASUS.py "$backup/"; fi
if [ -f "$conf" ]; then cp -p "$conf" "$backup/"; fi
mkdir -p "$(dirname "$conf")"
changed=1
mv "$stage/Don-IA-ASUS.py" "$base/"
mv "$stage/Don-Conocimiento-ASUS.py" "$base/"
cat > "$conf" <<'EOF'
[Service]
ExecStart=
ExecStart=/usr/bin/python3 %h/don-reloj-backend/piloto-simulador/Don-Conocimiento-ASUS.py
EOF
# Primero verifica que las cuatro capas HTML se montan; no inicia Qwen.
python3 - <<'PY'
import importlib.util
from pathlib import Path
def load(file):
    spec=importlib.util.spec_from_file_location(file,Path(file));m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);return m
ia=load("Don-IA-ASUS.py");kb=load("Don-Conocimiento-ASUS.py")
kb.mount(ia)
assert ia.BASE.HTML.count(b"<script>")==4
PY
systemctl --user daemon-reload
systemctl --user restart don-simulador.service
ok=0
for n in 1 2 3 4 5 6 7 8 9 10; do
  code="$(curl --max-time 2 -s -o /dev/null -w '%{http_code}' http://127.0.0.1:8737/ || true)"
  if [ "$code" = 401 ] && systemctl --user is-active --quiet don-simulador.service; then ok=1;break;fi
  sleep 1
done
test "$ok" -eq 1
changed=0
echo "Don Biblioteca: servicio activo y autenticación HTTP presente."
echo "Respaldo: $backup"
echo "Coloca archivos permitidos en $HOME/don-reloj-backend/conocimiento"
echo "Indexar: python3 $base/Don-Conocimiento-ASUS.py --indexar"
