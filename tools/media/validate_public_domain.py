#!/usr/bin/env python3
"""Fail closed on any unapproved MP3 in the full SD staging tree."""
import hashlib, json, pathlib, sys
root=pathlib.Path(sys.argv[1])
manifest=pathlib.Path(__file__).resolve().parents[2]/'licenses'/'MEDIA-PROVENANCE.json'
records=json.loads(manifest.read_text())
expected={r['path']:r['sha256'] for r in records if r['license']=='CC0-1.0'}
actual={p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
        for p in root.rglob('*') if p.is_file() and p.suffix.casefold()=='.mp3'}
if actual != expected or len(expected)!=3:
    raise SystemExit('FAIL: missing, changed, or unauthorized MP3: '+str(sorted(set(actual)^set(expected))))
print('PASS: all three and only approved CC0 MP3 byte hashes')
