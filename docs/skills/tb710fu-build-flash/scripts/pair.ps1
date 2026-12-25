#requires -Version 7.2
# Derived from the local PL202 pair procedure. No slot change or GPT programming.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$LoaderZip,
    [Parameter(Mandatory)][string]$Signed,
    [ValidateSet('Check','Backup','Apply')][string]$Mode = 'Check',
    [string]$BackupDir,
    [string]$PreviousBackup,
    [string]$PortName,
    [string]$UsbLocation,
    [switch]$AttachedFirehose,
    [string]$ExpectedReceipt
)
$ErrorActionPreference = 'Stop'
$LoaderEntry = 'package_qualcomm_edl-master/Lenovo/XiaoxinPad_ProGT_devprg'
$Signed = (Resolve-Path -LiteralPath $Signed).Path
$receipt = Join-Path $Signed 'build-receipt.json'
$receiptBytes = [IO.File]::ReadAllBytes($receipt)
$receiptHash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($receiptBytes))
$r = [Text.Encoding]::UTF8.GetString($receiptBytes) | ConvertFrom-Json
if ($r.avb_verified -isnot [bool] -or !$r.avb_verified -or $r.source_commit -notmatch '^[a-f0-9]{40}$') {
    throw 'Unverified receipt'
}
foreach ($field in 'boot_sha256','vendor_boot_sha256','vbmeta_sha256','vbmeta_sector_sha256',
                    'source_vendor_boot_sha256','source_vbmeta_sector_sha256') {
    if ($r.$field -notmatch '^[a-f0-9]{64}$') { throw "Missing digest $field" }
}
$VendorBootPath = Join-Path $Signed 'vendor_boot.img'
$VbmetaPath = Join-Path $Signed 'vbmeta.img'
foreach ($name in 'boot','vendor_boot','vbmeta') {
    $path = Join-Path $Signed "$name.img"
    $field = "${name}_sha256"
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $r.$field) { throw "$name changed" }
    $size = (Get-Item -LiteralPath $path).Length
    if ($name -eq 'vbmeta') {
        if ($size -lt 256 -or $size -gt 4096) { throw 'vbmeta must fit one sector' }
        $sector = [byte[]]::new(4096)
        [IO.File]::ReadAllBytes($path).CopyTo($sector,0)
        if ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($sector)) -ne $r.vbmeta_sector_sha256) {
            throw 'Padded vbmeta digest mismatch'
        }
    } elseif ($size -ne 100663296) { throw "Unexpected $name length" }
}
Add-Type -AssemblyName System.IO.Compression.FileSystem

# Extract Firehose loader ELF from zip into memory
$zip = [System.IO.Compression.ZipFile]::OpenRead($LoaderZip)
try {
    $entry = $zip.GetEntry($LoaderEntry)
    if (-not $entry) { throw "Loader entry not found: $LoaderEntry" }
    $ms = New-Object System.IO.MemoryStream
    $es = $entry.Open()
    $es.CopyTo($ms)
    $es.Dispose()
    [byte[]]$loaderBytes = $ms.ToArray()
} finally {
    $zip.Dispose()
}
$loaderSha = [Security.Cryptography.SHA256]::Create()
try {
    $loaderHash = [BitConverter]::ToString($loaderSha.ComputeHash($loaderBytes)).Replace('-', '').ToLowerInvariant()
    if ($loaderBytes.Length -ne 1573224 -or $loaderHash -ne '4dc6e7620f913f82b4376680b50ba0e2f3bfda64f80314c8ddaf0fca4aeb06c6') {
        throw 'Firehose programmer identity mismatch'
    }
} finally { $loaderSha.Dispose() }

