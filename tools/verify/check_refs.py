#!/usr/bin/env python3
"""L0 static reference checker for TB710FU manifests and documentation.

Validates repository-local paths referenced in:
- board.toml (structured device: patch series and prelink tool paths)
- hardware.toml (TOML string values referencing repo paths)
- porting.toml (non-historical [[area]] entries; entries with historical = true are skipped)
- README.md (repo-relative paths)
"""
from __future__ import annotations

import argparse
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REPO_PATH_RE = re.compile(
    r"(?<![A-Za-z0-9_./:-])"
    r"((?:patches|package|docs|tools|scripts|manifests|tests|assets|drivers|board)/[A-Za-z0-9_./-]+)"
)


def _extract_paths(text: str) -> list[str]:
    paths: list[str] = []
    for m in REPO_PATH_RE.finditer(text):
        ref = m.group(1).rstrip(".,;:)`'\"")
        if "*" in ref or "<" in ref or ">" in ref:
            continue
        paths.append(ref)
    return paths


def _walk_strings(obj: object) -> list[str]:
    out: list[str] = []
    if isinstance(obj, str):
        out.append(obj)
    elif isinstance(obj, list):
        for item in obj:
            out.extend(_walk_strings(item))
    elif isinstance(obj, dict):
        for val in obj.values():
            out.extend(_walk_strings(val))
    return out


def check_board_toml(root: Path) -> list[str]:
    failures: list[str] = []
    path = root / "board.toml"
    data = tomllib.loads(path.read_text(encoding="utf-8"))
    for entry in data.get("kernel", {}).get("patch_series", []):
        if isinstance(entry, str) and entry.startswith("device:"):
            rel = entry[len("device:") :]
            if not (root / rel).exists():
                failures.append(f"board.toml: missing device patch series '{rel}'")
    prelink_tool = data.get("kernel", {}).get("prelink", {}).get("tool")
    if isinstance(prelink_tool, str) and not (root / prelink_tool).exists():
        failures.append(f"board.toml: missing prelink tool '{prelink_tool}'")
    return failures


def check_toml_file(root: Path, rel_file: str, skip_historical_areas: bool = False) -> list[str]:
    failures: list[str] = []
    path = root / rel_file
    if not path.is_file():
        return [f"{rel_file}: file not found"]
    data = tomllib.loads(path.read_text(encoding="utf-8"))
    if skip_historical_areas and isinstance(data.get("area"), list):
        kept = [a for a in data["area"] if not (isinstance(a, dict) and a.get("historical") is True)]
        data = {**data, "area": kept}
    seen: set[str] = set()
    for s in _walk_strings(data):
        for ref in _extract_paths(s):
            if ref in seen:
                continue
            seen.add(ref)
            if not (root / ref.rstrip("/")).exists():
                failures.append(f"{rel_file}: missing path '{ref}'")
    return failures


def check_markdown_file(root: Path, rel_file: str) -> list[str]:
    failures: list[str] = []
    path = root / rel_file
    if not path.is_file():
        return [f"{rel_file}: file not found"]
    text = path.read_text(encoding="utf-8", errors="replace")
    seen: set[str] = set()
    for ref in _extract_paths(text):
        if ref in seen:
            continue
        seen.add(ref)
        if not (root / ref.rstrip("/")).exists():
            failures.append(f"{rel_file}: missing path '{ref}'")
    return failures


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--repo-root", type=Path, default=ROOT)
    args = ap.parse_args(argv)
    root = args.repo_root.resolve()

    failures: list[str] = []
    failures.extend(check_board_toml(root))
    failures.extend(check_toml_file(root, "hardware.toml", skip_historical_areas=False))
    failures.extend(check_toml_file(root, "porting.toml", skip_historical_areas=True))
    failures.extend(check_markdown_file(root, "README.md"))

    if failures:
        print(f"FAIL: {len(failures)} broken reference(s) found:", file=sys.stderr)
        for item in failures:
            print(f"  - {item}", file=sys.stderr)
        return 1

    print("PASS: all active references in board.toml, hardware.toml, porting.toml, and README.md resolved")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
