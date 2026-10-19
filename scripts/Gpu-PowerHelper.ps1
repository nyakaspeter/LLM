param($SmiExe,$GpuUuid,$Limit,$OwnerId,$Session,$RouterPidFile,$EngineNames)
$ErrorActionPreference='Stop'
$status=Join-Path $Session 'status.json'
$original=$null
$changed=$false
function Status($state,$message='') {
    @{state=$state;original=$original;message=$message}|ConvertTo-Json|Set-Content -LiteralPath $status
}
function ReadLimit {
    $value=& $SmiExe -i $GpuUuid --query-gpu=power.limit --format=csv,noheader,nounits
    if($LASTEXITCODE -ne 0){throw 'Could not read GPU power limit'}
    [double]::Parse(($value -join '').Trim(),[Globalization.CultureInfo]::InvariantCulture)
}
function SetLimit($watts) {
    $text=([double]$watts).ToString([Globalization.CultureInfo]::InvariantCulture)
    $out=& $SmiExe -i $GpuUuid -pl $text 2>&1
    if($LASTEXITCODE -ne 0){throw ($out -join ' ')}
    if([math]::Abs((ReadLimit)-[double]$watts) -gt 1){throw 'Power limit verification failed'}
}
try {
    $owner=Get-Process -Id $OwnerId
    Status 'ready'
    while(!(Test-Path -LiteralPath (Join-Path $Session 'restore'))) {
        $owner.Refresh()
        if($owner.HasExited){break}
        $loaded=$false
        if(Test-Path -LiteralPath $RouterPidFile) {
            $routerId=[int](Get-Content -LiteralPath $RouterPidFile -Raw)
            # Count configured backends only; telemetry and console children persist.
            $loaded=@(Get-CimInstance Win32_Process -Filter "ParentProcessId = $routerId" | Where-Object { $_.Name -in $EngineNames.Split(',') }).Count -gt 0
        }
        if($loaded -and !$changed) {
            $original=ReadLimit
            $changed=$true
            SetLimit $Limit
            Status 'applied'
        } elseif(!$loaded -and $changed) {
            SetLimit $original
            $changed=$false
            Status 'idle'
        }
        Start-Sleep -Milliseconds 500
    }
} catch {Status 'error' $_.Exception.Message}
finally {
    try {
        if($changed){SetLimit $original; $changed=$false}
        if((Get-Content -LiteralPath $status -Raw|ConvertFrom-Json).state -ne 'error'){Status 'restored'}
    } catch {Status 'error' ('Restore failed: '+$_.Exception.Message)}
}
