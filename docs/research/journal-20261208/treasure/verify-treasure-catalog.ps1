param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-',[string]$NameResource)
$ErrorActionPreference='Stop'
$openKh=Join-Path $Game 'Modding/openkh'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
$names=@('03system.bin','msg/gr/place.bin','msg/us/place.bin','menu/us/jiminy.bar','msg/us/jm.bar','msg/us/sys.bar','msg/gr/jm.bar','msg/gr/sys.bar')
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
$worldReader=[OpenKh.Kh2.Jiminy.Worl].GetMethod('Read')
$worldSource=Entry 'menu/us/jiminy.bar' 'worl'
$worldRows=$worldReader.Invoke($(if(!$worldReader.IsStatic){[OpenKh.Kh2.Jiminy.Worl]::new()}),@($worldSource))
$tr=[OpenKh.Kh2.SystemData.Trsr]::Read((Entry '03system.bin' 'trsr'))
$seenIndex=@{}; $seenRoom=@{}
$chests=@(foreach($row in $tr){
    if($row.Type -ne 'Chest') { if($row.Type -ne 'Event' -or $row.OverallChestIndex -ne 0){throw 'Unexpected event row'};continue }
    $world=[int]$row.World;$room=[int]$row.Room;$index=[int]$row.OverallChestIndex
    $location="$world/$room/$($row.RoomChestIndex)"
    if($seenRoom.ContainsKey($location) -or $index -lt 1 -or $index -gt 411 -or $seenIndex.ContainsKey($index)){throw "Invalid chest $index"}
    $seenIndex[$index]=$true; $seenRoom[$location]=$true
    $itemMessage=$itemMessages[[int]$row.ItemId]
    if(!$itemMessage){throw "Missing item name $($row.ItemId)"}
    $name=[ordered]@{};foreach($lang in 'us','gr'){
        $place=$places[$lang][$worldCodes[$world]][$room]
        if(!$place){throw "Missing $lang place $location"}
        $roomName=Label $lang sys $place.MessageId; $itemName=Label $lang sys $itemMessage
        if(!$roomName -or !$itemName){throw "Missing localized $lang $location or item $($row.ItemId)"}
        $name[$lang]=[ordered]@{room=$roomName;item=$itemName}
    }
    [ordered]@{id=[int]$row.Id;world=$world;room=$room;roomChestIndex=[int]$row.RoomChestIndex;openedBit=$index;item=[int]$row.ItemId;
        eventFlag=[int]$row.EventId;journalEligible=(($row.EventId -band 0xf7ff) -ne 0);name=$name}
})
$groups=@(foreach($world in ($chests.world | Sort-Object -Unique)){
    $w=@($worldRows|Where-Object Id -eq $journalOrder[$world])
    if($w.Count -ne 1 -or $w[0].Name -ne $worldCodes[$world]){throw "Unknown journal group for $world"}
    $rows=@($chests|Where-Object world -eq $world)
    $alternate=$null
    if($w[0].TextTitle2){$alternate=[ordered]@{storyFlag=[int]$w[0].StoryFlag2;nameEn=Label us jm $w[0].TextTitle2;nameDe=Label gr jm $w[0].TextTitle2}}
    [ordered]@{world=$world;code=$worldCodes[$world];journalWorld=$journalOrder[$world];nameEn=Label us jm $w[0].TextTitle;nameDe=Label gr jm $w[0].TextTitle;
        alternate=$alternate;physical=$rows.Count;journalMax=@($rows|Where-Object journalEligible).Count}
})
if($tr.Count -ne 430 -or $chests.Count -ne 317 -or @($chests|Where-Object journalEligible).Count -ne 301){throw 'Original chest population changed'}
if ($NameResource) {
    $items = [ordered]@{}
    foreach ($id in ($itemMessages.Keys | Sort-Object)) {
        $message = $itemMessages[$id]
        $en = Label us sys $message
        $de = Label gr sys $message
        if ($en -and $de) { $items[[string]$id] = [ordered]@{en=$en;de=$de} }
    }
    $worlds = [ordered]@{}
    foreach ($group in $groups) {
        $worlds[[string]$group.world] = [ordered]@{en=$group.nameEn;de=$group.nameDe;alternateEn=$group.alternate.nameEn;alternateDe=$group.alternate.nameDe}
    }
    $locations = [ordered]@{}
    foreach ($chest in ($chests | Sort-Object { [int]$_.openedBit })) {
        $locations[[string]$chest.openedBit] = [ordered]@{world=$chest.world;room=$chest.room;en=$chest.name.us.room;de=$chest.name.gr.room}
    }
    $data = [ordered]@{worlds=$worlds;locations=$locations;items=$items}
    [IO.File]::WriteAllText($NameResource, ($data | ConvertTo-Json -Depth 6 -Compress), [Text.UTF8Encoding]::new($false))
}
[ordered]@{resources=@($names|ForEach-Object{[ordered]@{name=$_;sha256=(Digest $assets[$_])}});rows=$tr.Count;eventRows=$tr.Count-$chests.Count;physicalChests=$chests.Count;
    maxJournalChests=301;globalRevealFlag=0x4837;worlds=$groups;chests=$chests} | ConvertTo-Json -Depth 7
