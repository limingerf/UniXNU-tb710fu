# PL335 Cortex-X4 Prime Pset Affinity Verification

- Branch: `exp/pl335-x4-prime-affinity`
- Commit: `e1b6940` (`perf(sched): keep single-thread prime work on Cortex-X4`)
- Prelink: local `XnuPrelink@c9082c9`, `kernel.macho` SHA-256 `4e5a853f9e8bff3372ffd6d287230523aea980427981d140364c535a70eb3235`, `unresolved=0`, `stubbed=0`
- Signed bundle: `out/pl335-local-signed` (AVB PASS, `kernel_inner_uuid=F036030E-6923-3B5D-97D4-A24221D2E60E`)
- Flash backup & readback: `out/edl-599f280ed59a49d79b229c40a3cdcf8d` (`vendor_boot_b` and `vbmeta_b` sector readback verified, `A=0x3A, B=0x7F`)
- Verified stage: **hardware boot + macOS 27.3 userspace + AC/Performance benchmark**

## Measured Results (AC + Performance + Screen Awake)

### 1. Cortex-X4 (`cpu5`) Affinity

| Workload | Baseline (`pl325l`) | `pl333` (`weighted_spill`) | `pl335` (EWMA/CSW prime keep + `DF`→P2) |
|---|---:|---:|---:|
| `1T USER_INTERACTIVE` | `0.0%` | `9.5%` | **`23.1%`** |
| `1T USER_INITIATED` | — | `10.2%` | **`25.1%`** |
| `1T DEFAULT` | — | `0.2%` | **`16.7%`** |
| `2T USER_INTERACTIVE` | `0.9%` | `18.2%` | **`18.1%`** |
| `4T USER_INTERACTIVE` | `2.6%` | `17.5%` | **`13.8%`** |

### 2. Full-Stack Benchmark (`bench_suite` + Crypto)

- `CPU_1T`: `187.39 Miter/s` (`1.6009 s`)
- `CPU_6T`: `928.82 Miter/s` (`1.9379 s`)
- `MEM_BW` (64 MiB): write `109.41 GB/s`, read `37.19 GB/s`, copy `25.69 GB/s`
- `MEM_LAT`: L1D `1.37–1.40 ns`, L2 `2.61–4.27 ns`, L3/LLCC `4.95–9.38 ns`, DRAM `122.3–136.2 ns`
- `IO_SEQ_WRITE_256M`: `1462.2 MB/s` (vs `1140 MB/s` baseline)
- `IO_SEQ_READ_256M`: `1519.5 MB/s` (vs `898 MB/s` baseline, `+69%`, now faster than write)
- `IO_RAND4K_READ_QD1`: `15,687 IOPS` (`64.3 MB/s`)
- Python `SHA256` (P0-1 `FEAT_SHA256=1`): `2.05 GB/s` (vs `1.51 GB/s` baseline, `+35.8%`)
- NativeMetal V2 divergent compute (P0-3 audit): `FP32 = 1412.2 GFLOPS`, `FP16 = 1462.0 GFLOPS` (`mad.f16` on `hr*` verified via `IR3_SHADER_DEBUG=disasm`)

## Remaining Next Candidates

1. **P0-4 (`tb710fu-cpufreq-turbo=1`)**: Enable and benchmark A720-high (3.15 GHz) / A720-low Turbo OPP rows after verifying EPSS `FREQ_LUT` / `VOLT_LUT` margin.
2. **P0-3 (`0057-submit-diagnostics-opt-in.patch`)**: Rebuild and deploy updated `NativeAdrenoMetal.bundle` so `[NM-V2] submit #N` stderr logging is off by default.
3. **P1-2 / P1-3**: Audit `boot_payload_memory` 40.1 MiB recovery (`kc-segment-release`), `RELEASE` kernel config, and lazy power-on for `Tb710fuCamera`/`Tb710fuIris`.
