#!/bin/sh
# Compile a fresh probe under the managed job root; no physical SD or device.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=${HB_JOB_DIR:-"$here/build"}
mkdir -p "$root"
scratch=$(mktemp -d "$root/keys.XXXXXXXX")
cc=${CC:-cc}
# Intentional word splitting for optional sanitizer flags from trusted caller.
# shellcheck disable=SC2086
"$cc" -O1 -g -Wall -Wextra -Wshadow -Wundef -Werror -DMAPP_AUTOQUIT_MS=700 ${SIM_TEST_CFLAGS:-} \
    -I"$here/../../picocalc/src" -I"$here" -o "$scratch/probe" \
    "$here/runtime.c" "$here/test_keys_app.c" \
    "$here/../../picocalc/src/core/gfx.c" "$here/../../picocalc/src/core/mixer.c" -lz
cd "$scratch"
python3 -I - <<'PY'
import os
import subprocess
import time

env0 = os.environ.copy()
env0.pop("MAPP_KEY_SCRIPT", None)
cases = 0

def execute(mode, script=None, valid=True):
    global cases
    env = env0.copy()
    if script is not None:
        env["MAPP_KEY_SCRIPT"] = script
    start = time.monotonic()
    p = subprocess.run(["./probe", mode], env=env, capture_output=True,
                       text=True, timeout=6)
    elapsed = time.monotonic() - start
    if valid:
        assert p.returncode == 0 and "PASS_KEYS" in p.stdout, (mode, p.returncode, p.stdout, p.stderr)
        if mode == "early":
            assert elapsed < 3, elapsed
    else:
        assert p.returncode != 0 and "APP_STARTED" not in p.stdout and p.stderr, (script, p.returncode, p.stdout, p.stderr)
    cases += 1
    print(f"PASS {mode} {repr(script)[:90]} ({elapsed:.3f}s)")

execute("default")
execute("mixed", "250:65,250:66,400:0,1000:2147483647")
execute("max", ",".join(f"0:{i}" for i in range(64)))
execute("early", "0:113,60000:100")
for bad in [
    "", "0", "0:", ":1", "0:1,", ",0:1", "0:1,,2:3", "0:1:2",
    "0:+1", "-1:2", "0:-1", " 0:1", "0:1 ", "0:1\n", "a:1",
    "0:a", "60001:1", "999999999999999999:1", "0:2147483648",
    "0:999999999999999999999999", "2:1,1:2",
    ",".join("0:1" for _ in range(65)),
    "9" * 10000 + ":1",
]:
    execute("early", bad, valid=False)
print(f"{cases} independent keyboard contract cases passed")
PY
