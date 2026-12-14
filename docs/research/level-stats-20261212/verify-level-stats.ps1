param([Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Candidate)
$ErrorActionPreference='Stop'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
$names=@('00objentry.bin','00battle.bin','03system.bin','msg/gr/sys.bar','msg/us/sys.bar')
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

# Verify original executable semantics without selecting an IDA database or starting the game.
$exe=Join-Path $Game 'KINGDOM HEARTS II FINAL MIX.exe'
$pe=[IO.File]::ReadAllBytes($exe)
if ((Digest $pe) -ne '9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed') { throw 'Unexpected KH2 executable' }

function Require([bool]$ok,[string]$reason) { if (!$ok) { throw $reason } }
function ReadRva([int]$rva,[int]$length) {
    $nt=[BitConverter]::ToInt32($pe,60)
    $start=$nt+24+[BitConverter]::ToUInt16($pe,($nt+20))
    for($i=0; $i -lt [BitConverter]::ToUInt16($pe,($nt+6)); $i++) {
        $section=$start+$i*40
        $rel=$rva-[BitConverter]::ToInt32($pe,($section+12))
        if ($rel -lt 0 -or ($rel+$length) -gt [BitConverter]::ToInt32($pe,($section+16))) { continue }
        $pos=$rel+[BitConverter]::ToInt32($pe,($section+20))
        return ,([byte[]]$pe[$pos..($pos+$length-1)])
    }
    throw "RVA outside PE data $rva"
}
$observed=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'ida-spans.json') -Raw | ConvertFrom-Json
Require ($observed.Count -eq 27) 'Incomplete IDA comparison'
foreach($span in $observed) {
    $bytes=ReadRva ([Convert]::ToInt32($span.rva,16)) $span.size
    Require ((Digest $bytes) -ceq $span.sha256) "Original differs from IDA at $($span.rva)"
}

$text=@{}
foreach($lang in 'us','gr') {
    $text[$lang]=@{}
    foreach($row in [OpenKh.Kh2.Msg]::Read((Entry "msg/$lang/sys.bar" 'sys'))) {
        $text[$lang][[int]$row.Id]=$row.Data
    }
}
function LocalText([string]$lang,[int]$key) {
    $bytes=$text[$lang][$key -band 32767]
    if(!$bytes){throw "Missing $lang sys message $key"}
    return [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($bytes))
}
function Message([int]$key) { [ordered]@{ message=$key; en=(LocalText us $key); de=(LocalText gr $key) } }
$nameWords=ReadRva 0x5C8F60 32
$characters=@(foreach($id in 1..15){
    $msgId=[BitConverter]::ToUInt16($nameWords,($id*2)) -band 0x7fff
    $saveId=if($id -eq 14){1}elseif($id -eq 15){6}else{$id}
    [ordered]@{ id=$id; saveId=$saveId; title=(Message $msgId) }
})
Require (($characters.title.message -join ',') -ceq '1311,1312,1313,1314,1315,1317,1318,1319,1320,1321,1322,1323,1324,1325,1316') 'Names table'
$mt=(Entry '03system.bin' 'memt').ToArray()
$oe=$assets['00objentry.bin']
$objs=@{}
foreach($i in 0..([BitConverter]::ToInt32($oe,4)-1)){
    $o=8+$i*96
    $objs[[int][BitConverter]::ToUInt32($oe,$o)]=[int][BitConverter]::ToUInt16($oe,($o+76))
}
Require ((Digest $mt) -ceq 'afd03b005a303b7f42656bb4ab32b76a4780a432f53f67d98cd6e03497fce51a') 'Party table'
Require ((Digest $oe) -ceq 'bdff8d46bdb71512792c3bdf352b8c7e1ca8c9aa1ab3c481f0f50f7259ad93a5') 'Original objects'
Require ([BitConverter]::ToInt32($mt,4) -eq 37) 'Party rows'
$special=@(foreach($i in 0..36) {
    $p=8+$i*52
    $world=[BitConverter]::ToUInt16($mt,$p)
    foreach($index in 0,3,10) {
        $obj=[int][BitConverter]::ToUInt16($mt,($p+16+$index*2))
        if(!$obj){continue}
        $char=$objs[$obj]
        if(($index -eq 0 -and $char -ne 1) -or ($index -eq 3 -and $world -eq 8) -or $index -eq 10) {
            [ordered]@{ row=$i; world=$world; slot=$index; object=$obj; character=$char }
        }
    }
})
Require ((@($special | Where-Object slot -eq 3).character -join ',') -ceq '15,6') 'World 8 guests'
Require (($objs[91] -eq 4) -and ($objs[792] -eq 4) -and ($objs[929] -eq 6000)) 'Special object identities'

