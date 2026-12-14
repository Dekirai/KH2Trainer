param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
$ErrorActionPreference='Stop'
$openKh=Join-Path $Game 'Modding/openkh'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$dll.dll")) }
function Digest([byte[]]$data) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant() }
$names=@('03system.bin','msg/gr/sys.bar','msg/us/sys.bar')
foreach($lang in 'us','gr','fr','it','sp','fm','uk'){$names += "menu/$lang/mixdata.bar"}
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
$sys=@{}
foreach($lang in 'us','gr') {
    $m=@{}; foreach($r in [OpenKh.Kh2.Msg]::Read((Entry "msg/$lang/sys.bar" 'sys'))){$m[[int]$r.Id]=$r.Data}
    $sys[$lang]=$m
}
function Text([string]$lang,[int]$id) {
    $bytes=$sys[$lang][$id -band 0x7fff]
    if ($null -eq $bytes){ throw "Missing $id in $lang" }
    [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($bytes))
}
$buf=[IO.MemoryStream]::new(); (Entry '03system.bin' 'item').CopyTo($buf); $b=$buf.ToArray(); $buf.Dispose(); $itemDefs=@{}; $all=@{}; $materialOrder=@()
for ($i=0; $i -lt [BitConverter]::ToInt32($b,4); $i++) {
    $off=8+24*$i; $id=[int][BitConverter]::ToUInt16($b,$off)
    $itemDefs[$id]=@([int][BitConverter]::ToUInt16($b,$off+8),[int][BitConverter]::ToUInt16($b,$off+10),[int]$b[$off+2],[int]$b[$off+3],[int][BitConverter]::ToUInt16($b,$off+18))
    if ($b[$off+2] -eq 16) {$materialOrder+=$id}
}
function Item([int]$id) {
    if (!$itemDefs.ContainsKey($id)){ throw "Unknown item $id" }
    if (!$all.ContainsKey($id)){
        $entry=$itemDefs[$id]
        $all[$id]=[ordered]@{id=$id; message=($entry[0] -band 32767); en=(Text us $entry[0]); de=(Text gr $entry[0]); type=$entry[2]; flags=$entry[3]; stock=$entry[4]}
    }
    $all[$id]
}
$p='menu/us/mixdata.bar'
$r=[OpenKh.Kh2.Mixdata.ReciLP]::Read((Entry $p reci)); $rows=@()
foreach($recipe in $r) {
    $ingredients=@(foreach($i in 1..6){$id=$recipe."Ingredient$i"; $n=$recipe."Ingredient${i}Amount"
        if($id){ if ($n -lt 1){throw "Missing amount"}; [ordered]@{item=(Item $id); amount=[int]$n} } elseif($n){throw 'Empty ingredient has quantity'} })
    $upgrade=if ($recipe.UpgradedItem){Item $recipe.UpgradedItem}else{$null}
    $rows += [ordered]@{ordinal=$rows.Count; id=[int]$recipe.Id; recipe=(Item $recipe.Id); method=$recipe.Unlock.ToString(); methodCode=[int]$recipe.Unlock;
        rank=[int]$recipe.Rank; result=(Item $recipe.Item); upgrade=$upgrade; ingredients=$ingredients}
}
$levels=[OpenKh.Kh2.Mixdata.LeveLP]::Read((Entry $p leve)); $lv=@()
foreach($level in $levels){ $lv += [ordered]@{level=$lv.Count+1; exp=[int]$level.Exp; enable=[int]$level.Enable; titleEn=(Text us $level.Title); titleDe=(Text gr $level.Title); effectEn=(Text us $level.Stat); effectDe=(Text gr $level.Stat)} }
$conditions=[OpenKh.Kh2.Mixdata.CondLP]::Read((Entry $p cond))
$co=@(foreach($cond in $conditions){[ordered]@{message=[int]$cond.TextId -band 32767; en=(Text us $cond.TextId); de=(Text gr $cond.TextId); rewardId=$cond.Reward;
    type=$cond.Type.ToString(); materialType=$cond.MaterialType; materialRank=$cond.MaterialRank; selection=$cond.ItemCollect.ToString(); count=$cond.Count; shopUnlock=$cond.ShopUnlock}})
$special=@(foreach($entry in $itemDefs.GetEnumerator() | Sort-Object Name) {
    if ($entry.Value[2] -ne 16) {continue}
    $name=Text us $entry.Value[0]
    if ($name -match 'Energy |Serenity |Bright ') {
        [ordered]@{item=(Item $entry.Key); descriptionEn=(Text us $entry.Value[1]); descriptionDe=(Text gr $entry.Value[1])}
    }
})
$tables=@(foreach($region in 'us','gr','fr','it','sp','fm','uk') {
    $file="menu/$region/mixdata.bar"
    [ordered]@{region=$region; sections=@(foreach($tag in 'reci','leve','cond','exp'){
        $e=Entry $file $tag
        [ordered]@{tag=$tag; size=$e.Length; sha256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($e)).ToLowerInvariant()}
    })}
})
if ($r.Count -ne 30 -or $lv.Count -ne 9 -or @($rows.id|Sort-Object -Unique).Count -ne 30) {throw 'Unexpected recipe/level table'}
$captions=@(foreach($id in 15583,15585,15590,16076,16835,19581) {
    [ordered]@{message=$id; en=(Text us $id); de=(Text gr $id)}
})
[ordered]@{sources=@($names|ForEach-Object {[ordered]@{name=$_; sha256=(Digest $assets[$_])}}); tables=$tables; materials=@($materialOrder|ForEach-Object {Item $_}); recipes=$rows; levels=$lv; collectionRewards=$co; specialMaterials=$special; menuCaptions=$captions} | ConvertTo-Json -Depth 9
