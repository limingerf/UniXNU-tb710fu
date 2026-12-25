# 从设备提交到可刷包

命令使用仓库根目录的 PowerShell 7.2+ 和 WSL。每个代码块按顺序执行，失败立即停。不要把多段命令用分号串成“无论成功都继续”。签名和 CI 是不同权限，沿用用户已给的授权。

## 1. 固定本轮输入

```powershell
$ErrorActionPreference = 'Stop'
function Confirm-Exit { if ($LASTEXITCODE -ne 0) { throw "上一步退出码 $LASTEXITCODE" } }
$skill = 'docs/skills/tb710fu-build-flash'
git config core.hooksPath .githooks
Confirm-Exit
git status -sb
git remote get-url origin
$branch = git branch --show-current
$commit = git rev-parse HEAD
Confirm-Exit
if (!$branch) { throw '先确定目标分支' }
wsl python3 --version
wsl bash -lc 'for x in mtype mdir mcopy openssl; do command -v "$x" || exit 1; done'
Confirm-Exit
```

- Windows 需 Python 3、Git、PowerShell 和 pyserial。WSL 需 Python 3.11+、mtools、OpenSSL。工作目录须能从 WSL 访问。WSL 和 Windows 可执行文件不能互换。
- 确认 origin 属于用户需要的仓库，再设置 `$repo` 为该仓库的 `owner/name`。CI 通过环境中的 `GH_TOKEN` 或 `GITHUB_TOKEN` 认证，仅检查是否可用，不打印值。执行前核对 `upstream.lock.json`、`manifests/baseline.lock.json` 和工作流锁定的 UniXNU、XNU、OS profile。禁止为过检查修改锁。
- 先运行改动相关的主机检查。Wi-Fi 示例为 `wsl python3 scripts/check-tb710fu-wifi-host.py`。认证改动还要在干净的 Linux 文件系统检出 `drivers/Ath12kWifi`，在该目录执行 `bash tools/fetch-sources.sh` 和 `python3 tools/test-supplicant.py`。不要用 Windows 复制失效的 Linux 符号链接。主机测试不覆盖 IOKit 内核链接。
- 目标分支已推送时核对 `git ls-remote origin "refs/heads/$branch"` 的 SHA。需要上传且已获授权时用 `python tools/github_admin.py push --branch $branch`。上传后再次核对。不要用默认分支代替实验分支。

## 2. 只调度一次

使用 [macos-kernel.yml](../../../../.github/workflows/macos-kernel.yml)。先看现有任务，已有合适的运行就复用。下例使用 PowerShell 原生命令退出码，需保持同一会话。

```powershell
$api = "repos/$repo/actions"
function Read-GitHubJson([string]$Path) {
    $raw = python tools/github_admin.py api GET $Path
    Confirm-Exit
    return ($raw | ConvertFrom-Json)
}
$workflow = "$api/workflows/macos-kernel.yml"
(Read-GitHubJson "$workflow/runs?per_page=20").workflow_runs |
    Select-Object id,head_branch,head_sha,status,conclusion
```

只有确实缺少对应任务时才执行下段。`native` 只用于单独编译检查，默认选 `prelink`。遇到网络超时先按 SHA 查服务器是否已经收到。不要因客户端超时重复 POST。

```powershell
$dispatch = New-TemporaryFile
@{ref=$branch; inputs=@{stage='prelink'}} | ConvertTo-Json |
    Set-Content -LiteralPath $dispatch.FullName -Encoding utf8NoBOM
python tools/github_admin.py api POST "$workflow/dispatches" --body-file $dispatch.FullName
Confirm-Exit
```

用 `(Read-GitHubJson "$workflow/runs?head_sha=$commit").workflow_runs` 对照分支、时间与 SHA 确定 `$runId`。每 30–60 秒检查 `(Read-GitHubJson "$api/runs/$runId/jobs").jobs.steps`，以工作流时限为界。失败先找第一个失败步骤和具体错误。没有分配 runner 时看 check annotations。`completed` 还需核对 `conclusion=success`。失败任务也可能上传日志包。

## 3. 下载并绑定产物

