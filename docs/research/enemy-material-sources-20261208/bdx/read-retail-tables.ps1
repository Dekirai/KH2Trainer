param([Parameter(Mandatory)][string]$Game, [Parameter(Mandatory)][string]$OpenKh, [Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
$root=[IO.Directory]::CreateDirectory($Output).FullName

foreach($asm in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$asm.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
$names=@('00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar','menu/us/jiminy.bar','menu/gr/jiminy.bar','msg/us/jm.bar','msg/gr/jm.bar','obj/M_EX590.mdlx')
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
$msgs=@{}
foreach($lang in 'us','gr'){
    $idx=@{};foreach($r in [OpenKh.Kh2.Msg]::Read((Member "msg/$lang/sys.bar" 'sys'))){$idx[[int]$r.Id]=$r.Data}
    $msgs[$lang]=$idx
}
function ItemName($lang,$id) {
    $a=$msgs[$lang][[int]($id -band 0x7fff)]
    $s=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($a))
    if(!$s){throw "Unexpected material label $id"}
    $s
}
$rows=@(foreach($row in $pr|Sort-Object Id){
    $items=@(foreach($slot in 1..3){
        $id=[int]$row."Item$slot"
        $pct=[int]$row."Item${slot}Percentage"
        if($id -gt 0){[ordered]@{slot=$slot;id=$id;pct=$pct;en=(ItemName us $itemNames[$id]);de=(ItemName gr $itemNames[$id])}}
    })
    [ordered]@{row=[int]$row.Id;items=$items}
})
[ordered]@{files=$files;rows=$rows;rawPrztSha256=(Digest ((Member '00battle.bin' 'przt').ToArray()))} |ConvertTo-Json -Depth 7|Set-Content -LiteralPath (Join-Path $root 'prizes-retail.json') -Encoding utf8
"Read $($rows.Count) retail prize rows"
$langData=@{}
foreach($lang in 'us','gr'){
    $names=@{}
    foreach($r in [OpenKh.Kh2.Msg]::Read((Member "msg/$lang/jm.bar" 'jm'))){$names[[int]$r.Id]=$r.Data}
    $list=@(foreach($c in [OpenKh.Kh2.Jiminy.Char]::Read((Member "menu/$lang/jiminy.bar" 'char'))){
        $id=[int]$c.Title -band 32767
        $data=$names[$id]
        if($data){$name=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($data))}else{$name=$null}
        [ordered]@{objectId=[int]$c.ObjectId;journalId=[int]$c.Id;titleMessage=$id;name=$name}
    })
    $langData[$lang]=$list
}
[ordered]@{files=$files;languages=$langData} |ConvertTo-Json -Depth 7|Set-Content -LiteralPath (Join-Path $root 'journal-names.json') -Encoding utf8

$m=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets['obj/M_EX590.mdlx'],$false)) | Where-Object Type -eq ModelCollision)
if($m.Count -ne 1){throw 'Ambiguous vendor collision table'}
$coll=[OpenKh.Kh2.ModelCollision]::new($m[0].Stream)
$commands=@{}
foreach($r in [OpenKh.Kh2.SystemData.Cmd]::Read((Member '03system.bin' 'cmd'))){$commands[[int]$r.Id]=$r}
$links=@(foreach($c in $coll.EntryList |Where-Object Type -eq REACTION|Sort-Object Group){
    $id=[int]$c.Argument; $row=$commands[$id]
    if($row.Argument -ne $id -or $row.Execute -ne $id){throw 'Inconsistent reaction command'}
    [ordered]@{group=[int]$c.Group;cmd=$id;execute=[int]$row.Execute;message=[int]$row.MessageId;en=(ItemName us ([int]$row.MessageId));de=(ItemName gr ([int]$row.MessageId))}
})
if(($links.group -join ',') -ne '3,4,5,6' -or ($links.cmd -join ',') -ne '629,630,631,632'){throw 'Unexpected vendor link table'}
[ordered]@{modelSha256=(Digest $assets['obj/M_EX590.mdlx']);cmdSha256=(Digest ((Member '03system.bin' 'cmd').ToArray()));groups=$links} |ConvertTo-Json -Depth 7|Set-Content -LiteralPath (Join-Path $root 'vendor-reactions.json') -Encoding utf8
