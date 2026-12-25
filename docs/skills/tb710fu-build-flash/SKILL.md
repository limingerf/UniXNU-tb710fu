---
name: tb710fu-build-flash
description: 为 UniXNU-tb710fu 构建 macOS 27.3 arm64e 内核，核对 GitHub prelink，保留现有 UEFI 和 Data 打包签名，通过 CDC 和高通 EDL 9008 更新 B 槽、回读与实机验收。适合已有可启动 macOS 的 TB710FU 内核更新、刷写前检查和失败定位。首次装机、重分区、重置 Data、换 UEFI 另走专用流程。
---

# TB710FU 内核构建与 B 槽更新

在仓库根目录执行。先读 `STATUS.md`（最多 80 行）和 `AGENTS.md`。本技能只覆盖 SM8650 TB710FU、现有 B 槽 UFS macOS 27.3、RC2 双哈希描述符启动链。旧版 [FLASH_UFS.md](../../FLASH_UFS.md) 讲的是早期 fastbootd 候选，不要混用。

## 先确定终点

| 用户目标 | 执行到哪里 |
|---|---|
| 检查或编译 | 本地检查或 CI native。明确此时不能刷 |
| 构建可刷包 | prelink → 离线回读 → 用户授权的本地签名 → Check。不要重启 |
| 已有匹配签名包，要求刷机 | 核对来源、签名和基线，执行 Check → EDL → 备份 → 写入 → 验收 |
| 修复后编译、刷入、实测 | 依次执行下面所有阶段。沿用用户已明确的授权 |

不要把“写文档、看看、编译、打包”当成刷机授权。不得顺带发布、合并、清理分支、重装系统或更新分发包。密钥、令牌、账号、用户种子、设备备份与日志留在本地，不进入 Git、CI、聊天或公开包。

## 按顺序通过四关

1. **锁定输入**。记录用户指定分支和完整 SHA、目标设备、当前已安装签名包及其回执、测试项。先看 `git status -sb`。未提交的文件不会进 CI。单变量实验用 `exp/plNNN-<slug>`，只暂存相关文件，提交含 `Origin-Commit:` 和 `Upstream-Ref:`。不要清理用户现场。
2. **构建和签名**。读取 [build.md](references/build.md)。一轮只跑一个相同目标。先核对 CI run 与 artifact，再执行 [prepare.py](scripts/prepare.py)。默认离线验证，不签名。明确传 `--sign` 才输出新目录。只替换 FAT 中的 `Payloads/kernel.macho`。如果还改了认证程序、固件、ADT、启动参数或用户态组件，先解决对应载荷和信任链，不能宣称本脚本已带上这些改动。
3. **刷写**。读取 [flash.md](references/flash.md) 全文。启动前运行 [pair.ps1](scripts/pair.ps1) 默认 `Check`。核对设备身份、USB 物理位置、当前 B 槽基线和新包回执。只有明确授权且各检查通过才能执行 `Apply`。每次使用新的备份目录。只写 `vendor_boot_b` 和 `vbmeta_b` 首扇区。禁止触碰 A 槽、boot_b、GPT、Data 或切换启动 LUN。
4. **验收**。两次写入回读均通过后才重启。分开验证 CDC、内核内层 UUID、macOS 用户态、网络和本轮功能。若出现失败，按 [flash.md 的故障表](references/flash.md#故障处理) 停在对应阶段，不要跳过检查重跑。

## 给用户的结果

报告分支、设备提交、CI 链接、实际阶段、签名包和备份位置、写入分区、回读结果、实机观察与未测项。无需贴完整日志。若中断，明确设备当前在 macOS、9008 还是 Firehose，哪些分区已改动，能否安全重启。把验证结果另存为 `hardware-result.json`，不要改签名包回执冒充实测。

仓库内示例可用“读取 docs/skills/tb710fu-build-flash/SKILL.md，构建当前提交并只做离线检查”。安装成技能后用 `$tb710fu-build-flash`。
