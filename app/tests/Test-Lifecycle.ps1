param([switch]$WithPower, [ValidateSet('Model','Range','Disabled')][string]$SkipPower, [switch]$Crash, [string]$ApplicationPath, [int]$Port = 18080)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$fixture = Join-Path $root ('app\build\native-' + [guid]::NewGuid().ToString('N'))
$profile = Join-Path $fixture 'profiles\test'
New-Item -ItemType Directory -Path $profile, (Join-Path $fixture 'runtimes\llama-swap-286-windows-amd64') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'runtimes\llama-swap-286-windows-amd64\llama-swap.exe') -Destination (Join-Path $fixture 'runtimes\llama-swap-286-windows-amd64\llama-swap.exe')
Copy-Item -LiteralPath (Join-Path $root 'app\build\mock-backend.exe') -Destination (Join-Path $fixture 'mock-backend.exe')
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
Set-Content -Encoding UTF8 -LiteralPath (Join-Path $profile 'mock.yaml') -Value $yaml.Replace('BACKEND',$backend).Replace('STARTPORT',[string]($Port + 1000))
$catalog = Join-Path $fixture 'profiles\profiles.json'
$gpu = (& nvidia-smi -i 0 --query-gpu=name --format=csv,noheader).Trim()
$settings = @{ display_name = 'Test GPU 32 GB'; gpu_name = $gpu; config = 'test/mock.yaml' }
$override = ''
if ($WithPower -and $SkipPower) { throw 'Choose one power test.' }
if ($WithPower -or $SkipPower) {
    $limitBefore = (& nvidia-smi -i 0 --query-gpu=power.limit --format=csv,noheader,nounits).Trim()
}
if ($WithPower) {
    $entries = (Get-Content -Raw -LiteralPath (Join-Path $root 'profiles\profiles.json') | ConvertFrom-Json).profiles
    $matchesForGpu = @($entries.PSObject.Properties.Value | Where-Object gpu_name -eq $gpu)
    if ($matchesForGpu.Count -ne 1 -or !$matchesForGpu[0].power_limit_watts) { throw 'Expected one power-managed profile for GPU 0.' }
    $watts = $matchesForGpu[0].power_limit_watts
    $settings.power_limit_watts = $watts
}
if ($SkipPower -eq 'Model') {
    $settings.gpu_name = "$gpu Other"
    $settings.power_limit_watts = 315
    $override = ' --profile test'
}
if ($SkipPower -eq 'Range') { $settings.power_limit_watts = 9999 }
$application = if ($ApplicationPath) { (Resolve-Path -LiteralPath $ApplicationPath).Path } else { Join-Path $root 'LLM Server.exe' }
function Test-Selection($profiles, $arguments, $expected) {
    @{ profiles = $profiles } | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 -LiteralPath $catalog
    $check = Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --smoke-test ' + $arguments) -WindowStyle Hidden -Wait -PassThru
    if ($check.ExitCode -ne $expected) { throw "Profile selection failed for '$arguments' (exit $($check.ExitCode), expected $expected)" }
}
$other = @{ gpu_name = "$gpu Other"; config = 'test/mock.yaml' }
Test-Selection @{test=$other} '' 1
Test-Selection @{test=$other} '--profile test' 0
$smoke = Get-Content -Raw -LiteralPath (Join-Path $profile 'logs\native-smoke-test.json') | ConvertFrom-Json
if ($smoke.profile_display_name -ne 'test') { throw 'Missing display name should fall back to the profile ID' }
if ($smoke.animation_frames -lt 2) { throw 'Tray animation did not initialize' }
Test-Selection @{test=$other} '--profile unknown' 1
Test-Selection @{test=@{gpu_name=$gpu;config='test/mock.yaml'};second=@{gpu_name=$gpu;config='second/mock.yaml'}} '' 1
Test-Selection @{test=$settings} $override 0
Write-Output 'Profile selection and overrides passed.'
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
$process = Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --port ' + $Port + $override) -WindowStyle Hidden -PassThru
$null = $process.Handle
try {
    $state = Wait-Status 'ready'
    if ($state.profile -ne 'test') { throw 'Wrong profile selected' }
    if ($state.profile_display_name -ne $settings.display_name) { throw 'Wrong profile display name' }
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
    if ($state.processing) { throw 'Idle router reported an active request' }
    Add-Type -AssemblyName System.Net.Http
    $client = [Net.Http.HttpClient]::new()
    try {
        $body = [Net.Http.StringContent]::new('{"model":"mock","stream":true,"messages":[{"role":"user","content":"test"}]}',[Text.Encoding]::UTF8,'application/json')
        $request = [Net.Http.HttpRequestMessage]::new([Net.Http.HttpMethod]::Post,"http://127.0.0.1:$Port/v1/chat/completions")
        $request.Content = $body
        $task = $client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead)
        $deadline = [DateTime]::UtcNow.AddSeconds(12)
        do {
            Start-Sleep -Milliseconds 100
            $state = Read-Status
        } until ($state.processing -or $task.IsCompleted -or [DateTime]::UtcNow -gt $deadline)
        if (!$state.processing -or $task.IsCompleted) { throw 'Missing prefill activity before response headers' }
        $response = $task.GetAwaiter().GetResult()
        $null = $response.EnsureSuccessStatusCode()
        $stream = $response.Content.ReadAsStringAsync()
        Start-Sleep -Milliseconds 750
        if ($stream.IsCompleted -or !(Read-Status).processing) { throw 'Missing activity during streaming' }
        if ($stream.GetAwaiter().GetResult() -notmatch '\[DONE\]') { throw 'Missing end of stream' }
    } finally { $client.Dispose() }
    Start-Sleep -Milliseconds 1100
    $state = Wait-Status 'loaded'
    if ($state.processing) { throw 'Activity did not stop after the response' }
    Write-Output 'Prefill, streaming and return to steady amber passed.'
    if ($state.model -ne 'Native lifecycle test') { throw 'Loaded display name is wrong' }
    Write-Output 'Model process launch, display name and amber state passed.'
    if ($WithPower) {
        Start-Sleep -Seconds 2
        $limit = & nvidia-smi -i 0 --query-gpu=power.limit --format=csv,noheader,nounits
        if ([double]$limit -ne $watts) { throw "Expected $watts W, got $limit" }
        Write-Output 'GPU limit applied at backend start.'
    }
    if ($SkipPower) {
        Start-Sleep -Seconds 2
        $limit = @(& nvidia-smi -i 0 --query-gpu=power.limit --format=csv,noheader,nounits)[0]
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
            $limit = & nvidia-smi -i 0 --query-gpu=power.limit --format=csv,noheader,nounits
            if ([double]$limit -ne [double]$limitBefore) { throw "GPU restoration after owner crash failed: $limit" }
        }
        Write-Output 'Owner crash: router/backend job cleanup and GPU restoration passed.'
        return
    }
    $cmd = Start-Process -FilePath $application -ArgumentList ('--root "' + $fixture + '" --unload') -WindowStyle Hidden -Wait -PassThru
    if ($cmd.ExitCode -ne 0) { throw 'Unload command failed' }
    $null = Wait-Status 'ready'
    if ($WithPower) {
        Start-Sleep -Seconds 2
        $limit = & nvidia-smi -i 0 --query-gpu=power.limit --format=csv,noheader,nounits
        if ([double]$limit -ne [double]$limitBefore) { throw "Expected restored limit of $limitBefore W, got $limit" }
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
