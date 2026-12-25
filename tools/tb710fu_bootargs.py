#!/usr/bin/env python3
"""Authoritative TB710FU macOS 27.3 boot-args loader and validator (reads board.toml)."""
from __future__ import annotations

import argparse
import pathlib
import re
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parents[1]
BOARD_TOML = ROOT / "board.toml"
BOOTARGS_REGISTRY = ROOT / "manifests" / "bootargs.toml"
BOOT_ARGS_LIMIT = 1020
PE_PARSE_RE = re.compile(r'PE_parse_boot_argn\s*\(\s*"(tb710fu-[a-z0-9-]+)"')

REQUIRED_DESKTOP_ARGS = (
    "native-source-storage=1",
    "native-ufs-root=1",
    "tb710fu-cdc=1",
    "data-persist=2",
    "sched_preemption_disable_debug_mode=0",
    "interrupt-masked-debug-mode=0",
    "tb710fu-gop=1",
    "tb710fu-gop-settle=2000",
    "offline-legacy-validate=1",
    "offline-legacy-transfer=1",
    "offline-legacy-pm=1",
    "offline-legacy-register=1",
    "offline-legacy-cpu-present=1",
    "vsync=120",
    "vsync-fixed=1",
    "fb-gamma=2",
    "gpu-power=9",
    "gpu-metal=1",
    "gpu-addon=1",
    "gpu-bundle-system=1",
    "gpu-stock-dvfs=1",
    "adsp=2",
    "battery=1",
    "tb710fu-cpufreq=4",
    "tb710fu-touch=3",
    "tb710fu-keys=1",
    "tb710fu-backlight=2",
    "dpu-scanout=2",
    "wifi=5",
    "bt=4",
)

FORBIDDEN_ARGS = (
    "text-fixup0=",
)


def load_boot_args(
    board_path: pathlib.Path = BOARD_TOML,
    extra: list[str] | None = None,
    data_reset: bool = False,
    experimental: list[str] | tuple[str, ...] | None = None,
) -> str:
    """Compose and validate the TB710FU boot-args from board.toml.

    REQUIRED_DESKTOP_ARGS pins the verified desktop baseline and refuses to emit a set that
    differs from it. A deliberate experiment that has to override one of those pinned values
    says so by naming the key in `experimental`; only the named keys are exempt, so a typo or a
    forgotten pin still cannot weaken the rest of the baseline.
    """
    data = tomllib.loads(board_path.read_text(encoding="utf-8"))
    raw_args: list[str] = list(data["payload"]["kernel_args"])
    if data_reset:
        raw_args.append("data-reset=1")
    if extra:
        for item in extra:
            raw_args.extend(item.split())

    # Deduplicate by key (last value wins) while preserving order for flags.
    ordered: list[str] = []
    seen_idx: dict[str, int] = {}
    for tok in raw_args:
        tok = tok.strip()
        if not tok:
            continue
        key = tok.split("=", 1)[0] if "=" in tok else tok
        if key in seen_idx:
            ordered[seen_idx[key]] = tok
        else:
            seen_idx[key] = len(ordered)
            ordered.append(tok)

    joined = " ".join(ordered)
    size = len(joined.encode("utf-8"))
    for bad in FORBIDDEN_ARGS:
        if bad in joined:
            raise ValueError(f"Forbidden boot-arg present: {bad}")
    exempt = {str(key) for key in (experimental or ())}
    unknown = exempt - {req.split("=", 1)[0] for req in REQUIRED_DESKTOP_ARGS}
    if unknown:
        raise ValueError(
            "experimental names no pinned desktop boot-arg: " + ", ".join(sorted(unknown)))
    for req in REQUIRED_DESKTOP_ARGS:
        if req.split("=", 1)[0] in exempt:
            continue
        if req not in ordered:
            raise ValueError(f"Missing required TB710FU boot-arg in {board_path}: {req}")
    # Validate all pins before compacting. The generated native_legacy_gamma_mode()
    # in build-tb710fu-gop-display.py defaults to 2. Keep explicit overrides.
    if (size >= BOOT_ARGS_LIMIT and "tb710fu-als=1" in ordered
            and "fb-gamma=2" in ordered):
        ordered.remove("fb-gamma=2")
        joined = " ".join(ordered)
        size = len(joined.encode("utf-8"))
    if size >= BOOT_ARGS_LIMIT:
        raise ValueError(f"Boot args exceed DarwinBoot {BOOT_ARGS_LIMIT}-byte budget: {size}")
    return joined


def scan_package_bootargs(package_dir: pathlib.Path = ROOT / "package") -> set[str]:
    """Scan package/ C/C++/ObjC sources for PE_parse_boot_argn("tb710fu-...") keys."""
    found: set[str] = set()
    for p in package_dir.rglob("*"):
        if p.suffix not in (".c", ".cpp", ".h", ".m", ".mm"):
            continue
        text = p.read_text(encoding="utf-8", errors="replace")
        for m in PE_PARSE_RE.finditer(text):
            found.add(m.group(1))
    return found


