param([Parameter(Mandatory=$true)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Profile)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$profileRoot=Join-Path $root "profiles\$Profile"
if(!(Test-Path -LiteralPath (Join-Path $profileRoot 'llama-swap.yaml'))){throw "No configuration for profile: $Profile"}
Set-Content -LiteralPath (Join-Path $root 'profiles\CURRENT') -Value $Profile
Write-Host "Selected $Profile. Check its settings against this GPU before starting."
