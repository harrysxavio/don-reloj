#!/usr/bin/env bash
# Preparación sin sudo; no cambia el servicio en ejecución.
set -euo pipefail
umask 077
for tool in python3 cmake git curl sha256sum nice; do
  command -v "$tool" >/dev/null || { printf 'Falta %s. No se cambió el servicio de Don.\n' "$tool" >&2; exit 1; }
done
root="$HOME/don-reloj-backend/ia-local"
mkdir -p "$root"
cd "$root"
tag=v1.2.0
if [[ ! -d llama.cpp ]]; then
  printf 'Descargando código de llama.cpp %s\n' "$tag"
  git -c advice.detachedHead=false clone --depth 1 --branch "$tag" https://github.com/ggml-org/llama.cpp.git
else
  [[ "$(git -C llama.cpp describe --exact-match --tags HEAD 2>/dev/null)" == "$tag" ]] || {
    printf 'Ya existe llama.cpp con otra versión. No voy a sobrescribir la carpeta.\n' >&2; exit 1;
  }
fi
if [[ ! -x llama.cpp/build/bin/llama-server ]]; then
  cmake -S llama.cpp -B llama.cpp/build -DCMAKE_BUILD_TYPE=Release \
    -DLLAMA_CURL=OFF -DLLAMA_BUILD_SERVER=ON -DLLAMA_BUILD_TESTS=OFF
  nice -n 10 cmake --build llama.cpp/build --target llama-server -j 2
fi
name=Qwen3-1.7B-Q4_K_M.gguf
sha=d2387ca2dbfee2ffabce7120d3770dadca0b293052bc2f0e138fdc940d9bc7b5
if [[ ! -f "$name" ]]; then
  printf 'Descargando Qwen3, 1.28 GB. Si se corta, este comando puede reanudar el .part.\n'
  curl -fL --retry 2 --connect-timeout 20 -C - \
    "https://huggingface.co/ggml-org/Qwen3-1.7B-GGUF/resolve/daeb8e2d528a760970442092f6bf1e55c3b659eb/$name" -o "$name.part"
  printf '%s  %s\n' "$sha" "$name.part" | sha256sum --check -
  mv "$name.part" "$name"
else
  printf '%s  %s\n' "$sha" "$name" | sha256sum --check -
fi
printf 'Preparación terminada. El servicio de Don no se modificó.\n'