def check_bootarg_registry(
    registry_path: pathlib.Path = BOOTARGS_REGISTRY,
    board_path: pathlib.Path = BOARD_TOML,
    package_dir: pathlib.Path = ROOT / "package",
) -> list[str]:
    """Bidirectionally validate manifests/bootargs.toml against package/ and board.toml."""
    errors: list[str] = []
    if not registry_path.is_file():
        return [f"missing boot-arg registry: {registry_path}"]
    data = tomllib.loads(registry_path.read_text(encoding="utf-8"))
    entries = data.get("bootarg", [])
    reg_by_name: dict[str, dict] = {}
    for entry in entries:
        name = entry.get("name", "")
        if not name:
            errors.append("registry entry missing 'name'")
            continue
        if name in reg_by_name:
            errors.append(f"duplicate registry entry: {name}")
        for req_field in ("type", "default", "driver", "layer", "diagnostic", "description"):
            if req_field not in entry:
                errors.append(f"registry entry '{name}' missing field '{req_field}'")
        reg_by_name[name] = entry

    code_keys = scan_package_bootargs(package_dir)
    reg_keys = set(reg_by_name.keys())
    for missing in sorted(code_keys - reg_keys):
        errors.append(f"undocumented PE_parse_boot_argn key in package/: '{missing}'")
    for stale in sorted(reg_keys - code_keys):
        errors.append(f"stale key in manifests/bootargs.toml not parsed in package/: '{stale}'")

    board_data = tomllib.loads(board_path.read_text(encoding="utf-8"))
    release_keys = {tok.split("=", 1)[0] for tok in board_data["payload"]["kernel_args"]}
    for name, entry in sorted(reg_by_name.items()):
        if entry.get("diagnostic") is True and name in release_keys:
            errors.append(f"diagnostic boot-arg '{name}' is forbidden in release board.toml kernel_args")
    return errors


def render_registry_markdown(registry_path: pathlib.Path = BOOTARGS_REGISTRY) -> str:
    """Render a Markdown table of all registered tb710fu-* boot-args."""
    data = tomllib.loads(registry_path.read_text(encoding="utf-8"))
    lines = [
        "## 3. Complete `tb710fu-*` Registry (`manifests/bootargs.toml`)",
        "",
        "> Auto-checked bidirectionally against `PE_parse_boot_argn` in `package/` via `python3 tools/tb710fu_bootargs.py --check-registry`. Diagnostic flags (`Diag = yes`) are forbidden in release `board.toml` `kernel_args`.",
        "",
        "| Name | Type | Default | Layer | Diag | Driver | Description |",
        "|---|---|---|---|---|---|---|",
    ]
    for e in sorted(data.get("bootarg", []), key=lambda x: x["name"]):
        diag = "yes" if e.get("diagnostic") else "no"
        default = f"`{e['default']}`" if e["default"] != "" else "*(unset)*"
        lines.append(
            f"| `{e['name']}` | `{e['type']}` | {default} | {e['layer']} | {diag} | `{e['driver']}` | {e['description']} |"
        )
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Emit and validate TB710FU boot-args from board.toml")
    ap.add_argument("--board", type=pathlib.Path, default=BOARD_TOML)
    ap.add_argument("--registry", type=pathlib.Path, default=BOOTARGS_REGISTRY)
    ap.add_argument("--extra", action="append", default=[])
    ap.add_argument("--data-reset", action="store_true")
    ap.add_argument(
        "--experimental",
        action="append",
        default=[],
        metavar="KEY",
        help="Exempt one pinned REQUIRED_DESKTOP_ARGS key (for example fb-gamma) for a deliberate "
             "experiment. Only the named keys are exempt; everything else stays enforced.")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--check-registry", action="store_true", help="Bidirectionally validate manifests/bootargs.toml against package/ and board.toml.")
    ap.add_argument("--render-registry-md", action="store_true", help="Print Markdown table for manifests/bootargs.toml.")
    args = ap.parse_args()
    if args.render_registry_md:
        print(render_registry_markdown(args.registry), end="")
        return 0
    if args.check_registry:
        errs = check_bootarg_registry(args.registry, args.board)
        if errs:
            for e in errs:
                print(f"FAIL: {e}", file=sys.stderr)
            return 1
        data = tomllib.loads(args.registry.read_text(encoding="utf-8"))
        print(f"PASS manifests/bootargs.toml ({len(data.get('bootarg', []))} keys synced with package/, 0 diagnostic leaks in board.toml)")
        return 0
    text = load_boot_args(args.board, extra=args.extra, data_reset=args.data_reset,
                          experimental=args.experimental)
    if args.check:
        print(f"PASS board.toml boot-args ({len(text.encode('utf-8'))} B): {text}")
    else:
        print(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
