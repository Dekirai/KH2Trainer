param([switch]$Generate, [Parameter(Mandatory)][string]$Game, [string]$OpenKh=(Join-Path $Game 'Modding/openkh'), [string]$Trainer=(Join-Path $PSScriptRoot "../../.."))
$ErrorActionPreference='Stop'

foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
function Entries([byte[]]$bytes) { [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes,$false)) }
$needed=@('00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar')
foreach($stem in 'FIRE','BLIZZARD','THUNDER','CURE','MAGNET','REFLECT'){
    foreach($level in 1..3){
        foreach($suffix in '','lk'){$needed+=('magic/{0}_{1}{2}.mag' -f $stem,$level,$suffix)}
    }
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
$spans=Get-Content (Join-Path $PSScriptRoot 'observed-spans.json') -Raw|ConvertFrom-Json
Check ($spans.Count -eq 12 -and ($spans.rva | Sort-Object -Unique).Count -eq 12) 'Expected 12 unique IDA spans'
foreach($sample in $spans){
    Check ((Digest (Span ([int]$sample.rva) $sample.size)) -eq $sample.sha256) "Executable differs at $($sample.rva)"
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
function Quoted([string]$s){[Text.Json.JsonSerializer]::Serialize[string]($s).Replace('\u0027',"'")}
Check ($files.Count -eq 40) 'Missing source archives'
Check ((Digest $magc) -eq '7b952eae1f236727c003aaab9b621b6c18a2613483c769249850fed92732f9dc' -and
       (Digest $cmd) -eq '5f8fcccc3162f974ddfa9154a5f3354ca34cf46abaa60e6488c2565a5d8bc6e8' -and
       (Digest $items) -eq 'b5b53266702f2f7439155dffed3c31cbabd9f1e13e60212656b316b10241c4a2') 'Original table mismatch'
Check ($files['msg/gr/sys.bar'].sha -eq '1d0be3816f723a7561d34884aa648fc15ada82cbfa0e2e6177b9a427a9a156a5' -and
       $files['msg/us/sys.bar'].sha -eq 'ea2ebef9d7fe394fafd55de64ac78b2c7894e73010fe866acc4b70b1f8e17c72') 'Message archive mismatch'
$pref=@(Entries (Bytes (Member '03system.bin' 'pref'))|Where-Object Name -ceq 'magi')
Check ($pref.Count -eq 1 -and $pref[0].Type -eq 'List') 'Missing magic motion preferences'
$magi=Bytes $pref[0].Stream
Check ($magi.Length -eq 3124 -and (U32 $magi 0) -eq 36 -and
       (Digest $magi) -eq '8b157181142a90d8f8df5e697a1bdb684c1566dcb382d9b76ee1ef931365428d') 'Magic motion preferences'
$cursor=148
foreach($index in 0..35){
    $offset=U32 $magi (4+4*$index)
    if($index%10 -lt 6){
        Check ($offset -eq $cursor) "Unexpected preference offset $index"
        $cursor+=124
    }else{
        Check (!$offset) "Unexpected preference data $index"
    }
}
Check ($cursor -eq $magi.Length) 'Unexpected size of preference records'
Check ((U32 $magc 4) -eq 36 -and (U32 $cmd 4) -eq 751 -and (U32 $items 4) -eq 535) 'Raw table lengths'
Check ($spells.Count -eq 36 -and $commands.Count -eq 751 -and $itemTable.Items.Count -eq 535) 'Table lengths'
Check ((U32 $magc 0) -eq 1 -and (U32 $cmd 0) -eq 2 -and (U32 $items 0) -eq 6) 'Unexpected format'
Check (@($commands|Where-Object Execute -eq 2).Count -eq 19) 'Extra magic actions'
Check (@($itemTable.Items|Where-Object Type -eq 18).Count -eq 6) 'Extra magic items'
$menu=$commands[2]
Check ($menu.Id -eq 2 -and $menu.Execute -eq 2 -and $menu.Argument -eq 2 -and $menu.Cost -eq 0 -and
       $menu.MessageId -eq 33249 -and $menu.DisableForm -eq 0xfd4a -and $menu.Group -eq 2) 'Magic menu mismatch'
$menuEn=Plain us $menu.MessageId
$menuDe=Plain gr $menu.MessageId
$chargeEn=Plain us 7672
$chargeDe=Plain gr 7672
$offEn=Plain us 7673
$offDe=Plain gr 7673
$worldEn=Plain us 539
$worldDe=Plain gr 539
Check ($chargeEn -ceq 'MP Charge' -and $chargeDe -ceq 'MP aufladen' -and $offEn -ceq "Don't MP Charge" -and
       $offDe -ceq 'MP nicht aufladen' -and $menuEn -ceq 'Magic' -and $menuDe -ceq 'Magie') 'Unexpected menu labels'
Check ((Plain gr 7674) -match 'restlichen MP' -and (Plain gr 7675) -match 'nicht genug MP' -and
       (Plain us 7674) -match 'regenerate until full' -and (Plain us 7675) -match 'cannot be used' -and
       (Caption gr sys 22046) -match 'dynamic-triangle' -and (Plain us 22046) -match 'toggles MP Charge') 'MP toggle hints'
$rows=@()
$proof=@()
$familyIds=21,22,23,24,87,88
$familySlots=20,21,22,23,79,80
$familyCosts=12,15,18,255,30,10
$seen=@{}
for($i=0;$i -lt 18;$i++){
    $f=[int][Math]::Floor($i/3)
    $lv=$i%3+1
    $m=$spells[2*$i]
    $item=$itemTable.Items[142+$f]
    $p=8+24*(142+$f)
    Check ($item.Type -eq 18 -and $item.Id -eq $familyIds[$f] -and $item.Slot -eq $familySlots[$f] -and
           $item.Id -eq (U16 $items $p) -and $items[$p+2] -eq 18 -and !$items[$p+3] -and
           (U16 $items ($p+4)) -eq $f -and $item.Slot -eq (U16 $items ($p+18)) -and
           $item.Name -eq (U16 $items ($p+8)) -and $item.Description -eq (U16 $items ($p+10)) -and
           $item.Command -eq (U16 $items ($p+16)) -and $item.Command -eq $spells[6*$f].Command) "Bad magic item $f"
    $byId=@($commands|Where-Object Id -eq $m.Command)
    Check ($byId.Count -eq 1 -and !$seen.ContainsKey([int]$m.Command)) "Nonunique action $($m.Command)"
    $seen[[int]$m.Command]=$true
    $c=$byId[0]
    $index=$commands.IndexOf($c)
    $q=8+48*$index
    Check ($c.Id -eq (U16 $cmd $q) -and $c.Execute -eq 2 -and (U16 $cmd ($q+2)) -eq 2 -and
           $c.Argument -eq $f -and (U16 $cmd ($q+4)) -eq $f -and $c.MessageId -eq (U32 $cmd ($q+8)) -and
           $c.Cost -eq $familyCosts[$f] -and $cmd[$q+28] -eq $c.Cost -and (U32 $cmd ($q+12)) -eq 0x31 -and
           (U16 $cmd ($q+44)) -eq 0 -and $cmd[$q+46] -eq 2) "Bad CMD link $index"
    $en=Plain us $c.MessageId
    $de=Plain gr $c.MessageId
    $itemEn=Plain us $item.Name
    $itemDe=Plain gr $item.Name
    $expectedEn=if($c.Cost -eq 255){'All'}else{[string]$c.Cost}
    $expectedDe=if($c.Cost -eq 255){'Alle'}else{[string]$c.Cost}
    Check ((Plain us $item.Description).EndsWith("MP Cost: $expectedEn") -and
           (Plain gr $item.Description).EndsWith("MP-Verbrauch: $expectedDe")) "ITEM description conflicts with CMD for $de"
    $variantCode=@()
    $asset=@()
    for($v=0;$v -lt 2;$v++){
        $rankIndex=2*$i+$v
        $o=8+56*$rankIndex
        $r=$spells[$rankIndex]
        $path=[Text.Encoding]::ASCII.GetString($magc,$o+4,32).TrimEnd([char]0)
        Check ($r.Id -eq $f -and $magc[$o] -eq $f -and $r.Level -eq $lv -and $magc[$o+1] -eq $lv -and
               $r.World -eq 10*$v -and $magc[$o+2] -eq $r.World -and $r.FileName -ceq $path -and
               $r.Item -eq $item.Id -and (U16 $magc ($o+36)) -eq $item.Id -and
               $r.Command -eq $c.Id -and (U16 $magc ($o+38)) -eq $c.Id -and
               $r.GroundMotion -eq (U16 $magc ($o+40)) -and $r.FinishMotion -eq (U16 $magc ($o+44)) -and
               $r.AirMotion -eq (U16 $magc ($o+48))) "Unexpected MAGC variant $rankIndex"
        Check (($r.FinishMotion -eq 65535) -eq ($f -in 3,4)) 'Finisher mismatch'
        $file=$files[$path]
        Check ($file -and $file.hed -eq 'kh2_fifth.hed') "Missing $path"
        $contents=@(Entries $file.data)
        Check (($contents.Type -join ',') -ceq 'Pax,Bdx,Bdx') "Unexpected member types in $path"
        $asset+=[pscustomobject][ordered]@{World=[int]$r.World;MagcIndex=$rankIndex;File=$path;Size=$file.data.Length
            Sha256=$file.sha;Pax=Digest (Bytes $contents[0].Stream);Bdx0=Digest (Bytes $contents[1].Stream);Bdx1=Digest (Bytes $contents[2].Stream)}
        $variantCode+=('new({0}, {1}, {2}, {3}, {4})' -f $r.World,(Quoted $path),$r.GroundMotion,$r.FinishMotion,$r.AirMotion)
    }
    Check ($asset[0].Bdx0 -eq $asset[1].Bdx0 -and $asset[0].Bdx1 -eq $asset[1].Bdx1 -and
           ($asset[0].Pax -ne $asset[1].Pax) -eq ($f -in 3,5) -and
           ($asset[0].Sha256 -ne $asset[1].Sha256) -eq ($f -in 3,5)) "Unexpected world-specific differences for $en"
    $proof+=[ordered]@{Family=$f;Level=$lv;CmdIndex=$index;Command=[int]$c.Id;Cost=[int]$c.Cost;Message=[int]$c.MessageId
        En=$en;De=$de;Item=[int]$item.Id;Slot=[int]$item.Slot;ItemMessage=[int]$item.Name;Description=[int]$item.Description;Archives=$asset}
    $rows+=('        new({0}, {1}, {2}, {3}, {4}, {5}, {6}, {7}, {8}, {9}, {10},' -f
        $f,$lv,$item.Id,$item.Slot,$c.Id,$c.Cost,$c.MessageId,(Quoted $en),(Quoted $de),(Quoted $itemEn),(Quoted $itemDe))
    $rows+='            '+$variantCode[0]+', '+$variantCode[1]+'),'
}

$source=@(
    '// Generated from KH2 Steam archives by docs/research/magic-data-20261212/verify.ps1.'
    'namespace KH2Trainer.Core;'
    ''
    'public sealed record MagicVariant(int World, string FileName, int GroundMotion, int FinishMotion, int AirMotion)'
    '{'
    '    public bool HasFinisher => FinishMotion != ushort.MaxValue;'
    '}'
    ''
    'public sealed record MagicSpell('
    '    int Family, int Level, int Item, int Slot, int Command, int Cost, int Message,'
    '    string En, string De, string ItemEn, string ItemDe, MagicVariant Standard, MagicVariant PrideLands)'
    '{'
    '    public bool Special => Cost == byte.MaxValue;'
    '    public string Name(bool de) => de ? De : En;'
    '    public string ItemName(bool de) => de ? ItemDe : ItemEn;'
    '    public MagicVariant Variant(int world) => world == 10 ? PrideLands : Standard;'
    '    public string CostLabel(bool de) => Special ? (de ? "Alle MP" : "All MP")'
    '        : Cost.ToString(System.Globalization.CultureInfo.InvariantCulture) + " MP";'
    '}'
    ''
    'public static class MagicCatalog'
    '{'
    '    public static IReadOnlyList<MagicSpell> All { get; } = Array.AsReadOnly<MagicSpell>(['
)
$source+=$rows
$source+=@(
    '    ]);'
    ''
    '    public static MagicSpell Get(int family, int level)'
    '    {'
    '        if (family is < 0 or > 5) throw new ArgumentOutOfRangeException(nameof(family));'
    '        if (level is < 1 or > 3) throw new ArgumentOutOfRangeException(nameof(level));'
    '        return All[3 * family + level - 1];'
    '    }'
    ''
    '    public static MagicSpell? Find(int command) => All.FirstOrDefault(x => x.Command == command);'
    '    public static MagicSpell ByCommand(int command) => Find(command) ?? throw new ArgumentOutOfRangeException(nameof(command));'
    ''
)
$source+='    public static string Menu(bool de) => de ? '+(Quoted $menuDe)+' : '+(Quoted $menuEn)+';'
$source+='    public static string PrideLands(bool de) => de ? '+(Quoted $worldDe)+' : '+(Quoted $worldEn)+';'
$source+='    public static string Charge(bool enabled, bool de) => enabled'
$source+='        ? (de ? '+(Quoted $chargeDe)+' : '+(Quoted $chargeEn)+')'
$source+='        : (de ? '+(Quoted $offDe)+' : '+(Quoted $offEn)+');'
$source+='}'
VerifyFile 'src/KH2Trainer.Core/MagicCatalog.cs' $source
VerifyFile 'docs/research/magic-data-20261212/spells.json' @((ConvertTo-Json -InputObject $proof -Depth 7).Replace("`r`n","`n"))
Write-Host 'PASS magic data: 6 items, 18 spells, 36 MAGC variants, 751 commands, 535 items, two SYS catalogs, 12 IDA spans'
