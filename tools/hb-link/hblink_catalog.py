"""HB Link v1 metadata-only snapshot, for explicitly chosen trusted-LAN folders."""
import hashlib
import http.server
import ipaddress
import os
import re
import secrets
import stat
from pathlib import Path

MAX_FILES = 16
MAX_BYTES = 4096
NAME = re.compile(r"[A-Z0-9][A-Z0-9_-]{0,7}(?:\.[A-Z0-9_-]{1,3})?", re.ASCII)
ROOM = re.compile(r"[0-9a-f]{16}", re.ASCII)
PRIVATE = tuple(map(ipaddress.IPv4Network, ("10.0.0.0/8", "172.16.0.0/12",
                                            "192.168.0.0/16", "127.0.0.0/8")))


def catalog(directory):
    root = Path(directory)
    if root.is_symlink() or not root.is_dir():
        raise ValueError("select a real directory")
    entries = {}
    for path in root.iterdir():
        before = path.lstat()
        if stat.S_ISDIR(before.st_mode):
            continue  # flat only
        if not stat.S_ISREG(before.st_mode):
            raise ValueError(f"not a regular file: {path.name}")
        name = path.name.upper()
        if not path.name.isascii() or not NAME.fullmatch(name):
            raise ValueError(f"not a supported 8.3 name: {path.name}")
        if name in entries or len(entries) >= MAX_FILES:
            raise ValueError("duplicate name or too many files (max 16)")
        if before.st_size > MAX_BYTES:
            raise ValueError(f"file exceeds 4096 bytes: {path.name}")
        flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
        flags |= getattr(os, "O_BINARY", 0)
        with os.fdopen(os.open(path, flags), "rb") as stream:
            opened = os.fstat(stream.fileno())
            if not stat.S_ISREG(opened.st_mode) or not os.path.samestat(before, opened):
                raise ValueError(f"file changed: {path.name}")
            data = stream.read(MAX_BYTES + 1)
            after = os.fstat(stream.fileno())
        if (len(data) != before.st_size or before.st_size != after.st_size
                or before.st_mtime_ns != after.st_mtime_ns
                or not os.path.samestat(before, path.lstat())):
            raise ValueError(f"file changed: {path.name}")
        entries[name] = (len(data), hashlib.sha256(data).hexdigest())
    lines = ["HBLINK 1"] + [f"{name} {size} {digest}"
                            for name, (size, digest) in sorted(entries.items())] + ["END", ""]
    return "\n".join(lines).encode("ascii")


def server(directory, bind="127.0.0.1", port=8765, room=None):
    """Serve only an immutable catalog; no file bodies or mutation endpoints."""
    address = ipaddress.IPv4Address(bind)
    if not any(address in subnet for subnet in PRIVATE):
        raise ValueError("bind to a specific private IPv4 or loopback address")
    room = secrets.token_hex(8) if room is None else room
    if not ROOM.fullmatch(room):
        raise ValueError("room must be 16 lowercase hex characters")
    body = catalog(directory)
    endpoint = "/h/" + room + "/catalog/v1"

    class Handler(http.server.BaseHTTPRequestHandler):
        def setup(self):
            self.request.settimeout(5)
            super().setup()

        def log_message(self, *_):
            pass  # don't log room tokens

        def do_GET(self):
            if self.path != endpoint:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=us-ascii")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

    return http.server.HTTPServer((str(address), port), Handler), room


def serve(directory, bind, port):
    with_server, room = server(directory, bind, port)
    with with_server:
        print("Metadata-only snapshot; trusted LAN, unencrypted. Ctrl+C stops.")
        print(f"{bind}:{with_server.server_port}/h/{room}", flush=True)
        try:
            with_server.serve_forever()
        except KeyboardInterrupt:
            pass
