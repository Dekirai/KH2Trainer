param([Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Trainer=(Join-Path $PSScriptRoot "../../.."))
$ErrorActionPreference='Stop'

foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
function Entries([byte[]]$bytes) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) }
$codes=@('zz','es','tt','di','hb','bb','he','al','mu','po','lk','lm','dc','wi','nm','wm','ca','tr','eh')
$needed=@('00objentry.bin','00battle.bin')
foreach($lang in 'us','gr'){
    $needed+=@("msg/$lang/jm.bar","msg/$lang/sys.bar","msg/$lang/place.bin")
    $needed+=@(foreach($code in $codes){foreach($n in 0..99){'ard/{0}/{1}{2:D2}.ard' -f $lang,$code,$n}})
}
$wanted=@{}; $files=@{}
foreach($name in $needed){$wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $ix=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {foreach($r in [OpenKh.Egs.Hed]::Read($ix)){
        $name=$wanted[[Convert]::ToHexString($r.MD5)]; if(!$name){continue}
        $pkg.Position=$r.Offset; $raw=[byte[]]::new($r.DataLength); $pkg.ReadExactly($raw)
        $data=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
        $sha=Digest $data
        if($files.ContainsKey($name) -and $files[$name].sha -ne $sha){throw "Different copies of $name"}
        $files[$name]=@{sha=$sha; data=$data}
    }}finally{$pkg.Dispose();$ix.Dispose()}
}
function Member($file,$member){
    $m=@(Entries $files[$file].data | Where-Object Name -eq $member)
    if($m.Count -ne 1){throw "Missing or ambiguous $file/$member"}; $m[0].Stream
}
$catalogs=@{}; $places=@{}
foreach($lang in 'us','gr'){
    foreach($tbl in 'jm','sys'){
        $dic=@{};foreach($s in [OpenKh.Kh2.Msg]::Read((Member "msg/$lang/$tbl.bar" $tbl))){$dic[[int]$s.Id]=$s.Data}; $catalogs["$lang/$tbl"]=$dic
    }
    $places[$lang]=[OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($files["msg/$lang/place.bin"].data,$false))
}
function Caption($lang,$tbl,$id){
    if(!$id){ return }
    $raw=$catalogs["$lang/$tbl"][[int]$id -band 0x7fff]
    if(!$raw){return}
    $text=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($raw))
    $text -creplace '\{:width [0-9]+\}',''
}

