param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
$ErrorActionPreference='Stop'
$openKh=Join-Path $Game 'Modding/openkh'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') {
    [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll"))
}
function Digest([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
$names=@('03system.bin','msg/gr/sys.bar','msg/us/sys.bar')
$wanted=@{}; $assets=@{}
foreach($name in $names) {
    $md5=[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))
    $wanted[$md5]=$name
}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $index=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {
        foreach($row in [OpenKh.Egs.Hed]::Read($index)) {
            $name=$wanted[[Convert]::ToHexString($row.MD5)]
            if (!$name) { continue }
            $pkg.Position=$row.Offset
            $raw=[byte[]]::new($row.DataLength); $pkg.ReadExactly($raw)
            $file=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
            if ($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $file)) { throw "Conflicting $name" }
            $assets[$name]=$file
        }
    } finally { $index.Dispose(); $pkg.Dispose() }
}
function Table($name,$entry) {
    $found=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false)) | Where-Object Name -eq $entry)
    if ($found.Count -ne 1) { throw "Missing or ambiguous $name/$entry" }; $found[0].Stream
}
$temp=[IO.MemoryStream]::new(); (Table '03system.bin' 'item').CopyTo($temp); $bytes=$temp.ToArray(); $temp.Dispose()
$count=[BitConverter]::ToInt32($bytes,4)
if ($count -ne 535 -or $bytes.Length -lt 8+24*$count) { throw 'Unexpected original item table' }
$msg=@{}
foreach($lang in 'us','gr') { $msg[$lang]=[OpenKh.Kh2.Msg]::Read((Table "msg/$lang/sys.bar" 'sys')) }
$pins=@(@(8,363,15,7,0xba0f),@(11,368,15,10,0xba15),@(67,329,14,60,0xba4f),@(78,331,14,71,0xba57))
$items=foreach($pin in $pins) {
    $offset=8+24*$pin[1]
    $id=[BitConverter]::ToUInt16($bytes,$offset); $type=$bytes[$offset+2]; $flags=$bytes[$offset+3]
    $stock=[BitConverter]::ToUInt16($bytes,$offset+18); $nameMsg=[BitConverter]::ToUInt16($bytes,$offset+8)
    if ($id -ne $pin[0] -or $type -ne $pin[2] -or ($flags -band 1) -or $stock -ne $pin[3] -or $nameMsg -ne $pin[4]) { throw "Mismatch for item $($pin[0])" }
    $labels=foreach($lang in 'us','gr') {
        $m=@($msg[$lang] | Where-Object Id -eq ($nameMsg -band 0x7fff))
        if ($m.Count -ne 1) { throw "Missing $lang name for $id" }
        [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($m[0].Data))
    }
    [ordered]@{id=$id; row=$pin[1]; type=$type; flags=$flags; stock=$stock; nameMessage=$nameMsg -band 0x7fff;
        en=$labels[0]; de=$labels[1]; rowSha256=(Digest ([byte[]]$bytes[$offset..($offset+23)]))}
}
[ordered]@{itemCount=$count; files=@($names|ForEach-Object {[ordered]@{name=$_; sha256=(Digest $assets[$_])}}); items=@($items)} | ConvertTo-Json -Depth 4
