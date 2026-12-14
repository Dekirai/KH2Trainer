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
$pe=[BitConverter]::ToInt32($exe,60);$sections=[BitConverter]::ToUInt16($exe,$pe+6);$sectionTable=$pe+24+[BitConverter]::ToUInt16($exe,$pe+20)
function Span([int]$rva,[int]$size){
    for($i=0;$i -lt $sections;$i++){
        $p=$sectionTable+$i*40;$va=[BitConverter]::ToInt32($exe,$p+12);$length=[BitConverter]::ToInt32($exe,$p+16)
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
$items=Bytes (Member '03system.bin' 'item')
Check ((Digest $items) -eq 'b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2') 'ITEM mismatch'
$table=[OpenKh.Kh2.SystemData.Item]::Read((Member '03system.bin' 'item'))
function U16([int]$p){[int][BitConverter]::ToUInt16($items,$p)}
Check ($table.Items.Count -eq 535 -and $table.Stats.Count -eq 151) 'Count'
function NameOf([int]$id,[string]$lang){
    if(!$id){ return '' }
    $item=@($table.Items|Where-Object Id -eq $id)
    Check ($item.Count -eq 1) "Unknown name $id"
    (Caption $lang sys $item[0].Name).Replace([char]0xB4,[char]0x27)
}
$rows=@(for($i=0;$i -lt 535;$i++){
    $off=8+24*$i
    $row=$table.Items[$i]
    if($row.Type -ne 15){continue}
    $id=U16 $off
    $statId=U16 ($off+4)
    $stat=@($table.Stats | Where-Object Id -eq $statId)
    Check ($stat.Count -eq 1) "Missing stat $statId"
    $k=$table.Stats.IndexOf($stat[0])
    $p=16+24*535+16*$k
    $ability=U16 ($p+2)
    Check ($id -eq $row.Id -and $items[$off+2] -eq 15 -and $items[$off+3] -eq 0 -and $row.Slot -eq (U16 ($off+18)) -and
           $row.Slot -lt 320 -and $statId -eq (U16 $p) -and $ability -eq $stat[0].Ability -and
           $row.Name -eq (U16 ($off+8)) -and $items[$p+4] -eq $stat[0].Attack -and $items[$p+5] -eq $stat[0].Magic -and
           $items[$p+6] -eq 0 -and $items[$p+7] -eq $stat[0].AbilityPoints) "Item field mismatch $id"
    [pscustomobject][ordered]@{
        Id=[int]$id;Index=$i;Slot=[int]$row.Slot;Title=[int]$row.Name;StatId=$statId;StatIndex=$k
        Ap=[int]$items[$p+7];Strength=[int]$items[$p+4];Magic=[int]$items[$p+5];Ability=[int]$ability
        En=(NameOf $id us);De=(NameOf $id gr);AbilityEn=(NameOf $ability us);AbilityDe=(NameOf $ability gr)
    }
})
Check ($rows.Count -eq 33 -and ($rows.Slot|Sort-Object -Unique).Count -eq 33) 'Accessory inventory'
foreach($row in $table.Items){
    $type=[int]$row.Type
    if($type -lt 2 -or $type -gt 14){continue}
    $key=if($type -eq 14){$row.Flag1}else{$row.StatEntry}
    Check (!($rows|Where-Object { $_.StatId -eq $key -and $_.Ap })) 'AP on other equipment'
}
Check (@($table.Stats|Where-Object { $_.AbilityPoints -and $_.Id -notin $rows.StatId }).Count -eq 0) 'Unhandled AP source'
Check (@($rows|Where-Object { !$_.En -or !$_.De -or ($_.Ability -and (!$_.AbilityEn -or !$_.AbilityDe)) }).Count -eq 0) 'Missing labels'
$parts=@('// Generated from verified Steam code by docs/research/element-scan-20261212/verify.ps1')
$pins=@('// Generated by verify.ps1 from the Steam executable and the original ITEM and STAT rows.','constexpr Pin Decisions[]={')
foreach($pin in @(@(0x3e39a0,45),@(0x3e3ef0,37),@(0x41e8e0,70),@(0x3c1fcf,42),@(0x3c1190,88),@(0x2fcc31,54),@(0x3592e3,151),@(0x355029,60),@(0x3c4a83,36),@(0x3c4e20,30))){
    $data=Span $pin[0] $pin[1]
    $parts+=Fixture ('0x{0:x}' -f $pin[0]) $data
    $hash=[bigint]14695981039346656037
    foreach($b in $data){$hash=(($hash -bxor $b)*1099511628211) % ([bigint]1 -shl 64)}
    $pins+=('    {{0x{0:x},{1},0x{2:x16}ULL}},' -f $pin[0],$pin[1],[uint64]$hash)
}
function VerifyFile([string]$path,$lines){
    $path=Join-Path $Trainer $path
    $text=($lines -join "`n")+"`n"
    if($Generate){[IO.File]::WriteAllText($path,$text,[Text.UTF8Encoding]::new($false))}
    Check ([IO.File]::ReadAllText($path).Replace("`r`n","`n") -ceq $text) "Mismatched $path"
}

$pins+='};','constexpr Accessory Catalog[]={'
foreach($r in $rows){
    $item=[BitConverter]::ToUInt64($items,8+24*$r.Index)
    $stat=[BitConverter]::ToUInt64($items,16+24*535+16*$r.StatIndex)
    $pins+=('    {{{0},{1},{2},{3},0x{4:x16}ULL,0x{5:x16}ULL}},' -f $r.Index,$r.StatIndex,$r.Slot,$r.Title,$item,$stat)
}
$pins+='};'
$parts+=Fixture 'Items' $items[0..12847]
$parts+=Fixture 'Stats' $items[12848..15271]
VerifyFile 'tests/KH2Trainer.Bridge.Tests/AccessoryFixture.inl' $parts
VerifyFile 'src/KH2Trainer.Bridge/AccessoryRows.inl' $pins
VerifyFile 'src/KH2Trainer.Core/Data/AccessoryAp.json' @((ConvertTo-Json -InputObject $rows -Depth 4).Replace("`r`n","`n"))
'Confirmed 535 items, 151 stat rows, 33 accessories, four accessory abilities and 10 code windows.'
