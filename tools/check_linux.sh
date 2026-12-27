#!/usr/bin/env bash
# Magmaz: the extra checks that need Linux (or WSL), on top of python tools/build_all.py.
#
#   tools/check_linux.sh        DSP tests under ASan/UBSan, arm32 libc-import check, native .so
#                               (and the end-to-end test of the real library, when tests/plugin_e2e.cpp exists)
#
# Run tools/build_all.py first (it makes the arm32 build this inspects). Needs g++, readelf and python3; zig from the
# SDK, from $ZIG, or ~/mftools/zigpkg/ziglang/zig. The SDK is two folders up (<sdk>/plugins/Magmaz) or $MPC_SDK.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SDK="${MPC_SDK:-$(cd "$PROJ/../.." && pwd)}"
SLUG=magmaz
cd "$PROJ"
ZIG="${ZIG:-$(command -v zig || echo "$HOME/mftools/zigpkg/ziglang/zig")}"
[ -n "${PYLIB:-}" ] && export PYTHONPATH="$PYLIB${PYTHONPATH:+:$PYTHONPATH}"
[ -d "$HOME/mftools/pylib" ] && export PYTHONPATH="$HOME/mftools/pylib${PYTHONPATH:+:$PYTHONPATH}"
ZIGARG=(); [ -x "$ZIG" ] && ZIGARG=(--zig "$ZIG")
[ -f "$SDK/tools/build.py" ] || { echo "No MPC Plugin SDK at $SDK (set MPC_SDK)"; exit 1; }

echo "== DSP + plugin tests (ASan/UBSan) and the native Linux .so, built side by side"
mkdir -p build/linux
# Compile from a copy on the Linux disk: reading headers through /mnt is many times slower.
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
cp -r src tests "$SDK/framework" "$T/"
FLAGS=(-std=c++17 -O1 -g1 -fsanitize=address,undefined -fno-omit-frame-pointer -isystem "$T/framework" -I"$T/src")
g++ "${FLAGS[@]}" -Wall -Wextra -Wshadow -Werror "$T/tests/dsp_test.cpp" -o "$T/dsp_asan" & A=$!
g++ "${FLAGS[@]}" "$T/tests/plugin_test.cpp" -o "$T/plugin_asan" & B=$!
g++ "${FLAGS[@]}" "$T/tests/seq_test.cpp" -o "$T/seq_asan" & D=$!
(cd "$SDK" && python3 tools/build.py "$PROJ" --target native "${ZIGARG[@]}" > "$T/so.log" 2>&1) & C=$!
wait $A; wait $B; wait $D
"$T/seq_asan" > build/linux/asan-seq.log 2>&1 & E=$!
"$T/plugin_asan" > build/linux/asan-plugin.log 2>&1 || { grep -hE "FAIL|ERROR|runtime error" build/linux/asan-plugin.log; exit 1; }
# the groups are independent: run them side by side ("speed" means nothing under a sanitizer)
pids=(); for g in voices sound chars safety programs; do "$T/dsp_asan" $g > build/linux/asan-$g.log 2>&1 & pids+=($!); done
for p in "${pids[@]}"; do wait "$p" || { grep -hE "FAIL|ERROR|runtime error" build/linux/asan-*.log; exit 1; }; done
wait $E || { grep -hE "FAIL|ERROR|runtime error" build/linux/asan-seq.log; exit 1; }
echo "ok"

echo "== arm32 imports that pass structs to libc (the DualBank fstat lesson)"
ARM32=$(find build -name "$SLUG-arm32.so" | head -1)
[ -n "$ARM32" ] || { echo "no arm32 build: run python tools/build_all.py first"; exit 1; }
if readelf --dyn-syms "$ARM32" | grep -E ' (fstat|stat|lstat|__fxstat|__xstat)' ; then
  echo "WARNING: struct-passing libc call in arm32 build"; else echo "none"; fi

wait $C || { tail -20 "$T/so.log"; exit 1; }
echo "native Linux .so: ok"

if [ -f tests/plugin_e2e.cpp ]; then
  echo "== end-to-end: the real plugin library (no host calls or threads, preset hold, UI-vs-audio stress)"
  g++ -std=c++17 -O2 -Wall -I"$SDK/framework" -Isrc tests/plugin_e2e.cpp -ldl -lpthread -o build/linux/plugin_e2e
  ./build/linux/plugin_e2e "$PROJ/build/native/$SLUG.so"
else
  echo "== end-to-end: skipped (this plugin has no tests/plugin_e2e.cpp; host_sim in build_all.py covers the library)"
fi
echo "== all Linux checks passed"
