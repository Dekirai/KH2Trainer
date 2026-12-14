param([Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Candidate)
$ErrorActionPreference='Stop'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
$names=@('00battle.bin','03system.bin','msg/gr/sys.bar','msg/us/sys.bar')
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
Require ($observed.Count -eq 42) 'Incomplete IDA comparison'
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
$raw=(Entry '00battle.bin' 'lvup').ToArray()
Require ((Digest $raw) -ceq 'ee42675f068e1c3d7d20a2deaee3e947f1dce0272dece848c62bcd212e1f582d') 'Level table'
$decoded=[OpenKh.Kh2.Battle.Lvup]::Read([IO.MemoryStream]::new($raw,$false)).Characters
Require ($decoded.Count -eq 13) 'OpenKh character count'
function Ap([int]$identity,[int]$point,[int]$difficulty) {
    if($difficulty -eq 3 -and $identity -in 1,14){return ((3*$point) -shr 1)}
    return $point
}
$block=4*[BitConverter]::ToInt32($raw,12)
$points=@(foreach($i in 0..98) {
    $b=[int]$raw[$block+4+16*$i+7]
    Require ($decoded[0].Levels[$i].Ap -eq $b) "lvup AP mismatch $i"
    Require ((Ap 1 $b 3) -eq (Ap 14 $b 3) -and (Ap 2 $b 3) -eq $b -and (Ap 1 $b 2) -eq $b) 'Scaling'
    $b
})
Require ($points[0] -eq 0 -and $points[98] -eq 66 -and (Ap 1 66 3) -eq 99) 'Level AP bounds'
$bin=(Entry '03system.bin' 'item').ToArray()
Require ((Digest $bin) -ceq 'b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2') 'Item table'
$items=[OpenKh.Kh2.SystemData.Item]::Read((Entry '03system.bin' 'item'))
$cut=8+24*535
Require ($bin.Length -eq $cut+8+16*151 -and [BitConverter]::ToInt32($bin,4) -eq 535 -and [BitConverter]::ToInt32($bin,($cut+4)) -eq 151) 'Table lengths'
$stats=@{}; $prev=-1
foreach($i in 0..150){
    $p=$cut+8+$i*16
    $s=[int][BitConverter]::ToUInt16($bin,$p)
    $ap=[int]$bin[$p+7]; $gift=[int][BitConverter]::ToUInt16($bin,($p+2))
    $d=$items.Stats[$i]
    Require ($s -gt $prev -and $s -eq $d.Id -and $ap -eq $d.AbilityPoints -and $gift -eq $d.Ability) "Stat row $s"
    $prev=$s
    $stats[$s]=@{ap=$ap;gift=$gift}
}
$ability=@{}; $equip=@{}; $ids=@{}; $hist=@(0,0,0,0,0,0)
foreach($i in 0..534) {
    $p=8+24*$i; $id=[int][BitConverter]::ToUInt16($bin,$p)
    $type=[int]$bin[$p+2]; $d=$items.Items[$i]
    Require (!$ids.ContainsKey($id) -and $d.Id -eq $id -and [int]$d.Type -eq $type) "Item row $id"
    $ids[$id]=$true
    if($type -eq 19) {
        $kind=[int]$bin[$p+6]; $cost=[int]$bin[$p+7]
        $flag=[int][BitConverter]::ToUInt16($bin,($p+4))
        Require ($kind -le 3 -and $cost -le 5 -and $flag -lt 256 -and $d.StatEntry -eq ($kind+256*$cost)) "Ability $id"
        $hist[$cost]++
        $ability[$id]=[pscustomobject]@{id=$id; flag=$flag; kind=$kind; cost=$cost}
    } elseif($type -in 2..15) {
        $s=[int][BitConverter]::ToUInt16($bin,($p+$(if($type -lt 14){6}else{4})))
        Require ($stats.ContainsKey($s) -and ($type -eq 15 -or $stats[$s].ap -eq 0)) "Equipment $id"
        $equip[$id]=[pscustomobject]@{id=$id; type=$type; stat=$s; ap=$stats[$s].ap; gift=$stats[$s].gift}
    }
}
foreach($entry in $equip.Values) { Require (!$entry.gift -or $ability.ContainsKey($entry.gift)) "Grant $($entry.id)" }
$flags=@($ability.Values | Group-Object flag)
$aliases=@($flags | Where-Object Count -gt 1 | Sort-Object {[int]$_.Name} | ForEach-Object {
    [ordered]@{flag=[int]$_.Name; ids=@($_.Group.id | Sort-Object)}
})
Require ($flags.Count -eq 164 -and $ability.Count -eq 171 -and ($hist -join ',') -ceq '41,11,52,43,11,13') 'Ability costs'
$accessories=@($equip.Values | Where-Object type -eq 15)
Require ($equip.Count -eq 151 -and $accessories.Count -eq 33 -and ($accessories.ap | Measure-Object -Maximum).Maximum -eq 30) 'Equipment'
# Independent arithmetic controls using real entries. No game memory is involved.
$word=[int[]]::new(80)
$word[0]=32768+162; $word[1]=398; $word[2]=32768+94; $word[3]=32768+259; $word[79]=32768+162
$used=0; $inherited=0
foreach($w in $word){
    if(($w -band 32768) -and ($w -band 32767)) {
        $entry=$ability[($w -band 32767)]
        $used+=$entry.cost
        if(!$entry.kind){$inherited+=$entry.cost}
    }
}
Require ($used -eq 4 -and $inherited -eq 2 -and $ability[259].cost -eq 0 -and $ability[398].cost -eq 5) 'Duplicates, disabled, free and form rows'
$budget=(Ap 14 $points[98] 3)+100+4*$equip[599].ap
Require ($budget -eq 319 -and $equip[63].gift -eq 407 -and $ability[407].cost -eq 5) 'Synthetic 16-bit AP control and equipment grant'
$evidence=[ordered]@{
    exeSha256=(Digest $pe); itemSha256=(Digest $bin); lvupSha256=(Digest $raw); idaSpanCount=$observed.Count
    apMessage=(Message 35553); difficulty=(Message 20016)
    countsByCost=$hist; countsByKind=@(foreach($k in 0..3){@($ability.Values|Where-Object kind -eq $k).Count})
    abilityFlags=$flags.Count; sharedFlags=$aliases
    stats=$stats.Count; equipment=$equip.Count; accessories=$accessories.Count
    withAP=@($accessories|Where-Object ap -gt 0).Count; grants=@($equip.Values|Where-Object gift -gt 0).Count
    controls=[ordered]@{used=$used;inherited=$inherited;syntheticMax=$budget;levelAP99=$points[98];criticalAP99=(Ap 1 $points[98] 3)}
}
$json=ConvertTo-Json -InputObject $evidence -Depth 7
if($Candidate){
    if(Test-Path -LiteralPath $Candidate){throw 'Use a new candidate file'}
    [IO.File]::WriteAllText([IO.Path]::GetFullPath($Candidate),$json+[char]10)
} else {
    $expected=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'summary.json') -Raw
    Require ($json.Replace([string][char]13,'') -ceq $expected.TrimEnd().Replace([string][char]13,'')) 'Summary differs from original data'
}
"PASS 42 IDA spans, 535 items, 171 abilities, 151 equipment rows, 99 Sora/Roxas levels, 2 languages."
