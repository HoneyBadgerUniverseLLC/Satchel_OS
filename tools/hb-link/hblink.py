#!/usr/bin/env python3
"""HB Link: local serial companion for Satchel/OS."""
import argparse
import binascii
import datetime
import glob
import hashlib
import json
import struct
import subprocess
import os
import sys
import tempfile
import time
import zlib
from pathlib import Path

CAPTURE_MAGIC = b"HBSN"
CAPTURE_VERSION = 1
CAPTURE_KIND_CELLS = 1
CAPTURE_HEADER_SIZE = 24
CAPTURE_TRAILER_SIZE = 4
CAPTURE_GLYPH_BYTES = 16
CAPTURE_CELL_SIZE = 22
CAPTURE_MAX_COLS = 40
CAPTURE_MAX_ROWS = 20
CAPTURE_MAX_PAYLOAD = CAPTURE_MAX_COLS * CAPTURE_MAX_ROWS * CAPTURE_CELL_SIZE
CAPTURE_MAX_PREAMBLE = 4096
# A cancelled or rejected capture can leave a complete frame and its prompt
# in flight; drain up to that plus a bounded prompt tail.
CAPTURE_RECOVERY_MAX = CAPTURE_HEADER_SIZE + CAPTURE_MAX_PAYLOAD + CAPTURE_TRAILER_SIZE + 4096


class CaptureError(Exception):
    pass


class CapturePayloadError(CaptureError):
    pass


