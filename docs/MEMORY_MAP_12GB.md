# TB710FU 12 GiB 内存配置与兼容指南

> 状态：12 GiB 机型已在硬件上验证 **10.76 GiB** macOS 可用内存（`hw.memsize = hw.memsize_usable = 11,556,339,712` B，6 核，记录日期 2026-12-26）。8 GiB 默认路径保持不变。

12 GiB 机型超过 10 GiB 依赖四项条件同时成立：

1. `unixnu-tb710uefi@d4a545c` 的 12 GiB 48 行内存表 UEFI（`TB710FU_RAM_GIB=12`）；
2. 12 GiB ADT 窗口（见下文第 3 节）；
3. 本仓库 `0044-tb710fu-outside-memory-4g-cluster.patch` 的低位 `outside` 内存采纳；
4. DarwinBoot 启动参数 **`outside-bs=0 outside-splash-tail=0`**（只采纳 `EfiConventionalMemory`）。

只满足前三项、未传第 4 项时，同一内核与 ADT 下 `hw.memsize` 为 **9.59 GiB**（10,299,097,088 B）；传入后为 **10.76 GiB**，串口记录 `memory outside the span: 76736 pages adopted, 0 refused`，`vm.pages=693139`，`vm.pages_excluded=10369`。

## 1. 物理内存分区（12 GiB 机型）

| 区域 | 起始地址 | 长度 | 可用容量 | 说明 |
| --- | --- | --- | --- | --- |
| Bank 0 (`outside`) | `0x81F20000..0xFFFFFFFF` | 多个连续段 | **~1,617 MiB (1.58 GiB)** | 仅 `Conv` 段被采纳；`outside-bs=0 outside-splash-tail=0` 后排除 BootServices / splash-tail |
| Bank 1 `RAM_Mid0` | `0x880000000` | `0x2F900000` | **761 MiB** | 结束 `0x8AF900000`（避开 7 MiB 固件空洞） |
| Bank 1 `RAM_Mid1` | `0x8B0000000` | `0x07F00000` | **127 MiB** | 结束 `0x8B7F00000`（避开 129 MiB 固件空洞） |
| Bank 1 `RAM_High` | `0x8C0000000` | `0x22F600000` | **8,950 MiB (8.74 GiB)** | 结束 `0xAEF600000`（避开高位保留区 `0xAEF62C000+`） |
| **合计可用** | — | — | **~11.19 GiB（扣除页表/排除段后实得 10.76 GiB）** | 相比 8 GiB 机型（`0044` 后 7.142 GiB）多出 ~3.6 GiB |

12 GiB 的 DRAM 声明覆盖 `0x80000000..0xAEF600000`（`dram-size = 0xA6F600000`）。Bank 1 三段共 9,838 MiB；Bank 0 可采纳的 ConventionalMemory 为 76,736 页（16 KiB 页，约 1.17 GiB），扣除页表与内核保留后得到 `hw.memsize = 11,556,339,712` B（10.76 GiB）。

## 2. UEFI 构建（`unixnu-tb710uefi`）

12 GiB 构建基线是 `unixnu-tb710uefi@d4a545c`，产物为 48 行内存表的 12 GiB UEFI（`STATUS.md` 记录的 8G/12G matching builds）：

```bash
TB710FU_RAM_GIB=12 MU_ROOT=/path/to/Mu-Silicium LLVM_BIN=/path/to/llvm/bin ./Scripts/build.sh
```

产物输出到 `Artifacts/12gb/SILICIUM_UEFI.fd`。旧版本文中的 `main@23ec013` / 54 行内存表描述已过时；`d4a545c` 之后 `main` 的提交不包含新的内存表变更。

## 3. ADT 配置（12 GiB）

默认 `board.toml` 保持 8 GiB（`owned_memory_size = "0x180000000"`）不变；为 12 GiB 机型生成 ADT 时需要：

| 字段 | 值 | 说明 |
| --- | --- | --- |
| `dram-base` | `0x80000000` | 必须指向 Bank 0 起点，低位内存在 `[gDramBase, gPhysBase)` 内才会被 `outside` 采纳 |
| `dram-size` | `0xA6F600000` | 覆盖 Bank 0 + Bank 1 至 `0xAEF600000` |
| `darwinboot-memory-size` | `0x26F600000` | Bank 1 窗口 `0x880000000..0xAEF600000` |
| `owned_memory_size` | `0x26F600000` | 覆盖整个 Bank 1 |
| `owned_memory_excluded_ranges` | `64` | Bank 1 两处固件空洞 |
| `owned_memory_outside_ranges` | `64` | Bank 0 低位内存 |
| `owned_memory_outside_reserved` | `["0xa6100000:0xf00000", "0xd0000000:0x10000", "0x880000000:0x200000"]` | `DBI_Dump` MMIO、音频 DSP、Bank 1 起点对齐残留，必须保留 |

