param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-', [ValidateSet('us','gr')][string]$AreaLocale='us')
$ErrorActionPreference='Stop'
# Reuse the hash-checked retail HED/PKG reader and original system text decoder.
. (Join-Path $PSScriptRoot '../journal-20261208/synthesis/read-recipe-tables.ps1') -Game $Game | Out-Null
function DisplayText($lang,[int]$id) {
    $clean=(Text $lang $id) -replace '\{:width [0-9]+\}','' -replace '\{:icon [\w-]+\}',''
    if (!$clean -or $clean.Contains('{:')) {throw "Unknown name encoding $id"}
    return $clean
}
$stream=Entry '03system.bin' 'shop'
$table=[OpenKh.Kh2.SystemData.Shop]::Read($stream)
$baseInv=16+24*$table.ShopEntries.Count
$baseProd=$baseInv+8*$table.InventoryEntries.Count
$warehouseUnlocks=@{}
foreach($reward in $co) {
    if ($reward.type -eq 'ShopUpgrade' -and $reward.shopUnlock -ge 73 -and $reward.shopUnlock -le 96) {
        $flag=[int]$reward.shopUnlock
        if ($warehouseUnlocks.ContainsKey($flag)) {throw "Duplicate material condition $flag"}
        $warehouseUnlocks[$flag]=[ordered]@{Flag=$flag; Count=[int]$reward.count; Message=$reward.message;
            En=(DisplayText us $reward.message); De=(DisplayText gr $reward.message)}
    }
}
$shops=@(foreach($row in $table.ShopEntries) {
    $start=([int]$row.InventoryOffset-$baseInv)/8
    if ($start -lt 0 -or $start -ne [Math]::Truncate($start) -or $start+$row.InventoryCount -gt $table.InventoryEntries.Count) {throw 'Bad shop inventory span'}
    $offers=@(for($j=0; $j -lt $row.InventoryCount; $j++) {
        $inventory=$table.InventoryEntries[$start+$j]
        $first=([int]$inventory.ProductOffset-$baseProd)/2
        if ($first -lt 0 -or $first -ne [Math]::Truncate($first) -or $first+$inventory.ProductCount -gt $table.ProductEntries.Count) {throw 'Bad product span'}
        $flag=[int]$inventory.UnlockEventID
        if ($flag -eq 65535) {$flag=-1} elseif (!$warehouseUnlocks.ContainsKey($flag)) {throw "Undecoded stock requirement $flag"}
        [ordered]@{Flag=$flag; Items=@(for($k=0;$k -lt $inventory.ProductCount;$k++){[int]$table.ProductEntries[$first+$k].ItemID})}
    })
    [ordered]@{Id=[int]$row.ShopID; Command=[int]$row.CommandArgument; Visit=[int]$row.UnlockMenuFlag; Mask=[int]$row.ExtraInventoryBitMask;
        Message=([int]$row.NameID -band 32767); En=(DisplayText us $row.NameID); De=(DisplayText gr $row.NameID); Groups=$offers}
})
$ids=@($table.ProductEntries.ItemID | Sort-Object -Unique)
$definitions=[OpenKh.Kh2.SystemData.Item]::Read((Entry '03system.bin' 'item'))
$items=@(foreach($def in $definitions.Items | Where-Object Id -in $ids | Sort-Object Id) {
    [ordered]@{Id=[int]$def.Id; Type=[int]$def.Type; Buy=[int]$def.ShopBuy; Sell=[int]$def.ShopSell; Message=([int]$def.Name -band 32767);
        En=(DisplayText us $def.Name); De=(DisplayText gr $def.Name)}
})
$commands=[OpenKh.Kh2.SystemData.Cmd]::Read((Entry '03system.bin' 'cmd'))
$sites=@(& (Join-Path $PSScriptRoot 'read-shop-locations.ps1') -Game $Game -ShopRows $table.ShopEntries -Commands $commands -AreaLocale $AreaLocale)
foreach($s in $shops){$s.Places=@($sites|Where-Object Shop -eq $s.Id)}
if ($shops.Count -ne 21 -or $items.Count -ne 59 -or $table.InventoryEntries.Count -ne 333 -or $table.ProductEntries.Count -ne 404 -or $warehouseUnlocks.Count -ne 24) {throw 'Unexpected Steam shop tables'}
[ordered]@{Shops=$shops; Items=$items; Conditions=@($warehouseUnlocks.Values|Sort-Object { $_.Flag })} | ConvertTo-Json -Depth 7
