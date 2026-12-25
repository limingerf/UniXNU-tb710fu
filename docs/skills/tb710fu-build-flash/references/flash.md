# TB710FU B 槽刷写与验收

只适用于当前 B 槽可启动、同一 UEFI、同一 Data 布局的内核更新。按本页顺序操作。每一段都要核对结果，禁止整页粘贴执行。脚本传输流程来自 PL202 实机操作，封装后的版本只做过离线验证。

## 1. 不接触设备的检查

在仓库根目录的 PowerShell 7.2+ 设置 `$signed` 为 [prepare.py](../scripts/prepare.py) 产出的目录，`$loaderZip` 为用户已有的匹配 Firehose 包路径。不要下载陌生 loader。`Check` 不访问串口。哈希和回执必须来自同一轮已验证的签名过程。接手现有包时，先用对应可信密钥对 `boot.img`、`vendor_boot.img`、`vbmeta.img` 分别执行 `avbtool verify_image --image 文件 --key 密钥路径`，核对 CI 来源、FAT、原基线及回执，不能只相信 JSON。

```powershell
$ErrorActionPreference = 'Stop'
$pair = './docs/skills/tb710fu-build-flash/scripts/pair.ps1'
$approved = (Get-FileHash "$signed/build-receipt.json" -Algorithm SHA256).Hash
$files = @{Signed=$signed; LoaderZip=$loaderZip; ExpectedReceipt=$approved}
& $pair @files -Mode Check
$receipt = Get-Content "$signed/build-receipt.json" -Raw | ConvertFrom-Json
$receipt | Select-Object source_commit,ci_run,kernel_inner_uuid,boot_sha256,
    source_vendor_boot_sha256,source_vbmeta_sector_sha256,vendor_boot_sha256,vbmeta_sector_sha256
```

检查 loader ZIP 中的 `package_qualcomm_edl-master/Lenovo/XiaoxinPad_ProGT_devprg`，大小 1573224，SHA-256 固定在脚本中。旧包或普通发布回执可能缺少刷写所需的旧分区哈希。此时回到打包步骤，不能手填缺失字段。不要重新计算 `$approved` 来接受中途改变的包。

## 2. 锁定设备，确认刷机授权

- 用户已要求刷入时沿用该授权。仅要求构建时到此停止。确认数据已保存、供电充足、USB 稳定，提醒用户保持连接。没有硬件时只报告离线验证。
- `python -m serial.tools.list_ports -v` 记录物理位置和设备身份。macOS CDC 常见 `1209:0001 / TB710FUCDC001`，UEFI 常见 `TB710FUUEFI001`。不要固定 COM5、COM7、COM3 或 IP。关闭占用目标端口的本轮监视器，不要结束其他人的进程。
- 设置 `$target` 为已确认的 SSH 目标。先排除本机 IP，再核对 SSH 主机身份、`hostname`、`sw_vers`、`sysctl kern.uuid kern.boottime`、`ifconfig en0`、`pmset -g batt`。无需在命令中写入密码。更新前执行 `ssh $target sync` 并检查退出码。
- 记录 `$cdc` 和 `$location` 为目标 CDC 的端口名与 USB 物理位置。先只读探测。`help` 返回 TB710FU SHELL 才继续。CDC 是受限内核控制台，不能在这里运行普通 shell 命令。

```powershell
function Send-Tb710fuCdc([ValidateSet('help','edl')] [string]$Command) {
    $port = [IO.Ports.SerialPort]::new($cdc,115200,'None',8,'One')
    try {
        $port.DtrEnable = $true
        $port.RtsEnable = $true
        $port.WriteTimeout = 2000
        $port.Open()
        Start-Sleep -Milliseconds 300
        $port.Write("$Command`r`n")
        if ($Command -eq 'help') {
            Start-Sleep -Milliseconds 700
            if ($port.ReadExisting() -notmatch 'TB710FU SHELL') { throw '控制台不匹配' }
        }
    } finally { $port.Dispose() }
}
Send-Tb710fuCdc help
```

已授权重启、确认目标后，单独执行 `Send-Tb710fuCdc edl` **一次**。等 3–15 秒再枚举。若已在 EDL，不发送 CDC 命令。只有唯一 `05C6:9008` 且位置与目标一致，才能将实际端口名赋给 `$edl`。位置不符、出现多台或无法确认身份时停止。不要把 9008 当作 fastbootd。

## 3. 先备份，后写入

设 `$attempt` 为新目录，至少留出两轮备份和日志空间。用同一 PowerShell 会话，确认第一段成功再执行下一段。备份读取的是设备原始数据，不提交、不公开。

```powershell
$attempt = "out/edl-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $attempt | Out-Null
$usb = @{PortName=$edl; UsbLocation=$location}
& $pair @files @usb -Mode Backup -BackupDir "$attempt/before" 6>&1 |
    Tee-Object -FilePath "$attempt/backup.log"
```

