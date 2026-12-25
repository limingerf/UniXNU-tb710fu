# Working Rules (`UniXNU-tb710fu` Clean-Room `dev`)

Read `STATUS.md` first (hard limit <= 80 lines). Historical context lives read-only in `archive/codex-dirty-cb03cb2` (`cb03cb2`).

For macOS kernel builds, signed B-slot updates, EDL flashing or post-boot verification, read [the TB710FU build and flash skill](docs/skills/tb710fu-build-flash/SKILL.md). Follow only the stages the user requested.

## 1. Four-Tier Authority Hierarchy (Read-Only References)

1. **UniXNU Upstream & Docs (Highest Authority)**: `UniXNU/UniXNU@0c1bac3d51a3009dca1708b15a5198f4b43d057a`, `UniXNU/XnuPrelink`, `UniXNU/DarwinBoot`, `UniXNU/ShengUfs`, `UniXNU/NativeMetal`. Never reinvent or hard-patch what UniXNU provides via native hooks or boot-args.
2. **SM8650 SoC Reference**: `UniXNU-zorn` / `UniXNU-sheng` for SoC register/MMIO/PMAP reference only. Never copy `zorn`'s patch layout.
3. **TB710FU Board Archive**: `archive/codex-tb710fu-dirty` (`cb03cb2`) for board-specific display/input/ADT parts with mandatory `Origin-Commit:` attribution.
4. **Apple Upstream XNU (`ac9718f`)**: Optional read-only dictionary for generic kernel invariants (locks, pmap, IOKit lifecycle) only; never copy Apple-silicon hardware code.

## 2. Four-Layer Architecture & Gate Redlines

Never modify a higher layer until the lower layer passes its Gate:

- **L0 (`manifests/baseline.lock.json`, `tools/verify/`)**: Explicit SHA-256 lock, `--adt-vendor` decoupling, `/arm-io/intc` (`arm,gic-v3`, `0x17000000` ranges) hard assertions, `build-receipt.json`. Zero hardcoded local paths; zero implicit `out/` fallback.
- **L1 (`patches/xnu/core/`, `board/tb710fu/`, `patches/ufs/`)**: Minimal boot + GOP display + touch/input + UFS + CDC kernel (`<= 15` core XNU patches).
- **L1.5 (`patches/xnu/platform/`)**: macOS desktop platform services, memory/scheduler policy, and code-signing patches layered after `core` and before `gpu-abi` (unlocked only when `dev-gate1-clean-boot` is satisfied).
- **L2 (`patches/xnu/gpu-abi/`)**: Placeholder for `NativeAdrenoABI v2` / `AGXAccelerator` (unlocked only after `dev-gate1-clean-boot`).
- **L3 (`external/NativeMetal`)**: Placeholder for official `UniXNU/NativeMetal` Git Submodule.

## 3. Branch, Probe, and Commit Discipline

- **Single-variable experiments**: All experiments MUST run on `exp/plNNN-<slug>` branches; never commit probes (`checkpoint`, `probe`, `debug_trace`, `ramoops`, `LiveLog`) or legacy GPU (`metal2vulkan`, `turnip`, old `AdrenoMetal`) to `dev`.
- **Commit provenance**: Every functional commit on `dev` MUST record `Origin-Commit:` and `Upstream-Ref:` in the commit message.
- **Stage honesty**: Native compile != prelink != hardware boot != macOS userspace. Report the exact verified stage.
- **Bounded CI**: One bounded GitHub run per independent target at a time; diagnose the first real failure before retrying.
- **No silent stubs or hacks**: Never add empty security/crypto/hardware stubs, comment out assertions, bypass locks, or commit credentials/keys/IPSWs/`scratch/`.

## 4. AI Tiered Permissions & Tooling Discipline

- **Batching & Compression**: Use scripts / `dsh` MCP for bulk indexing, diffstat, SHA-256, `git apply --check`, and static scans; return compact summaries only.
- **Read-Only Recon / Review Subagents**: Parallelize patch/file audits and adversarial reviews in isolated contexts; return structured evidence cards only.
- **Low-Cost Mechanical Subagents**: Restricted to docs, `.gitignore`, placeholders, and verbatim `[KEEP-CLEAN]` moves. **Forbidden** from writing/rewriting `patches/xnu/core/` kernel logic or `tools/verify/` core assertions.
- **Main Architect**: Owns all `[REWRITE-CLEAN]` kernel patches, `tools/verify/` core assertions, conflict resolution, and final Gate approval.
- Enable local hook via `git config core.hooksPath .githooks`.
