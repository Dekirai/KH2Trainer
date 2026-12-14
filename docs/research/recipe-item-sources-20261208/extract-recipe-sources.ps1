param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-', [string]$OutputDir=$PSScriptRoot)
$ErrorActionPreference='Stop'
$openKh=Join-Path $Game 'Modding/openkh'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
$names=@('03system.bin','msg/gr/place.bin','msg/us/place.bin','menu/us/jiminy.bar','msg/us/jm.bar','msg/us/sys.bar','msg/gr/jm.bar','msg/gr/sys.bar')
$names+=@('15jigsaw.bin','07localset.bin','menu/us/mixdata.bar','menu/gr/mixdata.bar','menu/gr/jiminy.bar')
$eventRooms=@('al15','tt04','he10','ca08','ca16','bb03','hb32','hb33','hb34','hb38')
foreach($local in 'us','gr'){foreach($roomCode in $eventRooms){$names+="ard/$local/$roomCode.ard"}}
$wanted=@{}; $assets=@{}
foreach($name in $names) { $wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name }
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $idx=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try { foreach($row in [OpenKh.Egs.Hed]::Read($idx)) {
        $name=$wanted[[Convert]::ToHexString($row.MD5)]
        if (!$name) { continue }
        $pkg.Position=$row.Offset; $raw=[byte[]]::new($row.DataLength); $pkg.ReadExactly($raw)
        $file=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
        if ($assets.ContainsKey($name) -and (Digest $file) -ne (Digest $assets[$name])) { throw "Conflicting $name" }
        $assets[$name]=$file
    } } finally { $idx.Dispose(); $pkg.Dispose() }
}
foreach($name in $names){ if (!$assets.ContainsKey($name)){throw "Missing $name"} }
function Entry($name,$entry) {
    $match=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false)) | Where-Object Name -eq $entry)
    if ($match.Count -ne 1) { throw "Ambiguous $name/$entry" }; $match[0].Stream
}
$msgs=@{}
foreach($lang in 'us','gr'){foreach($tbl in 'jm','sys'){
    $m=@{}; foreach($r in [OpenKh.Kh2.Msg]::Read((Entry "msg/$lang/$tbl.bar" $tbl))){$m[[int]$r.Id]=$r.Data}
    $msgs["$lang/$tbl"]=$m
}}
function Label($lang,$tbl,[int]$id) {
    $bytes=$msgs["$lang/$tbl"][$id -band 0x7fff]
    if ($null -eq $bytes) { return }
    $decoded=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($bytes))
    # KH2 applies these commands to glyph width. Desktop and OBS use plain text.
    $display=$decoded -creplace '\{:width [0-9]+\}',''
    if ($display -match '[{}\p{Cc}]') { throw "Unhandled game control in $lang/$tbl message $id" }
    $display
}
$worldCodes=@('zz','es','tt','di','hb','bb','he','al','mu','po','lk','lm','dc','wi','nm','wm','ca','tr','eh')
$journalOrder=@(-1,3,0,-1,1,2,3,4,5,6,7,8,9,10,11,-1,12,13,14)
$inputStream=[IO.MemoryStream]::new()
(Entry '03system.bin' 'item').CopyTo($inputStream); $itemData=$inputStream.ToArray();$inputStream.Dispose()
$itemMessages=@{}
for($i=0;$i -lt [BitConverter]::ToInt32($itemData,4);$i++) {
    $pos=8+24*$i; $itemMessages[[int][BitConverter]::ToUInt16($itemData,$pos)]=[int][BitConverter]::ToUInt16($itemData,$pos+8)
}
$places=@{}; foreach($lang in 'us','gr'){$places[$lang]=[OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($assets["msg/$lang/place.bin"],$false))}

