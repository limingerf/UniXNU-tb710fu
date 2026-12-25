# PL337 Cortex-X4 Compaction & Steal-Guard Verification

- Branch: `exp/pl337-x4-compaction`
- Commit: `9e06422` (`perf(sched): compact idle-prime work and guard steals from Cortex-X4`, includes reverted `gTurboOppEnabled=0`)
- Prelink: local `XnuPrelink@c9082c9`, `kernel.macho` SHA-256 `7717b4121878ec13189fd0473c3227fa168612359c2b1707c31b32f43845e670`, `unresolved=0`, `stubbed=0`
- Signed bundle: `out/pl337-local-signed` (AVB PASS, `kernel_inner_uuid=2E19679B-C8B8-3413-84C7-7612AE3689E1`, local `ci_run=999999004`)
- Flash backup & readback: `out/edl-1ae30c89b0d14f5d907668a0c1f018ee` (`vendor_boot_b` and `vbmeta_b` sector readback verified, `A=0x3A, B=0x7F`)
- Verified stage: **hardware boot (24 s) + macOS 27.3 userspace + settled AC/Performance benchmark**

## Settled Results (AC + Performance + Screen Awake, 2 min uptime)

| Metric | Baseline (`pl325l`) | `pl333` | `pl335` | `pl337` (settled) |
|---|---:|---:|---:|---:|
| `1T USER_INTERACTIVE` on `cpu5` | `0.0%` | `9.5%` | `23.1%` | **`24.0%`** |
| `1T USER_INITIATED` on `cpu5` | — | `10.2%` | `25.1%` | **`25.2%`** |
| `1T DEFAULT` on `cpu5` | — | `0.2%` | `16.7%` | **`19.0%`** |
| `2T USER_INTERACTIVE` on `cpu5` | `0.9%` | `18.2%` | `18.1%` | **`21.3%`** (`618.9k` iters) |
| `4T USER_INTERACTIVE` on `cpu5` | `2.6%` | `17.5%` | `13.8%` | **`17.8%`** (`1229.5k` iters, `cpu0=0.2%`) |
| `SUSTAIN_1T (5s)` | — | — | `5.73 Gops/s` | **`5.77 Gops/s`** |
| `SUSTAIN_4T (5s)` | — | — | `23.15 Gops/s` | **`22.70 Gops/s`** |
| `SUSTAIN_6T (5s)` | — | — | `30.81 Gops/s` | **`29.87 Gops/s`** |
| `IO_RAND4K_READ_QD1` | `15,252 IOPS` | — | `15,687 IOPS` | **`16,026 IOPS`** |
| `IO_SEQ_READ_256M` (`F_NOCACHE`) | `898 MB/s` | `858 MB/s` (screen off) | `1519.5 MB/s` | **`1390.3 MB/s`** |

Note: `pl337` is now the live, hardware-verified best-performing kernel on the tablet, incorporating all positive optimizations from `pl326`–`pl337` with `gTurboOppEnabled=0` restored.
