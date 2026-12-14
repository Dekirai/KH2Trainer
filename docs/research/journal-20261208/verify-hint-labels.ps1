param(
    [string]$Game = 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-',
    [switch]$VerifyOnly
)
$ErrorActionPreference = 'Stop'
foreach ($lib in 'OpenKh.Egs','OpenKh.Kh2') {
    [void][Reflection.Assembly]::LoadFrom((Join-Path $Game "Modding/openkh/$lib.dll"))
}
function Digest([byte[]]$bytes) {
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
}
$names = @('15jigsaw.bin','msg/us/place.bin','msg/gr/place.bin','msg/us/sys.bar','msg/gr/sys.bar')
$wanted = @{}
$assets = @{}
foreach ($name in $names) {
    $md5 = [Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name))
    $wanted.Add([Convert]::ToHexString($md5),$name)
}
foreach ($hed in Get-ChildItem -LiteralPath (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $index = $hed.OpenRead()
    $pkg = [IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {
        foreach ($entry in [OpenKh.Egs.Hed]::Read($index)) {
            $name = $wanted[[Convert]::ToHexString($entry.MD5)]
            if (!$name) { continue }
            $pkg.Position = $entry.Offset
            $raw = [byte[]]::new($entry.DataLength)
            $pkg.ReadExactly($raw)
            $data = [OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
            if ($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $data)) { throw "Conflicting $name" }
            $assets[$name] = $data
        }
    } finally { $index.Dispose(); $pkg.Dispose() }
}
$hashes = [ordered]@{}
foreach ($name in $names) {
    if (!$assets.ContainsKey($name)) { throw "Retail archive lacks $name" }
    $hashes[$name] = Digest $assets[$name]
}
$places = @{}
$msgs = @{}
foreach ($lang in 'us','gr') {
    $places[$lang] = [OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($assets["msg/$lang/place.bin"],$false))
    $sys = @([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets["msg/$lang/sys.bar"],$false)) | Where-Object Name -eq sys)
    if ($sys.Length -ne 1) { throw "Expected one sys message table for $lang" }
    $dict = @{}
    foreach ($entry in [OpenKh.Kh2.Msg]::Read($sys[0].Stream)) { $dict.Add([int]$entry.Id,$entry.Data) }
    $msgs[$lang] = $dict
}
function Get-RoomName($lang,$code,$room) {
    $list = $places[$lang][$code]
    if ($null -eq $list -or $room -ge $list.Count) { throw "No place entry for $lang/$code/$room" }
    $rawId = [int]$list[$room].MessageId
    if (($rawId -band 0x8000) -eq 0) { throw "Room message is world-local for $lang/$code/$room" }
    $id = $rawId -band 0x7fff
    if (!$msgs[$lang].ContainsKey($id)) { throw "No room message $rawId ($lang/$code/$room)" }
    $text = [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText(
        [OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($msgs[$lang][$id]))
    $text = (($text -replace '\{:width [0-9]+\}', '') -replace '\s+', ' ').Trim()
    if (!$text -or $text.Contains('{')) { throw "Unexpected room name '$text' for $lang/$code/$room (ID $rawId)" }
    [pscustomobject]@{name=$text; message=$id; rawId=$rawId}
}
$layoutPath = Join-Path $PSScriptRoot 'puzzle-layout.json'
$layoutHash = (Get-FileHash -LiteralPath $layoutPath).Hash.ToLowerInvariant()
if ($layoutHash -ne '596df1800a7107d8d5bba07a17d901bd8dc6f4b437e4a01d9fc5364a2c0ce1eb') { throw 'Puzzle layout revision differs' }
$layout = Get-Content -LiteralPath $layoutPath -Raw | ConvertFrom-Json
$worldEntries = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'world-names.json') -Raw | ConvertFrom-Json
if ($worldEntries.Count -ne 19) { throw 'Expected existing world names' }
$codes = 'zz','es','tt','di','hb','bb','he','al','mu','po','lk','lm','dc','wi','nm','wm','ca','tr','eh'
$worlds = @{}
foreach ($w in $worldEntries) { $worlds.Add([int]$w.value,$w) }
$bin = $assets['15jigsaw.bin']
if ([BitConverter]::ToInt32($bin,0) -ne 2 -or [BitConverter]::ToInt32($bin,4) -ne 158 -or $layout.placements.Count -ne 158) { throw 'Puzzle placement count differs' }
$rows = @(for ($i=0; $i -lt 158; $i++) {
    $p = $layout.placements[$i]
    $off = 8+10*$i
    $fields = [ordered]@{image=$bin[$off]; part=$bin[$off+1]; message=[BitConverter]::ToUInt16($bin,$off+2);
        world=$bin[$off+4]; room=$bin[$off+5]; roomPlacementId=$bin[$off+6]; reservedByte=$bin[$off+7]; requiredStoryFlag=[BitConverter]::ToUInt16($bin,$off+8)}
    foreach ($key in $fields.Keys) { if ($p.$key -ne $fields[$key]) { throw "Placement $i differs at $key" } }
    $code = $codes[$p.world]
    $en = Get-RoomName 'us' $code $p.room
    $de = Get-RoomName 'gr' $code $p.room
    $w = $worlds[[int]$p.world]
    if (!$w.label -or !$w.i18n.de.label) { throw "Missing world $($p.world)" }
    [ordered]@{index=$i; image=$p.image; part=$p.part; world=$p.world; room=$p.room; roomPlacementId=$p.roomPlacementId;
        worldEn=$w.label; worldDe=$w.i18n.de.label; roomEn=$en.name; roomDe=$de.name; roomMessageEn=$en.message; roomMessageDe=$de.message}
})
$rooms = @($rows | ForEach-Object { "$($_.world)/$($_.room)" } | Sort-Object -Unique)
$activeWorlds = @($rows | ForEach-Object { $_.world } | Sort-Object -Unique)
if ($rows.Count -ne 158 -or $rooms.Count -ne 103 -or $activeWorlds.Count -ne 15) { throw 'Distinct physical places differ' }
$out = [ordered]@{layoutSha256=$layoutHash; retailFiles=$hashes;
    worldNamesSource='Arcana current_world_name'; uniqueRooms=$rooms.Count; worldCount=$activeWorlds.Count; placements=$rows}
$json = ($out | ConvertTo-Json -Depth 7).Replace("`r`n","`n") + "`n"
$path = Join-Path $PSScriptRoot 'puzzle-hint-labels.json'
if ($VerifyOnly) {
    if ([IO.File]::ReadAllText($path) -cne $json) { throw 'Generated puzzle hint labels differ from the saved evidence' }
} else {
    [IO.File]::WriteAllText($path,$json,[Text.UTF8Encoding]::new($false))
}
"158 bilingual labels from $($rooms.Count) physical rooms in $($activeWorlds.Count) worlds; SHA256 $((Get-FileHash -LiteralPath $path).Hash)"
