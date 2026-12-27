#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

fail=0

if grep -R --line-number "ALIAS.CFG" docs >/dev/null; then
  echo "Inconsistent alias filename found in docs (expected ALIASES.CFG)."
  fail=1
fi

if grep -R --line-number "HABITS.TXT" docs >/dev/null; then
  echo "Inconsistent habits filename found in docs (expected HABITS.CFG)."
  fail=1
fi

if [[ "$fail" -ne 0 ]]; then
  exit 1
fi

python3 tools/quality/check_docs.py
DOC_QA=$(mktemp -d)
trap 'rm -rf -- "$DOC_QA"' EXIT
python3 tools/sdcard/build_documentation_pack.py --out "$DOC_QA/handbook.zip"
python3 tools/sdcard/build_documentation_pack.py --out "$DOC_QA/handbook-repeat.zip"
cmp "$DOC_QA/handbook.zip" "$DOC_QA/handbook-repeat.zip"
echo "Documentation consistency and deterministic offline pack checks passed."
