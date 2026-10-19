param(
    [Parameter(Mandatory=$true, Position=0)]
    [string]$Engine,
    [Parameter(ValueFromRemainingArguments=$true)]
    [string[]]$EngineArguments
)

# Mirror NInfer v0.16's launcher fallback without changing its tuned model
# arguments. The first attempt retains the engine's normal cache default.
$ErrorActionPreference = 'Continue'
$budgets = @($null, 8192, 6144, 4096, 2048, 0)
$retryArguments = [Collections.Generic.List[string]]::new()
$suppliedBudget = $null
for ($i = 0; $i -lt $EngineArguments.Count; $i++) {
    if ($EngineArguments[$i] -eq '--host-context-mib' -and $i + 1 -lt $EngineArguments.Count) {
        $suppliedBudget = $EngineArguments[++$i]
    } elseif ($EngineArguments[$i] -match '^--host-context-mib=(.+)$') {
        $suppliedBudget = $Matches[1]
    } else {
        $retryArguments.Add($EngineArguments[$i])
    }
}
if ($null -ne $suppliedBudget) {
    $parsedBudget = 0L
    if ([long]::TryParse($suppliedBudget, [ref]$parsedBudget) -and $parsedBudget -ge 0) {
        $budgets = @($null) + @($budgets | Where-Object { $null -ne $_ -and $_ -lt $parsedBudget })
    } else {
        $budgets = @($null) # Let the backend report an invalid argument.
    }
}
if ($EngineArguments -match '^--auto-host-cache(?:=|$)') {
    $budgets = @($null) # Automatic sizing owns its budget.
}
if (!(Test-Path -LiteralPath $Engine -PathType Leaf)) {
    Write-Error "Backend executable missing: $Engine"
    exit 1
}
for ($attempt = 0; $attempt -lt $budgets.Count; $attempt++) {
    $budget = $budgets[$attempt]
    $attemptArguments = @($EngineArguments)
    if ($null -ne $budget) { $attemptArguments = @($retryArguments.ToArray()) + @('--host-context-mib', [string]$budget) }
    $script:pinFailed = $false
    $script:served = $false
    & $Engine @attemptArguments 2>&1 | ForEach-Object {
        $line = $_.ToString()
        if ($line -match 'cudaMallocHost failed') { $script:pinFailed = $true }
        if ($line -match 'listening on https?://') { $script:served = $true }
        Write-Output $line
    }
    $engineExit = $LASTEXITCODE
    if ($null -eq $engineExit) { $engineExit = 1 }
    # Never replay a running server, or retry unrelated startup failures.
    if ($engineExit -eq 0 -or $script:served -or !$script:pinFailed) { exit $engineExit }
    if ($attempt + 1 -eq $budgets.Count) { exit $engineExit }
    Write-Output "[host-cache] Host memory pinning failed; retrying with $($budgets[$attempt + 1]) MiB host cache. Active context and model settings are unchanged."
}
exit $engineExit
