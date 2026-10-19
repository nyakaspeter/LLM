trap { Write-Host ('Server error: ' + $_.Exception.Message) -ForegroundColor Red; exit 1 }
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'runtimes\llama-swap-260-windows-amd64\llama-swap.exe'
$selection = Join-Path $root 'profiles\CURRENT'
if (!(Test-Path -LiteralPath $selection)) { throw 'Select a profile first; see README.md.' }
$profileName = (Get-Content -LiteralPath $selection -Raw).Trim()
if ($profileName -notmatch '^[a-zA-Z0-9_-]+$') { throw 'Invalid active profile name.' }
$profileRoot = Join-Path $root ('profiles\' + $profileName)
$config = Join-Path $profileRoot 'llama-swap.yaml'
$logRoot = Join-Path $profileRoot 'logs'
if (!(Test-Path -LiteralPath $exe)) { throw 'Runtime missing. Ask the assistant to download the selected router runtime after checking hardware compatibility; see README.md.' }
if (!(Test-Path -LiteralPath $config)) { throw 'No local profile selected. Ask the assistant to inspect this PC and select or tune a profile; see README.md.' }
$pidFile = Join-Path $logRoot 'router.pid'
New-Item -ItemType Directory -Path $logRoot -Force | Out-Null
if (Test-Path -LiteralPath $pidFile) {
    $existing = Get-Process -Id ([int](Get-Content -LiteralPath $pidFile)) -ErrorAction SilentlyContinue
    if ($existing -and $existing.Path -eq $exe) {
        Write-Host 'This server is already running. Use its existing window.' -ForegroundColor Yellow
        Write-Host 'Press any key to close this duplicate window...'
        $null = [Console]::ReadKey($true)
        return
    }
}
if (Get-NetTCPConnection -LocalPort 8080 -State Listen -ErrorAction SilentlyContinue) {
    throw 'Port 8080 is occupied by another process. It has not been stopped.'
}
if (Test-Path -LiteralPath $pidFile) { Remove-Item -LiteralPath $pidFile }
$validationOutput = & $exe -config $config -validate
if ($LASTEXITCODE -ne 0) { throw ('Configuration validation failed. ' + ($validationOutput -join [Environment]::NewLine)) }
# Power settings are tied to the benchmarked GPU, so moving the folder does
# not apply this machine's watts to an unrelated card.
$powerConfig = Join-Path $profileRoot 'power-limit.json'
$powerSettings = $null
$gpuUuid = $null
$originalPowerLimit = $null
$powerHelper = $null
$powerSession = $null
if (Test-Path -LiteralPath $powerConfig) {
    $powerSettings = Get-Content -LiteralPath $powerConfig -Raw | ConvertFrom-Json
    if ($powerSettings.enabled) {
        $smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
        if ($smi) {
            $gpuRows = @(& $smi.Source -i 0 --query-gpu=uuid,power.limit,power.min_limit,power.max_limit --format=csv,noheader,nounits)
            if ($LASTEXITCODE -ne 0) { throw 'Could not read GPU power limits.' }
            foreach ($row in $gpuRows) {
                $fields = $row.Split(',').Trim()
                if ($fields[0] -eq $powerSettings.gpu_uuid) {
                    $gpuUuid = $fields[0]
                    $originalPowerLimit = [double]::Parse($fields[1], [Globalization.CultureInfo]::InvariantCulture)
                    $minimum = [double]::Parse($fields[2], [Globalization.CultureInfo]::InvariantCulture)
                    $maximum = [double]::Parse($fields[3], [Globalization.CultureInfo]::InvariantCulture)
                    if ($powerSettings.watts -lt $minimum -or $powerSettings.watts -gt $maximum) { throw 'Configured power limit is outside this GPU''s supported range.' }
                    break
                }
            }
        }
        if (!$gpuUuid) { Write-Host 'Power tuning skipped: this GPU has not been benchmarked.' }
    }
}
# Only configured backend executables count as models. The router also owns
# persistent telemetry/console children while no model is loaded.
$engineNames = @([regex]::Matches([IO.File]::ReadAllText($config), '(?im)^\s+(?:cmd:\s*)?["'']?(\S+\.exe)(?=["''\s]|$)') | ForEach-Object {
    [IO.Path]::GetFileName($_.Groups[1].Value.Replace('/', '\'))
} | Select-Object -Unique)
if ($gpuUuid -and !$engineNames.Count) { throw 'Could not identify model backend executables for power monitoring.' }
function Start-PowerHelper {
    $powerSession = Join-Path $logRoot ('power-session-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $powerSession | Out-Null
    $helper = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'Gpu-PowerHelper.ps1'))
    # The privileged worker has no visible console. The original CMD and its
    # PowerShell child remain unelevated; only the worker changes GPU limits.
    $quote = {param($value) "'" + ([string]$value).Replace("'","''") + "'"}
    $payload = '& {' + $helper + '} ' + (& $quote $smi.Source) + ' ' + (& $quote $gpuUuid) + ' ' + $powerSettings.watts + ' ' + $PID + ' ' + (& $quote $powerSession) + ' ' + (& $quote $pidFile) + ' ' + (& $quote ($engineNames -join ','))
    $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($payload))
    $powerHelper = Start-Process -FilePath powershell.exe -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-EncodedCommand',$encoded) -Verb RunAs -WindowStyle Hidden -PassThru
    $deadline=[DateTime]::UtcNow.AddSeconds(20)
    while([DateTime]::UtcNow -lt $deadline) {
        $statusFile=Join-Path $powerSession 'status.json'
        if(Test-Path -LiteralPath $statusFile) {
            try {$status=Get-Content -LiteralPath $statusFile -Raw|ConvertFrom-Json} catch {Start-Sleep -Milliseconds 100;continue}
            if($status.state -eq 'ready') {return [pscustomobject]@{Session=$powerSession;Process=$powerHelper;Original=[double]$status.original}}
            if($status.state -eq 'error'){throw $status.message}
        }
        $powerHelper.Refresh()
        if($powerHelper.HasExited){throw 'Power helper exited before becoming ready'}
        Start-Sleep -Milliseconds 100
    }
    Set-Content -LiteralPath (Join-Path $powerSession 'restore') -Value 'restore'
    throw 'Power helper startup timed out'
}
function Stop-PowerHelper {
    if(!$powerSession -or !$powerHelper){return}
    Set-Content -LiteralPath (Join-Path $powerSession 'restore') -Value 'restore'
    $deadline=[DateTime]::UtcNow.AddSeconds(20)
    while([DateTime]::UtcNow -lt $deadline) {
        try {$status=Get-Content -LiteralPath (Join-Path $powerSession 'status.json') -Raw|ConvertFrom-Json} catch {Start-Sleep -Milliseconds 100;continue}
        if($status.state -eq 'restored'){return}
        if($status.state -eq 'error'){throw $status.message}
        Start-Sleep -Milliseconds 100
    }
    throw 'Power restoration timed out; check the power helper status in logs.'
}
# A Windows job owns the router and all engines it launches. Closing this
# console terminates PowerShell, closes the job handle and releases the GPU.
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.ComponentModel;
using System.Runtime.InteropServices;
public static class LLMServerJob {
    [StructLayout(LayoutKind.Sequential)] struct BasicLimits {
        public long ProcessTime, JobTime;
        public uint Flags;
        public UIntPtr MinWorkingSet, MaxWorkingSet;
        public uint ActiveProcesses;
        public UIntPtr Affinity;
        public uint Priority, Scheduling;
    }
    [StructLayout(LayoutKind.Sequential)] struct IoCounters {
        public ulong ReadOps, WriteOps, OtherOps, ReadBytes, WriteBytes, OtherBytes;
    }
    [StructLayout(LayoutKind.Sequential)] struct ExtendedLimits {
        public BasicLimits Basic;
        public IoCounters Io;
        public UIntPtr ProcessMemory, JobMemory, PeakProcessMemory, PeakJobMemory;
    }
    [DllImport("kernel32.dll", SetLastError=true)] static extern IntPtr CreateJobObject(IntPtr security, string name);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool SetInformationJobObject(IntPtr job, int kind, ref ExtendedLimits info, uint size);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
    [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr handle);
    public static IntPtr Create() {
        IntPtr job = CreateJobObject(IntPtr.Zero, null);
        if (job == IntPtr.Zero) throw new Win32Exception();
        var info = new ExtendedLimits();
        info.Basic.Flags = 0x2000; // JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if (!SetInformationJobObject(job, 9, ref info, (uint)Marshal.SizeOf(info))) {
            int error = Marshal.GetLastWin32Error(); CloseHandle(job); throw new Win32Exception(error);
        }
        return job;
    }
    public static void Attach(IntPtr job, Process process) {
        if (!AssignProcessToJobObject(job, process.Handle)) throw new Win32Exception();
    }
}
'@
$job = [LLMServerJob]::Create()
$process = $null
$powerApplied = $false
try {
    if ($gpuUuid) {
        $worker=Start-PowerHelper
        $powerSession=$worker.Session; $powerHelper=$worker.Process; $powerApplied=$true
    }
    Start-Sleep -Seconds 2
    $process = Start-Process -FilePath $exe -ArgumentList @('-config', ('"' + $config + '"'),'-listen','0.0.0.0:8080') -WorkingDirectory $root -WindowStyle Hidden -RedirectStandardOutput (Join-Path $logRoot 'llama-swap-stdout.log') -RedirectStandardError (Join-Path $logRoot 'llama-swap-stderr.log') -PassThru
    [LLMServerJob]::Attach($job, $process)
    Set-Content -LiteralPath $pidFile -Value $process.Id
    $ready = $false
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    while ([DateTime]::UtcNow -lt $deadline) {
        $process.Refresh()
        if ($process.HasExited) { throw "llama-swap exited. Inspect $logRoot\llama-swap-stderr.log." }
        try { $models = Invoke-RestMethod 'http://127.0.0.1:8080/v1/models' -TimeoutSec 2; $ready = $true; break }
        catch { Start-Sleep -Milliseconds 250 }
    }
    if (!$ready) { throw "Server startup timed out. Inspect $logRoot\llama-swap-stderr.log." }
    Write-Host 'Local API:  http://127.0.0.1:8080/v1'
    $lan = (Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway } | Select-Object -First 1).IPv4Address.IPAddress
    if ($lan) { Write-Host "LAN API:    http://${lan}:8080/v1" }
    Write-Host 'Interface:  http://127.0.0.1:8080/ui/'
    Write-Host "Profiles:   $($models.data.Count) available"
    Write-Host ''
    Write-Host 'Press any key to stop the server and restore GPU power limits...'
    while (![Console]::KeyAvailable) {
        $process.Refresh()
        if ($process.HasExited) { throw 'Router exited unexpectedly.' }
        if ($powerHelper) {
            $powerHelper.Refresh()
            if ($powerHelper.HasExited) { throw 'Power helper exited; inspect its status.json in the profile logs.' }
            try { $powerStatus=Get-Content -LiteralPath (Join-Path $powerSession 'status.json') -Raw|ConvertFrom-Json } catch { $powerStatus=$null }
            if ($powerStatus -and $powerStatus.state -eq 'error') { throw $powerStatus.message }
        }
        Start-Sleep -Milliseconds 250
    }
    $null = [Console]::ReadKey($true)
} finally {
    try {
    if ($process) {
        $process.Refresh()
        if (!$process.HasExited) {
            Write-Host 'Stopping the server...'
            try { $null = Invoke-RestMethod 'http://127.0.0.1:8080/api/models/unload' -Method Post -TimeoutSec 45 } catch {}
            $process.Refresh()
            if (!$process.HasExited) { Stop-Process -Id $process.Id; $process.WaitForExit() }
        }
    }
    if ((Test-Path -LiteralPath $pidFile) -and $process -and ([int](Get-Content -LiteralPath $pidFile) -eq $process.Id)) { Remove-Item -LiteralPath $pidFile }
    } finally {
        $null = [LLMServerJob]::CloseHandle($job)
        if ($powerApplied) {
            Stop-PowerHelper

        }
    }
}
