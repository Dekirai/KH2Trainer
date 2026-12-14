param([Parameter(Mandatory=$true)][string]$Game)
$ErrorActionPreference='Stop'
[void][Reflection.Assembly]::LoadFrom((Join-Path $Game 'Modding/openkh/OpenKh.Egs.dll'))
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
$assets=@{}
$names=@{}
foreach($name in '03system.bin','00objentry.bin') {
    $names[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name
}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $index=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {
        foreach($entry in [OpenKh.Egs.Hed]::Read($index)) {
            $name=$names[[Convert]::ToHexString($entry.MD5)]; if(!$name){continue}
            $pkg.Position=$entry.Offset; $raw=[byte[]]::new($entry.DataLength); $pkg.ReadExactly($raw)
            $bytes=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
            if($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $bytes)){throw "Conflicting $name"}
            $assets[$name]=$bytes
        }
    } finally { $index.Dispose();$pkg.Dispose() }
}
$system=$assets['03system.bin']; $objects=$assets['00objentry.bin']
if(!$system -or !$objects -or [Text.Encoding]::ASCII.GetString($system,0,3) -ne 'BAR'){throw 'Missing retail archives'}
$tables=@(for($i=0;$i -lt [BitConverter]::ToInt32($system,4);$i++) {
    $p=16+16*$i
    if([Text.Encoding]::ASCII.GetString($system,$p+4,4) -eq 'memt'){
        [pscustomobject]@{Offset=[BitConverter]::ToInt32($system,$p+8);Length=[BitConverter]::ToInt32($system,$p+12)}
    }
})
if($tables.Count -ne 1) {throw 'Expected one member table'}
$memt=[byte[]]::new($tables[0].Length);[Array]::Copy($system,$tables[0].Offset,$memt,0,$memt.Length)
$count=[BitConverter]::ToInt32($memt,4)
if([BitConverter]::ToInt32($memt,0) -ne 5 -or $count -lt 1 -or 8+52*$count -gt $memt.Length){throw 'Wrong member table layout'}
$modelMap=@{}
for($i=0;$i -lt [BitConverter]::ToInt32($objects,4);$i++) {
    $p=8+96*$i; $key=[BitConverter]::ToUInt32($objects,$p)
    $modelMap[[int]$key]=[pscustomobject]@{Id=$key;CharId=[BitConverter]::ToUInt16($objects,$p+76);Model=[Text.Encoding]::ASCII.GetString($objects,$p+8,32).TrimEnd([char]0)}
}
$aliases=@(566,567,568,571,572,573,575,576,704,793,794,1006,1578,1579)
$values=@{}
$summary=for($slot=0;$slot -lt 18;$slot++) {
    $collected=for($i=0;$i -lt $count;$i++) { $v=[BitConverter]::ToUInt16($memt,8+$i*52+16+$slot*2); if($v){ [int]$v } }
    $all=@($collected | Sort-Object -Unique)
    foreach($v in $all){$values[$v]=$true}
    [pscustomobject]@{slot=$slot;objects=@($all|ForEach-Object{$modelMap[$_]});aliases=@($all|Where-Object{$_ -in $aliases})}
}
[ordered]@{systemSha256=Digest $system;objectSha256=Digest $objects;tableSha256=Digest $memt;memberRows=$count;uniqueNonzeroModelIds=$values.Count;unknownModels=@($values.Keys|Where-Object{!$modelMap.ContainsKey($_)});aliases=@($values.Keys|Where-Object{$_ -in $aliases});slots=@($summary)} | ConvertTo-Json -Depth 6
