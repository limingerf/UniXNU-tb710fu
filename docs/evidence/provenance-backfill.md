# Provenance Backfill Log (`dev`, `dd76980..56ff922`)

> Historical commits on `dev` are never rewritten. This file records provenance for the 27 commits in the last 40 commits prior to enabling `.githooks/commit-msg` (2026-12-25) that omitted `Origin-Commit:` and/or `Upstream-Ref:` trailers.

| Commit | Date | Subject | Origin-Commit | Upstream-Ref |
|---|---|---|---|---|
| `56ff922` | 2026-12-25 | fix(touch-suite): defer lock-window FUS switch until display wake to prevent black curtain overlay | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `7b7e346` | 2026-12-24 | pl325l: fix macOS swap activation and restore A750 CS tex coherency + UBWC4 reuse flag init | `none (original)` | `UniXNU/NativeMetal@24d1597` |
| `a73e99b` | 2026-12-24 | pl325k: cap SM8650Q-AB GPU OPP table at 903 MHz (13 OPPs) to fix 40x clock collapse at 950/1000 MHz | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `fcaa29c` | 2026-12-24 | pl325j: add COM5 gpu <opp\|acd0\|bcl0> live DCVS/OPP/ACD/BCL diagnostic controls | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `91528c8` | 2026-12-24 | pl325i: dump full native_adreno_stall CP/IB/PM4/recover snapshot | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `ddcdb53` | 2026-12-24 | pl325h: dump NativeAdrenoSubmit stall/kick/long_jobs counters in gpu report | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `af61e88` | 2026-12-24 | pl325g: gate UBWC4 scanout on GPU first-write fence, 240Hz touch pacing, and 0055 copy-on-promote | `none (original)` | `UniXNU/NativeMetal@24d1597` |
| `a85dee9` | 2026-12-24 | pl325f: define strong native_adreno_note_ubwc_surface so UBW4 companion import succeeds | `none (original)` | `UniXNU/NativeMetal@24d1597` |
| `5061af7` | 2026-12-24 | pl325e: allow regular BO UBWC4 companion pairing and restore vm_compression_limit=262144 | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `6bcb5c8` | 2026-12-24 | pl325d: restore UBWC4 consumer hooks, 16K A750 DMA page size, and upstream hotpath/UI/memstat XNU patches | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `e17e79c` | 2026-12-24 | pl325: enable 16K CPU + 4K GPU SMMU hybrid pages with Adreno740 0bd6c5e | `UniXNU/Adreno740@0bd6c5e` | `UniXNU/UniXNU@0c1bac3d` |
| `9238a7a` | 2026-12-24 | pl324: fix UBWC 4.0 scanout (SSPP ctrl 0x40000000, copy-on-promote, companion cache clean) | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `a00a292` | 2026-12-24 | pl323b: revert default gUbwcMode to 0 (linear) until UBWC4 companion copy & cache coherency are fixed | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `7bce072` | 2026-12-24 | pl323: default UBWC4 scanout on (mode=2) and boost CPU/GPU on keyboard/mouse/trackpad/pen HID input | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `c0a5835` | 2026-12-23 | pl322d: swap R/B in SSPP_SRC_UNPACK_PATTERN for UBWC4 WZYX and default ctrl=0x40000136 | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `a711a51` | 2026-12-23 | pl322c: register UBWC sysctls via static SYSCTL_PROC(_hw, ...) to avoid write-protected sysctl__hw_children panic | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `02ef45d` | 2026-12-23 | pl322b: defer UBWC sysctl registration and add early boot breadcrumbs | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `374cc37` | 2026-12-23 | pl322: SM8650 DPU UBWC 4.0 direct scanout (Q8) | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `5c9dced` | 2026-12-23 | chore(uefi): remove legacy in-tree UEFI overlay, patches, workflows, and tools (moved to unixnu-tb710uefi) | `none (original)` | `unixnu-tb710uefi` |
| `ffe9115` | 2026-12-23 | pl321: replace 2-step CPU thermal cap with smooth linear taper | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `fd7f354` | 2026-12-23 | pl320(R3): add SM8650 hardware BWMON-LLCC/DDR memlat voting | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `8959460` | 2026-12-23 | pl319(Q2): enable GPU ACD via AOSS QMP handshake and GMU HFI ACD table | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `371b7ab` | 2026-12-23 | tb710fu: add event-driven sched_perfcontrol (CLPC-lite) fast ramp & work-interval hooks (R2) | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `92bd1bb` | 2026-12-23 | tb710fu: map 4 EPSS CPU frequency domains to 4 Edge scheduler clusters (R1) | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `258f97e` | 2026-12-23 | power,display,bt: fix PSCI idle hooks, auto display-sleep backlight, and BT/audio standby | `none (original)` | `UniXNU/UniXNU@0c1bac3d` |
| `ed478cb` | 2026-12-23 | metal: bump NativeMetal to 7b8620c, drop superseded 0042, and rebase 0029/0044 | `none (original)` | `UniXNU/NativeMetal@7b8620c` |
| `dd76980` | 2026-12-23 | xnu,armcpu: bump XnuPrelink to c9082c9, ArmCpu to 13a27d4, and map __NATIVE_RODATA | `none (original)` | `UniXNU/XnuPrelink@c9082c9` |
