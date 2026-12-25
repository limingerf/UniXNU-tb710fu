# `exp/pl326-sysctl-caps` baseline

This evidence belongs to the single-variable P0-1 experiment from
`docs/PERFORMANCE_OPTIMIZATION.md`. The device was queried over SSH in
read-only mode. No boot arguments, files, or persistent settings were changed.

## Device snapshot

- Kernel `Darwin 25.5.0`, `DEVELOPMENT_ARM64_BCM2837`
- Kernel UUID `977C6E21-9249-31EA-B025-41146BC8DBA3`
- macOS `27.3`
- Active branch base `dev`

## Observed baseline

```text
hw.l1icachesize: 256
hw.l1dcachesize: 256
hw.l2cachesize: 768
hw.cachesize: 2147483648 256 768 0 0 0 0 0 0 0
hw.cpufrequency: 0
hw.cpufrequency_max: 0
hw.optional.arm.FEAT_AES: 0
hw.optional.arm.FEAT_PMULL: 0
hw.optional.arm.FEAT_SHA1: 0
hw.optional.arm.FEAT_SHA256: 0
hw.optional.arm.FEAT_SHA512: 1
hw.optional.arm.FEAT_SHA3: 1
```

The same read-only query showed six CPU nodes with MPIDR values `0x000`,
`0x300`, `0x400`, `0x500`, `0x600`, and `0x700`. Their ADT
`clock-frequency` properties are zero, so this experiment does not add an
unverified `hw.cpufrequency_max` fallback.

## Change under test

`0038-tb710fu-sysctl-cache-crypto.patch` enables the architectural crypto
feature mapping for the TB710FU BCM2837 build profile and replaces the known
placeholder CCSIDR cache sizes with the measured 64 KiB L1, 256 KiB E-core L2,
and 512 KiB P-core L2 values used by XNU's available cluster records.

## Static checks

- `git diff --check` passed.
- `git -C .work/series-test apply --check ..\\..\\patches\\xnu\\platform\\0038-tb710fu-sysctl-cache-crypto.patch` passed.
- No hardware build, prelink, flash, reboot, or post-boot validation was run.
