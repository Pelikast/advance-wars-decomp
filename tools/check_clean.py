#!/usr/bin/env python3
"""Refuse anything that must not be published: ROMs, binary files, big data dumps, keys."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OK = {".c", ".h", ".py", ".csv", ".md", ".s", ".txt", ".yml", ""}
SKIP = {"build", ".git", "agbcc", "__pycache__"}
bad = []


def files():
    r = subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=ROOT, capture_output=True, text=True)
    if r.returncode == 0:
        return [ROOT / x for x in r.stdout.splitlines()]
    return [p for p in ROOT.rglob("*") if p.is_file() and not SKIP & set(p.relative_to(ROOT).parts) and p.suffix != ".gba"]


n = 0
for p in files():
    if not p.is_file():
        continue
    n += 1
    name, raw = p.relative_to(ROOT), p.read_bytes()
    if p.suffix not in OK:
        bad.append(f"{name}: unexpected kind of file")
    if b"\0" in raw:
        bad.append(f"{name}: binary file")
    text = raw.decode("utf-8", "replace")
    if re.search(r"(?:(?:0x[0-9A-Fa-f]+|\d+)\s*,\s*){64,}", text):
        bad.append(f"{name}: looks like a data dump")
    if re.search(r"\bsk-[A-Za-z0-9_-]{20,}|ghp_[A-Za-z0-9]{20,}", text):
        bad.append(f"{name}: looks like a secret key")
print("\n".join(bad) if bad else f"{n} files checked: nothing that should not be published")
sys.exit(bool(bad))
