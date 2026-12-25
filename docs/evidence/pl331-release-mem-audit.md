# PL331 release and memory audit

This experiment records the release and boot-memory audit before changing the kernel configuration.

- The device is running `DEVELOPMENT_ARM64_BCM2837`.
- `kern.boot_payload_memory` reports `freed 0 pages` and `0x2824000` dropped bytes.
- Upstream XNU `arm_vm_init.c` already owns `kc-segment-release` and checks static segment eligibility. This branch does not duplicate that release logic.
- Camera and Iris startup currently create DMA and worker resources during boot. Making them lazy requires a separate client-open lifecycle change and is deferred until resource ownership and shutdown paths are independently verified.

No release-kernel or lazy-device behavior is enabled by this branch. This audit prevents treating an unverified lifecycle change as a boot optimization.
