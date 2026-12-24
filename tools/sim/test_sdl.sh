#!/bin/sh
# Compile independent SDL viewer probes under the managed job root.
# Default mode uses SDL's dummy video driver and synthetic events; `gui` runs
# the same viewer probe against the current desktop video driver.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=${HB_JOB_DIR:-"$here/build"}
mkdir -p "$root"
scratch=$(mktemp -d "$root/sdl.XXXXXXXX")
cc=${CC:-cc}
sdl_cflags=$(pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags)
sdl_libs=$(pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs)
# Intentional word splitting for optional sanitizer flags from trusted caller.
# shellcheck disable=SC2086
common="-O1 -g -Wall -Wextra -Wshadow -Wundef -Werror -DSIM_SDL_VIEWER=1 -I$here/../../picocalc/src -I$here ${SIM_TEST_CFLAGS:-}"
# shellcheck disable=SC2086
"$cc" $common $sdl_cflags -pthread -o "$scratch/viewer_probe" \
    "$here/sdl_view.c" "$here/test_sdl_view.c" \
    "$here/../../picocalc/src/core/gfx.c" $sdl_libs
# shellcheck disable=SC2086
"$cc" $common $sdl_cflags -pthread -DMAPP_AUTOQUIT_MS=300 -o "$scratch/runtime_probe" \
    "$here/runtime.c" "$here/sdl_view.c" "$here/test_sdl_app.c" \
    "$here/../../picocalc/src/core/gfx.c" "$here/../../picocalc/src/core/mixer.c" \
    $sdl_libs -lz
cd "$scratch"
python3 -I - "${1:-dummy}" <<'PY'
import os
import shutil
import struct
import subprocess
import sys

mode = sys.argv[1]
base_env = os.environ.copy()
base_env["SDL_AUDIODRIVER"] = "dummy"
cases = 0


def run(cmd, env, expect=0, timeout=10):
    global cases
    p = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=timeout)
    if p.returncode != expect:
        sys.stderr.write(
            f"command {cmd} exited {p.returncode} (expected {expect})\n"
            f"stdout:\n{p.stdout}\nstderr:\n{p.stderr}\n")
        sys.exit(1)
    cases += 1
    return p


if mode == "gui":
    env = base_env.copy()
    env.pop("SDL_VIDEODRIVER", None)
    p = run(["./viewer_probe", "gui"], env, timeout=15)
    sys.stdout.write(p.stdout)
    if p.stderr:
        sys.stdout.write(p.stderr)
    sys.exit(0)

env = base_env.copy()
env["SDL_VIDEODRIVER"] = "dummy"
p = run(["./viewer_probe", "dummy"], env)
print(p.stdout.strip())

p = run(["./runtime_probe", "interactive"], env)
assert "PASS_SDL_INTERACTIVE" in p.stdout, (p.returncode, p.stdout, p.stderr)
shot = open("./shots/runtime_probe.png", "rb").read()
assert shot[:8] == bytes([137, 80, 78, 71, 13, 10, 26, 10]), "SDL screenshot signature"
assert struct.unpack(">II", shot[16:24]) == (160, 160), "SDL screenshot dimensions"

p = run(["./runtime_probe", "keyexit"], env)
assert "PASS_SDL_KEYEXIT" in p.stdout, (p.returncode, p.stdout, p.stderr)

scripted = env.copy()
scripted["MAPP_KEY_SCRIPT"] = "0:65,50:66"
p = run(["./runtime_probe", "scripted"], scripted)
assert "PASS_SDL_SCRIPT" in p.stdout, (p.returncode, p.stdout, p.stderr)

bad_script = env.copy()
bad_script["MAPP_KEY_SCRIPT"] = "1:2,1:3,0:4"
p = run(["./runtime_probe", "interactive"], bad_script, expect=2)
assert "APP_STARTED" not in p.stdout and p.stderr, (p.stdout, p.stderr)

missing = base_env.copy()
missing["SDL_VIDEODRIVER"] = "hbu-no-such-driver"
p = run(["./viewer_probe", "missing"], missing)
assert "PASS_MISSING" in p.stdout, (p.returncode, p.stdout, p.stderr)

shutil.rmtree("./shots", ignore_errors=True)
p = run(["./runtime_probe", "missing"], missing, expect=3)
assert "APP_STARTED" not in p.stdout, p.stdout
assert "SDL viewer unavailable" in p.stderr, p.stderr
assert not os.path.exists("./shots"), "missing display must not write a screenshot"

print(f"{cases} independent SDL viewer cases passed")
PY
