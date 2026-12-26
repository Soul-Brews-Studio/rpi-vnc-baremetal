#!/usr/bin/env bash
# In the tool box: src/core on this computer, under the sanitizers. First every test, then every fuzzer.
#   all.sh [SECONDS]       for how long each fuzzer looks for a file, a packet or a report that breaks something; 20 if nothing is given
set -euo pipefail
seconds=${1:-20}
out=$(mktemp -d)
trap 'rm -r "$out"' EXIT
cd "$out"
warnings="-std=gnu11 -g -Wall -Wextra -fno-sanitize-recover=all -DEXACT_SCRATCH"

# All of src/core, once for each compiler. A task on the Pi has a small stack, so no function may take much of it.
core() {        # NAME COMPILER...
  mkdir "$1"
  printf '%s\n' /lab/src/core/*.c | xargs -P 8 -I{} sh -c "cd $1 && ${*:2} -c {}"
  ar rcs "$1.a" "$1"/*.o
}
core gcc gcc $warnings -O2 -fsanitize=address,undefined -Werror=frame-larger-than=2048
core clang clang $warnings -O1 -fsanitize=fuzzer-no-link,address,undefined

tests() { find /lab/test -name '*.c' -printf '%f\n' | sed 's/\.c$//' | grep "$@" | sort; }
run_test() { gcc $warnings -O2 -fsanitize=address,undefined -o "$1" "/lab/test/$1.c" gcc.a -lz -lxkbcommon && "./$1"; }
run_fuzzer() {
  mkdir "$1.seeds"
  # Some tests can write down what they try: the fuzzer goes on from there
  ! grep -q argc "/lab/test/${1#fuzz-}.c" || "./${1#fuzz-}" "$1.seeds" > /dev/null
  clang $warnings -O1 -fsanitize=fuzzer,address,undefined -o "$1" "/lab/test/$1.c" clang.a -lz &&
    "./$1" -max_total_time="$seconds" -timeout=5 -max_len=4000 "$1.seeds"
}

failed=0
all() {         # FUNCTION NAME...: at the same time
  local f=$1 name; shift
  declare -A running
  for name; do "$f" "$name" > "$name.log" 2>&1 & running[$name]=$!; done
  for name; do
    if wait "${running[$name]}"; then
      printf 'ok      %-15s %s\n' "$name" "$(sed -n 's/^Done \([0-9]*\) runs in \([0-9]*\) second.*/\1 tries in \2 s/p' "$name.log" | grep . || echo "$(grep -c '^ok' "$name.log") checks")"
    else
      printf 'FAILED  %s\n' "$name"
      tail -30 "$name.log"
      failed=1
    fi
  done
}
# shellcheck disable=SC2046
all run_test $(tests -v '^fuzz-')
# shellcheck disable=SC2046
[ "$seconds" = 0 ] || all run_fuzzer $(tests '^fuzz-')
[ "$failed" = 0 ] && echo "all passed" || echo "some failed"
exit "$failed"
