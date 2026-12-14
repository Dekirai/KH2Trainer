param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$OpenKh,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference='Stop'
$root=[IO.Directory]::CreateDirectory($Output).FullName
$proof=& (Join-Path $PSScriptRoot 'locations/read-encounters.ps1') -Game $Game -OpenKh $OpenKh -ProofOnly | ConvertFrom-Json -AsHashtable
$reference=Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'expected.json') | ConvertFrom-Json -AsHashtable
foreach($definition in @(@('03system.bin','item'),@('03system.bin','trsr'),@('00battle.bin','enmp'))){
    $archive,$name=$definition
    $data=[Convert]::FromBase64String($proof[$archive])
    $members=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($data,$false)) | Where-Object Name -eq $name)
    if($members.Count -ne 1){throw "Expected exactly one $name in $archive"}
    $stream=$members[0].Stream
    $stream.Position=0
    $bytes=[byte[]]::new($stream.Length)
    $stream.ReadExactly($bytes)
    $sha=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
    if($sha -ne $reference.memberHashes[$name]){throw "Unknown original $archive/$name"}
    [IO.File]::WriteAllBytes((Join-Path $root "$name.bin"),$bytes)
    "$archive/$name $sha"
}