if (($ExpectedReceipt -or $Mode -ne 'Check') -and $ExpectedReceipt -ne $receiptHash) {
    throw 'Use independently reviewed receipt SHA256'
}
Write-Host "Offline files and loader OK. Receipt SHA256 $receiptHash"
if ($Mode -eq 'Check') { return }
if ($Mode -eq 'Apply') {
    if (!$AttachedFirehose -or !$PreviousBackup) { throw 'Complete Backup in this Firehose session first' }
    $prior = Get-Content -LiteralPath (Join-Path $PreviousBackup 'verified.json') -Raw | ConvertFrom-Json
    if ($prior.receipt -ne $receiptHash -or $prior.port -ne $PortName -or $prior.location -ne $UsbLocation) {
        throw 'Backup does not match target and receipt'
    }
}
if (!$BackupDir -or (Test-Path -LiteralPath $BackupDir)) { throw 'Need a new backup directory' }
if ($PortName -notmatch '^COM[0-9]+$' -or !$UsbLocation) { throw 'Require COM port and USB location' }
$ports = python -c "import json,serial.tools.list_ports as p;print(json.dumps([[x.device,x.location] for x in p.comports() if (x.vid,x.pid)==(0x05c6,0x9008)]))"
if ($LASTEXITCODE) { throw 'Cannot identify EDL target' }
$devices = ConvertFrom-Json -InputObject $ports -NoEnumerate
if ($devices.Count -ne 1 -or $devices[0][0] -ne $PortName -or $devices[0][1] -ne $UsbLocation) {
    throw 'EDL identity mismatch'
}
$folder = (New-Item -ItemType Directory -Path $BackupDir).FullName
$BootBackupPath = Join-Path $folder 'boot_b.img'
function Read-Exact([System.IO.Ports.SerialPort]$sp, [int]$count, [int]$timeoutMs = 5000) {
    $buf = New-Object byte[] $count
    $off = 0
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($off -lt $count) {
        if ($sw.ElapsedMilliseconds -gt $timeoutMs) {
            throw "Timeout reading $count bytes (got $off)"
        }
        try {
            $n = $sp.Read($buf, $off, $count - $off)
            if ($n -gt 0) { $off += $n }
        } catch [System.TimeoutException] {
        }
    }
    return ,$buf
}

function Read-XmlResponse([System.IO.Ports.SerialPort]$sp, [int]$timeoutMs = 15000) {
    $sb = New-Object System.Text.StringBuilder
    $buf = New-Object byte[] 16384
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $timeoutMs) {
        try {
            $n = $sp.Read($buf, 0, $buf.Length)
            if ($n -gt 0) {
                $chunk = [System.Text.Encoding]::ASCII.GetString($buf, 0, $n)
                [void]$sb.Append($chunk)
                $s = $sb.ToString()
                if ($s -match '<response\b[^>]*value="(ACK|NAK)"') {
                    return $s
                }
            }
        } catch [System.TimeoutException] {
        }
    }
    throw "Timeout waiting for Firehose XML response. Partial: $($sb.ToString())"
}

function Send-Xml([System.IO.Ports.SerialPort]$sp, [string]$xml) {
    $bytes = [System.Text.Encoding]::ASCII.GetBytes($xml)
    $sp.Write($bytes, 0, $bytes.Length)
    return Read-XmlResponse $sp 15000
}

