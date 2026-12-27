#!/usr/bin/env python3
"""Local, TLS-verified Remote Console host and refusal contract tests."""
import pathlib
import socket
import ssl
import subprocess
import tempfile
import threading
import unittest
import remote_console as rc

TOKEN = "0123456789abcdef0123456789abcdef"
AUTH = b"Bearer " + TOKEN.encode("ascii")
HELLO = b"HBRC/1 0 HELLO\n"
INFO = b"HBRC/1 1 INFO 7.0.0 21 83504 0 0\n"
POWER = b"HBRC/1 2 POWER 100 0 150 normal\n"
JOBS = b"HBRC/1 3 JOBS 1 0 0 0 0 0\n"


def request(body, auth=AUTH):
    return (b"POST /hbrc/v1/exchange HTTP/1.0\r\nHost: localhost:8443\r\n"
            b"Authorization: " + auth + b"\r\nContent-Type: text/plain\r\n"
            b"Content-Length: " + str(len(body)).encode() + b"\r\nConnection: close\r\n\r\n" + body)


class ContractTests(unittest.TestCase):
    def test_session(self):
        reports = []
        s = rc.Session(rc.OPS, token=TOKEN, emit=reports.append)
        self.assertEqual(s.accept(b"Bearer incorrect", HELLO), (403, b""))
        self.assertEqual(s.cursor, 0)
        for i, body in enumerate((HELLO, INFO, POWER, JOBS)):
            self.assertEqual(s.accept(AUTH, body),
                             (200, f"HBRC/1 {i+1} {s.operations[i]}\n".encode()))
        self.assertTrue(s.completed)
        self.assertEqual(reports, [b.decode().rstrip() for b in (INFO, POWER, JOBS)])
        self.assertEqual(s.accept(AUTH, HELLO), (403, b""))

    def test_replay_cancels_session(self):
        s = rc.Session(["INFO"], token=TOKEN, emit=lambda _: None)
        self.assertEqual(s.accept(AUTH, HELLO)[0], 200)
        self.assertEqual(s.accept(AUTH, HELLO)[0], 400)
        self.assertTrue(s.ended)
        self.assertFalse(s.completed)

    def test_report_refusal(self):
        for body in (b"HBRC/1 1 INFO 7.0.0 /SECRET\n",
                     b"HBRC/1 2 INFO 7.0.0 21 83504 0 0\n",
                     b"HBRC/1 1 INFO 7.0.0 21 83504 0 0\x1b\n",
                     b"HBRC/1 1 POWER 100 0 150 normal\n"):
            s = rc.Session(["INFO"], token=TOKEN, emit=lambda _: self.fail("invalid report emitted"))
            s.accept(AUTH, HELLO)
            self.assertEqual(s.accept(AUTH, body)[0], 400)
            self.assertTrue(s.ended)
        s = rc.Session(["POWER"], token=TOKEN, emit=lambda _: None)
        s.accept(AUTH, HELLO)
        self.assertEqual(s.accept(AUTH, b"HBRC/1 1 POWER 101 0 150 normal\n")[0], 400)

    def test_expiration_and_attempt_limits(self):
        now = [0.]
        s = rc.Session(["INFO"], token=TOKEN, now=lambda: now[0])
        now[0] = 181
        self.assertEqual(s.accept(AUTH, HELLO)[0], 403)
        now[0] = 0
        s = rc.Session(["INFO"], token=TOKEN, now=lambda: now[0])
        s.accept(AUTH, HELLO)
        now[0] = 16
        self.assertEqual(s.accept(AUTH, INFO)[0], 403)
        s = rc.Session(["INFO"], token=TOKEN)
        for _ in range(8):
            self.assertEqual(s.accept(b"bad", HELLO)[0], 403)
        self.assertTrue(s.ended)

    def test_request_bounds(self):
        raw = request(HELLO)
        for stop in range(len(raw)):
            self.assertIsNone(rc.parse_post(raw[:stop]))
        self.assertEqual(rc.parse_post(raw), (AUTH, HELLO))
        for bad in (raw + b"extra", raw.replace(b"Content-Length: 15", b"Content-Length: 015"),
                    raw.replace(b"Host: localhost:8443", b"Host: localhost:8443\r\nHost: other"),
                    raw.replace(b"Content-Type: text/plain", b"Transfer-Encoding: chunked"),
                    raw.replace(b"/hbrc/v1/exchange", b"/elsewhere"),
                    b"x" * 513):
            with self.assertRaises(ValueError):
                rc.parse_post(bad)
        self.assertFalse(rc.permitted_bind("0.0.0.0"))
        self.assertFalse(rc.permitted_bind("8.8.8.8"))
        self.assertTrue(rc.permitted_bind("192.168.1.4"))
        self.assertTrue(rc.permitted_bind("127.0.0.1"))


class TlsTests(unittest.TestCase):
    def test_verified_tls_and_pairing(self):
        with tempfile.TemporaryDirectory() as tmp:
            cert = pathlib.Path(tmp, "cert.pem")
            key = pathlib.Path(tmp, "key.pem")
            subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                            "-days", "1", "-subj", "/CN=localhost",
                            "-addext", "subjectAltName=DNS:localhost",
                            "-keyout", str(key), "-out", str(cert)], check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            reports = []
            session = rc.Session(rc.OPS, token=TOKEN, emit=reports.append)
            with rc.ConsoleServer(("127.0.0.1", 0), rc.tls_context(cert, key), session) as server:
                address = server.server_address
                worker = threading.Thread(target=server.serve_forever, daemon=True)
                worker.start()
                try:
                    trusted = ssl.create_default_context(cafile=str(cert))
                    def exchange(body, auth=AUTH, context=trusted, name="localhost"):
                        with socket.create_connection(address, timeout=3) as raw:
                            with context.wrap_socket(raw, server_hostname=name) as conn:
                                conn.sendall(request(body, auth))
                                chunks = []
                                while data := conn.recv(512):
                                    chunks.append(data)
                                conn.unwrap().close()
                                return b"".join(chunks)
                    with self.assertRaises(ssl.SSLCertVerificationError):
                        exchange(HELLO, name="wrong.example")
                    with self.assertRaises(ssl.SSLCertVerificationError):
                        exchange(HELLO, context=ssl.create_default_context())
                    self.assertEqual(session.cursor, 0)
                    self.assertIn(b"403 Forbidden", exchange(HELLO, b"Bearer wrong"))
                    self.assertEqual(session.cursor, 0)
                    for i, body in enumerate((HELLO, INFO, POWER,JOBS)):
                        expected = f"HBRC/1 {i+1} {session.operations[i]}\n".encode()
                        response = exchange(body)
                        self.assertEqual(response, (f"HTTP/1.0 200 OK\r\nContent-Length: {len(expected)}\r\n"
                                                    "Connection: close\r\n\r\n").encode() + expected)
                    self.assertTrue(session.completed)
                    self.assertEqual(len(reports), 3)
                finally:
                    server.shutdown()
                    worker.join(3)


if __name__ == "__main__":
    unittest.main()
