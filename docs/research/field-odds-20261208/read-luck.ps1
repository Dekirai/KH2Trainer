param([Parameter(Mandatory)][string]$Game,[string]$OpenKh=(Join-Path $Game 'Modding/openkh'))
$ErrorActionPreference='Stop'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2'){ [void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$dll.dll")) }
$wanted=@{}
foreach($name in '03system.bin','msg/us/sys.bar','msg/gr/sys.bar'){
    $wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name
}
$assets=@{}
function Digest([byte[]]$bytes){ [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)) }
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $index=$hed.OpenRead()
    $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try{
        foreach($row in [OpenKh.Egs.Hed]::Read($index)){
            $name=$wanted[[Convert]::ToHexString($row.MD5)]
            if(!$name){continue}
            $pkg.Position=$row.Offset
            $raw=[byte[]]::new($row.DataLength)
            $pkg.ReadExactly($raw)
            $asset=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
            if($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $asset)){throw "Conflicting original $name"}
            $assets[$name]=$asset
        }
    }finally{$pkg.Dispose();$index.Dispose()}
}
function SingleMember([byte[]]$bytes,[string]$tag,[int]$type=-1) {
    $members=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) | Where-Object { ($type -lt 0 -or [int]$_.Type -eq $type) -and $_.Name -ceq $tag })
    if($members.Count -ne 1){throw "Missing or ambiguous member $tag"}
    $stream=$members[0].Stream
    $stream.Position=0
    $result=[byte[]]::new($stream.Length)
    $stream.ReadExactly($result)
    return ,$result
}
$pref=SingleMember $assets['03system.bin'] 'pref' 1
$system=SingleMember $pref 'sstm' 2
$offset=[BitConverter]::ToInt32($system,4)
if($offset -ne 8 -or [BitConverter]::ToSingle($system,$offset+352) -ne 0.5){throw 'Unexpected Lucky Lucky coefficient'}
$items=SingleMember $assets['03system.bin'] 'item' 2
$title=@(for($i=0;$i -lt [BitConverter]::ToInt32($items,4);$i++){
    $pos=8+$i*24
    if([BitConverter]::ToUInt16($items,$pos) -eq 407){[BitConverter]::ToUInt16($items,$pos+8)}
})
if($title.Count -ne 1 -or $title[0] -ne 48118){throw 'Original ability row mismatch'}
$labels=@{}
foreach($lang in 'us','gr'){
    $messages=SingleMember $assets["msg/$lang/sys.bar"] 'sys'
    $entry=@([OpenKh.Kh2.Msg]::Read([IO.MemoryStream]::new($messages,$false)) | Where-Object Id -eq ($title[0] -band 0x7fff))
    if($entry.Count -ne 1){throw "Missing message for $lang"}
    $labels[$lang]=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($entry[0].Data))
}
if($labels.us -cne 'Lucky Lucky' -or $labels.gr -cne 'Glücks-Boost'){throw 'Original text mismatch'}
[pscustomobject]@{ability=407;en=$labels.us;de=$labels.gr;prefSha256=Digest $pref;sstmSha256=Digest $system;factorPerCopy=[BitConverter]::ToSingle($system,$offset+352)} | ConvertTo-Json