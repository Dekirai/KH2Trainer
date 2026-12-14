param([switch]$Generate, [Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Trainer=(Join-Path $PSScriptRoot "../../.."))
$ErrorActionPreference='Stop'

foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
function Entries([byte[]]$bytes) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) }
$needed=@('00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar')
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
$catalogs=@{}
foreach($lang in 'us','gr'){
    foreach($tbl in 'sys'){
        $dic=@{};foreach($s in [OpenKh.Kh2.Msg]::Read((Member "msg/$lang/$tbl.bar" $tbl))){$dic[[int]$s.Id]=$s.Data}; $catalogs["$lang/$tbl"]=$dic
    }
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
$enmp=Bytes (Member '00battle.bin' 'enmp')
$atkp=Bytes (Member '00battle.bin' 'atkp')
Check ((Digest $enmp) -eq 'e56847720aa99a981aca6f8317bfd4c02adfead653ccd74da3b7ded302461818') 'ENMP mismatch'
Check ((Digest $atkp) -eq '1eea46aa2dc5cd57295834380718d6d281afb1922cd7813261c05546fafe27c8') 'ATKP mismatch'
$attacks=[OpenKh.Kh2.Battle.Atkp]::Read([IO.MemoryStream]::new($atkp,$false))
$enemies=[OpenKh.Kh2.Battle.Enmp]::Read([IO.MemoryStream]::new($enmp,$false))
Check ($attacks.Count -eq 2713 -and $enemies.Count -eq 229) 'Unexpected counts'
$counts=@(0,0,0,0,0,0)
for($i=0;$i -lt $attacks.Count;$i++){
    $n=$atkp[8+48*$i+9]
    Check ($n -lt 6 -and $n -eq $attacks[$i].Element -and $atkp[8+48*$i+4] -eq [int]$attacks[$i].Type) 'ATKP fields'
    $counts[$n]++
}
Check (($counts -join ',') -eq '1878,200,67,131,45,392') 'ATKP element histogram'
$fields=@('PhysicalWeakness','FireWeakness','IceWeakness','ThunderWeakness','DarkWeakness','LightWeakness','GeneralWeakness')
$overflow=0
for($i=0;$i -lt $enemies.Count;$i++){
    $enemy=$enemies[$i]
    for($j=0;$j -lt 7;$j++){
        $field=$fields[$j]
        $n=[BitConverter]::ToUInt16($enmp,8+92*$i+72+2*$j)
        Check ($n -eq $enemy.$field) "ENMP $i $field"
        if ($j -eq 6){Check ($n -eq 100) 'ENMP general'}
        if ($n -gt 255) {
            $overflow++
            Check ($n -eq 300 -and $enemy.Id -eq 121 -and $j -eq 2) 'Unexpected truncation'
        }
    }
}
Check ($overflow -eq 1) 'Expected exactly one truncated ENMP coefficient'
$items=Bytes (Member '03system.bin' 'item')
$labels=@(for($i=0;$i -lt [BitConverter]::ToInt32($items,4);$i++){
    $off=8+24*$i
    $id=[BitConverter]::ToUInt16($items,$off)
    if($id -in 408,409,410){
        $title=[BitConverter]::ToUInt16($items,$off+8)
        [pscustomobject]@{Id=$id;Title=$title;En=(Caption us sys $title);De=(Caption gr sys $title)}
    }
})
Check ($labels.Count -eq 3 -and ($labels.Id -join ',') -eq '408,409,410' -and
       ($labels.Title -join ',') -eq '48120,48122,48124' -and
       ($labels.En -join ',') -ceq 'Fire Boost,Blizzard Boost,Thunder Boost' -and
       ($labels.De -join ',') -ceq 'Feuer-Boost,Eis-Boost,Blitz-Boost') 'Missing or inconsistent elemental boosts'
$labels | Format-Table
$parts=@('// Generated from verified Steam code by docs/research/element-scan-20261212/verify.ps1')
$rows=@('// Sample the normal formula, source resolution, ENMP load and both zero-factor checks.')
foreach($pin in @(@(0x3c131f,42),@(0x3c13d0,26),@(0x3c143b,60),@(0x3c1606,85),@(0x3c25c9,72),@(0x3ce8b4,40),@(0x3cefc2,45))){
    $data=Span $pin[0] $pin[1]
    $parts+=Fixture ('0x{0:x}' -f $pin[0]) $data
    $hash=[bigint]14695981039346656037
    foreach($b in $data){$hash=(($hash -bxor $b)*1099511628211) % ([bigint]1 -shl 64)}
    $rows+=('    {{0x{0:x},{1},0x{2:x16}ULL}},' -f $pin[0],$pin[1],[uint64]$hash)
}
function VerifyFile([string]$path,$lines){
    $path=Join-Path $Trainer $path
    $text=($lines -join "`n")+"`n"
    if($Generate){[IO.File]::WriteAllText($path,$text,[Text.UTF8Encoding]::new($false))}
    Check ([IO.File]::ReadAllText($path).Replace("`r`n","`n") -ceq $text) "Mismatched $path"
}
VerifyFile 'tests/KH2Trainer.Bridge.Tests/ElementScanFixture.inl' $parts
VerifyFile 'src/KH2Trainer.Bridge/ElementScanPins.inl' $rows
"Verified Steam EXE, 7 code windows, 2713 ATKP rows, 229 ENMP rows and 3 ability labels."
