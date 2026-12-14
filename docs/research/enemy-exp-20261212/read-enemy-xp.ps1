param([Parameter(Mandatory)][string]$Game,[string]$OpenKh=(Join-Path $Game 'Modding/openkh'))
$ErrorActionPreference='Stop'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2'){ [void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$dll.dll")) }
$wanted=@{}
foreach($name in '03system.bin','00battle.bin','00objentry.bin','msg/gr/jm.bar','msg/us/jm.bar','menu/us/jiminy.bar','menu/gr/jiminy.bar'){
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
$enmp=SingleMember $assets['00battle.bin'] 'enmp' 2
$lvpm=SingleMember $assets['00battle.bin'] 'lvpm' 2
$btlv=SingleMember $assets['00battle.bin'] 'btlv' 2
$items=SingleMember $assets['03system.bin'] 'item' 2
$pref=SingleMember $assets['03system.bin'] 'pref' 1
$system=SingleMember $pref 'sstm' 2
if ($enmp.Length -ne 21076 -or $lvpm.Length -ne 1188 -or $btlv.Length -ne 648) { throw 'Unexpected table layout' }
function Read16([byte[]]$bytes, [int]$index){ [BitConverter]::ToUInt16($bytes,$index) }
$rows=@(for($i=8;$i -lt $enmp.Length;$i+=92){
    [pscustomobject]@{id=Read16 $enmp $i; level=Read16 $enmp ($i+2); coefficient=Read16 $enmp ($i+86); loot=Read16 $enmp ($i+88); bonus=Read16 $enmp ($i+90)}
})
if (@($rows|Where-Object {$_.bonus -or $_.loot}).Count) { throw 'Unexpected secondary loot or bonus' }
$costs=@(for($i=10;$i -lt $lvpm.Length;$i+=12){Read16 $lvpm $i})
$mods=@(for($i=8;$i -lt $btlv.Length;$i+=32){
    [pscustomobject]@{bit=[BitConverter]::ToUInt32($btlv,$i);worlds=@($btlv[($i+8)..($i+26)])}
})
$zero=@(for($i=8;$i -lt 8+24*535;$i+=24){
    if($items[$i+2] -eq 19 -and (Read16 $items ($i+4)) -eq 116){Read16 $items $i}
})
if ($zero.Count -ne 1 -or $zero[0] -ne 404){throw 'No Experience ability mismatch'}
$offset=[BitConverter]::ToInt32($system,4)
$languages=@{}
foreach($lang in 'us','gr'){
    $names=@{}
    $texts=SingleMember $assets["msg/$lang/jm.bar"] 'jm'
    foreach($r in [OpenKh.Kh2.Msg]::Read([IO.MemoryStream]::new($texts,$false))){$names[[int]$r.Id]=$r.Data}
    $list=@{}
    $journal=SingleMember $assets["menu/$lang/jiminy.bar"] 'char'
    foreach($r in [OpenKh.Kh2.Jiminy.Char]::Read([IO.MemoryStream]::new($journal,$false))){
        $id=[int]$r.Title -band 32767
        $data=$names[$id]
        if(!$data -or !$id){continue}
        $oid=[int]$r.ObjectId
        $name=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($data)) -creplace '\{:width [0-9]+\}',''
        if(!$list.ContainsKey($oid)){$list[$oid]=@{}}
        $list[$oid][$id]=$name
    }
    $languages[$lang]=$list
}
$named=@(foreach($obj in [OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($assets['00objentry.bin'],$false))){
    if([string]$obj.ObjectType -notin 'ZAKO','BOSS','L_BOSS','L_ZAKO'){continue}
    $id=[int]$obj.ObjectId
    $en=$languages.us[$id]
    $de=$languages.gr[$id]
    if($en.Count -ne 1 -or $de.Count -ne 1){continue}
    $title=[int]@($en.Keys)[0]
    if(!$de.ContainsKey($title)){continue}
    [pscustomobject]@{Id=$id;En=$en[$title];De=$de[$title];Title=$title}
})
[pscustomobject]@{
    enmp=Digest $enmp;lvpm=Digest $lvpm;btlv=Digest $btlv;sstm=Digest $system
    lowHpThreshold=[BitConverter]::ToSingle($system,$offset+324); noExperience=$zero[0]
    names=$named;objectSha=Digest $assets['00objentry.bin']
    defaultXp=$costs;modifiers=$mods;enemies=$rows
} | ConvertTo-Json -Depth 7
