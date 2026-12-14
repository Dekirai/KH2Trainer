param([switch]$Generate, [Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Trainer=(Join-Path $PSScriptRoot "../../.."))
$ErrorActionPreference='Stop'

foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
function Entries([byte[]]$bytes) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) }
$needed=@('03system.bin','msg/us/sys.bar','msg/gr/sys.bar')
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
Check ($files['03system.bin'].sha -eq 'fd4b8469ae33b337304198382c19e5562dabd11b72546a548070baef2daf4204') '03system.bin mismatch'
Check ($files.Count -eq 3) 'Incomplete archives'
$pref=Bytes (Member '03system.bin' 'pref')
Check ((Digest $pref) -eq '8b3eb42f4988dd15fdff321d5713c27cfdb6074d2a77a8ed19b48d8cfaf95cf1') 'PREF mismatch'
$nested=@(Entries $pref|Where-Object Name -eq 'fmab')
Check ($nested.Count -eq 1 -and $nested[0].Type -eq 2) 'Missing or ambiguous FMAB'
$fmab=Bytes $nested[0].Stream
Check ((Digest $fmab) -eq '271f672628317001f5900926caeee54512d81f5fe161084d85491f8aafcd343e') 'FMAB mismatch'
# Independent BAR check. Confirm the stored offset, length and contents of the inner list.
Check ([BitConverter]::ToInt32($pref,0) -eq 0x01524142 -and [BitConverter]::ToInt32($pref,4) -eq 5) 'Unexpected PREF header'
Check ([Text.Encoding]::ASCII.GetString($pref,36,4) -ceq 'fmab' -and [BitConverter]::ToInt32($pref,40) -eq 1496 -and
       [BitConverter]::ToInt32($pref,44) -eq 364 -and (Digest $pref[1496..1859]) -eq (Digest $fmab)) 'PREF directory mismatch'
