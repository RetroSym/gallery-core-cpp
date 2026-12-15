#!/bin/sh
# RetroGallery host tests: every tests/test_<module>.cpp is built with g++ -std=gnu++98
# -Wall -Wextra (warnings fail) and run. Usage: sh run.sh [module]
cd "$(dirname "$0")"
CXX=${CXX:-g++}
FLAGS="-std=gnu++98 -Wall -Wextra -g -O1 -fsanitize=address,undefined $GL_FLAGS"
OUT=${TMPDIR:-/tmp}/retrogallery-tests
mkdir -p "$OUT"
core_for() {
  case "$1" in
    media) echo "../core/media.cpp" ;;
    thumbcache) echo "../core/thumbcache.cpp" ;;
    history) echo "../core/history.cpp ../core/imgops.cpp" ;;
    render) echo "../core/render.cpp ../core/imgops.cpp" ;;
    *) echo "../core/$1.cpp" ;;
  esac
}
fail=0
for t in test_*.cpp; do
  m=${t#test_}; m=${m%.cpp}
  [ -n "$1" ] && [ "$1" != "$m" ] && continue
  if ! $CXX $FLAGS "$t" $(core_for "$m") -o "$OUT/$m" 2>"$OUT/$m.log"; then
    echo "BUILD FAIL $m"; cat "$OUT/$m.log"; fail=1; continue
  fi
  [ -s "$OUT/$m.log" ] && { echo "warnings in $m:"; cat "$OUT/$m.log"; fail=1; }
  "$OUT/$m" || fail=1
done
[ $fail = 0 ] && echo "ALL PASS" || echo "SOME FAILED"
exit $fail
