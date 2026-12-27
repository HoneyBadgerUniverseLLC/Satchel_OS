#!/usr/bin/env python3
"""Opt-in test of a private running Depot FTPS prototype; uses synthetic ZIPs."""
import argparse
import ftplib
import hashlib
import io
import json
from pathlib import Path
import secrets
import ssl
import time
import zipfile


def verify(config):
    cfg = json.loads(config.read_text())
    root = Path(cfg["quarantine"])
    name = "QA-" + secrets.token_hex(8) + ".zip"
    big = "QA-BIG-" + secrets.token_hex(8) + ".zip"
    context = ssl.create_default_context(cafile=cfg["cert"])
    hold = io.BytesIO()
    with zipfile.ZipFile(hold, "w") as archive:
        archive.writestr("README.txt", "Synthetic transfer test; not an app submission.")
    data = hold.getvalue()

    def refuse(action, label):
        try:
            action()
        except ftplib.error_perm as err:
            print(f"PASS refused {label} ({str(err)[:3]})", flush=True)
        else:
            raise AssertionError("unexpected success: " + label)

    def connect():
        f = ftplib.FTP_TLS(context=context, timeout=15)
        f.connect(cfg["bind"], cfg["port"])
        f.login("submit", cfg["password"])
        f.prot_p()
        return f

    try:
        with ftplib.FTP() as f:
            f.connect(cfg["bind"], cfg["port"], timeout=8)
            refuse(lambda: f.login("submit", "not-the-password"), "plaintext authentication")
        with connect() as f:
            print("PASS verified TLS authentication and protected data mode", flush=True)
            f.storbinary("STOR " + name, io.BytesIO(data))
            assert (root / name).read_bytes() == data
            print("PASS exact ZIP upload; SHA-256 " + hashlib.sha256(data).hexdigest(), flush=True)
            refuse(lambda: f.storbinary("STOR " + name, io.BytesIO(b"overwrite")), "overwrite")
            assert (root / name).read_bytes() == data
            refuse(lambda: f.retrbinary("RETR " + name, lambda b: None), "download")
            refuse(lambda: f.nlst(), "listing")
            refuse(lambda: f.delete(name), "deletion")
            refuse(lambda: f.rename(name, "other.zip"), "rename")
            refuse(lambda: f.storbinary("STOR BAD-" + name + ".txt", io.BytesIO(data)), "non-ZIP upload")
            refuse(lambda: f.sendcmd("PORT 127,0,0,1,195,80"), "active FTP")
            f.prot_c()
            refuse(lambda: f.sendcmd("PASV"), "unencrypted data transfer")
            f.prot_p()
            print("PASS control session remains responsive", f.voidcmd("NOOP")[:3], flush=True)
        with connect() as f:
            try:
                f.storbinary("STOR " + big, io.BytesIO(b"x" * (8 * 1024 * 1024 + 1)))
            except ftplib.all_errors:
                print("PASS upload above 8 MiB refused", flush=True)
            else:
                raise AssertionError("oversize accepted")
        time.sleep(1)
        assert not (root / big).exists(), "incomplete oversized upload remains"
        with connect() as f:
            assert f.voidcmd("NOOP").startswith("200")
        print("PASS service remains responsive after oversized upload", flush=True)
    finally:
        # Only remove this test's known exact successful upload.
        path = root / name
        if path.is_file() and path.read_bytes() == data:
            path.unlink()
    print("PASS complete synthetic FTPS qualification", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, required=True)
    verify(parser.parse_args().config)