初次 9008 走 Sahara 上传已校验的 loader。`Backup` 只读 UFS，结束仍在 Firehose。若已经明确在同一次连接的 Firehose 会话，才可附加 `-AttachedFirehose` 跳过 Sahara。设备重新枚举、连接断开或模式不确定时重新识别。

检查输出中的主备 GPT、B 槽标志、三张备份和两个 GPT 副本。脚本只接受已知 LUN4 的主备 GPT 几何、CRC、分区范围、可启动 B 槽及原镜像哈希。备份 `vbmeta_b.img` 为 65536 字节，签名文件可能为 2240 或 2304 字节，首扇区为 4096 字节。三种 SHA-256 不可混用。比较旧首扇区时使用 `source_vbmeta_sector_sha256`。

- 只有打印 `Backup complete`、所有哈希一致且 B 重试次数充足时继续。`B=0x0F` 或 `0x17` 时停止，保持连接并报告。不得擅自改 GPT、切槽或刷新次数。
- 确认本轮授权、回执哈希未变、仍是同一 Firehose 会话。`Apply` 再读一套备份，验证当前设备未变，依次写入并立即回读。该步骤会重启。

```powershell
& $pair @files @usb -Mode Apply -AttachedFirehose `
    -PreviousBackup "$attempt/before" -BackupDir "$attempt/at-write" 6>&1 |
    Tee-Object -FilePath "$attempt/flash.log"
```

检查 `vendor_boot_b readback` 匹配 `vendor_boot_sha256`，`vbmeta_b readback` 匹配 `vbmeta_sector_sha256`，并有 `Firehose power reset acknowledged`。脚本只写 LUN4 的 vendor_boot_b 全分区和 vbmeta_b 第一扇区，余下 15 扇区保持原样。

## 4. 启动和功能验收

1. 重枚举，UEFI CDC 可能短暂出现，等待 macOS CDC。打开串口时设置 DTR/RTS，记录主机时间。保存关键行，过滤 SSID、密钥和个人信息。最初 2–3 分钟内可每 5 秒尝试一次 `ssh -o BatchMode=yes -o ConnectTimeout=4 $target 'sysctl kern.uuid kern.boottime; sw_vers; ifconfig en0'`。登录失败不等于内核未启动。
2. `kern.uuid` 必须匹配 `kernel_inner_uuid`（`com.apple.kernel`），外层 fileset UUID 可跨版本相同。再核对 macOS 版本、开机时间、网络和目标功能。SSH 未恢复时使用 CDC `help`、`ps`、`disp` 和心跳区分系统卡死、认证失败与 DHCP 变化。
3. Wi-Fi 休眠回归示例：先记录认证进程 PID、链路、网关和开机时间，开启串口采集。让用户准备好短按电源键，确认后用 `ssh -t $target 'sudo pmset sleepnow'`。看到 `system will sleep`、`radio off applied`、`standby radio parked` 后再提示短按一次，先不手动切换 Wi-Fi。以同一代号的 `standby worker resumed`、`join finished: module result 0`、`sta=6`、SSH 恢复、`pmset -g log` 和实际网关 20 次 ping 验收。开机时间应不变。记录从唤醒到成功关联的时间，区分单次、重复和长时待机结果。PL202 一次约 22 秒只作参考。
4. 没有收到用户的物理唤醒信号时，说明设备处于待机，不能把断网判为驱动故障。没有用户授权不要另加定时唤醒启动参数。

## 故障处理

| 证据 | 处理 |
|---|---|
| CI 失败、缺少产物、原包签名不符、FAT 改变了其他文件 | 不进 EDL。定位首次失败，修复来源、工具或基线，使用新目录重新验证 |
| 无 Sahara Hello 或 USB 断开 | 查端口、线缆和上一阶段记录。不能靠反复 reset 或盲加 AttachedFirehose 猜模式 |
| GPT、槽位、旧哈希不符 | 不写入。保留已完成的备份和当前模式。对照历史签名回执确认 UEFI、Data 种子和设备版本。不要改断言或套别的包 |
| 已写任一分区但未完成两次回读 | 停止自动化，保留供电、Firehose 和备份。禁止重启、重发整套写入或用新备份覆盖原件。先只读确认实际内容，再按原始成对备份、已核准的设备恢复流程处理混合状态 |
| 两次回读通过但重启 ACK 缺失 | 先看 USB 和启动日志，可能已经重启。不得因 ACK 缺失重刷 |
| 新系统不能启动 | 保存输出和故障阶段，核对剩余 B 槽次数。需要回滚时先确认授权、原始三张备份哈希、GPT 和当前分区状态。此脚本不提供强制回滚、GPT 修复或全盘擦除 |

任何失败都报告已完成的最后一步和下一项只读检查。禁止在写入异常后自动复位。