def capture_crc32(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def parse_capture_header(raw):
    if len(raw) != CAPTURE_HEADER_SIZE:
        raise CaptureError("Invalid snapshot header length")
    if raw[:4] != CAPTURE_MAGIC:
        raise CaptureError("Invalid snapshot magic")
    if raw[4] != CAPTURE_VERSION:
        raise CaptureError("Unsupported snapshot version")
    if raw[5] != CAPTURE_KIND_CELLS:
        raise CaptureError("Unsupported snapshot kind")
    if int.from_bytes(raw[20:24], "big") != capture_crc32(raw[:20]):
        raise CaptureError("Snapshot header CRC mismatch")
    fields = struct.unpack(">HHHHHI", raw[6:20])
    flags, width, height, cols, rows, payload_len = fields
    if flags != 0:
        raise CaptureError("Unsupported snapshot flags")
    if not 1 <= cols <= CAPTURE_MAX_COLS or not 1 <= rows <= CAPTURE_MAX_ROWS:
        raise CaptureError("Snapshot geometry out of bounds")
    if width != cols * 8 or height != rows * 16:
        raise CaptureError("Snapshot geometry mismatch")
    expected = cols * rows * CAPTURE_CELL_SIZE
    if payload_len != expected or payload_len > CAPTURE_MAX_PAYLOAD:
        raise CaptureError("Snapshot payload size out of bounds")
    return {
        "version": raw[4],
        "kind": raw[5],
        "flags": flags,
        "width": width,
        "height": height,
        "cols": cols,
        "rows": rows,
        "payload_len": payload_len,
    }


def _capture_read_some(stream, size, deadline):
    while True:
        if time.monotonic() >= deadline:
            raise TimeoutError("Timed out waiting for snapshot data")
        chunk = stream.read(size)
        if chunk:
            return bytes(chunk)
        if time.monotonic() >= deadline:
            raise TimeoutError("Timed out waiting for snapshot data")
        time.sleep(min(0.005, max(0.0, deadline - time.monotonic())))


def _capture_read_exact(stream, size, deadline):
    out = bytearray()
    while len(out) < size:
        out.extend(_capture_read_some(stream, size - len(out), deadline))
    return bytes(out)


def _read_capture_frame_until(stream, deadline):
    prelude = bytearray()
    while not prelude.endswith(CAPTURE_MAGIC):
        if len(prelude) >= CAPTURE_MAX_PREAMBLE:
            raise CaptureError("Snapshot preamble too long")
        prelude.extend(_capture_read_some(stream, 1, deadline))
    header = bytes(prelude[-len(CAPTURE_MAGIC):])
    header += _capture_read_exact(stream, CAPTURE_HEADER_SIZE - len(CAPTURE_MAGIC), deadline)
    info = parse_capture_header(header)
    payload = _capture_read_exact(stream, info["payload_len"], deadline)
    trailer = _capture_read_exact(stream, CAPTURE_TRAILER_SIZE, deadline)
    if int.from_bytes(trailer, "big") != capture_crc32(payload):
        raise CapturePayloadError("Snapshot payload CRC mismatch")
    return info, payload


def read_capture_frame(stream, timeout=30.0):
    return _read_capture_frame_until(stream, time.monotonic() + timeout)


def _prompt_seen(data):
    if not data:
        return False
    tail = data.rsplit(b"\n", 1)[-1]
    if not tail or any(b < 0x20 or b > 0x7E for b in tail):
        return False
    return tail.rstrip().endswith(b">")


def _consume_capture_prompt(stream, deadline):
    out = bytearray()
    while time.monotonic() < deadline:
        out.extend(_capture_read_some(stream, 64, deadline))
        if len(out) > 4096:
            raise CaptureError("Snapshot prompt too long")
        if _prompt_seen(out):
            return
    raise TimeoutError("Timed out waiting for shell prompt after snapshot")


def recover_capture(stream, timeout=2.0):
    deadline = time.monotonic() + timeout
    try:
        stream.write(b"\x03")
    except Exception:
        return False
    out = bytearray()
    try:
        while time.monotonic() < deadline:
            chunk = stream.read(64)
            if chunk:
                out.extend(chunk)
                if len(out) > CAPTURE_RECOVERY_MAX:
                    return False
                if _prompt_seen(out):
                    return True
            else:
                time.sleep(min(0.005, max(0.0, deadline - time.monotonic())))
    except Exception:
        return False
    return False


def capture_snapshot(stream, timeout=30.0):
    if timeout <= 0:
        raise ValueError("timeout must be positive")
    try:
        paced(stream, "hbcapture")
        deadline = time.monotonic() + timeout
        info, payload = _read_capture_frame_until(stream, deadline)
        _consume_capture_prompt(stream, deadline)
        return info, payload
    except CapturePayloadError:
        # The complete frame (including the trailer) was consumed, so the
        # device is already returning to its prompt; drain it without sending
        # a cancel byte that would be interpreted as shell Ctrl-C.
        try:
            _consume_capture_prompt(stream, time.monotonic() + min(timeout, 2.0))
        except Exception:
            pass
        raise
    except Exception:
        try:
            recover_capture(stream, min(timeout, 2.0))
        except Exception:
            pass
        raise


def render_capture(info, payload):
    width = int(info["width"])
    height = int(info["height"])
    cols = int(info["cols"])
    rows = int(info["rows"])
    if not 1 <= cols <= CAPTURE_MAX_COLS or not 1 <= rows <= CAPTURE_MAX_ROWS:
        raise CaptureError("Capture geometry out of bounds")
    if len(payload) != cols * rows * CAPTURE_CELL_SIZE or width != cols * 8 or height != rows * 16:
        raise CaptureError("Capture payload does not match header")
    rgb = bytearray(width * height * 3)
    offset = 0
    for row in range(rows):
        for col in range(cols):
            glyph = payload[offset:offset + CAPTURE_GLYPH_BYTES]
            fg = payload[offset + 16:offset + 19]
            bg = payload[offset + 19:offset + 22]
            offset += CAPTURE_CELL_SIZE
            for gy in range(16):
                bits = glyph[gy]
                base = ((row * 16 + gy) * width + col * 8) * 3
                for gx in range(8):
                    color = fg if bits & (0x80 >> gx) else bg
                    position = base + gx * 3
                    rgb[position] = color[0]
                    rgb[position + 1] = color[1]
                    rgb[position + 2] = color[2]
    return bytes(rgb)


def _png_chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", capture_crc32(kind + data))


def encode_capture_png(info, payload):
    rgb = render_capture(info, payload)
    width = int(info["width"])
    height = int(info["height"])
    stride = width * 3
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        raw.extend(rgb[y * stride:(y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) +
            _png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + _png_chunk(b"IEND", b""))


def write_capture_png(destination, info, payload):
    dest = Path(destination)
    if dest.exists():
        raise FileExistsError(dest)
    png = encode_capture_png(info, payload)
    temp_path = None
    try:
        with tempfile.NamedTemporaryFile(dir=str(dest.parent), prefix=".hbcapture-",
                                         delete=False) as tmp:
            tmp.write(png)
            tmp.flush()
            os.fsync(tmp.fileno())
            temp_path = Path(tmp.name)
        os.link(temp_path, dest)
    finally:
        if temp_path is not None:
            try:
                temp_path.unlink()
            except FileNotFoundError:
                pass
    return dest

def ports():
    return sorted(set(glob.glob('/dev/cu.usb*') + glob.glob('/dev/ttyUSB*') +
                      glob.glob('/dev/ttyACM*')))

def connect(port, baud):
    try:
        import serial
    except ImportError:
        raise SystemExit('Install pyserial: python3 -m pip install pyserial')
    return serial.Serial(port, baudrate=baud, timeout=.1, write_timeout=5)

def paced(s, command):
    for b in (command+'\r').encode():
        s.write(bytes([b]))
        time.sleep(.05)

def reply(s, timeout=45):
    end=time.monotonic()+timeout
    out=bytearray()
    while time.monotonic()<end:
        out.extend(s.read(s.in_waiting or 1))
        tail = out.rstrip()
        # A split DNS result ends in '->' before the address arrives.
        if tail.endswith(b'>') and not tail.endswith(b'->') and b'\n' in out:
            return bytes(out)
    raise TimeoutError('No shell prompt: '+out.decode(errors='replace'))

def command(s, line):
    paced(s,line)
    return reply(s)

def packet(number, data, size=128):
    if len(data)>size: raise ValueError('block too long')
    data=data.ljust(size,b'\x1a')
    return bytes([1 if size==128 else 2,number&255,255-(number&255)])+data+binascii.crc_hqx(data,0).to_bytes(2,'big')

def wait_for(s, values, timeout=15):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        b=s.read(1)
        if b and b[0] in values: return b[0]
    raise TimeoutError('Transfer handshake timed out')

def transmit(s, frame):
    for _ in range(4):
        # Pace bytes for the polling-only firmware UART receiver.
        for b in frame:
            s.write(bytes([b]))
            time.sleep(.003)
        status=wait_for(s,{6,21,24})
        if status==6:return
        if status==24:raise RuntimeError('Receiver cancelled')
    raise RuntimeError('CRC retry limit exceeded')

# Both directions use fixed-size YMODEM packets; no whole-file RAM buffer.
TRANSFER_MAX = 32 * 1024 * 1024

def transfer_path(path):
    # Firmware command tokens are limited to 63 bytes; avoid shell metacharacters.
    if (not path.startswith("/") or len(path) > 63 or
            any(not (c.isascii() and (c.isalnum() or c in "/._-")) for c in path) or
            any(part in ("", ".", "..") for part in path[1:].split("/"))):
        raise ValueError("Use a simple absolute file path (maximum 63 ASCII characters)")
    return path

def file_digest(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()

def cancel_transfer(s):
    try:
        s.write(b"\x18\x18")
        reply(s, timeout=5)
    except Exception:
        # The next connection may need to resynchronize explicitly.
        pass

def upload(s, path, destination, transport):
    path = Path(path)
    transfer_path(destination)
    size = path.stat().st_size
    if not 1 <= size <= TRANSFER_MAX:
        raise ValueError("Transfer must be 1..32 MiB")
    name = destination.rsplit("/", 1)[-1].encode("ascii")
    # Firmware also reserves an exclusive FAT entry; never rely on cat output.
    check = command(s, "stat " + destination)
    if b"stat: not found" not in check.lower():
        raise RuntimeError("Destination not confirmed absent; refusing overwrite")
    digest = hashlib.sha256()
    paced(s, "ymodem recv " + destination + " -p " + transport)
    try:
        wait_for(s, {67})
        meta = name + b"\0" + str(size).encode() + b"\0"
        transmit(s, packet(0, meta.ljust(128, b"\0")))
        wait_for(s, {67})
        with path.open("rb") as f:
            remaining = size
            i = 1
            while remaining:
                chunk = f.read(min(128, remaining))
                if len(chunk) != min(128, remaining):
                    raise RuntimeError("Local source changed during transfer")
                digest.update(chunk)
                transmit(s, packet(i, chunk))
                remaining -= len(chunk)
                i += 1
            if f.read(1):
                raise RuntimeError("Local source grew during transfer")
        s.write(b"\x04")
        status = wait_for(s, {6,21,24})
        if status == 21:
            s.write(b"\x04")
            status = wait_for(s, {6,24})
        if status != 6:
            raise RuntimeError("Transfer cancelled")
        wait_for(s, {67})
        s.write(b"\x04")
        if wait_for(s, {6,24}) != 6:
            raise RuntimeError("Transfer cancelled")
        response = reply(s)
    except BaseException:
        cancel_transfer(s)
        raise
    # An ACK is not proof of SD persistence: retrieve the stored bytes again.
    with tempfile.TemporaryDirectory(prefix="hblink-readback-") as d:
        readback = Path(d) / "readback.bin"
        download(s, destination, readback, transport, expected_sha256=digest.hexdigest())
        if readback.stat().st_size != size:
            raise RuntimeError("Saved file size mismatch; inspect destination")
    return response + ("\nHBPUT PASS: SHA256 " + digest.hexdigest() + "\n").encode()

def read_exact(s,n,timeout=15):
    out=bytearray(); end=time.monotonic()+timeout
    while len(out)<n and time.monotonic()<end:
        out.extend(s.read(n-len(out)))
    if len(out)!=n: raise TimeoutError("Incomplete packet")
    return bytes(out)

def receive_packet(s,header):
    size=128 if header==1 else 1024
    raw=read_exact(s,size+4)
    if raw[0]+raw[1]!=255 or binascii.crc_hqx(raw[2:-2],0)!=int.from_bytes(raw[-2:],"big"):
        raise ValueError("Bad packet CRC or sequence")
    return raw[0],raw[2:-2]

def download(s, source, target, transport, expected_sha256=None):
    target = Path(target)
    if target.exists() or target.is_symlink():
        raise FileExistsError(target)
    transfer_path(source)
    if expected_sha256 is not None:
        expected_sha256 = expected_sha256.lower()
        if len(expected_sha256) != 64 or any(c not in "0123456789abcdef" for c in expected_sha256):
            raise ValueError("Expected SHA256 must be 64 hexadecimal digits")
    # Finish and verify a private sibling file, then publish without overwriting.
    with tempfile.TemporaryDirectory(prefix=".hblink-", dir=target.parent) as directory:
        stage = Path(directory) / "payload"
        paced(s, "ymodem send " + source + " -p " + transport)
        time.sleep(2)
        s.reset_input_buffer()
        s.write(b"C")
        try:
            h = wait_for(s, {1,2,24})
            if h == 24:
                raise RuntimeError("Cancelled")
            num, meta = receive_packet(s, h)
            if num != 0:
                raise ValueError("Expected metadata")
            fields = meta.split(b"\0", 2)
            length = int(fields[1].split()[0])
            if not 0 <= length <= TRANSFER_MAX:
                raise ValueError("Invalid file length")
            s.write(b"\x06")
            time.sleep(.08)
            s.write(b"C")
            digest = hashlib.sha256()
            remaining, seq, errors = length, 1, 0
            with stage.open("xb") as f:
                while True:
                    h = wait_for(s, {1,2,4,24})
                    if h == 24:
                        raise RuntimeError("Cancelled")
                    if h == 4:
                        break
                    try:
                        num, chunk = receive_packet(s, h)
                    except ValueError:
                        errors += 1
                        if errors >= 4:
                            raise RuntimeError("CRC retry limit")
                        s.write(b"\x15")
                        continue
                    if num == seq & 255:
                        if not remaining:
                            raise ValueError("Data exceeds declared length")
                        chunk = chunk[:remaining]
                        f.write(chunk)
                        digest.update(chunk)
                        remaining -= len(chunk)
                        seq += 1
                        errors = 0
                    elif num == (seq-1) & 255:
                        errors += 1
                        if errors >= 4:
                            raise RuntimeError("Duplicate packet retry limit")
                    else:
                        errors += 1
                        if errors >= 4:
                            raise RuntimeError("Sequence retry limit")
                        s.write(b"\x15")
                        continue
                    s.write(b"\x06")
                if remaining:
                    raise ValueError("Incomplete file")
                f.flush()
                os.fsync(f.fileno())
            s.write(b"\x06")
            time.sleep(.08)
            s.write(b"C")
            h = wait_for(s, {1,2,24})
            if h == 24:
                raise RuntimeError("Cancelled")
            num, meta = receive_packet(s, h)
            if num != 0 or meta[0] != 0:
                raise ValueError("Expected end of batch")
            s.write(b"\x06")
            response = reply(s)
        except BaseException:
            cancel_transfer(s)
            raise
        actual = digest.hexdigest()
        if (expected_sha256 is not None and actual != expected_sha256) or file_digest(stage) != actual:
            raise RuntimeError("SHA256 verification failed; no destination published")
        os.link(stage, target)  # atomic exclusive publish; fail closed on unsupported FS
    return response + ("\nHBGET PASS: SHA256 " + actual + "\n").encode()

def archive_file(s,source,directory,transport):
    root=Path(directory)
    stamp=datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    bundle=root/("picocalc-"+stamp);bundle.mkdir(parents=True)
    name=source.rsplit("/",1)[-1]
    if not name or name in (".",".."):raise ValueError("Invalid source")
    target=bundle/name
    download(s,source,target,transport)
    manifest={"source":"Pico/OS","remote_path":source,"captured_utc":stamp,
              "sha256":file_digest(target),"bytes":target.stat().st_size}
    (bundle/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
    print(bundle)
    return bundle

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port');p.add_argument('--baud',type=int,default=115200)
    sub=p.add_subparsers(dest='action',required=True)
    sub.add_parser('ports');sub.add_parser('shell');sub.add_parser('diagnose')
    c=sub.add_parser('exec');c.add_argument('command')
    u=sub.add_parser('put');u.add_argument('file');u.add_argument('destination');u.add_argument('--transport',choices=['uart0','uart1','usb'],default='usb')
    g=sub.add_parser('get');g.add_argument('source');g.add_argument('destination');g.add_argument('--transport',default='usb',choices=['usb','uart0','uart1']);g.add_argument('--sha256')
    ar=sub.add_parser('archive');ar.add_argument('source');ar.add_argument('directory');ar.add_argument('--transport',default='usb',choices=['usb','uart0','uart1'])
    cap=sub.add_parser('capture');cap.add_argument('destination');cap.add_argument('--timeout',type=float,default=30.0)
    cat=sub.add_parser('catalog');cat.add_argument('directory')
    srv=sub.add_parser('serve-catalog');srv.add_argument('directory')
    srv.add_argument('--bind',default='127.0.0.1');srv.add_argument('--listen-port',type=int,default=8765)
    sync=sub.add_parser('serve-sync');sync.add_argument('directory')
    sync.add_argument('--bind',default='127.0.0.1');sync.add_argument('--listen-port',type=int,default=8765)
    a=p.parse_args()
    if a.action in ('catalog','serve-catalog','serve-sync'):
        import hblink_catalog
        try:
            if a.action=='catalog':
                print(hblink_catalog.catalog(a.directory).decode('ascii'),end='')
            elif a.action=='serve-sync':
                hblink_catalog.serve_sync(a.directory,a.bind,a.listen_port)
            else:
                hblink_catalog.serve(a.directory,a.bind,a.listen_port)
        except (OSError,ValueError) as exc:
            p.error(str(exc))
        return
    if a.action=='ports':
        print('\n'.join(ports()));return
    if a.action=='capture' and a.timeout<=0:
        p.error('--timeout must be positive')
    if not a.port:p.error('--port is required; use ports to list candidates')
    if a.action=='capture' and Path(a.destination).exists():
        raise SystemExit('capture: destination already exists: '+a.destination)
    with connect(a.port,a.baud) as s:
        if a.action=='shell':
            while True:
                try:line=input('HB Link > ')
                except (EOFError,KeyboardInterrupt):break
                if line==':quit':break
                print(command(s,line).decode(errors='replace'),end='')
        elif a.action=='diagnose':
            for line in ('version','sysinfo','pwd','uptime'):
                print(command(s,line).decode(errors='replace'),end='')
        elif a.action=='exec':print(command(s,a.command).decode(errors='replace'),end='')
        elif a.action=='capture':
            try:
                info,payload=capture_snapshot(s,a.timeout)
                write_capture_png(a.destination,info,payload)
            except Exception as exc:
                raise SystemExit('capture: '+str(exc))
            print(f"capture: wrote {a.destination} ({info['width']}x{info['height']})")
        elif a.action=='get':print(download(s,a.source,a.destination,a.transport,a.sha256).decode(errors='replace'),end='')
        elif a.action=='archive':archive_file(s,a.source,a.directory,a.transport)
        elif a.action=='put':print(upload(s,a.file,a.destination,a.transport).decode(errors='replace'),end='')
if __name__=='__main__':main()
