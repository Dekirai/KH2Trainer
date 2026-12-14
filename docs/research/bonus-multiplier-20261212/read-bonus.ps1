param([Parameter(Mandatory)][string]$Game,[string]$OpenKh=(Join-Path $Game 'Modding/openkh'))
$ErrorActionPreference='Stop'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2'){ [void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$dll.dll")) }
$wanted=@{}
foreach($name in '00objentry.bin','00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar'){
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
$items=SingleMember $assets['03system.bin'] 'item' 2
$f=SingleMember $assets['00battle.bin'] 'fmlv' 2
$txt=@{}
foreach($lang in 'us','gr'){
    $messages=SingleMember $assets["msg/$lang/sys.bar"] 'sys'
    $txt[$lang]=@{}
    foreach($entry in [OpenKh.Kh2.Msg]::Read([IO.MemoryStream]::new($messages,$false))){
        $txt[$lang][[int]$entry.Id]=$entry
    }
}
function Get-Label($lang,$title){
 $ent=$txt[$lang][[int]($title -band 0x7fff)]
 if($null -eq $ent){return 'MISSING'}
 [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($ent.Data))
}
function Get-U16([byte[]]$data,[int]$pos){[BitConverter]::ToUInt16($data,$pos)}
function Get-U32([byte[]]$data,[int]$pos){[BitConverter]::ToUInt32($data,$pos)}

function Check([bool]$ok,[string]$reason){ if(!$ok){ throw $reason } }
$hashes=[ordered]@{
    '00objentry.bin'='bdff8d46bdb71512792c3bdf352b8c7e1ca8c9aa1ab3c481f0f50f7259ad93a5'
    '00battle.bin'='1968de0b23e8883a133982c755ac2a6c97fa9514a92f287f537d1eb0d8d3b200'
    '03system.bin'='fd4b8469ae33b337304198382c19e5562dabd11b72546a548070baef2daf4204'
    'msg/us/sys.bar'='ea2ebef9d7fe394fafd55de64ac78b2c7894e73010fe866acc4b70b1f8e17c72'
    'msg/gr/sys.bar'='1d0be3816f723a7561d34884aa648fc15ada82cbfa0e2e6177b9a427a9a156a5'
}
foreach($entry in $hashes.GetEnumerator()){Check ((Digest $assets[$entry.Key]) -eq $entry.Value) $entry.Key}
$et=8+24*(Get-U32 $items 4)
Check ((Get-U32 $items 4) -eq 535 -and (Get-U32 $items ($et+4)) -eq 151 -and $items.Length -eq $et+8+151*16) 'item layout'
$eq=@{}
for($i=$et+8;$i -lt $items.Length;$i+=16){
    $grant=Get-U16 $items ($i+2)
    if($grant -in @(401,404)){ $eq.Add([int](Get-U16 $items $i),$grant) }
}
Check ($eq.Count -eq 2 -and $eq[132] -eq 401 -and $eq[149] -eq 404) 'stats to ability'
$names=@{}
$expected=@{
  401=@('Experience Boost','Erfahrungs-Boost',113)
  404=@('No Experience','Keine Erfahrung',116)
  489=@('Gull Wing','Möwenflügel',132)
  544=@("Winner's Proof",'Siegesbeweis',149)
}
for($i=0;$i -lt 535;$i++){
    $p=8+24*$i
    $id=[int](Get-U16 $items $p)
    $kind=$items[$p+2]
    $title=Get-U16 $items ($p+8)
    if($kind -eq 19){
        $index=[int](Get-U16 $items ($p+4))
        if($index -notin @(113,116)){continue}
        Check ($items[$p+6] -eq 0 -and $id -in @(401,404)) 'ability or form filter'
    }elseif($kind -ge 2 -and $kind -le 15){
        # 3E3EF0 uses the +4 index for kinds 14 and 15 and the +6 index for 2 through 13.
        $index=if($kind -ge 14){[int](Get-U16 $items ($p+4))}else{[int](Get-U16 $items ($p+6))}
        if(!$eq.ContainsKey($index)){continue}
        Check ($id -in @(489,544)) 'unexpected equipment source'
    }else{continue}
    $en=Get-Label 'us' $title
    $de=Get-Label 'gr' $title
    Check ($index -eq $expected[$id][2] -and $en -ceq $expected[$id][0] -and $de -ceq $expected[$id][1]) "item $id"
    $names.Add([string]$id,[ordered]@{en=$en;de=$de;row=$i;index=$index})
}
Check ($names.Count -eq 4) 'incomplete item mapping'
$lv=SingleMember $assets['00battle.bin'] 'lvup' 2
$p0=4*(Get-U32 $lv 12)+4
$unlock=@(foreach($n in 0..2){
    for($i=0;$i -lt 99;$i++){
        $id=Get-U16 $lv ($p0+16*$i+8+2*$n)
        if($id -eq 401){$i+1}
    }
})
Check (($unlock -join ',') -ceq '9,17,7') 'sword, shield, staff unlocks'
$system=SingleMember (SingleMember $assets['03system.bin'] 'pref' 1) 'sstm' 2
$threshold=[BitConverter]::ToSingle($system, (Get-U32 $system 4)+324)
Check ($threshold -eq 0.5) 'HP threshold'
$memt=SingleMember $assets['03system.bin'] 'memt' 2
$o=$assets['00objentry.bin']
$models=@{}
for($i=0;$i -lt (Get-U32 $o 4);$i++) {
    $p=8+96*$i
    $key=[int](Get-U32 $o $p)
    $models.Add($key,[int](Get-U16 $o ($p+76)))
}
Check ((Get-U32 $memt 4) -eq 37 -and (Get-U32 $memt 0) -eq 5) 'MEMT layout'
function Get-MemberColumn([int]$off){
    for($i=0;$i -lt 37;$i++){
        $v=[int](Get-U16 $memt (8+$i*52+$off))
        if($v){ $v }
    }
}
$main=@(Get-MemberColumn 16 | Sort-Object -Unique)
$rescue=@(Get-MemberColumn 36 | Sort-Object -Unique)
Check (($main -join ',') -ceq '84,90,650,693,803,929,958,1622,1623,1729,2389') 'party slot 0'
Check (($rescue -join ',') -ceq '91,792') 'rescue slot'
$actors=@($main | ForEach-Object {$models[$_]} | Sort-Object -Unique)
Check (($actors -join ',') -eq '1,14,6000' -and $models[91] -eq 4 -and $models[792] -eq 4) 'Mickey and main roster'
$enmp=SingleMember $assets['00battle.bin'] 'enmp' 2
$special=@(for($p=8;$p -lt $enmp.Length;$p+=92){
    if((Get-U16 $enmp $p) -in @(36,37)){ Get-U16 $enmp ($p+86) }
})
Check (($special -join ',') -eq '15,50') 'special EXP selectors'
[ordered]@{items=$names;boostSwordShieldStaff=$unlock;hpFraction=$threshold;primaryObjects=$main;
    primaryCharacterIds=$actors;rescueObjects=$rescue;rescueCharacter=4;enemy36and37Percent=$special} | ConvertTo-Json -Depth 4
