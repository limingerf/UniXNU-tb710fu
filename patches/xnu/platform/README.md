# L1.5 Platform, Scheduler, Memory & Code-Signing XNU Patch Series (`patches/xnu/platform/`)

This layer holds TB710FU macOS desktop experience, memory/scheduler policy, platform services, and code-signing revalidation patches separated verbatim (`[KEEP-CLEAN]`) from the minimal L1 `patches/xnu/core/` boot series (hard limit `<= 15` patches).

## Gate & Ordering
- Applied in `board.toml` strictly **after** `device:patches/xnu/core/series` and **before** `device:patches/xnu/gpu-abi/series`.
- **Gate**: Only modify when `dev-gate1-clean-boot` is satisfied.

## Categories
- **Memory & Scheduler Policy**: `0013`, `0018`, `0019`, `0020`, `0023`, `0027`, `0030` (depends on `0023` in `sched_clutch.c`), `0035`, `0036`, `0037`.
- **Platform Services & Sleep**: `0010`, `0015`, `0016`, `0017`, `0022`, `0025`, `0026`, `0028`, `0034`.
- **Code-Signing & Security Semantics**: `0012`, `0021`, `0031`, `0032`, `0033` (audit against upstream UniXNU boot-args/hooks before adding new relaxations).
