param([string]$Hex = '', [switch]$NonInteractive)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Get-BoardState {
    # Query only the STM32 CDC interface, not arbitrary COM devices. No reset/DTR pulse.
    $ports = @(Get-CimInstance Win32_PnPEntity | Where-Object {
        $_.PNPDeviceID -like 'USB\VID_0483&PID_5740&MI_00\*' -and $_.Name -match '\(COM\d+\)'
    })
    if ($ports.Count -ne 1) { return $null }
    $portName = [regex]::Match($ports[0].Name, 'COM\d+').Value
    $port = [IO.Ports.SerialPort]::new($portName, 115200, 'None', 8, 'One')
    $port.DtrEnable = $false
    $port.RtsEnable = $false
    $port.WriteTimeout = 1500
    try {
        $port.Open()
        $port.DiscardInBuffer()
        for ($attempt = 0; $attempt -lt 3; $attempt++) {
            $port.Write("UPDATE STATUS`n")
            $watch = [Diagnostics.Stopwatch]::StartNew()
            $text = ''
            while ($watch.ElapsedMilliseconds -lt 800) {
                $text += $port.ReadExisting()
                Start-Sleep -Milliseconds 40
            }
            $match = [regex]::Match($text, 'UPDATE CURRENT=(\d+) SLOT=(-?\d+) CONFIRMED=(\d+) STATE=(\d+) ERROR=(\d+) BUSY=(\d+)')
            if ($match.Success) {
                return [pscustomobject]@{Version=[uint32]$match.Groups[1].Value; Slot=[int]$match.Groups[2].Value;
                    Confirmed=[int]$match.Groups[3].Value; Busy=[int]$match.Groups[6].Value; Port=$portName}
            }
        }
    } catch { Write-Host ('Serial query unavailable: ' + $_.Exception.Message) -ForegroundColor Yellow }
    finally { if ($port.IsOpen) { $port.Close() }; $port.Dispose() }
    return $null
}

