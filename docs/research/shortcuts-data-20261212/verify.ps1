param([switch]$Generate, [switch]$Search, [Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Trainer=(Join-Path $PSScriptRoot "../../.."),
    [string]$MagicSource=(Join-Path $Trainer 'src/KH2Trainer.Core/MagicCatalog.cs'))
$ErrorActionPreference='Stop'

foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
function Entries([byte[]]$bytes) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) }
$needed=@('00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar','msg/us/tt.bar','msg/gr/tt.bar','msg/us/hb.bar','msg/gr/hb.bar')
if($Search){
    $needed+=Get-Content (Join-Path $OpenKh 'resources/kh2idx.txt')|Where-Object {$_ -match '^msg/(us|gr)/(?!(?:font|place))\w+.bar$'}
    $needed=@($needed|Sort-Object -Unique)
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
        $files[$name]=@{sha=$sha; data=$data; hed=$hed.Name}
    }}finally{$pkg.Dispose();$ix.Dispose()}
}
function Member($file,$member){
    $m=@(Entries $files[$file].data | Where-Object Name -eq $member)
    if($m.Count -ne 1){throw "Missing or ambiguous $file/$member"}; $m[0].Stream
}
$catalogs=@{}
foreach($lang in 'us','gr'){
    foreach($tbl in 'sys','tt','hb'){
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
$magc=Bytes (Member '00battle.bin' 'magc')
$items=Bytes (Member '03system.bin' 'item')
$cmd=Bytes (Member '03system.bin' 'cmd')
$spells=[OpenKh.Kh2.Battle.Magc]::Read((Member '00battle.bin' 'magc'))
$commands=[OpenKh.Kh2.SystemData.Cmd]::Read((Member '03system.bin' 'cmd'))
$itemTable=[OpenKh.Kh2.SystemData.Item]::Read((Member '03system.bin' 'item'))
function U16([byte[]]$bytes,[int]$index){ [int][BitConverter]::ToUInt16($bytes,$index) }
function U32([byte[]]$bytes,[int]$index){ [BitConverter]::ToUInt32($bytes,$index) }
function VerifyFile([string]$relative,[string[]]$lines){
    $path=Join-Path $Trainer $relative
    $text=($lines -join "`n")+"`n"
    if($Generate){[IO.File]::WriteAllText($path,$text,[Text.UTF8Encoding]::new($false))}
    Check ([string]::Equals([IO.File]::ReadAllText($path).Replace("`r`n","`n"),$text,[StringComparison]::Ordinal)) "Content differs in $relative"
}
function Plain([string]$lang,[int]$id){
    $text=Caption $lang sys $id
    Check $text "No text for $lang/$id"
    (($text -replace '\{:[^}]+\}','') -replace '\s+',' ').Trim().Replace([char]0xB4,[char]0x27)
}
Check ($files.Count -eq $needed.Count) 'Missing source archives'
Check ((Digest $magc) -eq '7b952eae1f236727c003aaab9b621b6c18a2613483c769249850fed92732f9dc' -and
       (Digest $cmd) -eq '5f8fcccc3162f974ddfa9154a5f3354ca34cf46abaa60e6488c2565a5d8bc6e8' -and
       (Digest $items) -eq 'b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2') 'Original table mismatch'
Check ($files['msg/gr/sys.bar'].sha -eq '1d0be3816f723a7561d34884aa648fc15ada82cbfa0e2e6177b9a427a9a156a5' -and
       $files['msg/us/sys.bar'].sha -eq 'ea2ebef9d7fe394fafd55de64ac78b2c7894e73010fe866acc4b70b1f8e17c72') 'Message archive mismatch'

Check ($files['msg/gr/tt.bar'].sha -eq 'b89f7db8a34552e21bb4c89678ca8562af76dcae273fa68581350abadf583c79' -and
       $files['msg/us/tt.bar'].sha -eq '17f11afd39f4a1ccd19cffc0d1755921f9e61a1e229c9ef1539d25f37d5539a3' -and
       $files['msg/gr/hb.bar'].sha -eq '44139584515390d6461494f19b59f606cfd989ea34710f652b76361a8ba2dc8e' -and
       $files['msg/us/hb.bar'].sha -eq 'ebe137f72a80050e59465148e34cda27ad8e777cd2bc6e599b62d5ef9f3091ef') 'Tutorial messages mismatch'
foreach($lang in 'us','gr'){
    Check ((Caption $lang tt 16130) -match 'dynamic-l1.+dynamic-cross' -and
           (Caption $lang hb 17624) -match 'dynamic-l1') "Original tutorial icons $lang"
    Check ((Plain $lang 7671) -match 'shortcut|Kurzbefehl' -and
           (Plain $lang 15241) -match 'shortcut|Kurzbefehl') "Original menu descriptions $lang"
}
Check ((Caption gr tt 16130) -match 'z\.B\.') 'German example marker'
if($Search){
    $count=0
    foreach($name in $files.Keys|Sort-Object){
        if($name -notmatch '^msg/'){continue}
        foreach($entry in Entries $files[$name].data){
            if($entry.Type -ne 'List'){continue}
            foreach($row in [OpenKh.Kh2.Msg]::Read($entry.Stream)){
                $cap=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($row.Data)) -replace '\r?\n',' '
                $count++
                if($cap -match 'shortcut|short.cut|kurzbefehl|quick.slot|schnellwahl|dynamic-l1|button-l1|dynamic-.*dynamic-.*dynamic-.*dynamic-'){
                    $icons=[regex]::Matches($cap,'\{:icon ((dynamic|button)-[^}]+)\}')|ForEach-Object {$_.Groups[1].Value}
                    Write-Host "$name $($row.Id) $($icons -join ' ')"
                }
            }
        }
    }
    Write-Host "Scanned $count messages in $($files.Count-2) BARs"
}
$spans=Get-Content (Join-Path $PSScriptRoot 'observed-spans.json') -Raw|ConvertFrom-Json
Check ($spans.Count -eq 36 -and ($spans.rva | Sort-Object -Unique).Count -eq 36) 'Expected 36 unique IDA spans'
foreach($sample in $spans){
    Check ((Digest (Span ([int]$sample.rva) $sample.size)) -eq $sample.sha256) "Executable differs at $($sample.rva)"
}
$limits=Span 0x5C9678 8
$masks=Span 0x5C4EE0 32
Check ($spells.Count -eq 36 -and $commands.Count -eq 751 -and $itemTable.Items.Count -eq 535) 'Table lengths'
Check ((U32 $magc 0) -eq 1 -and (U32 $cmd 0) -eq 2 -and (U32 $items 0) -eq 6) 'Unexpected format'
Check (@($commands|Where-Object Execute -eq 2).Count -eq 19) 'Extra magic actions'
Check (@($itemTable.Items|Where-Object Type -eq 18).Count -eq 6) 'Extra magic items'
Check (@($itemTable.Items|Where-Object Type -eq 0).Count -eq 7) 'Extra consumables'
$cmdById=@{}
foreach($c in $commands){
    $key=[int]$c.Id
    Check (!$cmdById.ContainsKey($key)) "Duplicate command $key"
    $cmdById[$key]=$c
}
function CommandRow([int]$number,[int]$kind,[int]$argument,[int]$item,[int]$level){
    $c=$cmdById[$number]
    Check $c "Missing command $number"
    $index=$commands.IndexOf($c)
    $q=8+48*$index
    Check ($c.Id -eq (U16 $cmd $q) -and $c.Execute -eq $kind -and (U16 $cmd ($q+2)) -eq $kind -and
           $c.Argument -eq $argument -and (U16 $cmd ($q+4)) -eq $argument -and
           $c.MessageId -eq (U32 $cmd ($q+8)) -and $cmd[$q+28] -eq $c.Cost -and
           $number -ne 81 -and $cmd[$q+7] -ne 1 -and (U16 $cmd ($q+44)) -eq 0) "Bad CMD link $index"
    $en=Plain us $c.MessageId
    $de=Plain gr $c.MessageId
    [pscustomobject][ordered]@{Command=$number;CmdIndex=$index;Execute=$kind;Argument=$argument;Item=$item;Level=$level
        Cost=[int]$c.Cost;Message=[int]$c.MessageId;En=$en;De=$de;Submenu=[int]$cmd[$q+6];Override=[int]$cmd[$q+7]}
}
function CatalogLine($row,[string]$kind){
    '        new({0}, ShortcutKind.{1}, {2}, {3}, "{4}", "{5}"),' -f $row.Command,$kind,$row.Item,$row.Cost,$row.En,$row.De
}
$empty=CommandRow 0 0 0 0 0
Check ($empty.En -ceq '-' -and $empty.De -ceq '-' -and !$empty.Cost) 'Empty placeholder'
$rows=@($empty)
$source=@()
$slots=@()
$itemLinks=@()
foreach($it in $itemTable.Items|Where-Object Type -in 0,18){
    $index=$itemTable.Items.IndexOf($it)
    $p=8+24*$index
    $id=[int]$it.Id
    $type=[int]$it.Type
    $baseCmd=[int]$it.Command
    $arg=U16 $items ($p+4)
    Check ($id -eq (U16 $items $p) -and $items[$p+2] -eq $type -and $it.Slot -eq (U16 $items ($p+18)) -and
           $it.Name -eq (U16 $items ($p+8)) -and $baseCmd -eq (U16 $items ($p+16))) "Bad item $id"
    $itemLinks+=[ordered]@{Item=$id;ItemIndex=$index;Type=$type;Name=[int]$it.Name;BaseCommand=$baseCmd;Argument=$arg;Slot=[int]$it.Slot}
    if($type -eq 0){
        Check ($index -eq $id-1 -and $id -in 1..7 -and (23,20,21,22,242,243,244)[$index] -eq $baseCmd) "Item command $id"
        $row=CommandRow $baseCmd 3 $id $id 0
        Check ($row.Message -eq $it.Name -and !$row.Cost) "Item name $id"
        $rows+=$row
        $source+=CatalogLine $row 'Item'
        continue
    }
    Check ($index -eq 142+$arg -and $arg -in 0..5 -and $baseCmd -eq $spells[6*$arg].Command) "Family $arg"
    for($level=1;$level -le 3;++$level){
        $n=6*$arg+2*($level-1)
        $number=[int]$spells[$n].Command
        foreach($v in 0,1){
            $o=8+56*($n+$v)
            Check ($magc[$o] -eq $arg -and $magc[$o+1] -eq $level -and $magc[$o+2] -eq 10*$v -and
                   (U16 $magc ($o+36)) -eq $id -and (U16 $magc ($o+38)) -eq $number) "MAGC $n"
        }
        $rows+=CommandRow $number 2 $arg $id $level
    }
}
Check ($rows.Count -eq 26 -and $rows.Command -notcontains 554 -and $cmdById[554].Argument -eq 4) 'Wrong assignment set'
for($i=0;$i -lt 4;++$i){
    $number=U16 $limits (2*$i)
    $mask=[BitConverter]::ToUInt64($masks,8*$i)
    Check ($number -eq (698,701,704,683)[$i] -and $mask -eq (1UL -shl (24+$i))) "Bad PE slot $i"
    $row=CommandRow $number 707 $number 0 0
    Check ($row.Cost -eq (60,75,65,80)[$i]) "Limit cost $number"
    $rows+=$row
    $source+=CatalogLine $row 'Limit'
    $slots+=[ordered]@{Index=$i;SaveOffset='0x{0:X4}' -f (0x36F8+2*$i);Mask='0x{0:X8}' -f $mask;Limit=$number}
}
Check ($rows.Count -eq 30 -and ($rows.Command|Sort-Object -Unique).Count -eq 30) 'Command set'
$core=Join-Path $Trainer 'src/KH2Trainer.Core/ShortcutCatalog.cs'
$catalog=[IO.File]::ReadAllText($core).Replace("`r`n","`n")
$magic=[IO.File]::ReadAllText($MagicSource).Replace("`r`n","`n")
Check ((Digest ([Text.Encoding]::UTF8.GetBytes($magic))) -eq '1a43e212d3343c81feca3ab6b782f8c48772241e142ea5570b232224fec4d3e5') 'Original .42 MagicCatalog.cs mismatch'
foreach($row in $rows|Where-Object Execute -eq 2){
    $prefix='new({0}, {1}, {2}, {3}, {4}, {5}, {6}, "{7}", "{8}",' -f $row.Argument,$row.Level,$row.Item,
        $itemTable.Items[142+$row.Argument].Slot,$row.Command,$row.Cost,$row.Message,$row.En,$row.De
    Check ($magic.Contains($prefix)) "MagicCatalog $($row.Command)"
}
$lines=$catalog.Split("`n")|Where-Object { $_ -match '^ +new\(\d+, ShortcutKind\.(Item|Limit),' }
Check ([string]::Equals(($source -join "`n"),($lines -join "`n"),[StringComparison]::Ordinal)) 'ShortcutCatalog item or Limit rows'
Check ($catalog.Contains('new(0, ShortcutKind.Empty, 0, 0, "Empty", "Leer")') -and
       $catalog.Contains('..MagicCatalog.All.Select(') -and $catalog.Contains('1UL << (24 + Index(index))')) 'Missing shortcut sources'
$proof=[ordered]@{Slots=$slots;Items=$itemLinks;Commands=$rows}
VerifyFile 'docs/research/shortcuts-data-20261212/shortcuts.json' @((ConvertTo-Json -InputObject $proof -Depth 7).Replace("`r`n","`n"))
Write-Host 'PASS shortcuts data: 4 slots, 7 items, 18 spells, 4 limits, 30 commands, 36 IDA spans'
