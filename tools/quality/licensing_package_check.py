#!/usr/bin/env python3
import hashlib, pathlib, subprocess, sys, tempfile, zipfile
root = pathlib.Path(__file__).resolve().parents[2]
required = ["LICENSE", "LICENSE-MIT-LEGACY", "LICENSE-TESSERAGRID-MIT", "NOTICE-HB.md"]
required += sorted(p.name for p in (root / "licenses").iterdir() if p.is_file())
assert len(required) == 31, required
with tempfile.TemporaryDirectory() as d:
    a, b = (pathlib.Path(d) / n for n in ("a.zip", "b.zip"))
    for target in (a, b):
        subprocess.run([sys.executable, str(root / "tools/sdcard/build_starter_pack.py"), "--out", str(target)], check=True, stdout=subprocess.DEVNULL)
    assert a.read_bytes() == b.read_bytes(), "starter ZIP is not deterministic"
    with zipfile.ZipFile(a) as z:
        assert z.testzip() is None
        names = z.namelist()
        assert len(names) == len(set(names)), "duplicate archive entries"
        for name in required:
            src = root / name if name in ("LICENSE", "LICENSE-MIT-LEGACY", "LICENSE-TESSERAGRID-MIT", "NOTICE-HB.md") else root / "licenses" / name
            assert z.read("licenses/" + name) == src.read_bytes(), name
        assert not any(n.lower().endswith((".mp3", ".wav", ".uf2", ".rom", ".img")) for n in names), "unreviewed binary/media in starter pack"
    print("PASS: 31 exact notice files, archive CRC, deterministic output, no unreviewed binary media")
    print("Starter ZIP SHA256:", hashlib.sha256(a.read_bytes()).hexdigest())