function Require($condition,$why) { if (!$condition){ throw $why } }
function RawEntry($name,$tag){$ms=[IO.MemoryStream]::new();(Entry $name $tag).CopyTo($ms); return ,$ms.ToArray()}
function Room([int]$world,[int]$number) {
    $code=$worldCodes[$world]
    $en=Label us sys ($places.us[$code][$number].MessageId)
    $de=Label gr sys ($places.gr[$code][$number].MessageId)
    Require ($en -and $de) "Missing place $code $number"
    [ordered]@{World=$world;Room=$number;En=$en;De=$de}
}
function Program($asset,$part,$id,$lang) {
    $records=@([OpenKh.Kh2.Ard.AreaDataScript]::Read((Entry "ard/$lang/$asset.ard" $part))|Where-Object ProgramId -eq $id)
    Require ($records.Count -eq 1) "Missing $lang/$asset/$part/$id"
    $records[0].ToString()
}
function Confirm($text,$clause) {Require ($text.Contains($clause)) "Program missing '$clause'" }
$proof=[Collections.Generic.List[object]]::new()
foreach($tag in 'puzz','ques'){Require ((Digest (RawEntry 'menu/us/jiminy.bar' $tag)) -eq (Digest (RawEntry 'menu/gr/jiminy.bar' $tag))) "US/GR Jiminy $tag mismatch"}
Require ((Digest (RawEntry 'menu/us/mixdata.bar' reci)) -eq (Digest (RawEntry 'menu/gr/mixdata.bar' reci))) 'Recipe table changes by locale'
$recipes=[OpenKh.Kh2.Mixdata.ReciLP]::Read((Entry 'menu/us/mixdata.bar' reci))
$treasures=[OpenKh.Kh2.SystemData.Trsr]::Read((Entry '03system.bin' trsr))
$puzz=RawEntry 'menu/us/jiminy.bar' puzz
$placements=$assets['15jigsaw.bin']
Require ($puzz.Length -eq 112 -and [BitConverter]::ToInt32($puzz,8) -eq 6 -and $placements.Length -ge 1588 -and [BitConverter]::ToInt32($placements,4) -eq 158) 'Puzzle schema'
$questsReader=[OpenKh.Kh2.Jiminy.Ques].GetMethod('Read')
$quests=$questsReader.Invoke($(if(!$questsReader.IsStatic){[OpenKh.Kh2.Jiminy.Ques]::new()}),@((Entry 'menu/us/jiminy.bar' ques)))
$localSets=[OpenKh.Kh2.Localset]::Read((@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets['07localset.bin'],$false)))[4].Stream))
# treasure id, entry world/room/script, local set to arena, arena, mission set, reward set,
# first-clear flag, named rematch set, rematch journal flag, same mission, boss name
$routes=@(
    @(544,7,15,19,120,'hb32',115,121,0x109B,146,0x10B0,'HB32_FM_VEX','Vexen'),
    @(545,2,4,2,122,'hb33',142,123,0x109C,147,0x10B1,'HB33_FM_LEX','Lexaeus'),
    @(546,6,10,5,124,'hb34',151,125,0x109E,152,0x10B2,'HB34_FM_ZEX','Zexion'),
    @(547,16,8,5,128,'hb33',143,129,0x109D,148,0x10B8,'HB33_FM_LAR','Larxene'),
    @(547,16,16,1,153,'hb33',155,154,0x109D,148,0x10B8,'HB33_FM_LAR','Larxene'),
    @(548,5,3,3,126,'hb38',145,127,0x109F,150,0x10B7,'HB38_FM_MAR','Marluxia')
)
$rows=@(for($i=0;$i -lt $recipes.Count;$i++){
    $r=$recipes[$i];if([int]$r.Unlock -ne 0){continue}
    $id=[int]$r.Id
    $row=[ordered]@{Ordinal=$i;Id=$id;En=(Label us sys $itemMessages[$id]);De=(Label gr sys $itemMessages[$id]);ProductEn=(Label us sys $itemMessages[[int]$r.Item]);ProductDe=(Label gr sys $itemMessages[[int]$r.Item]);Kind='';Places=@();SourceEn='';SourceDe=''}
    $tr=@($treasures | Where-Object ItemId -eq $id)
    $pictures=@(for($p=0;$p -lt 6;$p++){if([BitConverter]::ToUInt16($puzz,(16+16*$p+4)) -eq $id){$p}})
    Require (($pictures.Count+$tr.Count) -eq 1) "Expected exactly one registered source for $id"
    if($pictures.Count) {
        $p=$pictures[0];$pos=16+16*$p;$row.Kind='puzzle'
        $msg=[BitConverter]::ToUInt16($puzz,$pos+2)
        $row.SourceEn=(Label us jm $msg).Trim('"');$row.SourceDe=(Label gr jm $msg).Trim('"')
        $parts=@( $(for($j=0;$j -lt 158;$j++) {if($placements[8+$j*10] -eq $p){[int]$placements[9+$j*10]}}) | Sort-Object -Unique)
        Require ($p -eq 2 -and $puzz[$pos] -eq 2 -and ($puzz[$pos+1] -band 15) -eq 0 -and ($parts -join ',') -eq '0,1,2,3,4,5,6,7,8,9,10,11') 'Unique 12-piece puzzle'
        $proof.Add([ordered]@{item=$id;kind='puzzle';picture=$p;text=$msg;parts=$parts})
    } elseif($tr[0].Type -eq 'Chest') {
        $t=$tr[0];$row.Kind='chest';$row.Places=@(Room $t.World $t.Room)
        $proof.Add([ordered]@{item=$id;kind='chest';treasure=[int]$t.Id;world=[int]$t.World;room=[int]$t.Room;roomIndex=[int]$t.RoomChestIndex;openedBit=[int]$t.OverallChestIndex})
    } else {
        $t=$tr[0];Require ($t.Type -eq 'Event' -and [int]$t.OverallChestIndex -eq 0) "Invalid event $id"
        $paths=@($routes | Where-Object {$_[0] -eq $t.Id});Require ($paths.Count -in 1,2) "Missing $id event"
        $row.Kind='silhouette'
        foreach($path in $paths) {
            $tid,$wid,$room,$entryId,$intro,$arena,$battle,$grant,$firstFlag,$again,$namedFlag,$mission,$boss=$path
            $code=$worldCodes[$wid];$entryArea='{0}{1:D2}' -f $code,$room
            $description=@($quests | Where-Object ClearCondition -eq $firstFlag);$named=@($quests | Where-Object ClearCondition -eq $namedFlag)
            Require ($description.Count -eq 1 -and $named.Count -eq 1) 'Ambiguous journal quest linkage'
            foreach($lang in 'us','gr'){
                $target=if($lang -eq 'us'){'Inspect the Absent Silhouette'}else{'Die Abwesende Silhouette untersuchen'}
                Require ((Label $lang jm $description[0].Title) -eq $target -and (Label $lang jm $named[0].Title).Contains($boss)) "Unconfirmed journal name for $mission"
                $introText=Program $entryArea evt $entryId $lang
                Confirm $introText 'AreaSettings 161 -1'; Confirm $introText "World HB Area 0 Entrance 0 LocalSet $intro "
                Confirm (Program $arena evt $intro $lang) "World HB Area 0 Entrance 0 LocalSet $battle "
                foreach($sid in $intro,$battle,$grant,$again){
                    $mapped=@($localSets|Where-Object ProgramId -eq $sid)
                    Require ($mapped.Count -eq 1 -and $mapped[0].MapNumber -eq [int]($arena.Substring(2))) "Unexpected HB local set $sid"
                }
                $fight=Program $arena btl $battle $lang;$rematch=Program $arena btl $again $lang
                Confirm $fight $mission;Confirm $rematch $mission;Confirm $rematch 'BattleLevel 99'
                $end=Program $arena evt $battle $lang;Confirm $end 'AreaSettings 16 -1';Confirm $end ('SetProgressFlag 0x{0:X}' -f $firstFlag)
                Confirm $end "World HB Area 0 Entrance 0 LocalSet $grant "
                Confirm (Program $arena evt $again $lang) ('SetProgressFlag 0x{0:X}' -f $namedFlag)
                $gift=Program $arena evt $grant $lang
                Confirm $gift ('SetInventory {0} {1}' -f $tid,($tid+5));Confirm $gift "World $($code.ToUpperInvariant()) Area $room Entrance 21 "
            }
            $row.SourceEn=$boss;$row.SourceDe=$boss;$row.Places+=@(Room $wid $room)
            $proof.Add([ordered]@{item=$id;kind='silhouette';entryArea=$entryArea;entryProgram=$entryId;intro=$intro;arena=$arena;mission=$mission;battle=$battle;firstFlag=$firstFlag;grant=$grant;treasure=$tid;namedRematch=$again;namedFlag=$namedFlag;boss=$boss})
        }
    }
    $row
})
Require ($recipes.Count -eq 30 -and $rows.Count -eq 16 -and @($rows|Where-Object Kind -eq chest).Count -eq 10 -and @($rows|Where-Object Kind -eq silhouette).Count -eq 5) 'Original source counts changed'
[IO.Directory]::CreateDirectory($OutputDir) | Out-Null
$rows | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $OutputDir 'RecipeSources.json') -Encoding utf8
$exe=[IO.File]::ReadAllBytes((Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe'))
$exeHash=Digest $exe
Require ($exeHash -eq '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed') 'Different Steam executable'
$pe=[BitConverter]::ToInt32($exe,60)
$table=$pe+24+[BitConverter]::ToUInt16($exe,$pe+20)
foreach($span in (Get-Content -Raw (Join-Path $PSScriptRoot 'recipe-event-code.json') | ConvertFrom-Json)) {
    $spanSize=$span.hex.Length/2; $matched=$false
    for($section=0;$section -lt [BitConverter]::ToUInt16($exe,$pe+6);$section++) {
        $p=$table+40*$section; $va=[BitConverter]::ToInt32($exe,$p+12); $length=[BitConverter]::ToInt32($exe,$p+16)
        if($span.rva -lt $va -or $span.rva+$spanSize -gt $va+$length){continue}
        $raw=$span.rva-$va+[BitConverter]::ToInt32($exe,$p+20)
        $matched=([Convert]::ToHexString([byte[]]$exe[$raw..($raw+$spanSize-1)]) -eq $span.hex);break
    }
    Require $matched ('IDA span differs at RVA 0x{0:X}' -f $span.rva)
}
[ordered]@{executableSha256=$exeHash;sources=@($names|ForEach-Object{[ordered]@{name=$_;sha256=(Digest $assets[$_])}});routes=$proof}|ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $OutputDir 'recipe-source-proof.json') -Encoding utf8
"Confirmed $($rows.Count) recipes, $($proof.Count) physical chest, puzzle, or mission routes from $($names.Count) original archives."



