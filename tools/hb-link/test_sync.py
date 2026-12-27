#!/usr/bin/env python3
"""HB Link v2 loopback integration: exact firmware parsers, verified copies, conflicts."""
import hashlib
import os
from pathlib import Path
import shlex
import socket
import subprocess
import tempfile
import threading
import urllib.error
import urllib.request

import hblink_catalog as hb

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[1] / "picocalc" / "src"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def request(url, body=None, expected=200):
    req = urllib.request.Request(url, data=body, method="GET" if body is None else "POST")
    try:
        with urllib.request.urlopen(req, timeout=8) as response:
            assert response.status == expected
            return response.read()
    except urllib.error.HTTPError as exc:
        assert exc.code == expected, (url, exc.code, expected)
        exc.close()
        return None


def main():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        check = root / "catalog-check"
        subprocess.run(shlex.split(os.environ.get("CC", "cc")) +
                       ["-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(SRC),
                        str(HERE / "catalog_check.c"), str(SRC / "core/sha256.c"),
                        "-o", str(check)], check=True)

        def parse(mode, data, ok=True):
            result = subprocess.run([str(check), mode], input=data, capture_output=True)
            assert (result.returncode == 0) == ok, (mode, result.stderr)
            return result.stdout

        # Test maximum valid inventory and file size, and reject over-limit,
        # duplicate, invalid-name, wrong-size, and noncanonical catalog data.
        entries = {f"F{i:02}.BIN": bytes([i])*32768 for i in range(64)}
        wire = hb.encode_catalog(entries, 2)
        assert parse("v2", wire) == wire[9:-4]
        parse("v1", wire, False)
        parse("v2", wire.replace(b"HBLINK 2", b"HBLINK 1"), False)
        parse("v2", wire.replace(b"32768", b"32769", 1), False)
        parse("v2", wire.replace(b"F01.BIN", b"F00.BIN", 1), False)
        parse("v2", wire[:-4], False)
        parse("v2", wire.replace(b"F00.BIN", b"../BAD", 1), False)
        parse("v2", hb.encode_catalog({**entries, "EXTRA": b""}, 2), False)

        # Exercise the exact firmware HTTP parser with binary bodies and
        # interrupted, forged, duplicate-length or non-200 responses.
        payload = b"\0\r\n\r\n\xff" * 5461 + b"\x01\x02"
        raw = (f"HTTP/1.0 200 OK\r\nContent-Length: {len(payload)}\r\n"
               "Connection: close\r\n\r\n").encode() + payload
        assert parse("http", raw) == payload
        for bad in (raw[:-1], raw+b"x", raw.replace(b"200 OK", b"404 XX", 1),
                    raw.replace(b"Content-Length:", b"X-Content-Length:", 1),
                    raw.replace(b"Connection: close", b"Content-Length: 0", 1),
                    raw.replace(b"Connection: close", b"content-length: 0", 1),
                    raw.replace(b"Connection: close", b"Transfer-Encoding: chunked", 1)):
            parse("http", bad, False)
        assert parse("http", b"HTTP/1.0 200 OK\r\nContent-Length: 0\r\n\r\n") == b""

        share = root / "share"
        share.mkdir()
        local = root / "local"
        local.mkdir()
        for i in range(20):
            (share / f"F{i:02}.TXT").write_bytes(f"remote {i}".encode())
        binary = bytes(range(256))*128
        (share / "BIG.BIN").write_bytes(binary)
        (share / "ZERO.TXT").touch()
        (share / "CLASH.TXT").write_bytes(b"remote content")
        (share / "SAME.TXT").write_bytes(b"same")
        (share / "SUBDIR").mkdir()
        (local / "PUSH.BIN").write_bytes(binary[::-1])
        (local / "CLASH.TXT").write_bytes(b"local content")
        (local / "SAME.TXT").write_bytes(b"same")
        (local / "EMPTY.TXT").touch()

        srv, room = hb.sync_server(share, "127.0.0.1", 0)
        with srv:
            worker = threading.Thread(target=srv.serve_forever, daemon=True)
            worker.start()
            base = f"http://127.0.0.1:{srv.server_port}/h/{room}"
            def file_url(name, data):
                return f"{base}/sync/v2/file/{name}/{digest(data)}"
            def local_entries(path):
                return hb.scan(path, hb.SYNC_MAX_FILES, hb.SYNC_MAX_BYTES)
            def raw_http(method, suffix, payload=b""):
                with socket.create_connection(("127.0.0.1", srv.server_port), timeout=5) as sock:
                    header = (f"{method} /h/{room}/{suffix} HTTP/1.0\r\nHost: localhost\r\n"
                              f"Content-Length: {len(payload)}\r\nConnection: close\r\n\r\n")
                    sock.sendall(header.encode())
                    for offset in range(0, len(payload), 1024):
                        sock.sendall(payload[offset:offset+1024])
                    response = bytearray()
                    while True:
                        chunk = sock.recv(4096)
                        if not chunk:
                            break
                        response.extend(chunk)
                    return bytes(response)
            try:
                previous = request(base + "/catalog/v2")
                assert parse("v2", previous) == previous[9:-4]
                local_wire = hb.encode_catalog(local_entries(local), 2)
                assert parse("plan", local_wire+b"NEXT\n"+previous) == b"22 2 1 1\n"
                assert request(file_url("BIG.BIN", binary)) == binary
                assert parse("http", raw_http("GET", "sync/v2/file/BIG.BIN/"+digest(binary))) == binary
                assert request(file_url("ZERO.TXT", b"")) == b""
                request(file_url("BIG.BIN", b"bad"), expected=409)
                request(file_url("BIG.BIN", binary).replace(room, "f"*16), expected=404)
                request(file_url("../BIG.BIN", binary), expected=404)
                request(file_url("CLASH.TXT", b"replacement"), b"replacement", 409)
                request(file_url("BAD.BIN", b"good"), b"bad", 422)
                request(file_url("TOOBIG", b"x"*32769), b"x"*32769, 400)
                request(file_url("SUBDIR", b"x"), b"x", 409)
                assert not (share/"BAD.BIN").exists()
                assert not (share/"TOOBIG").exists()

                # Truncated upload must not create a file: signal write EOF
                # after sending only part of a declared payload.
                with socket.create_connection(("127.0.0.1", srv.server_port), timeout=5) as sock:
                    target = f"/h/{room}/sync/v2/file/SHORT.BIN/{digest(b'1234')}"
                    sock.sendall((f"POST {target} HTTP/1.0\r\nHost: localhost\r\n"
                                  "Content-Length: 4\r\n\r\n12").encode())
                    sock.shutdown(socket.SHUT_WR)
                    assert b"422" in sock.recv(512)
                assert not (share/"SHORT.BIN").exists()

                # Stale preview: refuse old content; a new catalog is different.
                (share/"F00.TXT").write_bytes(b"changed")
                request(file_url("F00.TXT", b"remote 0"), expected=409)
                assert request(base+"/catalog/v2") != previous

                # Two-way missing-only sync on fixtures: actual server transfers,
                # exact same hash/length checks, exclusive creates, conflicts untouched.
                before_remote = local_entries(share)
                before_local = local_entries(local)
                for name, data in before_remote.items():
                    if name not in before_local:
                        received = request(file_url(name, data))
                        assert len(received) == len(data) and digest(received) == digest(data)
                        with (local/name).open("xb") as out:
                            out.write(received)
                        assert (local/name).read_bytes() == data
                for name, data in before_local.items():
                    if name not in before_remote:
                        ack = raw_http("POST", f"sync/v2/file/{name}/{digest(data)}", data)
                        assert parse("http", ack) == ("OK "+digest(data)+"\n").encode()
                        assert (share/name).read_bytes() == data
                after_remote = request(base+"/catalog/v2")
                after_local = hb.encode_catalog(local_entries(local), 2)
                assert parse("plan", after_local+b"NEXT\n"+after_remote) == b"0 0 1 25\n"
                assert (share/"CLASH.TXT").read_bytes() == b"remote content"
                assert (local/"CLASH.TXT").read_bytes() == b"local content"
                request(file_url("PUSH.BIN", binary[::-1]), binary[::-1], 409)
                assert not list(share.glob(".hblink-*"))
                # Case-insensitive collision on any filesystem.
                request(file_url("F00.TXT", b"replacement"), b"replacement", 409)
                while len(local_entries(share)) < 64:
                    count = len(local_entries(share))
                    (share/f"N{count:02}.TXT").touch()
                assert parse("v2", request(base+"/catalog/v2"))
                request(file_url("OVERFLOW", b""), b"", 409)
                assert not (share/"OVERFLOW").exists()
            finally:
                srv.shutdown()
                worker.join()
    print("HB Link v2: 64-file inventory, 32 KiB binary, plan, strict HTTP, verified pull/push and rejection PASS")


if __name__ == "__main__":
    main()
