param([Parameter(Mandatory)][string]$Game,
      [Parameter(Mandatory)][string]$OpenKh,
      [Parameter(Mandatory)][string]$Output,
      [string]$Python='python')
$ErrorActionPreference='Stop'
$out=[IO.Directory]::CreateDirectory($Output).FullName
$inputs=@{Game=(Resolve-Path -LiteralPath $Game).Path; OpenKh=(Resolve-Path -LiteralPath $OpenKh).Path}
$expected=Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'expected-hashes.json') | ConvertFrom-Json -AsHashtable
& (Join-Path $PSScriptRoot 'read-encounters.ps1') @inputs -Output $out
& (Join-Path $PSScriptRoot 'read-chests.ps1') @inputs | Set-Content -Encoding utf8 -LiteralPath (Join-Path $out 'chest-evidence.json')
& (Join-Path $PSScriptRoot 'read-materials.ps1') @inputs | Set-Content -Encoding utf8 -LiteralPath (Join-Path $out 'recipe-evidence.json')
& $Python (Join-Path $PSScriptRoot 'pack-sources.py') $out (Join-Path $out 'material-sources.json')
if($LASTEXITCODE){throw 'Packing the material sources failed'}
foreach($name in $expected.products.Keys){
    $hash=(Get-FileHash (Join-Path $out $name)).Hash
    if($hash -ne $expected.products[$name]){throw "Digest differs for $name"}
    "$name $hash"
}
if((Get-FileHash (Join-Path $PSScriptRoot 'material-sources.json')).Hash -ne $expected.products['material-sources.json']){throw 'Shipped packed data differs'}
# Send the five retail byte streams directly to the independent parser without materializing game files on disk.
& (Join-Path $PSScriptRoot 'read-encounters.ps1') @inputs -Output $out -ProofOnly |
    & $Python (Join-Path $PSScriptRoot 'verify-material-sources.py') $inputs.Game $out --originals-stdin
if($LASTEXITCODE){throw 'Independent byte verifier failed'}
