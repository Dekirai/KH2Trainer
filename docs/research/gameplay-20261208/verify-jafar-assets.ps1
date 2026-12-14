param([string]$Game = 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
$ErrorActionPreference = 'Stop'
$openKh = Join-Path $Game 'Modding/openkh'
foreach ($dll in 'OpenKh.Egs','OpenKh.Kh2','OpenKh.Command.Bdxio') {
    [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll"))
}
$rooms = @(0..15 | ForEach-Object { 'ard/us/al{0:D2}.ard' -f $_ })
$names = $rooms + @('00objentry.bin','00place.bin','menu/us/jiminy.bar','obj/N_AL070_BTL.mdlx',
    'msg/gr/jm.bar','msg/us/jm.bar','msg/gr/sys.bar','msg/us/sys.bar',
    'msn/us/AL14_MS_K.bar','msn/us/AL14_MS_L.bar','msn/us/AL14_MS_M.bar')
$want = @{}
$assets = @{}
foreach ($name in $names) {
    $md5 = [Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name))
    $want[[Convert]::ToHexString($md5)] = $name
}
function Sha([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
function BarEntries($name) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false)) }
foreach ($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -Filter 'kh2*.hed') {
    $index = $hed.OpenRead()
    $pack = [IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {
        foreach ($entry in [OpenKh.Egs.Hed]::Read($index)) {
            $name = $want[[Convert]::ToHexString($entry.MD5)]
            if (!$name) { continue }
            $pack.Position = $entry.Offset
            $raw = [byte[]]::new($entry.DataLength)
            $pack.ReadExactly($raw)
            $original = [OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
            if ($assets.ContainsKey($name) -and (Sha $assets[$name]) -ne (Sha $original)) { throw "Conflicting originals for $name" }
            $assets[$name] = $original
        }
    } finally { $index.Dispose(); $pack.Dispose() }
}
foreach ($name in $names) { if (!$assets.ContainsKey($name)) { throw "Missing $name" } }
$rows = @([OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($assets['00objentry.bin'])) | Where-Object ObjectId -in 137,1593)
$people = BarEntries 'menu/us/jiminy.bar' | Where-Object { $_.Name -eq 'char' -and $_.Type -eq 'JimiData' }
$person = [OpenKh.Kh2.Jiminy.Char]::Read($people.Stream) | Where-Object ObjectId -eq 137
$place = [OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($assets['00place.bin']))['al'][14]
$localized = foreach ($language in 'gr','us') {
    $labels = foreach ($key in 'jm','sys') {
        $table = BarEntries "msg/$language/$key.bar" | Where-Object Name -eq $key
        $id = if ($key -eq 'jm') { $person.Title } else { $place.MessageId -band 0x7fff }
        $msg = [OpenKh.Kh2.Msg]::Read($table.Stream) | Where-Object Id -eq $id
        [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($msg.Data))
    }
    [ordered]@{language=$language; character=$labels[0]; room=$labels[1]}
}
$count = 0
$failures = @()
$matches = foreach ($room in $rooms) {
    foreach ($entry in BarEntries $room | Where-Object Type -eq AreaDataSpawn) {
        $count++
        try { $groups = [OpenKh.Kh2.Ard.SpawnPoint]::Read($entry.Stream) }
        catch { $failures += "$room $($entry.Name)"; continue }
        foreach ($group in $groups) {
            foreach ($actor in $group.Entities | Where-Object ObjectId -eq 1593) {
                $paths = @(foreach ($path in $group.WalkPath) {
                    [ordered]@{id=$path.Id; serial=$path.Serial; flags=$path.Flag; positions=@($path.Positions | Select-Object X,Y,Z)}
                })
                [ordered]@{file=$room; set=$entry.Name; group=$group.Id; serial=$actor.Serial; argument1=$actor.Argument1; paths=$paths}
            }
        }
    }
}
$battle = BarEntries 'ard/us/al14.ard' | Where-Object { $_.Name -eq 'btl' -and $_.Type -eq 'AreaDataScript' }
$programs = [OpenKh.Kh2.Ard.AreaDataScript]::Read($battle.Stream) | Where-Object ProgramId -in 10,11,12 | ForEach-Object { $_.ToString() }
$scripts = foreach ($name in @('obj/N_AL070_BTL.mdlx','msn/us/AL14_MS_K.bar','msn/us/AL14_MS_L.bar','msn/us/AL14_MS_M.bar')) {
    $entry = BarEntries $name | Where-Object Type -eq Bdx
    [ordered]@{file=$name; entry=$entry.Name; bytes=$entry.Stream.Length; sha256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($entry.Stream)).ToLowerInvariant()}
}
$entry = BarEntries 'obj/N_AL070_BTL.mdlx' | Where-Object Type -eq Bdx
$bdx = [OpenKh.Command.Bdxio.Utils.BdxDecoder]::new($entry.Stream,@(),$false,$false)
$instructions = foreach ($pc in $bdx.AddressAnnotated.Keys | Sort-Object) {
    if ($pc -notin 873..877 -and $pc -notin 904..917 -and $pc -notin 1144..1177 -and $pc -notin 1180..1243 -and $pc -notin 1500..1580) { continue }
    $instruction = $bdx.AddressAnnotated[$pc]
    if ($instruction.Desc) { "$pc $($instruction.Desc.Name) $(($instruction.Args.Value) -join ',')".TrimEnd() }
}
[ordered]@{resources=@($names | ForEach-Object { [ordered]@{name=$_; sha256=(Sha $assets[$_])} });
    objects=@($rows | Select-Object ObjectId,ModelName,AnimationName); journal=@($person | Select-Object Id,Title,ObjectId);
    roomMessage=$place.MessageId; localized=@($localized); spawnSetCount=$count; decodeFailures=$failures;
    matches=@($matches); battlePrograms=@($programs); bdx=@($scripts); triggers=$bdx.Header.Triggers; instructions=@($instructions)} | ConvertTo-Json -Depth 9
