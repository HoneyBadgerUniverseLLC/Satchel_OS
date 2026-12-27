#!/usr/bin/env python3
"""Opt-in tests for a running private Depot Telnet/Gopher kiosk."""
import argparse
import hashlib
import ipaddress
import json
from pathlib import Path
import socket
import tempfile
import time

from depot_retro import PRIVATE, load_catalog, wire_text


def read_until(sock, marker):
    data = bytearray()
    while marker not in data and len(data) < 16384:
        chunk = sock.recv(4096)
        if not chunk:
            break
        data.extend(chunk)
    return bytes(data)


def gopher(host, port, selector):
    with socket.create_connection((host, port), timeout=5) as conn:
        conn.sendall(selector + b"\r\n")
        return read_until(conn, b".\r\n")


def verify(host, telnet_port, gopher_port, index):
    address = ipaddress.IPv4Address(host)
    assert any(address in net for net in PRIVATE), "private LAN tests only"
    before = hashlib.sha256(index.read_bytes()).digest()
    with tempfile.TemporaryDirectory() as directory:
        p = Path(directory) / "approved.json"
        p.write_text(json.dumps({"schema": 1, "name": "Satchel Depot",
                                 "packages": [{"name": "Test\tapp", "version": "1.0",
                                               "description": "Esc\x1b[2J"}]}))
        assert "Test?app" in load_catalog(p) and "\x1b" not in load_catalog(p)
        assert wire_text(".\n..\n") == b"..\r\n...\r\n.\r\n"
        p.write_bytes(b" " * 8193)
        try:
            load_catalog(p)
        except ValueError:
            pass
        else:
            raise AssertionError("oversized index accepted")
    print("PASS bounded catalog display and Gopher framing", flush=True)

    menu = gopher(host, gopher_port, b"")
    assert menu.endswith(b".\r\n")
    for selector in (b"/about", b"/catalog", b"/submit"):
        assert b"\t" + selector + b"\t" in menu
    assert b"private LAN" in menu
    assert b"SATCHEL DEPOT" in gopher(host, gopher_port, b"/about")
    assert b"APPROVED APPLICATIONS" in gopher(host, gopher_port, b"/catalog")
    submit = gopher(host, gopher_port, b"/submit")
    assert b"Only reviewed versions" in submit
    assert b"FTPS is the sole submission route" in submit and b"Open an issue" not in submit
    for selector in (b"../etc/passwd", b"/quarantine", b"/catalog\tquery", b"/nonexistent"):
        assert gopher(host, gopher_port, selector).startswith(b"3Selector not available")
    assert not gopher(host, gopher_port, b"x" * 300)
    print("PASS Gopher menu, text pages, unknown/traversal/oversized selectors refused", flush=True)

    prompt = b"Choice (Enter): "
    with socket.create_connection((host, telnet_port), timeout=5) as conn:
        assert b"SATCHEL DEPOT BBS" in read_until(conn, prompt)
        conn.sendall(bytes((255, 253, 1)) + b"1\r\n")
        page = read_until(conn, prompt)
        assert bytes((255, 252, 1)) in page and b"Honey Badger Universe LLC" in page
        conn.sendall(b"2\r\n")
        assert b"APPROVED APPLICATIONS" in read_until(conn, prompt)
        conn.sendall(b"3\r\n")
        assert b"Only reviewed versions" in read_until(conn, prompt)
        conn.sendall(b"cat /etc/passwd\r\n")
        assert b"Unknown choice." in read_until(conn, prompt)
        conn.sendall(b"q\r\n")
        assert b"Thanks for visiting" in read_until(conn, b"Thanks for visiting Satchel Depot!")
    print("PASS Telnet NVT negotiation refusal, menu choices, shell command refused, disconnect", flush=True)
    # A long input cannot create an unbounded session.
    with socket.create_connection((host, telnet_port), timeout=5) as conn:
        assert prompt in read_until(conn, prompt)
        conn.sendall(b"x" * 260)
        assert b"Thanks for visiting" in read_until(conn, b"Thanks for visiting Satchel Depot!")
    time.sleep(0.2)
    held = []
    try:
        for _ in range(8):
            conn = socket.create_connection((host, telnet_port), timeout=5)
            held.append(conn)
            assert prompt in read_until(conn, prompt)
        with socket.create_connection((host, gopher_port), timeout=5) as extra:
            assert extra.recv(1) == b""
    finally:
        for conn in held:
            conn.close()
    time.sleep(0.2)
    assert b"SATCHEL DEPOT" in gopher(host, gopher_port, b"/about")
    assert hashlib.sha256(index.read_bytes()).digest() == before
    print("PASS Telnet input cap, shared connection cap, service recovery, approved index unchanged", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", required=True)
    parser.add_argument("--telnet-port", type=int, default=2323)
    parser.add_argument("--gopher-port", type=int, default=7070)
    parser.add_argument("--index", type=Path, required=True)
    args = parser.parse_args()
    verify(args.host, args.telnet_port, args.gopher_port, args.index)