$sp = New-Object System.IO.Ports.SerialPort $PortName, 115200, 'None', 8, 'One'
$sp.ReadTimeout = 500
$sp.WriteTimeout = 10000
$sp.ReadBufferSize = 1048576
$sp.WriteBufferSize = 1048576
$sp.DtrEnable = $true
$sp.RtsEnable = $true
$sp.Open()
try {
    # Skip Sahara only for a confirmed existing Firehose session.
    Write-Host "Checking Sahara / Firehose mode on $PortName..."
    if (!$AttachedFirehose) {
        $hdr = Read-Exact $sp 48 5000
        $cmd = [BitConverter]::ToUInt32($hdr, 0)
        $ver = [BitConverter]::ToUInt32($hdr, 8)
        Write-Host "Sahara Hello: cmd=$cmd ver=$ver"
        if ($cmd -ne 1 -or $ver -ne 3) { throw "Unexpected Sahara command/version $cmd/$ver" }
        # Reply Hello Response (cmd=2, len=48, ver=2, ver_min=1, status=0, mode=0)
        $resp = New-Object byte[] 48
        [BitConverter]::GetBytes([uint32]2).CopyTo($resp, 0)
        [BitConverter]::GetBytes([uint32]48).CopyTo($resp, 4)
        [BitConverter]::GetBytes([uint32]2).CopyTo($resp, 8)
        [BitConverter]::GetBytes([uint32]1).CopyTo($resp, 12)
        [BitConverter]::GetBytes([uint32]0).CopyTo($resp, 16)
        [BitConverter]::GetBytes([uint32]0).CopyTo($resp, 20)
        $sp.Write($resp, 0, 48)
        $chunks = 0
        while ($true) {
            $pktHdr = Read-Exact $sp 8 5000
            $pCmd = [BitConverter]::ToUInt32($pktHdr, 0)
            $pLen = [BitConverter]::ToUInt32($pktHdr, 4)
            if ($pLen -lt 8 -or $pLen -gt 4096 -or $chunks -gt 4096) { throw 'Invalid Sahara request' }
            $pBody = Read-Exact $sp ($pLen - 8) 5000
            if ($pCmd -eq 3) {
                # 32-bit Read Data
                $off = [BitConverter]::ToUInt32($pBody, 4)
                $len = [BitConverter]::ToUInt32($pBody, 8)
                $sp.Write($loaderBytes, [int]$off, [int]$len)
                $chunks++
            } elseif ($pCmd -eq 18) {
                # 64-bit Read Data
                $off = [BitConverter]::ToUInt64($pBody, 8)
                $len = [BitConverter]::ToUInt64($pBody, 16)
                $sp.Write($loaderBytes, [int]$off, [int]$len)
                $chunks++
            } elseif ($pCmd -eq 4) {
                # End of Image Transfer
                $status = [BitConverter]::ToUInt32($pBody, 4)
                Write-Host "Sahara transfer done ($chunks chunks), status=$status"
                if ($status -ne 0) { throw "Sahara EndTransfer error status=$status" }
                $done = New-Object byte[] 8
                [BitConverter]::GetBytes([uint32]5).CopyTo($done, 0)
                [BitConverter]::GetBytes([uint32]8).CopyTo($done, 4)
                $sp.Write($done, 0, 8)
                $doneResp = Read-Exact $sp 12 5000
                Write-Host "Sahara DoneResp cmd=$([BitConverter]::ToUInt32($doneResp,0)) status=$([BitConverter]::ToUInt32($doneResp,8))"
                if ([BitConverter]::ToUInt32($doneResp,0) -ne 6 -or [BitConverter]::ToUInt32($doneResp,8) -ne 1) {
                    throw 'Unexpected Sahara DoneResp'
                }
                Start-Sleep -Milliseconds 500
                break
            } else {
                throw "Unexpected Sahara packet cmd=$pCmd len=$pLen"
            }
        }
    }

    # Step 2: Firehose configure (UFS, 4096-byte sectors)
    $maxPay = $null
    $cfgXml = '<?xml version="1.0" ?><data><configure MemoryName="UFS" Verbose="0" AlwaysValidate="0" MaxDigestTableSizeInBytes="8192" MaxPayloadSizeToTargetInBytes="1048576" ZlpAwareHost="1" SkipStorageInit="0" /></data>'
    $configureReply = Send-Xml $sp $cfgXml
    Write-Host "Configure response: $($configureReply -replace "`r?`n",' ')"
    if ($configureReply -notmatch 'value="ACK"') {
        # Retry with smaller payload if target requested it
        if ($configureReply -match 'MaxPayloadSizeToTargetInBytes="(\d+)"') {
            $maxPay = $Matches[1]
            $cfgXml = "<?xml version=`"1.0`" ?><data><configure MemoryName=`"UFS`" Verbose=`"0`" AlwaysValidate=`"0`" MaxDigestTableSizeInBytes=`"8192`" MaxPayloadSizeToTargetInBytes=`"$maxPay`" ZlpAwareHost=`"1`" SkipStorageInit=`"0`" /></data>"
            $configureReply = Send-Xml $sp $cfgXml
            Write-Host "Configure retry ($maxPay): $($configureReply -replace "`r?`n",' ')"
        }
        if ($configureReply -notmatch 'value="ACK"') { throw "Firehose configure NAK: $configureReply" }
    }


    $writeChunk = 262144
    if ($configureReply -match 'MaxPayloadSizeToTargetInBytes="(\d+)"') {
        $writeChunk = [Math]::Min($writeChunk, [int]$Matches[1])
    } elseif ($maxPay) {
        $writeChunk = [Math]::Min($writeChunk, [int]$maxPay)
    }
    if ($writeChunk -lt 4096 -or $writeChunk % 4096) { throw 'Unusable negotiated write size' }
    function Wait-Ack([string]$operation, [int]$timeoutMs = 30000, [string]$rawMode = "") {
        $deadline = [Diagnostics.Stopwatch]::StartNew()
        $frame = New-Object Text.StringBuilder
        while ($deadline.ElapsedMilliseconds -lt $timeoutMs) {
            try { $value = $sp.ReadByte() } catch [TimeoutException] { continue }
            if ($value -lt 0) { throw "$operation port closed" }
            if (!$value -and !$frame.Length) { continue }
            [void]$frame.Append([char]$value)
            if ($frame.Length -gt 32768) { throw "$operation response exceeds bounds" }
            if ($value -ne 62) { continue }
            $xml = $frame.ToString()
            if (!$xml.EndsWith('</data>')) { continue }
            if ($xml -match '<response\b[^>]*value="(ACK|NAK)"') {
                if ($Matches[1] -ne 'ACK') { throw "$operation NAK" }
                if ($rawMode -and ($xml -notmatch '<response\b[^>]*rawmode="(true|false)"' -or
                    $Matches[1] -ne $rawMode)) { throw "$operation missing or unexpected raw transfer mode" }
                return
            }
            [void]$frame.Clear()
        }
        throw "$operation acknowledgement timed out"
    }

    function Write-Xml([string]$xml) {
        $bytes = [Text.Encoding]::ASCII.GetBytes($xml)
        $sp.Write($bytes, 0, $bytes.Length)
    }

    function Read-Blocks([uint64]$start, [uint64]$count) {
        if (!$count -or $count -gt 1024) { throw 'Block count outside read bounds' }
        Write-Xml ('<?xml version="1.0" ?><data><read SECTOR_SIZE_IN_BYTES="4096" num_partition_sectors="{0}" physical_partition_number="4" start_sector="{1}" /></data>' -f $count, $start)
        Wait-Ack "read @$start begin" 30000 "true"
        $block = Read-Exact $sp ([int]($count * 4096)) 35000
        Wait-Ack "read @$start end" 30000 "false"
        return ,$block
    }

    function Get-Crc32([byte[]]$data, [int]$length) {
        [uint32]$crc = [uint32]::MaxValue
        [uint32]$polynomial = 3988292384
        for ($index = 0; $index -lt $length; $index++) {
            $crc = $crc -bxor [uint32]$data[$index]
            for ($bit = 0; $bit -lt 8; $bit++) {
                $low = $crc -band 1
                $crc = $crc -shr 1
                if ($low) { $crc = $crc -bxor $polynomial }
            }
        }
        return ($crc -bxor [uint32]::MaxValue)
    }

    function Format-Digest([byte[]]$bytes) {
        return [BitConverter]::ToString($bytes).Replace('-', '').ToLowerInvariant()
    }

    function Hash-Bytes([byte[]]$bytes) {
        $sha = [Security.Cryptography.SHA256]::Create()
        try { return (Format-Digest ($sha.ComputeHash($bytes))) }
        finally { $sha.Dispose() }
    }

    function Read-Gpt([uint64]$lba) {
        $header = Read-Blocks $lba 1
        if ([Text.Encoding]::ASCII.GetString($header, 0, 8) -ne 'EFI PART') { throw "Invalid GPT signature at $lba" }
        $size = [BitConverter]::ToUInt32($header, 12)
        $crc = [BitConverter]::ToUInt32($header, 16)
        if ($size -lt 92 -or $size -gt 4096) { throw 'Bad GPT header size' }
        [Array]::Clear($header, 16, 4)
        if ((Get-Crc32 $header $size) -ne $crc) { throw "GPT header CRC mismatch at $lba" }
        $peer = [BitConverter]::ToUInt64($header, 32)
        $first = [BitConverter]::ToUInt64($header, 40)
        $last = [BitConverter]::ToUInt64($header, 48)
        $entryLba = [BitConverter]::ToUInt64($header, 72)
        $count = [BitConverter]::ToUInt32($header, 80)
        $entrySize = [BitConverter]::ToUInt32($header, 84)
        if ([BitConverter]::ToUInt64($header, 24) -ne $lba -or $first -ge $last -or
            $count -lt 1 -or $count -gt 256 -or $entrySize -ne 128) { throw 'Bad GPT geometry' }
        $tableSize = $count * 128
        $sectors = [uint64][Math]::Ceiling($tableSize / 4096.0)
        if ($lba -eq 1) {
            if ($entryLba -le 1 -or $entryLba + $sectors -gt $first -or $peer -le $last) { throw 'Bad primary GPT extent' }
        } elseif ($peer -ne 1 -or $entryLba -le $last -or $entryLba -ne 1048571 -or $sectors -ne 3 -or $lba -ne 1048575 -or $last -ne 1048570 -or $count -ne 96) {
            throw 'Bad backup GPT extent'
        }
        $table = Read-Blocks $entryLba $sectors
        if ((Get-Crc32 $table $tableSize) -ne [BitConverter]::ToUInt32($header, 88)) {
            throw "GPT table CRC mismatch at $lba"
        }
        return [pscustomobject]@{
            Peer = $peer; First = $first; Last = $last; Count = $count; Table = $table; Lba = $lba; EntryLba = $entryLba
            DiskId = [BitConverter]::ToString($header, 56, 16)
            TableHash = Hash-Bytes $table
        }
    }

    function Read-PartitionHash([uint64]$start, [uint64]$count, [string]$saveTo = '') {
        $fs = $null; if ($saveTo) { $fs = [IO.File]::Open($saveTo,[IO.FileMode]::CreateNew) }
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $offset = [uint64]0
            while ($offset -lt $count) {
                $take = [uint64][Math]::Min(1024, ($count - $offset))
                $block = Read-Blocks ($start + $offset) $take
                [void]$sha.TransformBlock($block, 0, $block.Length, $block, 0); if ($fs) { $fs.Write($block, 0, $block.Length) }
                $offset += $take
            }
            [void]$sha.TransformFinalBlock([byte[]]@(), 0, 0)
            return (Format-Digest $sha.Hash)
        } finally { $sha.Dispose(); if ($fs) { $fs.Close() } }
    }

    $primary = Read-Gpt 1
    if ($primary.Peer -ne 1048575) { throw 'Unexpected LUN4 backup location' }
    $backup = Read-Gpt $primary.Peer
    if ($primary.DiskId -ne $backup.DiskId -or $primary.TableHash -ne $backup.TableHash -or
        $primary.First -ne $backup.First -or $primary.Last -ne $backup.Last -or
        $primary.Count -ne $backup.Count) { throw 'Current GPT copies disagree' }
    $parts = @{}
    for ($index = 0; $index -lt $primary.Count; $index++) {
        $entry = $index * 128
        if ([Guid]::new([byte[]]$primary.Table[$entry..($entry + 15)]) -eq [Guid]::Empty) { continue }
        $label = [Text.Encoding]::Unicode.GetString($primary.Table, $entry + 56, 72).TrimEnd([char]0)
        $start = [BitConverter]::ToUInt64($primary.Table, $entry + 32)
        $end = [BitConverter]::ToUInt64($primary.Table, $entry + 40)
        if (!$label -or $parts.ContainsKey($label) -or $start -lt $primary.First -or $end -gt $primary.Last -or $end -lt $start) {
            throw 'Invalid entry in checked GPT'
        }
        $parts[$label] = [pscustomobject]@{
            Start = $start; End = $end; Sectors = ($end - $start + 1); Flags = $primary.Table[$entry + 54]; FlagOffset = $entry + 54
        }
    }
    $lastEnd = 0
    foreach ($partition in ($parts.Values | Sort-Object Start)) {
        if ($partition.Start -le $lastEnd) { throw 'GPT partitions overlap' }
        $lastEnd = $partition.End
    }
    $extents = @{ boot_b = @(454454,24576); vendor_boot_b = @(624118,24576); vbmeta_b = @(479082,16) }
    foreach ($label in $extents.Keys) {
        if (!$parts.ContainsKey($label) -or $parts[$label].Start -ne $extents[$label][0] -or
            $parts[$label].Sectors -ne $extents[$label][1]) { throw "Unexpected $label extent" }
    }
    if (!$parts.ContainsKey('boot_a')) { throw 'Missing boot_a' }
    $flagA = $parts['boot_a'].Flags
    $flagB = $parts['boot_b'].Flags
    if (($flagA -band 4) -or !($flagB -band 4) -or !($flagB -band 3) -or !($flagB -band 0x78) -or ($flagB -band 0x80)) {
        throw ('B is not selected and bootable (A=0x{0:X2}, B=0x{1:X2})' -f $flagA,$flagB)
    }
    Write-Host ('Primary/backup GPT and B selection passed (A=0x{0:X2}, B=0x{1:X2})' -f $flagA,$flagB)
    $bootSha = Read-PartitionHash $parts['boot_b'].Start $parts['boot_b'].Sectors $BootBackupPath
    Write-Host "boot_b readback SHA-256 $bootSha"

    function Prepare-Image([string]$label, [string]$path, [string]$expectedSha) {
        $data = [IO.File]::ReadAllBytes($path)
        if ((Hash-Bytes $data) -ne $expectedSha) { throw "$label candidate hash mismatch" }
        $count = [uint64][Math]::Ceiling($data.Length / 4096.0)
        $entry = $parts[$label]
        if (!$count -or $count -gt $entry.Sectors) { throw "$label candidate size mismatch" }
        if ($label -eq 'vendor_boot_b' -and $count -ne $entry.Sectors) { throw 'vendor_boot_b must cover its full partition' }
        $padded = New-Object byte[] ([int]($count * 4096))
        [Array]::Copy($data, $padded, $data.Length)
        return [pscustomobject]@{ Label=$label; Start=$entry.Start; Count=$count; Data=$padded; Sha=(Hash-Bytes $padded) }
    }

    function Write-Image($image) {
        Write-Host "Programming $($image.Label) LUN4 at $($image.Start) sectors=$($image.Count)"
        Write-Xml ('<?xml version="1.0" ?><data><program SECTOR_SIZE_IN_BYTES="4096" num_partition_sectors="{0}" physical_partition_number="4" start_sector="{1}" /></data>' -f $image.Count, $image.Start)
        Wait-Ack "$($image.Label) before program" 30000 "true"
        $offset = 0
        while ($offset -lt $image.Data.Length) {
            $length = [Math]::Min($writeChunk, ($image.Data.Length - $offset))
            $sp.Write($image.Data, $offset, $length)
            $offset += $length
        }
        Wait-Ack "$($image.Label) after program" 45000 "false"
        $actual = Read-PartitionHash $image.Start $image.Count
        if ($actual -ne $image.Sha) { throw "$($image.Label) readback mismatch: $actual" }
        Write-Host "$($image.Label) readback SHA-256 $actual"
    }

    foreach ($name in @('vendor_boot_b','vbmeta_b')) {
        $dst = Join-Path $folder ($name+'.img')
        $digest = Read-PartitionHash $parts[$name].Start $parts[$name].Sectors $dst
        Write-Host "$name backup $digest"
        if ($digest -ne (Get-FileHash -LiteralPath $dst).Hash) { throw 'Backup verification failed' }
        if ($name -eq 'vendor_boot_b') { $oldVendor = $digest }
        else { $fullMetaHash = $digest; $oldMeta = Hash-Bytes ([byte[]]([IO.File]::ReadAllBytes($dst)[0..4095])) }
    }
    if ((Get-FileHash -LiteralPath $BootBackupPath).Hash -ne $bootSha) {throw 'Boot backup mismatch'}
    # The active A slot may carry the boot-success marker (bit 3) after a
    # normal boot.  0x73 is the baseline state, 0x7B adds the boot-success
    # marker, and 0x3A is the observed inactive-A state after an AB retry
    # transition. Keep the B retry-state allowlist exact.
    if ($flagA -notin @(0x3a,0x73,0x7b) -or $flagB -notin @(0x0f,0x17,0x1f,0x27,0x2f,0x37,0x3f,0x77,0x7f)) {throw 'unexpected slot state'}
    foreach ($copy in @($backup,$primary)) {
        $before = Read-Blocks $copy.Lba 1
        [IO.File]::WriteAllBytes((Join-Path $folder "gpt-$($copy.Lba)-header.bin"),$before)
        [IO.File]::WriteAllBytes((Join-Path $folder "gpt-$($copy.Lba)-table.bin"),$copy.Table)
        if ((Get-FileHash (Join-Path $folder "gpt-$($copy.Lba)-table.bin")).Hash -ne $copy.TableHash) {throw "GPT backup failure"}
        if ((Get-FileHash (Join-Path $folder "gpt-$($copy.Lba)-header.bin")).Hash -ne (Hash-Bytes $before)) {throw "GPT header backup failure"}
    }
    Write-Host "Old vbmeta sector SHA256 $oldMeta"
    if ($bootSha -ne $r.boot_sha256 -or $oldVendor -ne $r.source_vendor_boot_sha256 -or
        $oldMeta -ne $r.source_vbmeta_sector_sha256) { throw 'Baseline mismatch. Backups retained. No write.' }
    if ($Mode -eq 'Backup') {
        @{ receipt=$receiptHash; port=$PortName; location=$UsbLocation; disk=$primary.DiskId
           table=$primary.TableHash; vbmeta=$fullMetaHash } | ConvertTo-Json |
            Set-Content -LiteralPath (Join-Path $folder 'verified.json')
        Write-Host 'Backup complete. Still in Firehose.'
        return
    }
    if ($Mode -ne 'Apply' -or $prior.disk -ne $primary.DiskId -or
        $prior.table -ne $primary.TableHash -or $prior.vbmeta -ne $fullMetaHash) {
        throw 'Disk, GPT or vbmeta changed since Backup'
    }
    if ($flagB -le 0x17) { throw 'Low B retries. No GPT changes permitted here.' }
    $vendor = Prepare-Image 'vendor_boot_b' $VendorBootPath $r.vendor_boot_sha256
    $vbmeta = Prepare-Image 'vbmeta_b' $VbmetaPath $r.vbmeta_sha256
    if ($vbmeta.Sha -ne $r.vbmeta_sector_sha256) { throw 'Unexpected sector digest' }
    Write-Image $vendor
    Write-Image $vbmeta
    Write-Host 'Both B images read back; requesting reboot'
    Write-Xml '<?xml version="1.0" ?><data><power DelayInSeconds="1" value="reset" /></data>'
    Wait-Ack 'power reset'
    Write-Host 'Firehose power reset acknowledged'
} finally {
    try { $sp.Close() } catch {}
    $sp.Dispose()
}
