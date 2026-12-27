#!/usr/bin/env python3
"""End-to-end host snapshot / firmware parser tests; loopback HTTP only."""
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import threading
import urllib.error
import urllib.request

import hblink_catalog as hb

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[1] / "picocalc" / "src"


def fails(action):
    try:
        action()
    except (ValueError, OSError):
        return
    raise AssertionError("expected rejection")


def http_error(url, status, method="GET"):
    try:
        urllib.request.urlopen(urllib.request.Request(url, method=method), timeout=5)
    except urllib.error.HTTPError as exc:
        assert exc.code == status
        exc.close()
        return
    raise AssertionError("unexpected HTTP success")


def main():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        check = root / "catalog-check"
        subprocess.run(shlex.split(os.environ.get("CC", "cc")) +
                       ["-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(SRC),
                        str(HERE / "catalog_check.c"), str(SRC / "core/sha256.c"),
                        "-o", str(check)], check=True)
        folder = root / "share"
        folder.mkdir()

        def parse(body, valid=True):
            result = subprocess.run([str(check)], input=body, capture_output=True)
            assert (result.returncode == 0) == valid, (body, result)
            return result.stdout

        assert parse(hb.catalog(folder)) == b""
        (folder / "one.bas").write_bytes(b"print 1\n")
        (folder / "EMPTY").write_bytes(b"")
        (folder / "LIMIT.BIN").write_bytes(b"x" * 4096)
        (folder / "nested").mkdir()
        (folder / "nested" / "PRIVATE.TXT").write_text("not shared")
        body = hb.catalog(folder)
        assert b"PRIVATE" not in body and b"print 1" not in body
        assert parse(body) == body.removeprefix(b"HBLINK 1\n").removesuffix(b"END\n")
        assert hashlib.sha256(b"print 1\n").hexdigest().encode() in body
        for bad in [
            body.replace(b"HBLINK 1", b"HBLINK 2"),
            body[:-1], body[:-4], body + b"extra", body.replace(b"ONE.BAS", b"../OTHER"),
            body.replace(b"ONE.BAS", b"one.bas"), body.replace(b"EMPTY 0", b"EMPTY 00"),
            body.replace(b"EMPTY 0", b"EMPTY -1"), body.replace(b"EMPTY 0", b"EMPTY 4097"),
            body.replace(b"EMPTY 0", b"EMPTY +1"), body.replace(b"EMPTY", b"EM\0TY"),
            body.replace(b"LIMIT.BIN", b"EMPTY"), body.replace(b"LIMIT.BIN", b"LIMIT..X"),
            body.replace(b" 4096 ", b" 4096  "), body.replace(b"END\n", b"END\r\n"),
            b"HBLINK 1\nX 0 " + b"Z" * 64 + b"\nEND\n",
            b"HBLINK 1\n" + b"".join(f"F{i} 0 ".encode() + b"0"*64 + b"\n"
                                      for i in range(17)) + b"END\n",
        ]:
            parse(bad, False)

        for name, payload in [("LONGFILENAME.TXT", b"x"), ("BAD.TXT", b"x"*4097)]:
            target = folder / name
            target.write_bytes(payload)
            fails(lambda: hb.catalog(folder))
            target.unlink()
        target = folder / "ALIAS.TXT"
        try:
            target.symlink_to(folder / "one.bas")
        except OSError:
            pass
        else:
            fails(lambda: hb.catalog(folder))
            target.unlink()
        for i in range(14):
            (folder / f"F{i}").touch()
        fails(lambda: hb.catalog(folder))
        for i in range(14):
            (folder / f"F{i}").unlink()
        fails(lambda: hb.server(folder, "0.0.0.0", 0))
        fails(lambda: hb.server(folder, "8.8.8.8", 0))
        fails(lambda: hb.server(folder, "127.0.0.1", 0, "INVALID"))

        server, room = hb.server(folder, "127.0.0.1", 0)
        with server:
            worker = threading.Thread(target=server.serve_forever, daemon=True)
            worker.start()
            url = f"http://127.0.0.1:{server.server_port}/h/{room}/catalog/v1"
            try:
                with urllib.request.urlopen(url, timeout=5) as response:
                    assert int(response.headers["Content-Length"]) == len(body)
                    assert response.read() == body
                http_error(url + "/one.bas", 404)
                http_error(url.replace(room, "0"*16), 404)
                http_error(url, 501, "POST")
                assert (folder / "one.bas").read_bytes() == b"print 1\n"
                # Immutable snapshot: the service does not re-read or edit files.
                (folder / "one.bas").write_bytes(b"print 2\n")
                with urllib.request.urlopen(url, timeout=5) as response:
                    assert response.read() == body
            finally:
                server.shutdown()
                worker.join()
    print("HB Link catalog: host + firmware parser + loopback read-only HTTP PASS")


if __name__ == "__main__":
    main()
