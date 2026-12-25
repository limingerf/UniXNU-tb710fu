# PL334 local measurement and J2 build validation

This experiment records the unified performance baseline before the next optimization step and validates the persistent tablet build path required by P1-5.

## Runtime baseline

- Device `TB710FU`, macOS `27.3`, build `26C5035r`
- Kernel UUID `A629607B-E774-3B26-97B6-7300A4E59CE1`
- Power mode `2`, page size `16384`
- `hw.l1icachesize=65536`, `hw.l1dcachesize=65536`, `hw.l2cachesize=262144`
- `hw.optional.arm.FEAT_AES/PMULL/SHA1/SHA256 = 1/1/1/1`
- `kern.memorystatus_vm_pressure_level=1`, `vm.memory_pressure=0`
- `kern.boot_payload_memory` still reports `freed 0 pages` and `0x2824000` dropped bytes

## Measured baseline

The values below are one AC + Performance run from the persistent device workspace. The benchmark is intentionally retained as a measurement, rather than used as a claim of a controlled median.

- CPU 1T `69.48 Miter/s`
- CPU 6T `359.30 Miter/s`
- Memory write/read/copy `148.35 / 14.62 / 12.54 GB/s`
- UFS sequential write/read `771.5 / 858.1 MB/s`
- UFS random 4K QD1 read/write `9552 / 4267 IOPS`
- NativeMetal FP32 microbenchmark `380.5 GFLOPS`
- 3200x2000 render microbenchmark `avg 2.71 ms`, `max 7.64 ms`

## Persistent local build validation

Two consecutive `unixnu build kernel -j2 --skip-prelink` runs used the same persistent output tree and cache.

| Run | Exit | Wall time | Minimum available pages | Maximum `vm.memory_pressure` | Native kernel SHA-256 |
|---|---:|---:|---:|---:|---|
| J2-1 | 0 | 509.16 s | 170855 | 5 | `f22edc3d726c0a912c474304bcbeae423ef5d355b7ccab2014e6fea83578fb73` |
| J2-2 | 0 | 397.63 s | 164514 | 0 | `6a8564769f93048b553c10dd5ff4ac11b38352202fbecf6bcef5225f4f9fb2a0` |

SSH stayed available during both runs and the tablet did not reboot. The native-only SHA changes between runs are retained as evidence that the build output is regenerated. Prelink and hardware flashing remain separate gates.

Raw logs remain in the persistent tablet directory `/Users/tb710fu/pl280/device/.work/codex-pl334-data`.
