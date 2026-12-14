param([Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Output=$PSScriptRoot, [switch]$ProofOnly)
$ErrorActionPreference='Stop'
$out=[IO.Directory]::CreateDirectory($Output).FullName
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
function Entries([byte[]]$bytes) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) }
$codes=@('zz','es','tt','di','hb','bb','he','al','mu','po','lk','lm','dc','wi','nm','wm','ca','tr','eh')
$needed=@('00objentry.bin','00battle.bin','03system.bin','menu/us/jiminy.bar','menu/us/mixdata.bar')
foreach($lang in 'us','gr'){
    $needed+=@("msg/$lang/jm.bar","msg/$lang/sys.bar","msg/$lang/place.bin")
    $needed+=@(foreach($code in $codes){foreach($n in 0..99){'ard/{0}/{1}{2:D2}.ard' -f $lang,$code,$n}})
}
$wanted=@{}; $files=@{}
if($ProofOnly){$needed=@('00objentry.bin','00battle.bin','03system.bin','ard/us/bb06.ard','ard/gr/bb06.ard')}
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
if($ProofOnly){
    $values=[ordered]@{}
    foreach($name in $needed){$values[$name]=[Convert]::ToBase64String($files[$name].data)}
    ConvertTo-Json -Depth 3 -Compress -InputObject $values
    return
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
$rooms=[Collections.Generic.List[object]]::new()
$journal=[OpenKh.Kh2.Jiminy.Char]::Read((Member 'menu/us/jiminy.bar' 'char'))
$wRead=[OpenKh.Kh2.Jiminy.Worl].GetMethod('Read')
$worldDefs=$wRead.Invoke($(if(!$wRead.IsStatic){[OpenKh.Kh2.Jiminy.Worl]::new()}),@((Member 'menu/us/jiminy.bar' 'worl')))
$worlds=@(foreach($row in $worldDefs){[ordered]@{code=$row.Name;title=$row.TextTitle;en=Caption us jm $row.TextTitle;de=Caption gr jm $row.TextTitle;altEn=Caption us jm $row.TextTitle2;altDe=Caption gr jm $row.TextTitle2}})
$enemy=@{}
foreach($obj in [OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($files['00objentry.bin'].data,$false))){
    if([string]$obj.ObjectType -notin 'ZAKO','BOSS','L_BOSS','L_ZAKO'){continue}
    $names=@($journal | Where-Object ObjectId -eq $obj.ObjectId | ForEach-Object {$_.Title} | Sort-Object -Unique)
    $labels=@(foreach($id in $names){[ordered]@{title=[int]$id;en=Caption us jm $id;de=Caption gr jm $id}})
    $enemy[[int]$obj.ObjectId]=[ordered]@{objectId=[int]$obj.ObjectId;model=$obj.ModelName;class=[string]$obj.ObjectType;journal=$labels}
}
$prizes=@(foreach($p in [OpenKh.Kh2.Battle.Przt]::Read((Member '00battle.bin' 'przt'))){
    $goods=@(foreach($slot in 1..3){$id=$p."Item$slot"; if($id){[ordered]@{id=[int]$id;pct=[int]$p."Item${slot}Percentage";slot=$slot}}})
    [ordered]@{row=[int]$p.Id;items=$goods}
})
$reads=[IO.MemoryStream]::new();(Member '03system.bin' 'item').CopyTo($reads);$items=$reads.ToArray();$reads.Dispose()
$itemNames=@(for($i=0;$i -lt [BitConverter]::ToInt32($items,4);$i++){
    $off=8+24*$i; $id=[BitConverter]::ToUInt16($items,$off);$title=[BitConverter]::ToUInt16($items,$off+8)
    [ordered]@{id=$id;title=$title;en=Caption us sys $title;de=Caption gr sys $title}
})
function SpawnCommands($commands,$branch=''){
    $i=0
    foreach($c in $commands){
        $op=$c.GetType().Name
        if($op -in 'Spawn','RandomSpawn','CasualSpawn','SpawnAlt'){
            $sets=if($op -eq 'SpawnAlt'){$c.Value}else{$c.SpawnSet}
            foreach($s in $sets){[pscustomobject]@{set=[string]$s;cmd=$op;path="$branch/$i"}}
        }elseif($op -eq 'If'){SpawnCommands $c.Commands "$branch/if$i=$($c.Value)"}
        $i++
    }
}
function RoomEvidence($file){
    $bar=@(Entries $files[$file].data)
    $scripts=@($bar|Where-Object {$_.Type -eq 'AreaDataScript' -and $_.Name -eq 'btl'})
    if(!$scripts.Count){return}; if($scripts.Count -ne 1){throw "Multiple btl scripts in $file"}
    $bodies=@{}; foreach($e in $bar|Where-Object Type -eq AreaDataSpawn){if($bodies.ContainsKey($e.Name)){throw "Ambiguous $file/$($e.Name)"}; $bodies[$e.Name]=$e}
    $cache=@{}
    foreach($prog in [OpenKh.Kh2.Ard.AreaDataScript]::Read($scripts[0].Stream)){
        $links=@(SpawnCommands $prog.Functions)
        foreach($q in $links){
            if(!$bodies.ContainsKey($q.set)){continue}
            if(!$cache.ContainsKey($q.set)){
                $hit=[Collections.Generic.HashSet[int]]::new()
                foreach($sp in [OpenKh.Kh2.Ard.SpawnPoint]::Read($bodies[$q.set].Stream)){
                    foreach($ent in $sp.Entities){$id=[int]$ent.ObjectId; if($enemy.ContainsKey($id)){[void]$hit.Add($id)}}
                }
                $cache[$q.set]=@($hit|Sort-Object)
            }
            if($cache[$q.set].Count){
                [ordered]@{program=[int]$prog.ProgramId;op=$q.cmd;path=$q.path;set=$q.set;objects=$cache[$q.set];programCommands=@($prog.Functions|ForEach-Object {$_.ToString()})}
            }
        }
    }
}
foreach($enFile in $files.Keys|Where-Object {$_ -like 'ard/us/*'} | Sort-Object) {
    $key=[IO.Path]::GetFileNameWithoutExtension($enFile); $code=$key.Substring(0,2); $room=[int]$key.Substring(2)
    $deFile="ard/gr/$key.ard"; if(!$files.ContainsKey($deFile)){throw "Missing $deFile"}
    $iso=@(RoomEvidence $enFile)
    $deIso=@(RoomEvidence $deFile)
    $enSemantic=Digest ([Text.Encoding]::UTF8.GetBytes((ConvertTo-Json -Compress -Depth 8 -InputObject $iso)))
    $deSemantic=Digest ([Text.Encoding]::UTF8.GetBytes((ConvertTo-Json -Compress -Depth 8 -InputObject $deIso)))
    $msgId=@{}; $label=@{}
    foreach($lang in 'us','gr') {
        $placesForCode=$places[$lang][$code]
        if($null -ne $placesForCode -and $room -lt $placesForCode.Count){
            $msgId[$lang]=[int]$placesForCode[$room].MessageId; $label[$lang]=Caption $lang sys $msgId[$lang]
        }
    }
    $rooms.Add([ordered]@{key=$key;world=[Array]::IndexOf($codes,$code);room=$room;en=$label.us;de=$label.gr;placeEn=$msgId.us;placeDe=$msgId.gr;
        shaEn=$files[$enFile].sha;shaDe=$files[$deFile].sha;btlSemanticEn=$enSemantic;btlSemanticDe=$deSemantic;links=$iso;
        alternateLinks=$(if($enSemantic -ne $deSemantic){,$deIso})})
}
$originals=@(foreach($name in $files.Keys | Where-Object {$_ -notlike 'ard/*'} | Sort-Object){[ordered]@{asset=$name;sha256=$files[$name].sha}})
$data=[ordered]@{sources=$originals;worlds=$worlds;rooms=$rooms;enemies=@($enemy.Values |Sort-Object { $_.objectId });itemLabels=$itemNames;prizes=$prizes}
[IO.File]::WriteAllText((Join-Path $out 'encounter-evidence.json'),(ConvertTo-Json -Depth 9 -Compress -InputObject $data),[Text.UTF8Encoding]::new($false))
"$($rooms.Count) original rooms per region, $($enemy.Count) battle actors and $($prizes.Count) loot rows"
