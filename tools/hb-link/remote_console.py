#!/usr/bin/env python3
"""One locally started, one-pairing, read-only Satchel Remote Console host."""
import argparse
import hmac
import ipaddress
import re
import secrets
import socket
import socketserver
import ssl
import sys
import time

PATH = b"/hbrc/v1/exchange"
MAX_REQUEST = 512
MAX_REPORT = 160
MAX_OPERATIONS = 64
SESSION_SECONDS = 180
IDLE_SECONDS = 15
OPS = ("INFO", "POWER", "JOBS")
PRIVATE_NETS = tuple(ipaddress.IPv4Network(x) for x in
                     ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"))


def permitted_bind(value):
    addr = ipaddress.IPv4Address(value)
    return addr.is_loopback or any(addr in net for net in PRIVATE_NETS)


class Session:
    def __init__(self, operations, token=None, emit=print, now=time.monotonic):
        operations = tuple(operations)
        if not 1 <= len(operations) < MAX_OPERATIONS or any(op not in OPS for op in operations):
            raise ValueError("Choose 1–63 diagnostic operations")
        self.operations = operations + ("STOP",)
        self.token = token if token is not None else secrets.token_hex(16)
        if not re.fullmatch(r"[0-9a-f]{32}", self.token):
            raise ValueError("Invalid pairing token")
        self.now = now
        self.deadline = now() + SESSION_SECONDS
        self.idle_deadline = self.deadline
        self.cursor = 0
        self.failures = 0
        self.ended = False
        self.completed = False
        self.emit = emit

    def live(self):
        if self.now() >= min(self.deadline, self.idle_deadline):
            self.ended = True
        return not self.ended

    def authorize(self, auth):
        if not self.live():
            return False
        if not hmac.compare_digest(auth, b"Bearer " + self.token.encode("ascii")):
            self.failures += 1
            if self.failures >= 8:
                self.ended = True
            return False
        return True

    def valid_report(self, body):
        if self.cursor == 0:
            return body == b"HBRC/1 0 HELLO\n"
        prefix = f"HBRC/1 {self.cursor} {self.operations[self.cursor - 1]} ".encode("ascii")
        if not body.startswith(prefix) or not body.endswith(b"\n"):
            return False
        fields = body[len(prefix):-1]
        op = self.operations[self.cursor - 1]
        if op == "INFO":
            return re.fullmatch(rb"[0-9]{1,4}\.[0-9]{1,4}\.[0-9]{1,4}( [0-9]{1,10}){4}", fields) is not None
        if op == "POWER":
            match = re.fullmatch(rb"(-1|[0-9]{1,3}) ([01]) ([0-9]{1,3}) (normal|save|off)", fields)
            return match is not None and -1 <= int(match[1]) <= 100
        if op == "JOBS":
            return (re.fullmatch(rb"[0-6]( [0-6]){5}", fields) is not None and
                    sum(map(int, fields.split())) <= 6)
        return False

    def accept(self, auth, body):
        if not self.authorize(auth):
            return 403, b""
        if len(body) > MAX_REPORT or not self.valid_report(body):
            self.ended = True
            return 400, b""
        if self.cursor:
            # The strict report schema excludes credentials, paths, control
            # characters and arbitrary terminal text.
            self.emit(body.decode("ascii").rstrip("\n"))
        op = self.operations[self.cursor]
        self.cursor += 1
        response = f"HBRC/1 {self.cursor} {op}\n".encode("ascii")
        self.idle_deadline = self.now() + IDLE_SECONDS
        if op == "STOP":
            self.ended = self.completed = True
        return 200, response


def parse_post(raw):
    """Exact request header/body grammar used by the device. No ambiguity."""
    if len(raw) > MAX_REQUEST:
        raise ValueError("oversized request")
    header, marker, body = raw.partition(b"\r\n\r\n")
    if not marker:
        return None
    fields = header.split(b"\r\n")
    if (len(fields) != 6 or fields[0] != b"POST " + PATH + b" HTTP/1.0" or
            re.fullmatch(rb"Host: [A-Za-z0-9.-]{1,127}:[0-9]{1,5}", fields[1]) is None or
            not fields[2].startswith(b"Authorization: ") or
            fields[3] != b"Content-Type: text/plain" or
            not fields[4].startswith(b"Content-Length: ") or fields[5] != b"Connection: close"):
        raise ValueError("invalid header")
    length = fields[4][len(b"Content-Length: "):]
    if re.fullmatch(rb"[1-9][0-9]{0,2}", length) is None:
        raise ValueError("invalid length")
    count = int(length)
    if count > MAX_REPORT or len(body) > count:
        raise ValueError("invalid body size")
    if len(body) < count:
        return None
    return fields[2][len(b"Authorization: "):], body


def read_post(conn, session):
    raw = bytearray()
    deadline = min(session.deadline, session.idle_deadline, time.monotonic() + 8)
    while time.monotonic() < deadline:
        parsed = parse_post(bytes(raw))
        if parsed is not None:
            return parsed
        if len(raw) == MAX_REQUEST:
            break
        conn.settimeout(max(0.01, deadline - time.monotonic()))
        data = conn.recv(MAX_REQUEST - len(raw))
        if not data:
            break
        raw.extend(data)
    raise ValueError("incomplete request")


def reply(conn, status, body):
    labels = {200: "OK", 400: "Bad Request", 403: "Forbidden"}
    header = (f"HTTP/1.0 {status} {labels[status]}\r\nContent-Length: {len(body)}\r\n"
              "Connection: close\r\n\r\n").encode("ascii")
    conn.sendall(header + body)


class ConsoleServer(socketserver.TCPServer):
    allow_reuse_address = False
    timeout = 0.25

    def __init__(self, address, context, session):
        if not permitted_bind(address[0]):
            raise ValueError("Bind must be a specific private IPv4 or loopback address")
        self.context = context
        self.session = session
        super().__init__(address, ConsoleHandler)

    def verify_request(self, request, client_address):
        # No public-network peers even if a router forwards a private bind.
        return permitted_bind(client_address[0])


class ConsoleHandler(socketserver.BaseRequestHandler):
    def handle(self):
        session = self.server.session
        if not session.live():
            return
        raw = self.request
        raw.settimeout(max(0.01, min(8, session.deadline - time.monotonic(),
                                   session.idle_deadline - time.monotonic())))
        try:
            with self.server.context.wrap_socket(raw, server_side=True) as conn:
                try:
                    auth, body = read_post(conn, session)
                except (ValueError, OSError):
                    return
                status, response = session.accept(auth, body)
                conn.settimeout(2)
                reply(conn, status, response)
                # An authenticated TLS close is mandatory on the device.
                # If the peer vanishes, never roll back or re-issue an operation.
                try:
                    conn.unwrap().close()
                except (OSError, ssl.SSLError):
                    pass
        except (OSError, ssl.SSLError):
            # Never log request bytes or TLS errors containing peer material.
            pass


def tls_context(cert, key):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(cert, key)
    return context


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", required=True, help="Specific private IPv4 address (not wildcard)")
    parser.add_argument("--port", type=int, default=8443)
    parser.add_argument("--cert", required=True, help="Trusted server certificate chain")
    parser.add_argument("--key", required=True, help="Server private key")
    parser.add_argument("--ops", nargs="+", choices=OPS, default=list(OPS))
    args = parser.parse_args()
    if not sys.stdout.isatty() or not sys.stdin.isatty():
        parser.error("Run in an authenticated local interactive terminal; do not redirect pairing output")
    if not 1 <= args.port <= 65535:
        parser.error("Invalid port")
    try:
        context = tls_context(args.cert, args.key)
        session = Session(args.ops)
        with ConsoleServer((args.bind, args.port), context, session) as server:
            print(f"One session on {args.bind}:{args.port}; expires in {SESSION_SECONDS}s.")
            print("Pairing token (enter locally on PicoCalc; do not share or save):", session.token)
            while session.live():
                server.handle_request()
        print("STOP issued; session closed (receipt not acknowledged)." if session.completed else "Session expired or refused.")
        return 0 if session.completed else 1
    except KeyboardInterrupt:
        print("\nSession stopped by local operator.")
        return 1
    except (OSError, ValueError) as exc:
        # Setup exceptions contain no token or request bytes.
        print(f"Remote Console setup failed: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
