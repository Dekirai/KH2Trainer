param([Parameter(Mandatory=$true)][string]$Game)
$ErrorActionPreference='Stop'
$tools=Join-Path $Game 'Modding/openkh'
foreach($lib in 'OpenKh.Egs','OpenKh.Kh2'){ [void][Reflection.Assembly]::LoadFrom((Join-Path $tools "$lib.dll")) }
$names=@('00progress.bin','07localset.bin','00objentry.bin','ard/us/eh03.ard','ard/us/eh21.ard','ard/us/tt14.ard','ard/us/tt08.ard',
    'msn/us/EH21_MS101.bar','menu/us/jiminy.bar','msg/us/eh.bar','msg/gr/eh.bar','msg/us/jm.bar','msg/gr/jm.bar')
function Assert($truth,[string]$message){if(!$truth){throw $message}}
function Digest([byte[]]$data){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant()}
$wanted=@{}; $assets=@{}
foreach($name in $names){$wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $index=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try{
        foreach($row in [OpenKh.Egs.Hed]::Read($index)){
            $name=$wanted[[Convert]::ToHexString($row.MD5)];if(!$name){continue}
            $pkg.Position=$row.Offset;$buf=[byte[]]::new($row.DataLength);$pkg.ReadExactly($buf)
            $content=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($buf,$false)).OriginalData
            if($assets.ContainsKey($name)){Assert ((Digest $assets[$name]) -eq (Digest $content)) "Duplicate conflict: $name"}
            $assets[$name]=$content
        }
    }finally{$index.Dispose();$pkg.Dispose()}
}
foreach($name in $names){Assert $assets.ContainsKey($name) "Missing $name"}
function Entries($name){[OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false))}
function Program($room,$part,$id){
    $e=@(Entries "ard/us/$room.ard"|Where-Object {$_.Type -eq 'AreaDataScript' -and $_.Name -eq $part})
    Assert ($e.Count -eq 1) "Expected one $part in $room"
    $p=@([OpenKh.Kh2.Ard.AreaDataScript]::Read($e[0].Stream)|Where-Object ProgramId -eq $id)
    Assert ($p.Count -eq 1) "Missing or ambiguous program $id $part $room"
    $p[0].ToString()
}
function ConfirmProgram($room,$part,$id,[string[]]$need){
    $body=Program $room $part $id
    foreach($line in $need){Assert $body.Contains($line) "Missing '$line' in $room $part $id"}
    [ordered]@{room=$room;section=$part;program=$id;commands=$need}
}
$programs=@(
    ConfirmProgram 'eh03' 'evt' 1 @('SetProgressFlag 0x4806','SetJump Type 2 World EH Area 0 Entrance 0 LocalSet 65')
    ConfirmProgram 'eh21' 'btl' 65 @('Mission 0xEF "EH21_MS101"','Spawn "b_40"')
    ConfirmProgram 'eh21' 'evt' 65 @('AreaSettings 16 -1','SetJump Type 1 World EH Area 21 Entrance 0 LocalSet 0')
    ConfirmProgram 'eh21' 'evt' 1 @('SetProgressFlag 0x4807','SetEvent "103a"','SetJump Type 2 World TT Area 0 Entrance 0 LocalSet 214')
    ConfirmProgram 'tt14' 'evt' 214 @('SetEvent "051"','SetJump Type 2 World TT Area 0 Entrance 0 LocalSet 216')
    ConfirmProgram 'tt08' 'evt' 216 @('SetEvent "053"','SetJump Type 2 World EH Area 0 Entrance 0 LocalSet 121')
    ConfirmProgram 'eh21' 'evt' 121 @('SetEvent "103b"','SetJump Type 1 World EH Area 3 Entrance 0 LocalSet 0')
    ConfirmProgram 'eh03' 'evt' 2 @('SetProgressFlag 0x4809','SetEvent "105"','SetJump Type 1 World EH Area 3 Entrance 50','SetInventory 277 532')
    ConfirmProgram 'eh21' 'btl' 99 @('Mission 0xEF "EH21_MS101"','Spawn "b_80"','BattleLevel 99')
    ConfirmProgram 'eh21' 'evt' 99 @('SetProgressFlag 0x484E')
)
$lt=@(Entries '07localset.bin')
$localSets=@(foreach($mapping in @(@(18,65,21),@(2,214,14),@(2,216,8),@(18,121,21),@(18,99,21))){
    $stream=$lt[$mapping[0]].Stream;$stream.Position=0
    $row=@([OpenKh.Kh2.Localset]::Read($stream)|Where-Object ProgramId -eq $mapping[1])
    Assert ($row.Count -eq 1 -and $row[0].MapNumber -eq $mapping[2]) 'Local set route disagrees'
    [ordered]@{world=$mapping[0];program=$mapping[1];room=$mapping[2]}
})
$progress=@(Entries '00progress.bin'|Where-Object Type -eq List)
Assert ($progress[18].Name -eq 'eh') 'World 18 must refer to EH'
$eh=$progress[18].Stream.ToArray()
$records=@{}
foreach($v in @(@(6,'01080300FFFFFFFF00001500FFFFFFFF01000000'),@(7,'01080300FFFFFFFF02001500FFFFFFFF00000000'),@(9,'01080300FFFFFFFF00000400FFFFFFFF01000C0142480000'))){
    $from=[BitConverter]::ToUInt16($eh,2*$v[0]);$hex=$v[1];$size=$hex.Length/2
    $got=[Convert]::ToHexString($eh[$from..($from+$size-1)])
    Assert ($got -eq $hex) "Changed progress record $($v[0]): $got"
    $records[[string]$v[0]]=[ordered]@{offset=$from;hex=$got}
}
$objects=@([OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($assets['00objentry.bin'],$false))|Where-Object ObjectId -eq 2385)
Assert ($objects.Count -eq 1 -and $objects[0].ModelName -eq 'B_EX390') 'Actor 2385 no longer identifies B_EX390'
$spawns=@(foreach($target in 'b_40','b_80'){
    $e=@(Entries 'ard/us/eh21.ard'|Where-Object {$_.Type -eq 'AreaDataSpawn' -and $_.Name -eq $target})
    $ids=@([OpenKh.Kh2.Ard.SpawnPoint]::Read($e[0].Stream).Entities.ObjectId)
    Assert ($e.Count -eq 1 -and ($ids -contains 2385) -and (@($ids | Sort-Object -Unique) -join ',') -eq '566,567,568,2385') 'Unexpected actor roster'
    [ordered]@{set=$target;ids=$ids}
})
$descriptor=(Entries 'msn/us/EH21_MS101.bar'|Where-Object Type -eq List).Stream.ToArray()
Assert ($descriptor.Length -eq 48 -and [BitConverter]::ToUInt16($descriptor,2) -eq 239 -and [BitConverter]::ToUInt16($descriptor,10) -eq 0x5045) 'Unexpected mission'
$q=(Entries 'menu/us/jiminy.bar'|Where-Object Name -eq ques).Stream
$method=[OpenKh.Kh2.Jiminy.Ques].GetMethod('Read')
$quest=@($method.Invoke($(if(!$method.IsStatic){[OpenKh.Kh2.Jiminy.Ques]::new()}),@($q))|Where-Object Title -eq 0x4F43)
Assert ($quest.Count -eq 1 -and $quest[0].ClearCondition -eq 0x484e) 'Journal rematch link is ambiguous or missing'
function Message($language,$group,$id){
    $e=Entries "msg/$language/$group.bar"|Where-Object Name -eq $group
    $m=@([OpenKh.Kh2.Msg]::Read($e.Stream)|Where-Object Id -eq $id)
    Assert ($m.Count -eq 1) 'Expected exactly one message'
    [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($m[0].Data))
}
$labels=@(foreach($lang in 'us','gr'){
    $text=Message $lang 'jm' 0x4f43; Assert $text.Contains('Roxas') 'Rematch is not named'
    [ordered]@{language=$lang;rematch=$text;objective=(Message $lang 'eh' 0x5045).Split("`n")[0].Trim()}
})
$exe=[IO.File]::ReadAllBytes((Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe'))
Assert ((Digest $exe) -eq '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed') 'Different executable'
$spans=Get-Content -Raw (Join-Path $PSScriptRoot 'final-story-native.json')|ConvertFrom-Json
$pe=[BitConverter]::ToInt32($exe,60);$sections=[BitConverter]::ToUInt16($exe,$pe+6);$table=$pe+24+[BitConverter]::ToUInt16($exe,$pe+20)
foreach($s in $spans){
    $rva=[Convert]::ToInt32($s.rva.Substring(2),16);$ok=$false
    for($i=0;$i -lt $sections;$i++) {
        $p=$table+$i*40;$va=[BitConverter]::ToInt32($exe,$p+12);$length=[BitConverter]::ToInt32($exe,$p+16)
        if($va -le $rva -and $rva+$s.size -le $va+$length){$start=[BitConverter]::ToInt32($exe,$p+20)+$rva-$va;$ok=(Digest ([byte[]]$exe[$start..($start+$s.size-1)])) -eq $s.sha256;break}
    }
    Assert $ok "IDA evidence differs at $($s.rva)"
}
[ordered]@{resources=@($names|ForEach-Object{[ordered]@{name=$_;sha256=(Digest $assets[$_])}});originalCodeSpans=$spans.Count;programs=$programs;localSets=$localSets;progressRecords=$records;spawns=$spawns;missionId=239;actorObject=2385;journalTitleId=0x4f43;journalClearFlag=0x484e;labels=$labels} | ConvertTo-Json -Depth 7
