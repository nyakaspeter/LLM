param([switch]$WithPower, [ValidateSet('Model','Range','Disabled')][string]$SkipPower, [switch]$Crash, [string]$ApplicationPath, [int]$Port = 18080)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$fixture = Join-Path $root ('profiles\rtx3090-24gb\testing\native-' + [guid]::NewGuid().ToString('N'))
$profile = Join-Path $fixture 'profiles\test'
New-Item -ItemType Directory -Path $profile, (Join-Path $fixture 'runtimes\llama-swap-286-windows-amd64') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'runtimes\llama-swap-286-windows-amd64\llama-swap.exe') -Destination (Join-Path $fixture 'runtimes\llama-swap-286-windows-amd64\llama-swap.exe')
Copy-Item -LiteralPath (Join-Path $root 'app\build\mock-backend.exe') -Destination (Join-Path $fixture 'mock-backend.exe')
Set-Content -LiteralPath (Join-Path $fixture 'profiles\CURRENT') -Value 'test'
$backend = (Join-Path $fixture 'mock-backend.exe').Replace('\','/')
$yaml = @'
healthCheckTimeout: 10
globalTTL: 0
startPort: STARTPORT
models:
  mock:
    name: Native lifecycle test
    cmd: >-
      BACKEND --port ${PORT}
    proxy: http://127.0.0.1:${PORT}
    checkEndpoint: /v1/models
'@
Set-Content -LiteralPath (Join-Path $profile 'llama-swap.yaml') -Value $yaml.Replace('BACKEND',$backend).Replace('STARTPORT',[string]($Port + 1000))
if ($WithPower) { Copy-Item -LiteralPath (Join-Path $root 'profiles\rtx3090-24gb\power-limit.json') -Destination (Join-Path $profile 'power-limit.json') }
if ($SkipPower) {
    # The server must still start, without touching the limit, on another GPU model, an unsupported wattage or a disabled limit.
    $gpu = @(& nvidia-smi --query-gpu=name --format=csv,noheader)[0]
    $settings = switch ($SkipPower) {
        'Model' { @{ gpu_name = "$gpu Other"; watts = 315 } }
        'Range' { @{ gpu_name = $gpu; watts = 9999 } }
        'Disabled' { @{ enabled = $false; gpu_name = $gpu; watts = 315 } }
    }
    Set-Content -LiteralPath (Join-Path $profile 'power-limit.json') -Value ($settings | ConvertTo-Json)
    $limitBefore = @(& nvidia-smi --query-gpu=power.limit --format=csv,noheader,nounits)[0]
}
$application = if ($ApplicationPath) { (Resolve-Path -LiteralPath $ApplicationPath).Path } else { Join-Path $root 'LLM Server.exe' }
$report = Join-Path $profile 'logs\native-tray-status.json'
function Read-Status { try { Get-Content -LiteralPath $report -Raw | ConvertFrom-Json } catch { $null } }
function Wait-Status([string]$icon) {
    $deadline = [DateTime]::UtcNow.AddSeconds(40)
    do {
        Start-Sleep -Milliseconds 250
        $state = Read-Status
        if ($state.error) { throw $state.error }
        if ($state.icon -eq $icon) { return $state }
    } until ([DateTime]::UtcNow -gt $deadline)
    throw "Timed out waiting for $icon; last state: $($state | ConvertTo-Json -Compress)"
}
Write-Output "Fixture: $fixture"
$process = Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --port ' + $Port) -WindowStyle Hidden -PassThru
$null = $process.Handle
try {
    $state = Wait-Status 'ready'
    if ($state.model -ne 'not loaded') { throw 'Idle model label is wrong' }
    Write-Output 'Idle API and teal state passed.'
    $process.Refresh()
    $cpuStart = $process.TotalProcessorTime.TotalSeconds
    $timer = [Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds 5
    $process.Refresh(); $timer.Stop()
    $cpuPercent = 100 * ($process.TotalProcessorTime.TotalSeconds - $cpuStart) / $timer.Elapsed.TotalSeconds / [Environment]::ProcessorCount
    Write-Output ('Idle native tray: {0:N1} MB working set, {1:N1} MB private, {2:N4}% total CPU' -f ($process.WorkingSet64/1MB), ($process.PrivateMemorySize64/1MB), $cpuPercent)
    if ($WithPower) {
        $helperId = Get-Content -LiteralPath (Join-Path $profile 'logs\native-power-helper.pid')
        if ($helperId) {
            $p = Get-Process -Id ([int]$helperId)
            Write-Output ('Native power helper: {0:N1} MB working set, {1:N1} MB private' -f ($p.WorkingSet64/1MB), ($p.PrivateMemorySize64/1MB))
        }
    }
    $null = Invoke-RestMethod http://127.0.0.1:$Port/v1/chat/completions -Method Post -ContentType application/json -Body '{"model":"mock","messages":[{"role":"user","content":"test"}]}'
    $state = Wait-Status 'loaded'
    if ($state.model -ne 'Native lifecycle test') { throw 'Loaded display name is wrong' }
    Write-Output 'Model process launch, display name and amber state passed.'
    if ($WithPower) {
        Start-Sleep -Seconds 2
        $limit = & nvidia-smi --query-gpu=power.limit --format=csv,noheader,nounits
        if ([double]$limit -ne 315) { throw "Expected 315 W, got $limit" }
        Write-Output 'GPU limit applied at backend start.'
    }
    if ($SkipPower) {
        Start-Sleep -Seconds 2
        $limit = @(& nvidia-smi --query-gpu=power.limit --format=csv,noheader,nounits)[0]
        if ($limit -ne $limitBefore) { throw "Skipped limit changed the GPU from $limitBefore to $limit W" }
        if ($SkipPower -eq 'Disabled') {
            if (Test-Path -LiteralPath (Join-Path $profile 'logs\native-power-helper.pid')) { throw 'Disabled limit still started the power helper' }
        } else {
            $reason = if ($SkipPower -eq 'Model') { 'no GPU named' } else { 'outside this GPU' }
            if (!(Select-String -LiteralPath (Join-Path $profile 'logs\native-tray.log') -SimpleMatch $reason -Quiet)) { throw 'Skip reason was not logged' }
        }
        Write-Output "Power limit skipped ($SkipPower); server kept running at $limit W."
    }
    if ($Crash) {
        Stop-Process -Id $process.Id
        $process.WaitForExit()
        Start-Sleep -Seconds 3
        if (Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue) { throw 'Router survived owner crash' }
        if ($WithPower) {
            $limit = & nvidia-smi --query-gpu=power.limit --format=csv,noheader,nounits
            if ([double]$limit -ne 350) { throw "GPU restoration after owner crash failed: $limit" }
        }
        Write-Output 'Owner crash: router/backend job cleanup and GPU restoration passed.'
        return
    }
    $cmd = Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --unload') -WindowStyle Hidden -Wait -PassThru
    if ($cmd.ExitCode -ne 0) { throw 'Unload command failed' }
    $null = Wait-Status 'ready'
    if ($WithPower) {
        Start-Sleep -Seconds 2
        $limit = & nvidia-smi --query-gpu=power.limit --format=csv,noheader,nounits
        if ([double]$limit -ne 350) { throw "Expected restored limit of 350 W, got $limit" }
        Write-Output "Restored limit: $limit W"
    }
    Write-Output 'Unload and return to teal passed.'
    $cmd = Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --exit') -WindowStyle Hidden -Wait -PassThru
    if (!$process.WaitForExit(15000)) { throw 'Native shutdown timed out' }
    if ($process.ExitCode -ne 0) { throw "Native exit code $($process.ExitCode)" }
    if (Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue) { throw 'Router survived shutdown' }
    if (Test-Path -LiteralPath (Join-Path $profile 'logs\router.pid')) { throw 'PID file survived shutdown' }
    Write-Output 'Shutdown, job cleanup and PID cleanup passed.'
} finally {
    if (!$process.HasExited) { Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --exit') -WindowStyle Hidden -Wait }
}
