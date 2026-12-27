"""HB Link v1 metadata-only snapshot, for explicitly chosen trusted-LAN folders."""
import hashlib
import http.server
import ipaddress
import os
import re
import secrets
import stat
import tempfile
from pathlib import Path

MAX_FILES = 16
MAX_BYTES = 4096
SYNC_MAX_FILES = 64
SYNC_MAX_BYTES = 32768
DIGEST = re.compile(r"[0-9a-f]{64}", re.ASCII)
NAME = re.compile(r"[A-Z0-9][A-Z0-9_-]{0,7}(?:\.[A-Z0-9_-]{1,3})?", re.ASCII)
ROOM = re.compile(r"[0-9a-f]{16}", re.ASCII)
PRIVATE = tuple(map(ipaddress.IPv4Network, ("10.0.0.0/8", "172.16.0.0/12",
                                            "192.168.0.0/16", "127.0.0.0/8")))


def scan(directory, max_files, max_bytes):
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
        if name in entries or len(entries) >= max_files:
            raise ValueError(f"duplicate name or too many files (max {max_files})")
        if before.st_size > max_bytes:
            raise ValueError(f"file exceeds {max_bytes} bytes: {path.name}")
        flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
        flags |= getattr(os, "O_BINARY", 0)
        with os.fdopen(os.open(path, flags), "rb") as stream:
            opened = os.fstat(stream.fileno())
            if not stat.S_ISREG(opened.st_mode) or not os.path.samestat(before, opened):
                raise ValueError(f"file changed: {path.name}")
            data = stream.read(max_bytes + 1)
            after = os.fstat(stream.fileno())
        if (len(data) != before.st_size or before.st_size != after.st_size
                or before.st_mtime_ns != after.st_mtime_ns
                or not os.path.samestat(before, path.lstat())):
            raise ValueError(f"file changed: {path.name}")
        entries[name] = data
    return entries


def encode_catalog(entries, version):
    lines = [f"HBLINK {version}"] + [
        f"{name} {len(data)} {hashlib.sha256(data).hexdigest()}"
        for name, data in sorted(entries.items())] + ["END", ""]
    return "\n".join(lines).encode("ascii")


def catalog(directory):
    return encode_catalog(scan(directory, MAX_FILES, MAX_BYTES), 1)



def _address_room(bind, room):
    address = ipaddress.IPv4Address(bind)
    if not any(address in subnet for subnet in PRIVATE):
        raise ValueError("bind to a specific private IPv4 or loopback address")
    room = secrets.token_hex(8) if room is None else room
    if not ROOM.fullmatch(room):
        raise ValueError("room must be 16 lowercase hex characters")
    return str(address), room


def server(directory, bind="127.0.0.1", port=8765, room=None):
    """Serve only an immutable catalog; no file bodies or mutation endpoints."""
    address, room = _address_room(bind, room)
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

def sync_server(directory, bind="127.0.0.1", port=8765, room=None):
    """Explicit v2 share. GET verified bytes; POST only creates a missing file."""
    address, room = _address_room(bind, room)
    original = Path(directory)
    if original.is_symlink() or not original.is_dir():
        raise ValueError("select a real directory")
    root = original.resolve(strict=True)
    root_stat = root.stat()
    prefix = "/h/" + room + "/"
    file_prefix = prefix + "sync/v2/file/"
    scan(root, SYNC_MAX_FILES, SYNC_MAX_BYTES)  # fail before listening

    def current():
        if root.is_symlink() or not os.path.samestat(root_stat, root.stat()):
            raise ValueError("share directory changed")
        return scan(root, SYNC_MAX_FILES, SYNC_MAX_BYTES)

    class Handler(http.server.BaseHTTPRequestHandler):
        def setup(self):
            self.request.settimeout(15)
            super().setup()

        def log_message(self, *_):
            pass

        def reply(self, code, data=b"", kind="text/plain"):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(data)

        def file_parts(self):
            if not self.path.startswith(file_prefix):
                return None
            parts = self.path[len(file_prefix):].split("/")
            if len(parts) != 2 or not NAME.fullmatch(parts[0]) or not DIGEST.fullmatch(parts[1]):
                return None
            return parts

        def do_GET(self):
            try:
                if self.path == prefix + "catalog/v2":
                    self.reply(200, encode_catalog(current(), 2))
                    return
                parts = self.file_parts()
                if not parts:
                    self.reply(404)
                    return
                name, expected = parts
                data = current().get(name)
                if data is None or hashlib.sha256(data).hexdigest() != expected:
                    self.reply(409)  # preview changed; refresh
                    return
                self.reply(200, data, "application/octet-stream")
            except (OSError, ValueError):
                self.reply(409)

        def do_POST(self):
            parts = self.file_parts()
            sizes = self.headers.get_all("Content-Length") or []
            if not parts:
                self.reply(404)
                return
            if (len(sizes) != 1 or not re.fullmatch(r"0|[1-9][0-9]{0,4}", sizes[0])
                    or self.headers.get("Transfer-Encoding") is not None
                    or int(sizes[0]) > SYNC_MAX_BYTES):
                self.reply(400)
                return
            name, expected = parts
            try:
                data = self.rfile.read(int(sizes[0]))
                if len(data) != int(sizes[0]) or hashlib.sha256(data).hexdigest() != expected:
                    self.reply(422)
                    return
                entries = current()
                if (len(entries) >= SYNC_MAX_FILES or name in entries
                        or any(p.name.upper() == name for p in root.iterdir())):
                    self.reply(409)
                    return
                # Stage and fsync before publishing; link is exclusive and
                # never replaces a destination. Fail closed without hard links.
                temp = None
                try:
                    with tempfile.NamedTemporaryFile(dir=root, prefix=".hblink-", delete=False) as f:
                        temp = Path(f.name)
                        f.write(data)
                        f.flush()
                        os.fsync(f.fileno())
                    if root.is_symlink() or not os.path.samestat(root_stat, root.stat()):
                        raise ValueError("share directory changed")
                    if any(p.name.upper() == name for p in root.iterdir()):
                        self.reply(409)
                        return
                    with temp.open("rb") as staged:
                        verified = staged.read(SYNC_MAX_BYTES + 1)
                    if len(verified) != len(data) or hashlib.sha256(verified).hexdigest() != expected:
                        raise ValueError("staged file verification failed")
                    os.link(temp, root / name)
                    if not os.path.samestat(temp.stat(), (root / name).lstat()):
                        raise ValueError("published file changed")
                finally:
                    if temp is not None:
                        temp.unlink(missing_ok=True)
                self.reply(200, ("OK " + expected + "\n").encode("ascii"))
            except (OSError, ValueError):
                self.reply(409)

    return http.server.HTTPServer((address, port), Handler), room


def serve_sync(directory, bind, port):
    httpd, room = sync_server(directory, bind, port)
    with httpd:
        print("HB Link v2: trusted LAN, unencrypted, new-file writes allowed. Ctrl+C stops.")
        print(f"{bind}:{httpd.server_port}/h/{room}", flush=True)
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass
