#!/usr/bin/env python3
"""Tests for HB Link opt-in screen capture framing and host handling."""
import os
import struct
import sys
import tempfile
import zlib
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import hblink as hb  # noqa: E402


def make_header(cols=2, rows=1, magic=b"HBSN", version=1, kind=1, flags=0,
                width=None, height=None, payload_len=None, header_crc=None):
    if width is None:
        width = cols * 8
    if height is None:
        height = rows * 16
    if payload_len is None:
        payload_len = cols * rows * hb.CAPTURE_CELL_SIZE
    prefix = (magic + bytes([version, kind]) +
              struct.pack(">HHHHHI", flags, width, height, cols, rows, payload_len))
    crc = hb.capture_crc32(prefix) if header_crc is None else header_crc
    return prefix + struct.pack(">I", crc)


def make_cell(glyph, fg, bg):
    assert len(glyph) == 16 and len(fg) == 3 and len(bg) == 3
    return bytes(glyph) + bytes(fg) + bytes(bg)


def make_frame(cols=2, rows=1, cells=None):
    if cells is None:
        cells = [make_cell(bytes(16), (10, 20, 30), (1, 2, 3)) for _ in range(cols * rows)]
    payload = b"".join(cells)
    header = make_header(cols, rows, payload_len=len(payload))
    return header + payload + struct.pack(">I", hb.capture_crc32(payload))


def expect_raises(exc_type, func):
    try:
        func()
    except exc_type as exc:
        return exc
    raise AssertionError(f"expected {exc_type.__name__}")


class FakeSerial:
    def __init__(self, rx=b"", disconnect_after=None, fail_write=False, cancel_response=b""):
        self.rx = bytearray(rx)
        self.tx = bytearray()
        self.consumed = 0
        self.disconnect_after = disconnect_after
        self.fail_write = fail_write
        self.cancel_response = cancel_response

    def __enter__(self):
        return self

    def __exit__(self, *args):
        return False

    def write(self, data):
        if self.fail_write:
            raise OSError("disconnected write")
        self.tx.extend(data)
        if bytes(data) == b"\x03" and self.cancel_response:
            self.rx.extend(self.cancel_response)
        return len(data)

    def read(self, n):
        if self.disconnect_after is not None and self.consumed >= self.disconnect_after:
            raise OSError("disconnected read")
        if not self.rx:
            return b""
        limit = n
        if self.disconnect_after is not None:
            limit = min(limit, self.disconnect_after - self.consumed)
        chunk = bytes(self.rx[:limit])
        del self.rx[:limit]
        self.consumed += len(chunk)
        return chunk


def parse_png(data):
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    pos = 8
    chunks = []
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        payload = data[pos + 8:pos + 8 + length]
        crc = struct.unpack(">I", data[pos + 8 + length:pos + 12 + length])[0]
        assert crc == zlib.crc32(kind + payload) & 0xFFFFFFFF
        chunks.append((kind, payload))
        pos += 12 + length
    assert chunks[0][0] == b"IHDR" and chunks[-1][0] == b"IEND"
    width, height, depth, color, _, _, _ = struct.unpack(">IIBBBBB", chunks[0][1])
    raw = zlib.decompress(b"".join(payload for kind, payload in chunks if kind == b"IDAT"))
    return width, height, depth, color, raw


def checks():
    # Standard CRC vector shared with the firmware C tests.
    assert hb.capture_crc32(b"123456789") == 0xCBF43926

    # Header parsing and bounds.
    header = make_header()
    info = hb.parse_capture_header(header)
    assert info == {"version": 1, "kind": 1, "flags": 0, "width": 16, "height": 16,
                    "cols": 2, "rows": 1, "payload_len": 44}
    expect_raises(hb.CaptureError, lambda: hb.parse_capture_header(header[:-1]))
    for bad in [
        make_header(magic=b"BAD!"),
        make_header(version=2),
        make_header(kind=2),
        make_header(flags=1),
        make_header(header_crc=0),
        make_header(cols=0, rows=1, payload_len=0),
        make_header(cols=2, rows=1, width=15),
        make_header(cols=2, rows=1, height=15),
        make_header(cols=2, rows=1, payload_len=43),
        make_header(cols=41, rows=20, payload_len=41 * 20 * 22),
        make_header(cols=40, rows=21, payload_len=40 * 21 * 22),
    ]:
        expect_raises(hb.CaptureError, lambda b=bad: hb.parse_capture_header(b))

    # Valid capture with marker prelude and shell prompt consumption.
    glyph0 = bytearray(16)
    glyph0[0] = 0x80
    glyph0[1] = 0x01
    glyph1 = bytearray(16)
    glyph1[1] = 0x80
    cells = [make_cell(glyph0, (10, 20, 30), (1, 2, 3)),
             make_cell(glyph1, (40, 50, 60), (4, 5, 6))]
    frame = make_frame(cells=cells)
    # The firmware's default prompt ends with " > " (custom PROMPT='%c> ').
    fake = FakeSerial(b"hbcapture\r\n" + frame + b"/ > ")
    got_info, got_payload = hb.capture_snapshot(fake, timeout=1.0)
    assert got_info == info and got_payload == b"".join(cells)
    assert fake.tx == b"hbcapture\r"
    assert not fake.rx

    # Rendering uses glyph bits and foreground/background colours exactly.
    rgb = hb.render_capture(info, got_payload)
    assert len(rgb) == 16 * 16 * 3
    for bad_info, bad_payload in [
        (dict(info, cols=0, width=0), b""),
        (dict(info, rows=21, height=21 * 16), b""),
        (dict(info, cols=-1, width=-8, rows=-1, height=-16), b""),
    ]:
        expect_raises(hb.CaptureError,
                      lambda i=bad_info, p=bad_payload: hb.render_capture(i, p))
    def pixel(x, y):
        offset = (y * 16 + x) * 3
        return tuple(rgb[offset:offset + 3])
    assert pixel(0, 0) == (10, 20, 30)
    assert pixel(1, 0) == (1, 2, 3)
    assert pixel(7, 1) == (10, 20, 30)
    assert pixel(0, 1) == (1, 2, 3)
    assert pixel(8, 0) == (4, 5, 6)
    assert pixel(8, 1) == (40, 50, 60)
    assert pixel(15, 1) == (4, 5, 6)

    # PNG output is exact, atomic, and refuses overwrite.
    with tempfile.TemporaryDirectory() as directory:
        dest = Path(directory) / "screen.png"
        hb.write_capture_png(dest, info, got_payload)
        png = dest.read_bytes()
        width, height, depth, color, raw = parse_png(png)
        assert (width, height, depth, color) == (16, 16, 8, 2)
        assert len(raw) == 16 * (16 * 3 + 1)
        for y in range(16):
            row = raw[y * (16 * 3 + 1):(y + 1) * (16 * 3 + 1)]
            assert row[0] == 0
            assert row[1:] == rgb[y * 48:(y + 1) * 48]
        expect_raises(FileExistsError, lambda: hb.write_capture_png(dest, info, got_payload))
        assert dest.read_bytes() == png
        expect_raises(hb.CaptureError,
                      lambda: hb.write_capture_png(Path(directory) / "bad.png", info, got_payload[:-1]))
        assert not (Path(directory) / "bad.png").exists()
        assert sorted(p.name for p in Path(directory).iterdir()) == ["screen.png"]

    # Timeout: no partial file, cancel sent, prompt drained for recovery.
    truncated = make_header() + b"".join(cells)[:10]
    timeout_fake = FakeSerial(b"hbcapture\r\n" + truncated, cancel_response=b"^C\r\n > ")
    expect_raises(TimeoutError, lambda: hb.capture_snapshot(timeout_fake, timeout=0.05))
    assert b"\x03" in timeout_fake.tx
    assert not timeout_fake.rx

    # Corrupted header CRC, version and payload CRC are rejected.
    bad_payload = bytearray(frame)
    bad_payload[-5] ^= 0x01
    corrupt_fake = FakeSerial(bytes(bad_payload) + b" > ", cancel_response=b" > ")
    err = expect_raises(hb.CaptureError, lambda: hb.capture_snapshot(corrupt_fake, timeout=0.2))
    assert "payload CRC" in str(err)
    assert b"\x03" not in corrupt_fake.tx
    assert not corrupt_fake.rx

    bad_header = bytearray(make_header())
    bad_header[20] ^= 0x01
    header_fake = FakeSerial(bytes(bad_header) + b" > ", cancel_response=b"")
    err = expect_raises(hb.CaptureError, lambda: hb.capture_snapshot(header_fake, timeout=0.2))
    assert "header CRC" in str(err)
    assert b"\x03" in header_fake.tx

    bad_version = bytearray(make_header())
    bad_version[4] = 9
    version_fake = FakeSerial(bytes(bad_version) + b" > ", cancel_response=b"")
    err = expect_raises(hb.CaptureError, lambda: hb.capture_snapshot(version_fake, timeout=0.2))
    assert "version" in str(err)

    # Preamble bound protects against a noisy or wrong stream.
    noisy = FakeSerial(b"x" * 5000, cancel_response=b"\n > ")
    err = expect_raises(hb.CaptureError, lambda: hb.capture_snapshot(noisy, timeout=1.0))
    assert "preamble" in str(err)

    # Recovery drains a full rejected frame and prompt, but remains bounded.
    large_recovery = FakeSerial(b"", cancel_response=b"x" * 18000 + b"\nhbcapture: cancelled\n/ > ")
    assert hb.recover_capture(large_recovery, timeout=1.0)
    assert not large_recovery.rx
    oversized = FakeSerial(b"", cancel_response=b"x" * (hb.CAPTURE_RECOVERY_MAX + 1))
    assert not hb.recover_capture(oversized, timeout=1.0)

    # Disconnect during read/write fails cleanly and keeps recovery best-effort.
    disconnect = FakeSerial(frame, disconnect_after=10, cancel_response=b" > ")
    expect_raises(OSError, lambda: hb.capture_snapshot(disconnect, timeout=0.2))
    write_fail = FakeSerial(frame, fail_write=True)
    expect_raises(OSError, lambda: hb.capture_snapshot(write_fail, timeout=0.2))

    # Failed capture recovers to a prompt, then the next capture succeeds.
    retry_fake = FakeSerial(b"hbcapture\r\n" + truncated,
                            cancel_response=b"\nhbcapture: cancelled\n > ")
    expect_raises(TimeoutError, lambda: hb.capture_snapshot(retry_fake, timeout=0.05))
    assert not retry_fake.rx
    retry_fake.rx.extend(b"hbcapture\r\n" + frame + b" > ")
    retry_info, retry_payload = hb.capture_snapshot(retry_fake, timeout=1.0)
    assert retry_info == info and retry_payload == got_payload
    assert retry_fake.tx.count(b"hbcapture\r") == 2  # two paced commands

    # Maximum 40x20 frame is accepted and bounded.
    full_cells = [make_cell(bytes(16), (0, 0, 0), (0, 0, 0))] * (40 * 20)
    full_frame = make_frame(40, 20, full_cells)
    full_fake = FakeSerial(full_frame + b" > ")
    full_info, full_payload = hb.capture_snapshot(full_fake, timeout=1.0)
    assert (full_info["width"], full_info["height"]) == (320, 320)
    assert len(full_payload) == hb.CAPTURE_MAX_PAYLOAD == 17600

    # CLI wiring uses the same capture path and refuses existing destinations.
    with tempfile.TemporaryDirectory() as directory:
        dest = Path(directory) / "cli.png"
        cli_fake = FakeSerial(b"hbcapture\r\n" + frame + b" > ")
        original_connect = hb.connect
        original_argv = sys.argv
        try:
            hb.connect = lambda port, baud: cli_fake
            sys.argv = ["hblink.py", "--port", "FAKE", "capture", str(dest)]
            hb.main()
            assert dest.exists()
            sent = bytes(cli_fake.tx)
            sys.argv = ["hblink.py", "--port", "FAKE", "capture", str(dest)]
            expect_raises(SystemExit, hb.main)
            # A refused destination must not trigger another capture request.
            assert cli_fake.tx == sent
        finally:
            hb.connect = original_connect
            sys.argv = original_argv

    # Archive manifest still uses the imported datetime module.
    with tempfile.TemporaryDirectory() as directory:
        original_download = hb.download

        def fake_download(stream, source, target, transport):
            target.write_bytes(b"archive bytes")
            return b"ok"

        try:
            hb.download = fake_download
            bundle = hb.archive_file(None, "/TEST.TXT", directory, "usb")
        finally:
            hb.download = original_download
        assert (bundle / "TEST.TXT").read_bytes() == b"archive bytes"
        manifest = (bundle / "manifest.json").read_text()
        assert '"remote_path": "/TEST.TXT"' in manifest
        assert '"bytes": 13' in manifest



def transfer_checks():
    import hashlib

    class SplitReply:
        def __init__(self):
            self.chunks = [b"dns example.com\nexample.com ->", b" 192.0.2.1\n/ > "]
        @property
        def in_waiting(self):
            return len(self.chunks[0]) if self.chunks else 0
        def read(self, n):
            return self.chunks.pop(0) if self.chunks else b""

    assert b"192.0.2.1" in hb.reply(SplitReply(), timeout=1)

    class TransferSerial(FakeSerial):
        @property
        def in_waiting(self):
            return len(self.rx)
        def reset_input_buffer(self):
            pass

    # 33 KiB crosses the YMODEM 8-bit sequence wrap and the legacy Wi-Fi cap.
    data = bytes(range(256)) * 132
    digest = hashlib.sha256(data).hexdigest()
    stream = hb.packet(0, b"TEST.BIN\0" + str(len(data)).encode() + b"\0")
    stream += b"".join(hb.packet(i, data[pos:pos+128])
                       for i, pos in enumerate(range(0, len(data), 128), 1))
    stream += b"\x04" + hb.packet(0, bytes(128)) + b"\n/ > "
    with tempfile.TemporaryDirectory() as directory:
        target = Path(directory) / "download.bin"
        hb.download(TransferSerial(stream), "/TEST.BIN", target, "usb", digest)
        assert target.read_bytes() == data
        assert hb.file_digest(target) == digest
        refused = TransferSerial(stream)
        expect_raises(FileExistsError, lambda: hb.download(refused, "/TEST.BIN", target, "usb"))
        assert refused.tx == b""
        bad = Path(directory) / "bad.bin"
        expect_raises(RuntimeError, lambda: hb.download(TransferSerial(stream), "/TEST.BIN", bad, "usb", "0" * 64))
        assert not bad.exists()
        assert sorted(x.name for x in Path(directory).iterdir()) == ["download.bin"]
        for invalid in ("/", "/../X", "/X;rm", "/X Y", "/"+ "A"*64):
            expect_raises(ValueError, lambda: hb.transfer_path(invalid))
        # Upload verifies the actual bytes transmitted with a second transfer.
        sent = []
        original = (hb.command, hb.paced, hb.wait_for, hb.transmit, hb.reply, hb.download)
        statuses = iter((67, 67, 6, 67, 6))
        try:
            hb.command = lambda *_: b"stat: not found\n/ > "
            hb.paced = lambda *args: None
            hb.wait_for = lambda *args: next(statuses)
            hb.transmit = lambda s, frame: sent.append(frame)
            hb.reply = lambda *args, **kwargs: b"received\n/ > "
            def readback(s, source, dest, transport, expected_sha256):
                assert expected_sha256 == digest
                dest.write_bytes(data)
            hb.download = readback
            assert b"HBPUT PASS" in hb.upload(TransferSerial(), target, "/TEST.BIN", "usb")
            assert len(sent) == 265
        finally:
            hb.command, hb.paced, hb.wait_for, hb.transmit, hb.reply, hb.download = original

if __name__ == "__main__":
    original_sleep = hb.time.sleep
    hb.time.sleep = lambda _: None
    try:
        checks()
        transfer_checks()
    finally:
        hb.time.sleep = original_sleep
    print("PASS HB Link capture protocol, rendering, PNG, timeout, corruption, disconnect and recovery")
