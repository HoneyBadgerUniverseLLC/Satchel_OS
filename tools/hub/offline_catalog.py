#!/usr/bin/env python3
"""Build a self-contained offline SD catalogue from an index and artifacts.

The output directory contains index.json plus each package's artifact file.
Copy that directory to the card (for example /HUB) and select it on-device:

    mpkg catalog /HUB/index.json
    mpkg list
    mpkg install NAME --local --trust

Every artifact is checked against the index size and SHA-256 before anything
is written. Files are created without overwriting existing destinations, and
a failed build removes the files it created. No artifact is executed here.
"""

import argparse
import hashlib
import json
import os
import sys
import tempfile
from pathlib import Path

import indexer

CHUNK = 65536


class OfflineCatalogError(Exception):
    pass


def _sha256_and_size(path):
    digest = hashlib.sha256()
    size = 0
    with open(path, "rb") as handle:
        while True:
            chunk = handle.read(CHUNK)
            if not chunk:
                break
            digest.update(chunk)
            size += len(chunk)
    return digest.hexdigest(), size


def _copy_verified(source, destination, expected_size, expected_sha):
    """Copy into a temp file, verify bytes, then link without overwriting."""
    destination = Path(destination)
    if destination.exists():
        raise FileExistsError(destination)
    temp_path = None
    try:
        with tempfile.NamedTemporaryFile(dir=str(destination.parent),
                                         prefix=".offline-", delete=False) as tmp:
            temp_path = Path(tmp.name)
            digest = hashlib.sha256()
            written = 0
            with open(source, "rb") as src:
                while True:
                    chunk = src.read(CHUNK)
                    if not chunk:
                        break
                    tmp.write(chunk)
                    digest.update(chunk)
                    written += len(chunk)
            tmp.flush()
            os.fsync(tmp.fileno())
        if written != expected_size:
            raise OfflineCatalogError("copied size changed for %s" % destination.name)
        if digest.hexdigest() != expected_sha.lower():
            raise OfflineCatalogError("copied digest changed for %s" % destination.name)
        os.link(temp_path, destination)
    finally:
        if temp_path is not None:
            try:
                temp_path.unlink()
            except FileNotFoundError:
                pass


def _write_text_no_overwrite(destination, text):
    destination = Path(destination)
    if destination.exists():
        raise FileExistsError(destination)
    temp_path = None
    try:
        with tempfile.NamedTemporaryFile(dir=str(destination.parent),
                                         prefix=".offline-", delete=False) as tmp:
            temp_path = Path(tmp.name)
            tmp.write(text.encode("utf-8"))
            tmp.flush()
            os.fsync(tmp.fileno())
        os.link(temp_path, destination)
    finally:
        if temp_path is not None:
            try:
                temp_path.unlink()
            except FileNotFoundError:
                pass


def build_offline(index_path, artifacts_dir, out_dir):
    """Verify and write an offline catalogue; returns the written index path."""
    index_path = Path(index_path)
    artifacts_root = Path(artifacts_dir).resolve()
    out_root = Path(out_dir)

    try:
        index = json.loads(index_path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        raise OfflineCatalogError("cannot read index: %s" % exc)
    if not isinstance(index, dict):
        raise OfflineCatalogError("index must be a JSON object")
    problems = indexer.validate(index)
    if problems:
        raise OfflineCatalogError("; ".join(problems))

    packages = index.get("packages", [])
    plans = []
    for entry in packages:
        file_name = entry.get("file", "")
        # indexer.validate() already rejects separators and ".."; repeat the
        # bare-name check locally so this tool never trusts a different caller.
        if not file_name or "/" in file_name or "\\" in file_name or ".." in file_name:
            raise OfflineCatalogError("unsafe artifact name %r" % (file_name,))
        source = artifacts_root / file_name
        try:
            resolved = source.resolve()
            if os.path.commonpath([str(artifacts_root), str(resolved)]) != str(artifacts_root):
                raise OfflineCatalogError("artifact escapes the input directory: %s" % file_name)
        except OSError as exc:
            raise OfflineCatalogError("cannot resolve %s: %s" % (file_name, exc))
        if not resolved.is_file():
            raise OfflineCatalogError("missing artifact: %s" % file_name)
        digest, size = _sha256_and_size(resolved)
        if size != entry.get("size"):
            raise OfflineCatalogError("%s: size %d does not match index size %s"
                                      % (file_name, size, entry.get("size")))
        if digest != entry.get("sha256", "").lower():
            raise OfflineCatalogError("%s: SHA-256 does not match the index" % file_name)
        plans.append((resolved, file_name, size, digest))

    out_root.mkdir(parents=True, exist_ok=True)
    if not out_root.is_dir():
        raise OfflineCatalogError("output path is not a directory")
    index_destination = out_root / "index.json"
    destinations = [out_root / file_name for _, file_name, _, _ in plans]
    for destination in [index_destination] + destinations:
        if destination.exists():
            raise FileExistsError(destination)

    created = []
    try:
        for (source, file_name, size, digest), destination in zip(plans, destinations):
            _copy_verified(source, destination, size, digest)
            created.append(destination)
        text = json.dumps(index, indent=2, sort_keys=False) + "\n"
        _write_text_no_overwrite(index_destination, text)
        created.append(index_destination)
    except Exception:
        for path in created:
            try:
                path.unlink()
            except FileNotFoundError:
                pass
        raise
    return index_destination


def main(argv=None):
    parser = argparse.ArgumentParser(prog="offline_catalog", description=__doc__)
    parser.add_argument("--index", required=True, help="source index.json")
    parser.add_argument("--artifacts", required=True,
                        help="directory containing each package's file name")
    parser.add_argument("--out", required=True, help="new offline catalogue directory")
    args = parser.parse_args(argv)
    try:
        destination = build_offline(args.index, args.artifacts, args.out)
    except (OfflineCatalogError, FileExistsError, OSError) as exc:
        print("offline_catalog: %s" % exc, file=sys.stderr)
        return 1
    print("offline_catalog: wrote %s" % destination)
    return 0


if __name__ == "__main__":
    sys.exit(main())
