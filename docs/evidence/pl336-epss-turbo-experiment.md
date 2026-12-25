# PL336 A720 Multi-Slot EPSS Turbo OPP Experiment (Negative Result — Reverted Default)

- Branch: `exp/pl336-epss-turbo`
- Tested commit: `cf69798` (`perf(cpufreq): enable A720 turbo OPP rows by default`)
- Prelink: local `XnuPrelink@c9082c9`, `kernel.macho` SHA-256 `fac1449f04997cffc388831f08a3bcd216bf8c0062d959a1d313d28352a9bc01`, `unresolved=0`, `stubbed=0`
- Signed bundle: `out/pl336-local-signed` (AVB PASS, `kernel_inner_uuid=3CDD9FF7-4D36-30EF-9BB3-9ACB8B471C13`)
- Flash backup & readback: `out/edl-3c8cd32a93d149768382dfdd352b3ec2` (`vendor_boot_b` and `vbmeta_b` sector readback verified, `A=0x3A, B=0x7F`)
- Verified stage: **hardware boot + macOS 27.3 userspace + 1T/4T/6T sustained benchmark**

## Result Summary (AC + Performance + Screen Awake)

| Metric | `pl335` (`gTurboOppEnabled=0`) | `pl336` (`gTurboOppEnabled=1`) | Delta |
|---|---:|---:|---:|
| `SUSTAIN_1T (5s)` | `5.73 Gops/s` | `5.77 Gops/s` | `+0.7%` (noise) |
| `SUSTAIN_4T (5s)` | `23.15 Gops/s` | `21.44 Gops/s` | **`-7.4%` regression** |
| `SUSTAIN_6T (5s)` | `30.81 Gops/s` | `27.95 Gops/s` | **`-9.3%` regression** |
| `SUSTAIN_6T (20s)` | — | `28.01 Gops/s` | stable, 0 reboots |
| `bench_suite CPU_1T` | `187.39 Miter/s` | `187.17 Miter/s` | `-0.1%` |
| `bench_suite CPU_6T` | `928.82 Miter/s` | `926.78 Miter/s` | `-0.2%` |

## Conclusion

Unlocking `((row >> 16) & 7) == 1` (single-core turbo) OPP rows on multi-slot A720 EPSS domains (`d1`/`d3`) is boot-stable and passes 20 s 6T stress without crashes, but **regresses 4T/6T sustained throughput by 7.4%–9.3%** while providing no 1T gain (1T already runs on `d2` Cortex-X4, which retains its 1-slot turbo row).

Decision: **Revert default `gTurboOppEnabled` back to `0`** (preserving `tb710fu-cpufreq-turbo=1` as an explicit opt-in diagnostic boot-arg) and keep `exp/pl335-x4-prime-affinity` as the active performance winner.