## 4. 启动参数：必须显式关闭 BootServices 与 splash-tail 的 `outside` 采纳

在上述 12 GiB ADT 基础上，DarwinBoot 启动参数需要追加：

```text
outside-bs=0 outside-splash-tail=0
```

- 这两个是 DarwinBoot 参数，不是 `tb710fu-*` 内核 PE 参数，因此不在 `manifests/bootargs.toml` 的注册表校验范围内。
- 加上后 `outside` 只采纳 `EfiConventionalMemory` 段，实测 76,736 页；不加时会把 BootServices 与 splash-tail 页一并纳入，登录后触发用户态堆损坏 / panic（见下表）。
- `board.toml` 的 8 GiB 默认 `kernel_args` 被 `tools/test_tb710fu_bootargs.py::test_default_board_is_unchanged` 锁定，**不要**直接把这两个参数写进默认 8 GiB 列表。12 GiB 构建通过额外启动参数机制传入（`tools/tb710fu_bootargs.py` 的 `load_boot_args(..., extra=[...])` / `--extra`），并保持 UTF-8 总长 `< 1020` 字节（`BOOT_ARGS_LIMIT`）。

### 硬件失败对照（12 GiB，必须避免）

| 版本 | `outside` 采纳 | 结果 |
| --- | --- | --- |
| 全开 `outside` | 81,313 页（含 BootServices / splash-tail） | 登录后 `applekeystored` SIGKILL，`dyld[400] Assertion failed: (_lastFreeMetadata->pool() == this), Allocator.cpp:955`，随后 `kern_exit.c:969 Assertion failed: type == KCDATA_BUFFER_BEGIN_CRASHINFO` |
| 仅排除 `DXE_Heap` | 53,967 页 | Wi-Fi key / neagent 路径 `Kernel data abort` |
| 限制采纳量 | 20,368 页 | `dyld[384] Assertion failed: (sMemoryManagerInitialized), Allocator.cpp:351`，同样 panic |
| 新参数 + `memory-outside=0` | 0 页 | 稳定 9.59 GiB，证明新参数本身不是崩溃原因 |
| **`outside-bs=0 outside-splash-tail=0`** | **76,736 页 adopted，0 refused** | **稳定 10.76 GiB（v18/v19）** |

结论：问题不在“采纳多少页”，而在采纳了 BootServices / splash-tail 等非 ConventionalMemory 页；必须用 `outside-bs=0 outside-splash-tail=0` 只取 ConventionalMemory。

## 5. 12 GiB ADT 的 CPU 屏蔽核

不同 12 GiB 机器的屏蔽核并不相同，ADT 的 CPU 表必须逐机核对，不能照抄 8 GiB 参考：

- 实测 12 GiB 机：屏蔽 `0x100, 0x500`，可用核表 `0x0, 0x200, 0x300, 0x400, 0x600, 0x700`（6 核）。
- 8 GiB 参考配置：屏蔽 `0x100, 0x200`，使用 `0x500`。

刷机后应以串口日志、`sysctl -n hw.ncpu` 与 `hw.memsize` 确认为准。

## 6. 内核自适应内存策略（无需单独编译 12 GiB 内核）

- `0040`（60% wire 上限）与 `0043`（`desiredvnodes=32768`、`kdebug=16 MiB`）均带 `<= 8 GiB` 运行时判定：8 GiB 自动启用紧缩预算，12 GiB 自动保留完整 80% wire 上限、`98304` vnodes 与标准 kdebug 缓冲。
- `0044` 自动过滤 `0x880000000` 对齐残留并按 `ARM_TT_TWIG_SIZE`（32 MiB）对齐 16K `outside` 虚拟地址窗口，8 GiB 与 12 GiB 通用；12 GiB 仍需配合 `outside-bs=0 outside-splash-tail=0`。

## 7. 验证摘要（12 GiB，2026-12-26）

| 项目 | 值 |
| --- | --- |
| 内核 | `UniXNU-tb710fu@dev 1538fec` |
| UEFI | 12 GiB 48 行表（`unixnu-tb710uefi@d4a545c`） |
| ADT | 第 3 节字段 + 逐机核对后的 6 核 CPU 表 |
| 启动参数 | 8 GiB 默认基线 + `outside-bs=0 outside-splash-tail=0` |
| `memory outside the span` | `76736 pages adopted, 0 refused` |
| `hw.memsize` / `hw.memsize_usable` | `11,556,339,712` B（10.76 GiB） |
| CPU | 6 核 |
| `vm.pages` / `vm.pages_excluded` | `693139` / `10369` |
| 9.59 GiB 对照 | 关闭 `outside` 采纳 → `10,299,097,088` B |

参考：`docs/MEMORY_MAP_8GB.md`（8 GiB 映射与 `outside` 机制推导）。
