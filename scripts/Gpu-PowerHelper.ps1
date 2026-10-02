param($SmiExe,$GpuUuid,$Limit,$OwnerId,$Session)
$ErrorActionPreference='Stop'
$status=Join-Path $Session 'status.json'
$original=$null
$changed=$false
function Status($state,$message='') {
    @{state=$state;original=$original;message=$message}|ConvertTo-Json|Set-Content -LiteralPath $status
}
function SetLimit($watts) {
    $text=([double]$watts).ToString([Globalization.CultureInfo]::InvariantCulture)
    $out=& $SmiExe -i $GpuUuid -pl $text 2>&1
    if($LASTEXITCODE -ne 0){throw ($out -join ' ')}
}
try {
    $owner=Get-Process -Id $OwnerId
    $value=& $SmiExe -i $GpuUuid --query-gpu=power.limit --format=csv,noheader,nounits
    if($LASTEXITCODE -ne 0){throw 'Could not read original power limit'}
    $original=[double]::Parse(($value -join '').Trim(),[Globalization.CultureInfo]::InvariantCulture)
    $changed=$true
    SetLimit $Limit
    $value=& $SmiExe -i $GpuUuid --query-gpu=power.limit --format=csv,noheader,nounits
    if($LASTEXITCODE -ne 0 -or [math]::Abs([double]::Parse(($value -join '').Trim(),[Globalization.CultureInfo]::InvariantCulture)-[double]$Limit) -gt 1){throw 'Power limit verification failed'}
    Status 'applied'
    while(!(Test-Path -LiteralPath (Join-Path $Session 'restore'))) {
        $owner.Refresh()
        if($owner.HasExited){break}
        Start-Sleep -Milliseconds 200
    }
} catch {Status 'error' $_.Exception.Message}
finally {
    if($changed) {
        try {SetLimit $original; if((Get-Content -LiteralPath $status -Raw|ConvertFrom-Json).state -ne 'error'){Status 'restored'}}
        catch {Status 'error' ('Restore failed: '+$_.Exception.Message)}
    }
}
