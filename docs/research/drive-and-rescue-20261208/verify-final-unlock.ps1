param([string]$Game = 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
$ErrorActionPreference='Stop'
function Check($condition, [string]$message) { if (!$condition) { throw $message } }
function Sha([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
function StreamBytes($stream) {
    $stream.Position=0
    $b=[byte[]]::new($stream.Length)
    $stream.ReadExactly($b)
    return ,$b
}
function BarEntry([byte[]]$archive,[string]$tag) {
    $matches=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($archive,$false)) | Where-Object Name -eq $tag)
    Check ($matches.Count -eq 1) "Unexpected BAR matches for $tag"
    return ,(StreamBytes $matches[0].Stream)
}
$exe=[IO.File]::ReadAllBytes((Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe'))
Check ((Sha $exe) -eq '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed') 'Game executable identity differs'
$pe=[BitConverter]::ToUInt32($exe,60)
$sectionCount=[BitConverter]::ToUInt16($exe,$pe+6)
$sectionTable=$pe+24+[BitConverter]::ToUInt16($exe,$pe+20)
function PeBytes([int]$rva,[int]$size) {
    for ($i=0;$i -lt $sectionCount;$i++) {
        $s=$sectionTable+40*$i
        $start=[BitConverter]::ToUInt32($exe,$s+12)
        $len=[BitConverter]::ToUInt32($exe,$s+16)
        if ($rva -lt $start -or $rva+$size -gt $start+$len) { continue }
        $filepos=[BitConverter]::ToUInt32($exe,$s+20)+$rva-$start
        $bytes=[byte[]]::new($size)
        [Array]::Copy($exe,$filepos,$bytes,0,$size)
        return ,$bytes
    }
    throw "File-backed game bytes missing at $rva"
}
$spans=(Get-Content (Join-Path $PSScriptRoot 'final-unlock-spans.json') -Raw | ConvertFrom-Json).spans
$total=0
foreach ($span in $spans) {
    $bytes=PeBytes ([Convert]::ToInt32($span.rva,16)) $span.length
    Check ((Sha $bytes) -eq $span.sha256) "IDA span differs at $($span.rva)"
    $total+=$bytes.Length
}
Check (([BitConverter]::ToSingle((PeBytes 0x5b4d30 4),0) * [Math]::Pow(2,32) -eq 1) -and
       ([BitConverter]::ToSingle((PeBytes 0x623be4 4),0) -eq 100)) 'Unexpected RNG normalization'
$key=0x4842
$storyRva=0x9ab540 + 4*(8*($key -shr 10)+(($key -band 0x3ff) -shr 5))
Check ($storyRva -eq 0x9ab788 -and (1 -shl ($key -band 31)) -eq 4) 'Wrong story gate'
$counterRva=0x9abda0+3588+56*(5-1)+4
Check ($counterRva -eq 0x9acc88) 'Wrong Final Form record'
foreach($lib in 'OpenKh.Egs','OpenKh.Kh2') {
    [void][Reflection.Assembly]::LoadFrom((Join-Path $Game "Modding/openkh/$lib.dll"))
}
$wanted=@{}
foreach ($name in '03system.bin','msg/gr/sys.bar','msg/us/sys.bar') {
    $wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name
}
$assets=@{}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $index=$hed.OpenRead(); $pack=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {
        foreach ($record in [OpenKh.Egs.Hed]::Read($index)) {
            $name=$wanted[[Convert]::ToHexString($record.MD5)]
            if (!$name) { continue }
            $pack.Position=$record.Offset; $packed=[byte[]]::new($record.DataLength); $pack.ReadExactly($packed)
            $original=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($packed,$false)).OriginalData
            Check (!$assets.ContainsKey($name) -or (Sha $original) -eq (Sha $assets[$name])) "Conflicting retail bytes in $name"
            $assets[$name]=$original
        }
    } finally { $index.Dispose(); $pack.Dispose() }
}
Check ($assets.Count -eq 3) 'Three original assets are required'
Check ((Sha $assets['03system.bin']) -eq 'fd4b8469ae33b337304198382c19e5562dabd11b72546a548070baef2daf4204') 'Unexpected 03system.bin'
$items=BarEntry $assets['03system.bin'] 'item'
$count=[BitConverter]::ToInt32($items,4)
Check ($count -eq 535) 'Wrong item row count'
$found=@(for ($i=0;$i -lt $count;$i++) { if ([BitConverter]::ToUInt16($items,8+24*$i) -eq 29) {$i} })
Check ($found.Count -eq 1) 'Item 29 must be unique'
$at=8+24*$found[0]
Check ($items[$at+2] -eq 21 -and ($items[$at+3] -band 1) -ne 0 -and [BitConverter]::ToUInt16($items,$at+18) -eq 4) 'Wrong ownership semantics for item 29'
$nameId=([BitConverter]::ToUInt16($items,$at+8) -band 0x7fff)
$labels=[ordered]@{}
foreach($lang in 'us','gr') {
    $msg=BarEntry $assets["msg/$lang/sys.bar"] 'sys'
    $entry=@([OpenKh.Kh2.Msg]::Read([IO.MemoryStream]::new($msg,$false)) | Where-Object Id -eq $nameId)
    Check ($entry.Count -eq 1) "Missing label $lang"
    $labels[$lang]=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($entry[0].Data))
}
Check ($labels['us'] -eq 'Final Form' -and $labels['gr'] -eq 'Über-Form') 'Unexpected localized names'
$pref=BarEntry $assets['03system.bin'] 'pref'
$sstm=BarEntry $pref 'sstm'
$offset=[BitConverter]::ToInt32($sstm,4)
Check ($offset -eq 8 -and $offset+164 -le $sstm.Length) 'Invalid runtime preference array'
$base=[BitConverter]::ToSingle($sstm,$offset+152)
$growth=[BitConverter]::ToSingle($sstm,$offset+156)
$cap=[BitConverter]::ToSingle($sstm,$offset+160)
Check ($base -eq 3 -and $growth -eq 3 -and $cap -eq 75) 'Threshold parameters differ'
$ladder=@(0..5 | ForEach-Object {[Math]::Min([single]$cap,[single]($base*[single][Math]::Pow($growth,$_)))})
Check (($ladder -join ',') -eq '3,9,27,75,75,75') 'Unexpected threshold tiers'
[ordered]@{executableSha256=(Sha $exe); idaSpans=$spans.Count; idaBytes=$total; itemCount=$count; retailItemIndex=$found[0]; itemId=29; type=21; ownershipBit=4; itemNames=$labels; parameters=@($base,$growth,$cap); sstmArrayOffset=$offset; thresholds=$ladder; sstmParameterBytes=[Convert]::ToHexString($sstm,$offset+152,12); storyFlag='0x4842'; savedCounterRva='0x9ACC88'; parameterTableSha256=(Sha $sstm)} | ConvertTo-Json -Depth 4