function Bytes($stream){
    $stream.Position=0;$data=[byte[]]::new($stream.Length)
    $stream.ReadExactly($data)
    return ,$data
}
function Check($condition,$text){if(!$condition){throw $text}}
$btlv=Bytes (Member '00battle.bin' 'btlv')
$lvpm=Bytes (Member '00battle.bin' 'lvpm')
Check ($btlv.Length -eq 648 -and (Digest $btlv) -eq '1f0f3dcd5364a04e8ef6875999ce3504011e43fae1e65b3ef5c5409632bf5502') 'BTLV mismatch.'
Check ($lvpm.Length -eq 1188 -and (Digest $lvpm) -eq '8b24eb04221674ce3401e8649b78df4ae34c1310eba63db9fa7f0c14fa937a37') 'LVPM mismatch.'
$rows=@(for($i=8;$i -lt $btlv.Length;$i+=32){
    [ordered]@{Bit=[BitConverter]::ToUInt32($btlv,$i);Trigger=[BitConverter]::ToUInt32($btlv,$i+4);Values=@($btlv[($i+8)..($i+26)])}
})
$baseline=@(for($i=10;$i -lt $lvpm.Length;$i+=12){[BitConverter]::ToUInt16($lvpm,$i)})
Check (($rows.Bit -join ',') -eq '0,1,2,3,4,5,6,7,8,10,11,12,13,14,15,16,17,18,19,20') 'Bit selection changed.'
$enemies=@{}
foreach($obj in [OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($files['00objentry.bin'].data,$false))){
    if([string]$obj.ObjectType -in 'ZAKO','L_ZAKO' -and $obj.ModelName -clike 'M_*'){
        $enemies[[int]$obj.ObjectId]=[ordered]@{model=$obj.ModelName;class=[string]$obj.ObjectType}
    }
}
function RegularSpawns($name){
    $bar=@(Entries $files[$name].data)
    $scripts=@($bar|Where-Object {$_.Type -eq 'AreaDataScript' -and $_.Name -eq 'btl'})
    if(!$scripts.Count){return}
    Check ($scripts.Count -eq 1) "Multiple btl scripts in $name"
    $sets=@{}
    foreach($e in $bar|Where-Object Type -eq AreaDataSpawn){
        Check (!$sets.ContainsKey($e.Name)) "Ambiguous $name/$($e.Name)"
        $sets[$e.Name]=$e
    }
    $cache=@{}
    foreach($program in [OpenKh.Kh2.Ard.AreaDataScript]::Read($scripts[0].Stream)){
        # Conservative field examples only. This is a sample filter, not a VM definition.
        if($program.ProgramId -ge 50 -or $program.ToString() -match 'Mission|BattleLevel'){continue}
        foreach($cmd in $program.Functions){
            if($cmd.GetType().Name -ne 'Spawn'){continue}
            $set=[string]$cmd.SpawnSet
            if(!$sets.ContainsKey($set)){continue}
            if(!$cache.ContainsKey($set)){
                $cache[$set]=@(foreach($sp in [OpenKh.Kh2.Ard.SpawnPoint]::Read($sets[$set].Stream)){
                    foreach($ent in $sp.Entities){$id=[int]$ent.ObjectId; if($enemies.ContainsKey($id)){$id}}
                })
            }
            if($cache[$set].Count){
                $id=$cache[$set][0]
                [ordered]@{program=[int]$program.ProgramId;spawn=$set;object=$id;class=$enemies[$id].class;model=$enemies[$id].model}
            }
        }
    }
}
$examples=@('tt13','hb09','bb06','he15','al01','mu02','lk08','dc03','wi01','nm02','ca02','tr01','eh02')
$proof=[Collections.Generic.List[object]]::new()
$placesUsed=[Collections.Generic.List[object]]::new()
$inventory=Get-Content -Raw (Join-Path $Trainer 'src/KH2Trainer.Core/Data/MaterialSources.json')|ConvertFrom-Json
foreach($file in $files.Keys|Where-Object {$_ -like 'ard/us/*'} |Sort-Object){
    $key=[IO.Path]::GetFileNameWithoutExtension($file)
    $code=$key.Substring(0,2);$room=[int]$key.Substring(2)
    $other="ard/gr/$key.ard"
    Check ($files.ContainsKey($other)) "Missing $other"
    $us=@(RegularSpawns $file)
    $gr=@(RegularSpawns $other)
    if(!$us.Count -or !$gr.Count){continue}
    $world=[Array]::IndexOf($codes,$code)
    $common=@(foreach($row in $us){
        if(@($gr|Where-Object {$_.program -eq $row.program -and $_.spawn -eq $row.spawn -and $_.object -eq $row.object}).Count){$row}
    })
    if(!$common.Count){continue}
    $proof.Add([ordered]@{room=$key;world=$world;us=$files[$file].sha;gr=$files[$other].sha;first=$common[0]})
    if($key -notin $examples){continue}
    $usName=Caption us sys $places.us[$code][$room].MessageId
    $deName=Caption gr sys $places.gr[$code][$room].MessageId
    $ref=@($inventory.Rooms|Where-Object Key -eq $key)
    Check ($ref.Count -eq 1 -and $ref[0].World -eq $world -and $ref[0].Room -eq $room -and $ref[0].En -eq $usName -and $ref[0].De -eq $deName) "Place mismatch $key"
    Check ($key -in $inventory.Chests.RoomKey) "No original material chest $key"
    $placesUsed.Add([ordered]@{World=$world;Key=$key})
}
$worlds=@($proof.world|Sort-Object -Unique)
Check (($worlds -join ',') -eq '2,4,5,6,7,8,10,12,13,14,16,17,18') 'Combat world list changed.'
Check ($placesUsed.Count -eq $worlds.Count -and (@($placesUsed.World|Sort-Object -Unique) -join ',') -eq ($worlds -join ',')) 'Missing example'
$exe=[IO.File]::ReadAllBytes((Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe'))
Check ((Digest $exe) -eq '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed') 'Steam executable mismatch.'
$pe=[BitConverter]::ToInt32($exe,60);$sections=[BitConverter]::ToUInt16($exe,$pe+6);$table=$pe+24+[BitConverter]::ToUInt16($exe,$pe+20)
function Span([int]$rva,[int]$size){
    for($i=0;$i -lt $sections;$i++){
        $p=$table+$i*40;$va=[BitConverter]::ToInt32($exe,$p+12);$length=[BitConverter]::ToInt32($exe,$p+16)
        if($va -le $rva -and $rva+$size -le $va+$length){
            $start=[BitConverter]::ToInt32($exe,$p+20)+$rva-$va
            return ,[byte[]]$exe[$start..($start+$size-1)]
        }
    }
    throw "Invalid RVA $rva"
}
function Fixture([string]$base,[byte[]]$data){
    '{ const BYTE bytes[]={'
    for($i=0;$i -lt $data.Length;$i+=32){($data[$i..([Math]::Min($i+31,$data.Length-1))] -join ',')+','}
    "}; memcpy(&At<BYTE>($base),bytes,sizeof bytes); }"
}
$parts=@('// Generated by verify.ps1. Original BTLV/LVPM and verified function bytes for synthetic observations.')
$parts+=Fixture 'btlv' $btlv
$parts+=Fixture 'lvpm' $lvpm
foreach($pin in @(@(0x3ee1d0,578),@(0x3ee490,8),@(0x3ee8d0,8),@(0x3ee8e0,29),@(0x3a23a4,11),@(0x3a2a27,9),@(0x4109fa,18))){
    $parts+=Fixture ('0x{0:x}' -f $pin[0]) (Span $pin[0] $pin[1])
}
$utf8=[Text.UTF8Encoding]::new($false)
$payload=[ordered]@{Rows=$rows;BaseXp=$baseline;Places=@($placesUsed|Sort-Object { $_.World })}
$evidence=[ordered]@{steam=Digest $exe;btlv=Digest $btlv;lvpm=Digest $lvpm;objects=$files['00objentry.bin'].sha;regions=@($files.Keys|Where-Object {$_ -like 'ard/*'}).Count;rooms=$proof}
[IO.File]::WriteAllText((Join-Path $Trainer 'src/KH2Trainer.Core/Data/WorldLevels.json'),(ConvertTo-Json -Depth 7 -InputObject $payload).Replace("`r`n","`n")+"`n",$utf8)
[IO.File]::WriteAllText((Join-Path $Trainer 'tests/KH2Trainer.Bridge.Tests/WorldLevelFixture.inl'),($parts -join "`n")+"`n",$utf8)
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'encounters.json'),(ConvertTo-Json -Depth 7 -InputObject $evidence).Replace("`r`n","`n")+"`n",$utf8)
"Verified $($evidence.regions) area archives, $($proof.Count) matched rooms and $($placesUsed.Count) combat worlds, $($rows.Count) BTLV entries and $($baseline.Count) LVPM base values."