$raw=(Entry '00battle.bin' 'lvup').ToArray()
Require ((Digest $raw) -ceq 'ee42675f068e1c3d7d20a2deaee3e947f1dce0272dece848c62bcd212e1f582d') 'Level table'
$decoded=[OpenKh.Kh2.Battle.Lvup]::Read([IO.MemoryStream]::new($raw,$false)).Characters
Require ($decoded.Count -eq 13) 'OpenKh character count'
function Ap([int]$identity,[int]$point,[int]$difficulty) {
    if($difficulty -eq 3 -and $identity -in 1,14){return ((3*$point) -shr 1)}
    return $point
}
$hashes=@{}
$transitions=0
$summary=@(foreach($id in 1..13) {
    $block=4*[BitConverter]::ToInt32($raw,(8+4*$id))
    $levels=$decoded[$id-1].Levels
    Require ($block -eq (64+1588*($id-1)) -and [BitConverter]::ToUInt32($raw,$block) -eq 99 -and $levels.Count -eq 99) "Character block $id"
    $prev=@(); $costs=@(); $increases=@(0,0,0,0); $abilities=0
    for($l=1;$l -le 99;$l++){
        $p=$block+4+16*($l-1)
        $row=$levels[$l-1]
        $values=@($row.Strength,$row.Magic,$row.Defense,$row.Ap)
        $threshold=[BitConverter]::ToInt32($raw,$p)
        Require ($threshold -eq $row.Exp -and ($values -join ',') -ceq ($raw[($p+4)..($p+7)] -join ',')) "Raw row $id/$l"
        foreach($col in 0..2) {
            if([BitConverter]::ToUInt16($raw,($p+8+2*$col))) { $abilities++ }
        }
        if($l -gt 1){
            Require ($(if($l -eq 99){$threshold -eq $costs[-1]}else{$threshold -gt $costs[-1]})) "Unexpected EXP threshold $id/$l"
            $sum=0
            foreach($i in 0..3) {
                $gain=[int]$values[$i]-[int]$prev[$i]
                Require ($gain -ge 0) "Decreasing base stat $id/$l/$i"
                if($gain -gt 0){$increases[$i]++}
                $sum+=$gain
            }
            Require ($sum -gt 0) "No stat change at $id/$l"
            $bonus=(Ap $id $values[3] 3)-(Ap $id $prev[3] 3)
            if($id -eq 1) {
                Require (($bonus -eq 0 -and $values[3] -eq $prev[3]) -or ($bonus -eq 3 -and $values[3]-$prev[3] -eq 2)) 'Critical AP growth'
            } else {
                Require ($bonus -eq $values[3]-$prev[3]) 'Guest AP growth'
            }
            $transitions++
        } else { $first=$values }
        $prev=$values
        $costs+=$threshold
    }
    Require ($abilities -eq $(if($id -eq 1){69}else{0})) "Choice abilities for $id"
    $hash=Digest ([Text.Encoding]::UTF8.GetBytes(($costs -join ',')))
    if(!$hashes.ContainsKey($hash)){$hashes[$hash]=$id}
    [ordered]@{ id=$id; block=$block; expGroup=$hashes[$hash]; totalAt99=$costs[97]; baseAt1=$first;
        baseAt99=$prev; criticalAP99=(Ap $id $prev[3] 3); gains=$increases; grants=$abilities }
})
Require ($hashes.Count -eq 4 -and $transitions -eq 1274) 'EXP groups and transition count'
Require ($summary[3].baseAt99[2] -eq 104 -and $summary[0].criticalAP99 -eq 99) 'High level controls'
Require ((Ap 14 66 3) -eq 99 -and (Ap 15 6 3) -eq 6 -and (Ap 1 66 2) -eq 66) 'Alias and difficulty controls'
$evidence=[ordered]@{
    exeSha256=(Digest $pe); lvupSha256=(Digest $raw); idaSpanCount=$observed.Count
    characters=$characters; messages=@(foreach($key in 35550,35551,35552,35553,20016,15344){Message $key})
    specialMemberRows=$special; columns=@('Strength','Magic','Defense','AP'); transitions=$transitions; rows=$summary
}
$json=ConvertTo-Json -InputObject $evidence -Depth 7
if($Candidate){
    if(Test-Path -LiteralPath $Candidate){throw 'Use a new candidate file'}
    [IO.File]::WriteAllText([IO.Path]::GetFullPath($Candidate),$json+[char]10)
} else {
    $expected=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'summary.json') -Raw
    Require ($json.Replace([string][char]13,'') -ceq $expected.TrimEnd().Replace([string][char]13,'')) 'Summary differs from original data'
}
"PASS 27 IDA spans, 15 names, 13 character blocks, 1287 level rows, 1274 transitions, 4 EXP groups, 2 languages."
