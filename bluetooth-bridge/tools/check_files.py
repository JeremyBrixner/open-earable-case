#!/usr/bin/env python3
"""Verify packaged files; --refresh updates the packaging manifest explicitly."""
import hashlib
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
manifest = root / "sha256.json"

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

if sys.argv[1:] == ["--refresh"]:
    files = {p.relative_to(root).as_posix(): digest(p)
             for p in sorted(root.rglob("*"))
             if p.is_file() and p != manifest and "__pycache__" not in p.parts}
    manifest.write_text(json.dumps(files, indent=2) + "\n")
elif sys.argv[1:]:
    raise SystemExit("Usage: check_files.py [--refresh]")

entries = json.loads(manifest.read_text())
bad = [name for name, expected in entries.items()
       if not (root / name).is_file() or digest(root / name) != expected]
if bad:
    raise SystemExit("Mismatch/missing: " + ", ".join(bad))
print(f"OK: {len(entries)} packaged files match SHA-256.")