Check ($fmab.Length -eq 364 -and [BitConverter]::ToInt32($fmab,0) -eq 5) 'Unexpected FMAB layout'
$native=@('// Generated from 03system.bin/pref/fmab by movement-data-20261212/verify.ps1.', 'constexpr BYTE OriginalTable[]={')
for($i=0;$i -lt $fmab.Length;$i+=16){
    $native+='    '+($fmab[$i..([Math]::Min($i+15,$fmab.Length-1))] -join ',')+','
}
$native+='};','static_assert(sizeof OriginalTable==364);'
$levels=@('[')
for($i=0;$i -lt 5;$i++){
    $start=[BitConverter]::ToInt32($fmab,4+4*$i)
    Check ($start -eq 24+68*$i) "Unexpected rank offset $i"
    $row=@(for($j=0;$j -lt 17;$j++){
        $value=[BitConverter]::ToSingle($fmab,$start+4*$j)
        Check ([single]::IsFinite($value)) "Non-finite field $i,$j"
        $value.ToString('R',[Globalization.CultureInfo]::InvariantCulture)
    })
    $line='  ['+($row -join ', ')+']'
    if($i -lt 4){$line+=','}
    $levels+=$line
}
$levels+=']'
function VerifyFile([string]$relative,[string[]]$lines){
    $file=Join-Path $Trainer $relative
    $text=($lines -join "`n")+"`n"
    if($Generate){[IO.File]::WriteAllText($file,$text,[Text.UTF8Encoding]::new($false))}
    Check ([IO.File]::ReadAllText($file).Replace("`r`n","`n") -ceq $text) "Generated content differs in $relative"
}
VerifyFile 'src/KH2Trainer.Bridge/MovementTable.inl' $native
VerifyFile 'src/KH2Trainer.Core/Data/MovementLevels.json' $levels
# Round-trip all 85 JSON values into the exact float32 bits at the original 5 offsets.
$rebuilt=[byte[]]$fmab.Clone()
$json=ConvertFrom-Json -InputObject ($levels -join "`n") -NoEnumerate
for($i=0;$i -lt 5;$i++){
    for($j=0;$j -lt 17;$j++){
        [BitConverter]::GetBytes([single]$json[$i][$j]).CopyTo($rebuilt,24+68*$i+4*$j)
    }
}
Check ((Digest $rebuilt) -eq (Digest $fmab)) 'JSON loses float32 precision'
# Match the IDA disassembly excerpts and follow signed RIP-relative loads/calls.
$spans=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'observed-spans.json') -Raw | ConvertFrom-Json
Check ($spans.Count -eq 19) 'Incomplete IDA comparison'
foreach($sample in $spans){
    Check ((Digest (Span ([int]$sample.rva) $sample.size)) -eq $sample.sha256) "IDA code mismatch $($sample.rva)"
}
function Opcode([int]$address,[string]$expected){
    $actual=[Convert]::ToHexString((Span $address ($expected.Length/2)))
    Check ($actual -eq $expected) ('Instruction {0:x}: {1} != {2}' -f $address,$actual,$expected)
}
function Relative([int]$address,[string]$prefix,[int]$target){
    Opcode $address $prefix
    $p=[int]($address+$prefix.Length/2)
    $delta=[BitConverter]::ToInt32((Span $p 4),0)
    Check ($p+4+$delta -eq $target) ('Relocation {0:x} does not resolve to {1:x}' -f $address,$target)
}
Relative 0x3e93cd '488d15' 0x5c90d8
Opcode 0x5c90d8 '666d616200'
Opcode 0x3e93f8 '418d5102'
Relative 0x3e941c '488905' 0x2ae5778
Relative 0x3e92d0 '4c8b05' 0x2ae5778
Relative 0x401690 'e8' 0x3abcd0
Opcode 0x3abcd0 '803d31b33600127509803d29b336001774108b0518576602c1e80da801750332c0c3b001c3'
# Each rank reader feeds index 0..4 to 401680. High Jump zeroes EDX directly.
foreach($rva in 0x3b5a03,0x3b5a83) {
    Opcode ($rva-2) '33d2'
    Relative $rva 'e8' 0x401680
}
foreach($entry in @(@(0x3a9727,1),@(0x3a9852,1),@(0x3a8516,1),@(0x3cba0e,2),
                    @(0x3a9afa,3),@(0x3a82d2,3),@(0x3a83f4,4),@(0x3a9a1a,4))) {
    Opcode ($entry[0]-5) ('ba0{0}000000' -f $entry[1])
    Relative $entry[0] 'e8' 0x401680
}
foreach($rva in 0x3b5a13,0x3b5a93){Opcode $rva 'f30f1000'}
Opcode 0x3cba7b 'f30f104708'
Opcode 0x3cba86 'f30f104704'
foreach($rva in 0x3a974e,0x3a9879,0x3a8538){Opcode $rva 'f30f104810'}
foreach($rva in 0x3a9773,0x3a989e,0x3a855d){Opcode $rva '8b4614'}
foreach($rva in 0x3a9783,0x3a98ad,0x3a856d){Opcode $rva '8b460c'}
foreach($rva in 0x3a978c,0x3a98b6,0x3a8576){Opcode $rva '8b4618'}
Opcode 0x3a9b7d '0f2f4734'
Opcode 0x3a8352 '0f2f4334'
Opcode 0x401697 'b80500000075050fb6443b20'
# Separate field checks for all three Quick Run consumers and both Dodge Roll consumers.
foreach($rva in 0x3a973d,0x3a9868,0x3a8527,0x3a9aaf,0x3a8488,0x3b5a0e,0x3b5a8e,0x3cba5a,0x3a8328,0x3a9b50){
    Relative $rva 'e8' 0x3e92d0
}
foreach($rva in 0x3a97e8,0x3a9912,0x3a85cf){Opcode $rva 'f30f104e1c'}
foreach($rva in 0x3a9ab7,0x3a848d){Opcode $rva 'f30f104840'}
Relative 0x3a85d4 'e9' 0x3a8492
foreach($rva in 0x3a97ed,0x3a9917,0x3a9abc,0x3a8495){Relative $rva 'e8' 0x3d7e40}
Opcode 0x3d7e40 'f30f1189700d0000c3'
Opcode 0x3d7440 'f30f1089700d00000f57c00f2fc87610'
Relative 0x3d7450 'f30f5c0d' 0x717480
Opcode 0x3d7458 'f30f1189700d0000c3'
foreach($rva in 0x3d4ce9,0x3d68d9){
    Opcode $rva 'f30f1083700d00000f57c90f2fc17610'
    Relative ($rva+16) 'f30f5c05' 0x717480
    Opcode ($rva+24) 'f30f1183700d0000'
}
foreach($rva in 0x3d532e,0x3d65bb){Opcode $rva 'f30f108b700d00000f57c00f2fc8771b'}
# Each nonzero bit from the original growth matrix must name exactly one class-3 ITEM row.
$items=Bytes (Member '03system.bin' 'item')
Check ((Digest $items) -eq 'b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2') 'ITEM mismatch'
$bits=Span 0x5c9f00 25
$abilities=@(for($i=0;$i -lt [BitConverter]::ToInt32($items,4);$i++){
    $p=8+24*$i
    if($items[$p+2] -ne 19){continue}
    [pscustomobject]@{Id=[int][BitConverter]::ToUInt16($items,$p);Bit=[int][BitConverter]::ToUInt16($items,$p+4)
        Class=[int]$items[$p+6];Cost=[int]$items[$p+7];NameId=[int][BitConverter]::ToUInt16($items,$p+8)}
})
Check ($abilities.Count -eq 171 -and @($abilities|Where-Object Class -eq 3).Count -eq 20 -and
       0 -notin $abilities.Bit) 'Ability counts or bit zero changed'
$ids=94,98,102,106,564
$costs=2,2,3,3,3
$labels=@(for($group=0;$group -lt 5;$group++){
    Check ($bits[$group*5+4] -eq 0) "Group $group has a regular rank five bit"
    for($i=0;$i -lt 4;$i++){
        $bit=[int]$bits[$group*5+$i]
        $matchesByBit=@($abilities|Where-Object Bit -eq $bit)
        Check ($matchesByBit.Count -eq 1) "Unknown movement bit $bit"
        $a=$matchesByBit[0]
        Check ($a.Class -eq 3 -and $a.Id -eq ($ids[$group]+$i) -and $a.Cost -eq $costs[$group]) "Incorrect mapping for $bit"
        $en=Caption us sys $a.NameId
        $de=Caption gr sys $a.NameId
        Check ($en -and $de) "Missing label for $bit"
        [ordered]@{Group=$group;Rank=($i+1);Id=$a.Id;Bit=$bit;Ap=$a.Cost;Message=$a.NameId;En=$en;De=$de}
    }
})
VerifyFile 'docs/research/movement-data-20261212/abilities.json' @((ConvertTo-Json -InputObject $labels -Depth 4).Replace("`r`n","`n"))
"Verified 364 FMAB bytes, 5 ranks x 17 float32 values, 20 class-3 abilities, 19 IDA regions and all five Sprint / Dodge Roll countdown paths."
