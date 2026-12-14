param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$TrainerSource,
    [string]$OpenKh=(Join-Path $Game 'Modding/openkh'),
    [string]$Output=(Join-Path $PSScriptRoot '../../../src/KH2Trainer.Core/Data/BattleBonuses.json'),
    [string]$Fixture=(Join-Path $PSScriptRoot '../../../tests/KH2Trainer.Bridge.Tests/BattleBonusFixture.inl')
)
$ErrorActionPreference='Stop'
function Check($value,$reason){if(!$value){throw $reason}}
function Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
foreach($lib in 'OpenKh.Egs','OpenKh.Kh2'){[void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$lib.dll"))}
$source=Join-Path $TrainerSource 'docs/research/drive-and-rescue-20261208/mickey-rescue-missions.json'
$index=(Get-Content -Raw -LiteralPath $source|ConvertFrom-Json).allUsDescriptors
Check ($index.Count -eq 303) 'Source name inventory changed.'
$names=@('00battle.bin','03system.bin','ard/us/eh21.ard','ard/gr/eh21.ard','msg/us/eh.bar','msg/gr/eh.bar','msg/us/jm.bar','msg/gr/jm.bar','msg/us/sys.bar','msg/gr/sys.bar','menu/us/jiminy.bar')
$worlds=@('al','bb','ca','dc','eh','hb','he','lk','mu','nm','tr','tt','wi')
foreach($group in $worlds|Where-Object {$_ -ne 'eh'}){foreach($lang in 'us','gr'){$names+="msg/$lang/$group.bar"}}
foreach($record in $index){foreach($lang in 'us','gr'){$names+="msn/$lang/$($record.name).bar"}}
$labels=@{}
foreach($line in Get-Content -LiteralPath (Join-Path $PSScriptRoot 'mission-labels.txt') -Encoding utf8){
    $key,$en,$de=$line.Split("`t")
    Check ($key -and $en -and $de -and !$labels.ContainsKey($key)) "Bad label $line"
    $labels[$key]=@($en,$de)
    foreach($lang in 'us','gr'){
        $ard="ard/$lang/$($key.Substring(0,4).ToLowerInvariant()).ard"
        if($ard -notin $names){$names+=$ard}
    }
}
$names+='msg/us/place.bin','msg/gr/place.bin'
$wanted=@{}
$assets=@{}
foreach($name in $names){$wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $idx=$hed.OpenRead();$pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try{
        foreach($row in [OpenKh.Egs.Hed]::Read($idx)){
            $name=$wanted[[Convert]::ToHexString($row.MD5)]
            if(!$name){continue}
            $pkg.Position=$row.Offset;$buf=[byte[]]::new($row.DataLength);$pkg.ReadExactly($buf)
            $bytes=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($buf,$false)).OriginalData
            if($assets.ContainsKey($name)){Check ((Sha $assets[$name]) -eq (Sha $bytes)) "Conflicting $name"}
            $assets[$name]=$bytes
        }
    }finally{$idx.Dispose();$pkg.Dispose()}
}
Check ($assets.Count -eq $names.Count) 'Missing required original archive.'
function Entries($name){[OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false))}
function Member($name,$entry){
    $matches=@(Entries $name|Where-Object Name -eq $entry)
    Check ($matches.Count -eq 1) "Missing or ambiguous $name/$entry"
    $matches[0].Stream
}
function Bytes($stream){
    $stream.Position=0;$b=[byte[]]::new($stream.Length);$stream.ReadExactly($b);return ,$b
}
function ReadUInt16($b,$i){[int][BitConverter]::ToUInt16($b,$i)}
$messages=@{}
foreach($lang in 'us','gr'){
    foreach($group in @("sys","jm")+$worlds){
        $map=@{}
        foreach($msg in [OpenKh.Kh2.Msg]::Read((Member "msg/$lang/$group.bar" $group))){$map[[int]$msg.Id]=$msg.Data}
        $messages["$lang/$group"]=$map
    }
}
function Caption($lang,$group,$id){
    $data=$messages["$lang/$group"][[int]$id -band 0x7fff]
    Check $data "Missing $lang/$group/$id"
    [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($data)) -replace '\{:width [0-9]+\}',''
}
$items=Bytes (Member '03system.bin' 'item')
$itemLookup=@{}
for($j=0;$j -lt [BitConverter]::ToInt32($items,4);$j++){
    $off=8+24*$j;$id=ReadUInt16 $items $off;$title=ReadUInt16 $items ($off+8)
    $itemLookup[$id]=$title
}
$bons=Bytes (Member '00battle.bin' 'bons')
$count=[BitConverter]::ToInt32($bons,4)
Check ($count -eq 179 -and $bons.Length -eq 8+16*$count) 'Unexpected BONS table.'
$rows=@(for($j=0;$j -lt $count;$j++){
    $off=8+16*$j
    $rewards=@(foreach($i in 8,10){
        $id=ReadUInt16 $bons ($off+$i)
        if($id){$title=$itemLookup[$id];Check $title "Unknown bonus item $id";[ordered]@{id=$id;title=$title;en=(Caption us sys $title);de=(Caption gr sys $title)}}
    })
    $char=[int]$bons[$off+1]
    $hp=[int]$bons[$off+2];$mp=[int]$bons[$off+3]
    $criticalHalf=$char -in 1,2,3,14
    [ordered]@{id=[int]$bons[$off];character=$char;maxHp=$hp;maxMp=$mp;criticalMaxHp=$(if($criticalHalf){$hp -shr 1}else{$hp});criticalMaxMp=$(if($criticalHalf){$mp -shr 1}else{$mp});drive=[int]$bons[$off+4];itemSlots=[int]$bons[$off+5];accessorySlots=[int]$bons[$off+6];armorSlots=[int]$bons[$off+7];items=$rewards}
})
$known=@($rows|ForEach-Object {$_.id}|Sort-Object -Unique)
$missions=@(foreach($rec in $index){
    $key=$rec.name
    $regional=@()
    foreach($lang in 'us','gr'){
        $a=@(Entries "msn/$lang/$key.bar"|Where-Object Type -eq List|Select-Object -First 1)
        Check ($a.Count -eq 1) "Missing descriptor $key $lang"
        $data=Bytes $a[0].Stream
        if($lang -eq 'us'){Check ((Sha $data) -eq $rec.descriptor.descriptorSha256) "Descriptor hash mismatch $key"}
        $regional+=,[int[]]@((ReadUInt16 $data 2),[int]$data[13],(ReadUInt16 $data 10))
    }
    Check ($regional[0][0] -eq $regional[1][0] -and $regional[0][1] -eq $regional[1][1]) "Different regional bonus $key"
    if($regional[0][1]){
        Check ($known -contains $regional[0][1]) "Unknown mission bonus $key"
        [ordered]@{archive=$key;mission=$regional[0][0];bonus=$regional[0][1];objectiveUS=$regional[0][2];objectiveDE=$regional[1][2]}
    }
})
Check ($labels.Count -eq 62 -and $missions.Count -eq 62) 'Unexpected number of missions.'
$places=@{}
foreach($lang in 'us','gr'){
    $places[$lang]=[OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($assets["msg/$lang/place.bin"],$false))
}
Check ((Caption us sys 20016).Trim() -eq 'Critical Mode' -and (Caption gr sys 20016).Trim() -eq 'Veteran') 'Critical difficulty label changed.'
foreach ($m in $missions){
    $g=$m.archive.Substring(0,2).ToLowerInvariant()
    Check ($labels.ContainsKey($m.archive)) "Missing label $($m.archive)"
    $m.en=$labels[$m.archive][0]
    $m.de=$labels[$m.archive][1]
    $area=$m.archive.Substring(0,4).ToLowerInvariant()
    $room=[int]$area.Substring(2,2)
    foreach($lang in 'us','gr'){
        $target='Mission 0x{0:X} "{1}"' -f $m.mission,$m.archive
        $programs=@([OpenKh.Kh2.Ard.AreaDataScript]::Read((Member "ard/$lang/$area.ard" 'btl'))|Where-Object {$_.ToString().Contains($target)})
        Check ($programs.Count -gt 0) "Missing battle script $target in $lang"
        $m["programs$($lang.ToUpperInvariant())"]=@($programs|ForEach-Object {$_.ProgramId})
        $m[$(if($lang -eq "us"){"roomEn"}else{"roomDe"})]=Caption $lang sys $places[$lang][$g][$room].MessageId
    }
    if($m.objectiveUS){[void](Caption us $g $m.objectiveUS)}
    if($m.objectiveDE){[void](Caption gr $g $m.objectiveDE)}
}
Check ((Sha $bons) -eq 'b850f82b211c6ac9953a46c3c30ab30fbbfbab513dcdb07ba1d4301f1ca733ae') 'Unexpected BONS content.'
$roxas=@($missions|Where-Object archive -eq 'EH21_MS101')
Check ($roxas.Count -eq 1 -and $roxas[0].bonus -eq 69 -and $roxas[0].mission -eq 239) 'Roxas descriptor differs.'
$reward=@($rows|Where-Object {$_.id -eq 69})
Check ($reward.Count -eq 1 -and $reward[0].character -eq 1 -and $reward[0].maxHp -eq 5 -and $reward[0].criticalMaxHp -eq 2) 'Roxas reward differs.'
Check ($reward[0].items.Count -eq 1 -and $reward[0].items[0].id -eq 539 -and $reward[0].items[0].de -eq 'Combomeister') 'Missing Combo Master.'
$questMethod=[OpenKh.Kh2.Jiminy.Ques].GetMethod('Read')
$questTarget=if(!$questMethod.IsStatic){[OpenKh.Kh2.Jiminy.Ques]::new()}
$q=@($questMethod.Invoke($questTarget,@((Member 'menu/us/jiminy.bar' 'ques')))|Where-Object Title -eq 0x4f43)
Check ($q.Count -eq 1 -and $q[0].ClearCondition -eq 0x484e) 'Journal fight not identified.'
$encounter=@(foreach($lang in 'us','gr'){
    $battles=@([OpenKh.Kh2.Ard.AreaDataScript]::Read((Member "ard/$lang/eh21.ard" 'btl')))
    foreach($prog in 65,99){
        $p=@($battles|Where-Object ProgramId -eq $prog)
        Check ($p.Count -eq 1 -and $p[0].ToString().Contains('Mission 0xEF "EH21_MS101"')) "Missing EH21/$prog in $lang"
    }
    $events=@([OpenKh.Kh2.Ard.AreaDataScript]::Read((Member "ard/$lang/eh21.ard" 'evt'))|Where-Object ProgramId -eq 99)
    Check ($events.Count -eq 1 -and $events[0].ToString().Contains('SetProgressFlag 0x484E')) 'Rematch flag missing'
    $title=Caption $lang jm 0x4f43
    Check ($title.Contains('Roxas')) 'Rematch journal caption missing.'
    $objId=if($lang -eq 'us'){$roxas[0].objectiveUS}else{$roxas[0].objectiveDE}
    [ordered]@{region=$lang;journal=$title;objective=(Caption $lang eh $objId);storyProgram=65;rematchProgram=99}
})
$exe=[IO.File]::ReadAllBytes((Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe'))
Check ((Sha $exe) -eq '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed') 'Different executable.'
$pe=[BitConverter]::ToInt32($exe,60);$sections=ReadUInt16 $exe ($pe+6);$table=$pe+24+(ReadUInt16 $exe ($pe+20))
$spans=Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'native-spans.json')|ConvertFrom-Json
foreach($span in $spans){
    $rva=[Convert]::ToInt32($span.rva.Substring(2),16);$ok=$false
    for($i=0;$i -lt $sections;$i++){
        $p=$table+$i*40;$va=[BitConverter]::ToInt32($exe,$p+12);$length=[BitConverter]::ToInt32($exe,$p+16)
        if($va -le $rva -and $rva+$span.size -le $va+$length){$start=[BitConverter]::ToInt32($exe,$p+20)+$rva-$va;$ok=[Convert]::ToHexString($exe,$start,$span.size) -eq $span.bytes;break}
    }
    Check $ok "IDA evidence differs at $($span.rva)"
}
$missionIds=@($missions|ForEach-Object {$_.bonus}|Sort-Object -Unique)
$report=[ordered]@{originalSha256=(Sha $exe);bonsMemberSha256=(Sha $bons);nativeSpans=$spans.Count;regionalDescriptors=$index.Count*2;rewardRows=$rows.Count;uniqueBonusIds=$known.Count;descriptorsWithBonus=$missions.Count;uniqueMissionBonusIds=$missionIds.Count;separateUnmappedBonsIds=@($known|Where-Object {$_ -notin $missionIds});roxas=$encounter;missions=$missions;rows=$rows}
$utf8=[Text.UTF8Encoding]::new($false)
$parts=@('// Generated by verify-battle-bonus.ps1 for synthetic observations of the original Steam reward table.')
foreach($s in $spans|Where-Object {$_.rva -in '0x3a41f7','0x3edca0','0x3edfc7','0x3edc70'}){
    $bytes=[Convert]::FromHexString($s.bytes)
    $parts+="{const BYTE code[]={"+($bytes -join ',')+"};memcpy(&At<BYTE>($($s.rva)),code,sizeof code);}"
}
$parts+='const BYTE table[]={'
for($i=0;$i -lt $bons.Length;$i+=32){$parts+=($bons[$i..([Math]::Min($i+31,$bons.Length-1))] -join ',')+','}
$parts+='};'
$parts+='static_assert(sizeof table==battle_bonus::TableBytes);'
$parts+='memcpy(&At<BYTE>(tableRva),table,sizeof table);'
[IO.File]::WriteAllText($Fixture,($parts -join "`n")+"`n",$utf8)
[IO.File]::WriteAllText($Output,((ConvertTo-Json -Depth 7 -InputObject $report).Replace("`r`n","`n"))+"`n",$utf8)
"Verified $($report.regionalDescriptors) localized descriptors, $($report.descriptorsWithBonus) mission bonus links, $($report.uniqueMissionBonusIds)/$($report.uniqueBonusIds) distinct BONS ids, $($report.rewardRows) character rows, $($report.nativeSpans) native spans."