```powershell
$run = Read-GitHubJson "$api/runs/$runId"
if ($run.head_sha -ne $commit -or $run.head_branch -ne $branch -or
    $run.conclusion -ne 'success' -or $run.path -ne '.github/workflows/macos-kernel.yml') {
    throw '任务与目标分支、提交或阶段不符'
}
$items = @((Read-GitHubJson "$api/runs/$runId/artifacts").artifacts |
    Where-Object { $_.name -eq "tb710fu-prelink-$runId" -and !$_.expired })
if ($items.Count -ne 1 -or !$items[0].digest) { throw '缺少唯一有效的 prelink 产物或摘要' }
$ci = "out/build-$runId"
New-Item -ItemType Directory -Path $ci | Out-Null
foreach ($key in 'run','artifact') {
    $endpoint = if ($key -eq 'run') { "$api/runs/$runId" } else { "$api/artifacts/$($items[0].id)" }
    $raw = python tools/github_admin.py api GET $endpoint
    Confirm-Exit
    $raw | Set-Content "$ci/$key.json" -Encoding utf8NoBOM
}
python tools/github_admin.py download "$api/artifacts/$($items[0].id)/zip" --output "$ci/artifact.zip"
Confirm-Exit
if ("sha256:$((Get-FileHash "$ci/artifact.zip").Hash)" -ne $items[0].digest) { throw 'ZIP 摘要不符' }
```

已下载时直接复用同一目录的三个文件，禁止覆盖旧证据。`run.json.head_sha` 才是设备仓库的提交。`build-result.json.source_commit` 是 UniXNU 的提交。必须有 `prelinked`、严格映射、无 missing/stub、CDC 和 storage 已链接、DarwinBoot 解析和 GPU 检查通过。不要把 `kernel.macho` 当分区镜像。

## 4. 选对基线

设置 `$base` 为**目标平板当前运行的签名包目录**，包含 `boot.img`、`vendor_boot.img`、`vbmeta.img` 和 `build-receipt.json`。路径从仓库根目录显式给出。先对照上轮回读、回执和当前设备，进 EDL 后还要读盘核对。没有可信来源时先定位历史签名包或用户提供的备份，不得把刚测出的哈希填进预期值冒充独立校验。

- `boot_b` 是 UEFI。`vendor_boot_b` 内的 FAT 才有内核、ADT、固件、addon、trustcache 和 Data 种子。`vbmeta_b` 绑定前两者。老 UEFI、新 UEFI、不同 Data 容量及个人化种子均可能使签名包不同。
- `images/*_b.img`、`dist`、上次实机包是不同目标。相同内核不代表种子相同。个人化包禁止复制到分发目录。不要根据目录时间选“最新”。
- 本流程只更新内核。若需要更新 Wi-Fi 用户态，另建与目标匹配的 addon 及 trustcache，验证 Mach-O 签名、CDHash、权限和 FAT 回读。仅编译出 `wifi/unixnu-wpa_supplicant` 不会自动替换设备载荷。涉及 UEFI、其他 AVB 描述符、密钥轮换或数据布局改变时停止本流程。
- 本仓库 `tools/sign_kernel_probe_pair.py` 有独立的旧基线白名单，不能删除断言来签新包。不要从 `out/` 搜索同名文件作为隐式替代。

## 5. 离线回放与签名

```powershell
$prepare = @('python3','-B',"$skill/scripts/prepare.py",'--repo',$repo,'--run',"$runId",
             '--commit',$commit,'--ci',$ci,'--base',$base)
wsl @prepare
Confirm-Exit
```

默认只验证 ZIP、内核和 FAT，不要求私钥。保存打印的内层 UUID。`--base` 和 `--ci` 可以用相对路径。若是绝对路径，传给 WSL 的参数须为 Linux 路径。若 WSL 报 `mcopy` 空间不足，先查压缩大小和 FAT 剩余空间，禁止删文件腾空间或重建不兼容的 FAT。

用户已授权签名后，将 `$avbtool` 设为可信的独立 `avbtool.py` 的 WSL 路径，`$key` 为对应授权 RSA4096 密钥的 WSL 路径。不要打印密钥或写入脚本。`$signed` 用新的仓库相对目录，以下命令会重新执行全部验证。

```powershell
$signed = "$ci/signed"
wsl @prepare --sign $signed --avbtool $avbtool --key $key
Confirm-Exit
Get-Content "$signed/build-receipt.json"
```

工具用 LZMA ALONE 并在偏移 5 写入 8 字节小端原始长度，回读解压对比，逐文件比对其余 FAT 内容。只支持本机型既有的双描述符 AVB、flags=2、rollback index=0。先验旧包及密钥，再为新 vendor 添加 footer、重建 vbmeta，最后验三张镜像。签名失败不得换测试密钥或忽略错误。`hardware_verified=false` 是正确的初始状态。进入 [刷写与验收](flash.md)。
