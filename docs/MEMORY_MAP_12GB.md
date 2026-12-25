# TB710FU 12 GiB 内存配置与兼容指南

`unixnu-tb710uefi`（`main@23ec013`）提供 `TB710FU_RAM_GIB=12` 构建档位（`Mid12.inc` + Bank 0 回收），结合本仓库 `0044-tb710fu-outside-memory-4g-cluster.patch`（16 KiB 页低位内存采纳修复），12 GiB 机型可获得最高 **~11.15 GiB** macOS 可用内存。

## 物理内存分区（12 GiB 机型）

| 区域 | 起始地址 | 长度 | 可用容量 | 说明 |
| --- | --- | --- | --- | --- |
| Bank 0 (`outside`) | `0x81F20000..0xFFFFFFFF` | 多个连续段 | **~1,617 MiB (1.58 GiB)** | UEFI 声明为 `Conv`，XNU `ml_adopt_outside_memory` 逐页探测采纳（含 +288 MiB 干净/reusable 回收） |
| Bank 1 `RAM_Mid0` | `0x880000000` | `0x2F900000` | **761 MiB** | 结束 `0x8AF900000`（避开 7 MiB 固件空洞） |
| Bank 1 `RAM_Mid1` | `0x8B0000000` | `0x07F00000` | **127 MiB** | 结束 `0x8B7F00000`（避开 129 MiB 固件空洞） |
| Bank 1 `RAM_High` | `0x8C0000000` | `0x22F600000` | **8,950 MiB (8.74 GiB)** | 结束 `0xAEF600000`（避开高位保留区 `0xAEF62C000+`） |
| **合计可用** | — | — | **~11.19 GiB（扣除页表/对齐后实得 ~11.1 GiB）** | 相比 8 GiB 机型（~7.44 GiB）多出 ~3.7 GiB |

## 12 GiB 构建与打包要点

1. **UEFI 构建**（`unixnu-tb710uefi` 仓库，要求 `UniXNU/DarwinBoot >= 65b337aa` 的 32 MiB 16K 对齐）：
   ```bash
   TB710FU_RAM_GIB=12 MU_ROOT=/path/to/Mu-Silicium LLVM_BIN=/path/to/llvm/bin ./Scripts/build.sh
   ```
   产物输出到 `Artifacts/12gb/SILICIUM_UEFI.fd`，脚本自动调用 `Tools/ram_profile.py --ram-gib 12` 校验 54 行内存表。
2. **ADT 窗口配置**（`board.toml` `[payload.adt]`）：
   - 默认 `board.toml` 为 8 GiB 设定 `owned_memory_size = "0x180000000"`（6 GiB）。
   - 为 12 GiB 机型生成 ADT 时，将 `owned_memory_size` 设为 **`"0x26F600000"`**（覆盖 `0x880000000..0xAEF600000` 全部 Bank 1），并保留：
     - `owned_memory_excluded_ranges = 64`（排除 Bank 1 两处固件空洞）
     - `owned_memory_outside_ranges = 64`（传递全部 Bank 0 低位内存）
     - `owned_memory_outside_reserved = ["0xa6100000:0xf00000", "0xd0000000:0x10000", "0x880000000:0x200000"]`
3. **内核自适应内存策略（无需单独编译 12 GiB 内核）**：
   - `0040`（60% wire 上限）与 `0043`（`desiredvnodes=32768`、`kdebug=16 MiB`）均带 `<= 8 GiB` 运行时判定：8 GiB 自动启用紧缩预算，12 GiB 自动保留完整 80% wire 上限、`98304` vnodes 与标准 kdebug 缓冲。
   - `0044` 自动过滤 `0x880000000` 对齐残留并按 `ARM_TT_TWIG_SIZE`（32 MiB）对齐 16K `outside` 虚拟地址窗口，8 GiB 与 12 GiB 通用。