try {
    $config = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'config.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    $project = [IO.Path]::GetFullPath($config.project)
    $python = [IO.Path]::GetFullPath($config.python)
    $tool = Join-Path $project 'Tools\prepare_sd_update.py'
    if (!(Test-Path -LiteralPath $python -PathType Leaf) -or !(Test-Path -LiteralPath $tool -PathType Leaf)) {
        throw 'Project/Python moved. Update UpgradeTools/config.json to their installed paths.'
    }
    $sdRoot = [IO.Directory]::GetParent($PSScriptRoot).FullName
    if ([IO.Path]::GetPathRoot($sdRoot).TrimEnd('\') -ne $sdRoot.TrimEnd('\')) {
        throw 'Place MAKE_UPDATE.cmd and UpgradeTools directly in the SD card root.'
    }
    $letter = $sdRoot.Substring(0,1)
    $volume = Get-Volume -DriveLetter $letter
    $partition = Get-Partition -DriveLetter $letter
    $disk = Get-CimInstance Win32_DiskDrive | Where-Object {$_.Index -eq $partition.DiskNumber}
    if ($volume.FileSystem -ne 'FAT32') { throw 'Expected the FAT32 SD card.' }
    $isBoardDisk = $disk.Model -eq 'LORA SD CARD USB Device' -and $disk.PNPDeviceID -like ('*'+$config.board_serial+'*')
    if (!$isBoardDisk) {
        if ($NonInteractive) { throw 'Card reader requires manual SD destination confirmation.' }
        Write-Host ('Card reader destination: ' + $sdRoot + ' [' + $disk.Model + ']')
        if ((Read-Host 'Confirm this is the board SD card: type YES') -cne 'YES') { throw 'Cancelled' }
    }
    Set-Location -LiteralPath $project
    if (!$Hex) { $Hex = $env:LORA_UPGRADE_HEX }
    if (!$Hex) {
        if ($NonInteractive) { throw 'Missing HEX path' }
        Add-Type -AssemblyName System.Windows.Forms
        $dialog = [Windows.Forms.OpenFileDialog]::new()
        $dialog.Title = 'Select the freshly compiled Lora_terminal HEX'
        $dialog.Filter = 'Intel HEX (*.hex)|*.hex'
        $dialog.InitialDirectory = Join-Path $project 'MDK-ARM\Lora_terminal'
        try {
            if ($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK) { throw 'Cancelled' }
            $Hex = $dialog.FileName
        } finally { $dialog.Dispose() }
    }
    $Hex = (Get-Item -LiteralPath $Hex).FullName
    $state = Get-BoardState
    $automatic = $null -ne $state
    if ($automatic) {
        if ($state.Confirmed -ne 1 -or $state.Busy -ne 0 -or $state.Slot -notin @(0,1)) {
            throw 'Board must be running a healthy confirmed A/B application with no update in progress.'
        }
        $currentVersion = $state.Version
        $currentSlot = @('A','B')[$state.Slot]
        Write-Host ('Detected current firmware: v' + $currentVersion + ' / ' + $currentSlot)
    } else {
        if ($NonInteractive) { throw 'Could not read board status' }
        Write-Host 'Read CURRENT VERSION and CURRENT SLOT on the board Update page.'
        Write-Host 'If using a card reader, reconnect the card only after this tool exits.'
        $currentVersion = [uint32](Read-Host 'Current version number (for example 16)')
        $currentSlot = (Read-Host 'Current slot A or B').Trim().ToUpperInvariant()
        if ($currentSlot -notin @('A','B')) { throw 'Invalid slot' }
    }
    $resultDir = Join-Path $project 'Build\SdUpgrades\Launcher'
    [IO.Directory]::CreateDirectory($resultDir) | Out-Null
    $result = Join-Path $resultDir ([Guid]::NewGuid().ToString('N') + '.json')
    $env:PYTHONIOENCODING = 'utf-8'
    & $python $tool prepare --hex $Hex --current-version $currentVersion --current-slot $currentSlot --result $result
    if ($LASTEXITCODE -ne 0) { throw 'Build/check failed. Existing SD package was not replaced.' }
    $manifest = (Get-Content -LiteralPath $result -Raw -Encoding UTF8 | ConvertFrom-Json).manifest
    # A reboot/update during compilation invalidates the original target selection.
    if ($automatic) {
        $now = Get-BoardState
        if ($null -eq $now -or $now.Version -ne $currentVersion -or $now.Slot -ne $state.Slot -or $now.Confirmed -ne 1 -or $now.Busy -ne 0) {
            throw 'Board changed/disconnected during build. Package retained on PC; run again before copying.'
        }
    }
    $nowPartition = Get-Partition -DriveLetter $letter
    $nowDisk = Get-CimInstance Win32_DiskDrive | Where-Object {$_.Index -eq $nowPartition.DiskNumber}
    if ($nowDisk.PNPDeviceID -ne $disk.PNPDeviceID -or (Get-Volume -DriveLetter $letter).UniqueId -ne $volume.UniqueId) {
        throw 'SD destination changed during build. Package retained on PC.'
    }
    & $python $tool publish --manifest $manifest --sd-root $sdRoot
    if ($LASTEXITCODE -ne 0) { throw 'SD copy/verification failed. Do not install; read the error above.' }
    Write-Host ''
    Write-Host ('SUCCESS: ' + (Join-Path $sdRoot 'update.ltu')) -ForegroundColor Green
    Write-Host 'Close this window, safely eject the SD disk in Windows, then use Update > Check > Install on the board.'
    Write-Host 'Keep USB power connected. After installation, restart normally; allow about one minute for boot verification.'
    Write-Host 'This script prepared the package only. The board has not been upgraded.'
    exit 0
} catch {
    Write-Host ('FAILED: ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
