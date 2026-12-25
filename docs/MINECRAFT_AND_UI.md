# Minecraft、NativeMetal 与桌面性能记录

本页汇总 TB710FU（macOS 27.3 `26C5035r`，3200×2000，Adreno 750 NativeMetal V2）上实机验证的 Minecraft 基准与桌面状态。

## 1. PlayCover MCPE 16 区块驱动优化（`pl287-v5..v7`）

测试条件：`3200×2000`、`powermode=2`（`tb710fu-power-mode` 实时同步 `kern.tb710fu_power_mode=2`）、16 区块世界。

| 阶段 | 关键驱动改动 | 16 区块帧率（实机 DPU 翻页） | 主提交 CPU (`plan`/`emit`) | 主提交 GPU / Blit |
| --- | --- | --- | --- | --- |
| 优化前基线 | 原始驱动 | ~72 FPS (`13 ms+`) | `plan ~1.8 ms` / `emit ~1.9 ms` | `GPU ~5.0 ms`（终端/键盘存在透明横条） |
| `pl287-v5` (`0043`–`0044`) | `IOSurface` 预触页（根治横条）、无锁 buffer `contents` | 95.6 FPS | `1800 / 1854 us` | `4.97 ms` |
| `pl287-v6` (`0038`, `0045`–`0046`) | 平坦 TLS SDS 去重、增量 GMEM 融合预算、小 buffer 视图池 + ARC 热路径 | **114.3 FPS**（静视角，平均间隔 `8.75 ms`） | `856 / 1014 us`（`submit` 线程空闲 75.9%） | `4.31 ms`（`bar=22`, `blit+gaps=90 us`） |
| `pl287-v7` (`0047`–`0048`) | `BlitCopyBuffer` 字节区间 hazard 追踪、跳过 Clear-only RO-DS 扫描、32 B+ `CP_MEMCPY` 合并 | **80.1 FPS**（15 秒持续跑图，GPU 99% @ 720 MHz 87.6°C） | **`842 / 953 us`**（同级别 3508 cmds） | **`bar=2`**（blit 间 0 barrier），**`blit+gaps=30 us`**（3× 提速），0 故障 |

剩余硬件边界：Adreno 750 GMEM 固定 3 MiB（`3200×2000` `BGRA8+D32S8` 最优为 24 tiles）；后续最大潜在 GPU 收益为内核 `GopDisplay` 补齐 SM8650 DPU UBWC 4.0 直出（微基准可再降约 `0.53 ms` GPU）。

## 2. Minecraft Java 26.4.1（`MoltenVK` + `NativeMetal V2`）

测试条件：Java 25 + Fabric 0.20.1 + Sodium 0.9.4 + Lithium 0.27.1 + Controlify 4.1.0，固定视角离线创造存档（PL254/PL261）。

| 配置（3200×2000 全屏，上限 120） | 平均 FPS | P99 间隔 | GPU 忙碌度 |
| --- | ---: | ---: | ---: |
| 精美画质，视距 16，模拟 12，垂直同步开（关闭间接绘制合并） | 53.74 | 20.8 ms | 99.6% |
| 精美画质，视距 16，模拟 12，垂直同步开（开启 A750 间接绘制合并） | **56.90** (+5.9%) | 18.9 ms | 98.8% |
| 性能配置，视距 10，模拟 8，垂直同步关 | **117.67** | 12.39 ms | 98.5% |

分辨率缩放（视距 16、垂直同步关）：`3200×2000` = `83.0 FPS`（GPU 96.6%），`2560×1600` = `97.8 FPS`，`1440×900` = `191.4 FPS`。

## 3. 桌面与外设状态

- **桌面刷新与动态壁纸**：144 Hz 桌面滚动实测 `143.95 Hz`（`p99 = 7.365 ms`）；保留动态壁纸，冷登录偶发短暂黑屏等待 Aerials 就绪。
- **控制中心与外设**：`OPDTouchControl` 接管六项板级开关、Widget、自动亮度、自动旋转与保持清醒；`tb710fu-power-mode` 守护进程同步 `pmset powermode`；蓝牙手柄（Controlify）与原装 3-pin Pogo 键盘/触控板均已验证可用。
