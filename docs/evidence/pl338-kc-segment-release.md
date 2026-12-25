# PL338 Native `kc-segment-release=1` Verification (40.14 MiB Reclaimed)

- Branch: `exp/pl338-kc-segment-release`
- Commit: `f676f6d` (`perf(mem): enable UniXNU native kc-segment-release=1 to reclaim 40 MiB`)
- Kernel: unchanged `pl337` (`kernel_inner_uuid=2E19679B-C8B8-3413-84C7-7612AE3689E1`, SHA-256 `7717b4121878ec13189fd0473c3227fa168612359c2b1707c31b32f43845e670`)
- FAT delta: **only** `::/EFI/UniXNU/unixnu.toml` (`kc-segment-release=0` → `kc-segment-release=1`); all other 7 FAT payloads byte-identical
- Signed bundle: `out/pl338-local-signed` (AVB PASS, `pair.ps1 Check` PASS, local `ci_run=999999005`)
- Flash backup & readback: `out/edl-9b6efc28511949c8aed9642b74d278fd` (`vendor_boot_b` and `vbmeta_b` sector readback verified, `A=0x3A, B=0x7F`)
- Verified stage: **hardware cold boot (31 s) + macOS 27.3 userspace + VM reclamation check**

## Before vs After

| Metric | `pl337` (`kc-segment-release=0`) | `pl338` (`kc-segment-release=1`) | Delta |
|---|---:|---:|---:|
| `boot_payload_memory` freed | `0 pages` (`0 MiB`) | **`2569 pages` (`40.14 MiB`)** | **`+40.14 MiB` reclaimed** |
| `boot_payload_memory` dropped | `5 calls` (`0x2824000` bytes) | **`1 call` (`0x0` bytes)** | **`-40.14 MiB` leak eliminated** |
| `Pages wired down` (16 KiB) | `84,676` (`1323.1 MiB`) | **`81,777` (`1277.8 MiB`)** | **`-45.3 MiB`** |
| `kern.memorystatus_level` | `52` | **`55`** | **`+3%` headroom** |
| `vm.swapusage` | `0.00M` | **`0.00M`** | clean |
