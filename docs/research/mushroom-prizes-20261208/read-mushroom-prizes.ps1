param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-', [Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
$root=[IO.Directory]::CreateDirectory($Output).FullName
$openKh=Join-Path $Game 'Modding/openkh'
foreach($asm in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$asm.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
$names=@('00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar','menu/us/jiminy.bar')+@(1..12|ForEach-Object {'obj/M_EX350_{0:00}.mdlx' -f $_})
$wanted=@{}; $assets=@{}
foreach($name in $names) {$wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name}
foreach($h in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $stream=$h.OpenRead();$pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($h.FullName,'.pkg'))
    try {foreach($row in [OpenKh.Egs.Hed]::Read($stream)){
        $name=$wanted[[Convert]::ToHexString($row.MD5)]
        if(!$name){continue}
        $pkg.Position=$row.Offset;$bytes=[byte[]]::new($row.DataLength);$pkg.ReadExactly($bytes)
        $data=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($bytes,$false)).OriginalData
        if($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $data)){throw "Conflicting $name"}
        $assets[$name]=$data
    }}finally{$pkg.Dispose();$stream.Dispose()}
}
if($assets.Count -ne $names.Count){throw 'Missing retail resources'}
function Member($file,$name) {
    $entries=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$file],$false))|Where-Object Name -eq $name)
    if($entries.Count -ne 1){throw "Missing or ambiguous $file/$name"}
    $entries[0].Stream
}
$files=@(foreach($name in $names){[ordered]@{name=$name;sha256=(Digest $assets[$name])}})
$pr=[OpenKh.Kh2.Battle.Przt]::Read((Member '00battle.bin' 'przt'))
$itemTable=Member '03system.bin' 'item'
$itemBytes=[byte[]]::new($itemTable.Length); $itemTable.ReadExactly($itemBytes)
$itemNames=@{}
for($i=0;$i -lt [BitConverter]::ToInt32($itemBytes,4);$i++) {
    $start=8+24*$i
    $itemNames[[int][BitConverter]::ToUInt16($itemBytes,$start)]=[int][BitConverter]::ToUInt16($itemBytes,$start+8)
}
$prizes=@(foreach($r in ($pr|Where-Object {$_.Id -ge 166 -and $_.Id -le 170} | Sort-Object Id)){
    $pairs=[Collections.Generic.List[object]]::new()
    foreach($n in 1..3){$pairs.Add(@([int]$r."Item$n",[int]$r."Item$($n)Percentage"))}
    [ordered]@{row=[int]$r.Id;items=$pairs.ToArray()}
})
$msgs=@{}
foreach($lang in 'us','gr'){
    $idx=@{};foreach($r in [OpenKh.Kh2.Msg]::Read((Member "msg/$lang/sys.bar" 'sys'))){$idx[[int]$r.Id]=$r.Data}
    $msgs[$lang]=$idx
}
function ItemName($lang,$id) {
    $a=$msgs[$lang][[int]($id -band 0x7fff)]
    $s=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($a))
    if(!$s -or $s -match '[{}\p{Cc}]'){throw "Unexpected material label $id"}
    $s
}
$materials=@(foreach($id in 580..583) {
    if(!$itemNames.ContainsKey($id)){throw "Missing material $id"}
    [ordered]@{id=$id;en=(ItemName us $itemNames[$id]);de=(ItemName gr $itemNames[$id])}
})
$quests=[OpenKh.Kh2.Jiminy.Ques]::new().Read((Member 'menu/us/jiminy.bar' 'ques'))
$mini=[OpenKh.Kh2.Jiminy.Mini]::new().Read((Member 'menu/us/jiminy.bar' 'mini'))
$journal=@(foreach($q in $quests|Where-Object {$_.GameId -ge 28 -and $_.GameId -le 39 -and $_.Score -gt 0}|Sort-Object GameId){
    $entry=@($mini|Where-Object GameId -eq $q.GameId)
    if($entry.Count -ne 1 -or $entry[0].HighscoreText -notin 19252,19253){throw "Unknown record format for $($q.GameId)"}
    [ordered]@{gameId=[int]$q.GameId;target=[int]$q.Score;unit=$(if($entry[0].HighscoreText -eq 19253){'time'}else{'points'})}
})
$scripts=@(foreach($n in 1..12){
    $name='obj/M_EX350_{0:00}.mdlx' -f $n
    $s=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false))|Where-Object Type -eq Bdx)
    if($s.Count -ne 1){throw "Unexpected AI count in $name"}
    $data=[byte[]]::new($s[0].Stream.Length);$s[0].Stream.ReadExactly($data)
    $prefix=Join-Path $root ('pilz-{0:00}' -f $n)
    [IO.File]::WriteAllBytes("$prefix.bdx",$data)
    & (Join-Path $openKh 'OpenKh.Command.Bdxio.exe') decode -r -b "$prefix.bdx" "$prefix.bdscript" *> $null
    if($LASTEXITCODE -ne 0){throw "Failed to decode $name"}
    [ordered]@{number=$n;tag=$s[0].Name;sha256=(Digest $data)}
})
[ordered]@{files=$files;scripts=$scripts;prizes=$prizes;materials=$materials;journal=$journal} | ConvertTo-Json -Depth 7 | Set-Content -Encoding utf8 -LiteralPath (Join-Path $root 'original-mushrooms.json')

