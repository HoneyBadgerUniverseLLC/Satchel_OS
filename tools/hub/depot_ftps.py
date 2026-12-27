#!/usr/bin/env python3
"""Private LAN-only FTPS prototype for untrusted Depot submission ZIPs.

Run only with an explicit private configuration, never in the published
catalogue directory. No upload is extracted, executed, or approved here.
"""
import argparse
import errno
import ipaddress
import json
import os
from pathlib import Path
import re

from OpenSSL import SSL
from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.filesystems import AbstractedFS
from pyftpdlib.handlers import TLS_FTPHandler
from pyftpdlib.servers import FTPServer

MAX_UPLOAD = 8 * 1024 * 1024
MAX_FILES = 64
ZIP_NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,79}\.zip", re.ASCII)
PRIVATE = tuple(ipaddress.ip_network(n) for n in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"))


class BoundedFile:
    def __init__(self, file):
        self.file = file
        self.written = 0

    def __getattr__(self, name):
        return getattr(self.file, name)

    def write(self, data):
        if self.written + len(data) > MAX_UPLOAD:
            raise OSError(errno.EFBIG, "submission exceeds 8 MiB")
        count = self.file.write(data)
        self.written += count
        return count


def serve(config):
    bind = ipaddress.IPv4Address(config["bind"])
    subnet = ipaddress.IPv4Network(config["subnet"])
    port = int(config["port"])
    root = Path(config["quarantine"]).resolve(strict=True)
    if not (bind in subnet and any(subnet.subnet_of(net) for net in PRIVATE)):
        raise ValueError("explicit RFC1918 LAN address and subnet are required")
    if not 1024 <= port <= 65535 or not root.is_dir() or root.stat().st_mode & 0o077:
        raise ValueError("nonprivileged port and private quarantine required")
    if len(config["password"]) < 20:
        raise ValueError("use a strong submission password")

    class QuarantineFS(AbstractedFS):
        def open(self, filename, mode):
            path = Path(filename)
            if (mode != "wb" or path.parent.resolve() != root
                    or not ZIP_NAME.fullmatch(path.name)
                    or len(list(root.iterdir())) >= MAX_FILES):
                raise OSError(errno.EACCES, "upload denied")
            return BoundedFile(path.open("xb"))

    class DropOff(TLS_FTPHandler):
        abstracted_fs = QuarantineFS
        tls_control_required = True
        tls_data_required = True
        permit_foreign_addresses = False
        permit_privileged_ports = False
        passive_ports = range(50120, 50128)
        timeout = 60
        banner = "Satchel Depot private submission drop-off (FTPS)."

        def on_connect(self):
            try:
                allowed = ipaddress.IPv4Address(self.remote_ip) in subnet
            except ValueError:
                allowed = False
            if not allowed:
                self.close()

        def ftp_STOR(self, file, mode="w"):
            self._restart_position = 0
            if mode != "w" or self._current_type != "i":
                self.respond("550 Binary ZIP uploads only.")
                return
            return super().ftp_STOR(file, mode)

        def ftp_STOU(self, line):
            self.respond("550 Provide a unique ZIP filename.")

        def ftp_REST(self, line):
            self.respond("550 Resuming uploads is disabled.")

        def ftp_PORT(self, line):
            self.respond("550 Passive FTPS only.")

        def ftp_EPRT(self, line):
            self.respond("550 Passive FTPS only.")

        def on_incomplete_file_received(self, file):
            path = Path(file)
            if path.parent.resolve() == root and ZIP_NAME.fullmatch(path.name):
                path.unlink(missing_ok=True)

    auth = DummyAuthorizer()
    # w = upload; no retrieval, listing, directory creation, deletion, or rename.
    auth.add_user("submit", config["password"], str(root), perm="w")
    DropOff.authorizer = auth
    DropOff.certfile = config["cert"]
    DropOff.keyfile = config["key"]
    context = DropOff.get_ssl_context()
    context.set_min_proto_version(SSL.TLS1_2_VERSION)
    context.check_privatekey()
    server = FTPServer((str(bind), port), DropOff)
    server.max_cons = 8
    server.max_cons_per_ip = 3
    print(f"LAN-only Depot FTPS listening on {bind}:{port}; quarantine only", flush=True)
    try:
        server.serve_forever()
    finally:
        server.close_all()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", required=True, type=Path)
    args = parser.parse_args()
    if args.config.stat().st_mode & 0o077:
        parser.error("private configuration must be mode 0600")
    os.umask(0o077)
    serve(json.loads(args.config.read_text(encoding="utf-8")))


if __name__ == "__main__":
    main()
