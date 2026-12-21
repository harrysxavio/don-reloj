#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
pkg="$root/firmware/components/don_picotts"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/resources.S" <<EOF2
.section .rodata
.balign 8
.global _binary_es_ES_ta_bin_start
_binary_es_ES_ta_bin_start:
.incbin "$pkg/pico/lang/es-ES_ta.bin"
.balign 8
.global _binary_es_ES_zl0_sg_bin_start
_binary_es_ES_zl0_sg_bin_start:
.incbin "$pkg/pico/lang/es-ES_zl0_sg.bin"
.section .note.GNU-stack,"",@progbits
EOF2
cc -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-sign-compare -Wno-unused-parameter \
  -I"$pkg/include" -I"$pkg/pico/lib" -c "$root/tests/voice35_host.c" -o "$tmp/test.o"
cc -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-sign-compare -Wno-pointer-sign \
  -I"$pkg/include" -I"$pkg/pico/lib" -c "$pkg/don_tts.c" -o "$tmp/tts.o"
while IFS= read -r source; do
  name="${source##*/}"
  opts=()
  if [[ "$name" == picoos.c ]]; then opts+=("-Dpicoos_quick_exp=picoos_quick_nope"); fi
  cc -std=gnu11 -w -O2 -I"$pkg/pico/lib" "${opts[@]}" -c "$pkg/pico/lib/$name" -o "$tmp/$name.o"
done < <(awk '/^  pico.*\.c$/{print $1}' "$pkg/CMakeLists.txt")
cc -std=gnu11 -w -O2 -I"$pkg/pico/lib" -c "$pkg/esp_picorsrc.c" -o "$tmp/rsrc.o"
cc -c "$tmp/resources.S" -o "$tmp/embedded.o"
cc "$tmp"/*.o -lm -o "$tmp/run"
"$tmp/run" "$@"
