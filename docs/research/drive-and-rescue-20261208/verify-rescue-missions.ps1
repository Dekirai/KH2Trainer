param([string]$Game = 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
$ErrorActionPreference = 'Stop'
$openKh = Join-Path $Game 'Modding/openkh'
$loose = Join-Path $openKh 'data/kh2'
foreach ($lib in 'OpenKh.Egs','OpenKh.Kh2') {
    [void][Reflection.Assembly]::LoadFrom((Join-Path $openKh "$lib.dll"))
}
function Digest([byte[]]$bytes) {
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
}
function Entries([byte[]]$bytes) {
    [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($bytes, $false))
}
function Table-Bytes($entry) {
    $stream = [IO.MemoryStream]::new()
    try { $entry.Stream.Position=0; $entry.Stream.CopyTo($stream); return ,$stream.ToArray() } finally { $stream.Dispose() }
}
function Mission-Sites($commands, [string]$branch = '') {
    $ordinal=0
    foreach($command in $commands) {
        if ($command -is [OpenKh.Kh2.Ard.AreaDataScript+Mission]) {
            [pscustomobject]@{command=$command; branch=$branch; siblings=$commands}
        } elseif ($command -is [OpenKh.Kh2.Ard.AreaDataScript+If]) {
            Mission-Sites $command.Commands "$branch/if@$ordinal"
        }
        $ordinal++
    }
}
$langs = @('us','gr','fr','it','sp')
$paths = @('00objentry.bin','menu/us/jiminy.bar','msg/us/place.bin','msg/gr/place.bin')
foreach ($lang in $langs) {
    $paths += @(Get-ChildItem (Join-Path $loose "msn/$lang") -File -Filter '*.bar' | ForEach-Object { "msn/$lang/$($_.Name)" })
    $paths += @(Get-ChildItem (Join-Path $loose "ard/$lang") -File -Filter '*.ard' | ForEach-Object { "ard/$lang/$($_.Name)" })
}
foreach ($lang in 'us','gr') {
    foreach ($table in 'jm','sys','al','bb','ca','eh','he','mu') { $paths += "msg/$lang/$table.bar" }
}
$wanted = @{}
$assets = @{}
foreach ($name in $paths) {
    $key = [Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))
    $wanted.Add($key,$name)
}
foreach ($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $idx=$hed.OpenRead()
    $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {
        foreach ($entry in [OpenKh.Egs.Hed]::Read($idx)) {
            $name=$wanted[[Convert]::ToHexString($entry.MD5)]
            if (!$name) { continue }
            $pkg.Position=$entry.Offset
            $raw=[byte[]]::new($entry.DataLength)
            $pkg.ReadExactly($raw)
            $data=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
            if ($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $data)) { throw "Conflicting retail bytes in $name" }
            $assets[$name]=$data
        }
    } finally { $idx.Dispose(); $pkg.Dispose() }
}
foreach ($name in $paths) { if (!$assets.ContainsKey($name)) { throw "Missing $name" } }
$msg = @{}
foreach ($path in $paths | Where-Object { $_ -like 'msg/*.bar' }) {
    $table=[IO.Path]::GetFileNameWithoutExtension($path)
    $entry=@(Entries $assets[$path] | Where-Object Name -eq $table)
    if ($entry.Length -ne 1) { throw "Ambiguous $path" }
    $dict=@{}
    foreach ($item in [OpenKh.Kh2.Msg]::Read($entry[0].Stream)) { $dict[[int]$item.Id]=$item.Data }
    $msg[$path]=$dict
}
function LocalText([string]$lang,[string]$table,[int]$id) {
    $dict=$msg["msg/$lang/$table.bar"]
    if ($null -eq $dict -or !$dict.ContainsKey($id)) { return $null }
    [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($dict[$id]))
}
$objects=@{}
foreach ($obj in [OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($assets['00objentry.bin'],$false))) { $objects[[int]$obj.ObjectId]=$obj }
$journal=@([OpenKh.Kh2.Jiminy.Char]::Read((Entries $assets['menu/us/jiminy.bar'] | Where-Object Name -eq 'char').Stream))
$places=@{}
foreach($language in 'us','gr') { $places[$language]=[OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($assets["msg/$language/place.bin"],$false)) }
$catalog=@{}
$archives=@{}
$counts=[ordered]@{}
foreach ($lang in $langs) {
    $count=0; $yes=0
    foreach ($path in $paths | Where-Object { $_ -like "msn/$lang/*" } | Sort-Object) {
        $count++
        $id=[IO.Path]::GetFileNameWithoutExtension($path)
        $row=@(Entries $assets[$path] | Where-Object { [int]$_.Type -eq 2 } | Select-Object -First 1)
        if ($row.Length -ne 1 -or $row[0].Stream.Length -lt 28) { throw "Missing descriptor $path" }
        $data=Table-Bytes $row[0]
        $num=[BitConverter]::ToUInt16($data,2)
        $flags=[BitConverter]::ToUInt16($data,4)
        $hint=[BitConverter]::ToUInt16($data,10)
        $canRescue=($flags -band 0x200) -ne 0
        if ($lang -eq 'us') {
            $archives[$id]=[ordered]@{missionId=$num; flags=$flags; permitted=$canRescue; archiveSha256=(Digest $assets[$path]); descriptorSha256=(Digest $data)}
        } elseif (!$archives.ContainsKey($id) -or $archives[$id].missionId -ne $num -or $archives[$id].flags -ne $flags) {
            throw "Regional mission ID/flags disagree for $path"
        }
        if (!$canRescue) { continue }
        $yes++
        if ($lang -eq 'us') {
            $world=$id.Substring(0,2).ToLowerInvariant()
            $catalog[$id]=[ordered]@{name=$id; missionId=$num; flags=$flags; objectiveMessage=$hint;
                objectiveEn=(LocalText 'us' $world $hint); objectiveDe=(LocalText 'gr' $world $hint); languages=[ordered]@{}; programs=@()}
        }
        $catalog[$id].languages[$lang]=[ordered]@{archiveSha256=(Digest $assets[$path]); descriptorSha256=(Digest $data); objectiveMessage=$hint}
    }
    $counts[$lang]=[ordered]@{descriptors=$count; permit=$yes}
}
$scriptCount=0; $programCount=0; $missionLoads=0; $problems=@(); $usMissionCommands=@()
foreach ($path in $paths | Where-Object { $_ -like 'ard/us/*' } | Sort-Object) {
    $areaEntries=@(Entries $assets[$path])
    $world=[IO.Path]::GetFileNameWithoutExtension($path).Substring(0,2)
    $roomNum=[int]([IO.Path]::GetFileNameWithoutExtension($path).Substring(2))
    foreach ($script in $areaEntries | Where-Object Type -eq AreaDataScript) {
        $scriptCount++
        try { $programs=@([OpenKh.Kh2.Ard.AreaDataScript]::Read($script.Stream)) }
        catch { $problems+="$path/$($script.Name): $($_.Exception.GetBaseException().Message)"; continue }
        foreach ($prog in $programs) {
            $programCount++
            foreach ($site in Mission-Sites $prog.Functions) {
                $m=$site.command
                $missionLoads++
                $usMissionCommands+="$([IO.Path]::GetFileName($path))/$($script.Name)/$($prog.ProgramId)$($site.branch)/$($m.Unk00)/$($m.Value)"
                if (!$catalog.ContainsKey([string]$m.Value)) { continue }
                $item=$catalog[[string]$m.Value]
                if ([int]$m.Unk00 -ne $item.missionId) { throw "Mismatched $path / $($m.Value) id" }
                $spawnObjects = @()
                foreach ($spawn in $site.siblings | Where-Object { $_.GetType().Name -eq 'Spawn' }) {
                    $spawnEn=@($areaEntries | Where-Object { $_.Type -eq 'AreaDataSpawn' -and $_.Name -eq $spawn.SpawnSet })
                    if ($spawnEn.Length -ne 1) { throw "Missing spawn set $($spawn.SpawnSet) in $path" }
                    $spawnEn[0].Stream.Position=0
                    $ids=@([OpenKh.Kh2.Ard.SpawnPoint]::Read($spawnEn[0].Stream) | ForEach-Object { $_.Entities } | ForEach-Object { [int]$_.ObjectId } | Sort-Object -Unique)
                    foreach ($oid in $ids) {
                        $obj=$objects[$oid]
                        if ($null -eq $obj) { continue }
                        if ($obj.ModelName -notmatch '^[BEN]_') { continue }
                        $objAliases=@($objects.Values | Where-Object { $_.ModelName -in $obj.ModelName,($obj.ModelName+'_GM') } | Sort-Object ObjectId)
                        $names=@(foreach($alias in $objAliases) {
                            $titles=@($journal | Where-Object { $_.ObjectId -eq $alias.ObjectId -and $_.Title -gt 0 } | Select-Object -ExpandProperty Title -Unique | Sort-Object)
                            foreach($title in $titles) {
                                [ordered]@{objectId=[int]$alias.ObjectId; model=$alias.ModelName; message=[int]$title; en=(LocalText 'us' 'jm' $title); de=(LocalText 'gr' 'jm' $title)}
                            }
                        })
                        $spawnObjects+=[ordered]@{set=$spawn.SpawnSet; id=$oid; model=$obj.ModelName; journal=$names}
                    }
                }
                $enId=$places['us'][$world][$roomNum].MessageId -band 0x7fff
                $deId=$places['gr'][$world][$roomNum].MessageId -band 0x7fff
                $item.programs+= [ordered]@{area=$path; areaSha256=(Digest $assets[$path]); script=$script.Name; program=[int]$prog.ProgramId; branch=$site.branch;
                    roomMessageEn=$enId; roomMessageDe=$deId; roomEn=(LocalText 'us' 'sys' $enId); roomDe=(LocalText 'gr' 'sys' $deId);
                    commands=@($prog.Functions | ForEach-Object {$_.ToString()}); actors=$spawnObjects}
            }
        }
    }
}
$regionalCommands=[ordered]@{}
foreach($language in 'gr','fr','it','sp') {
    $loads=@(); $programsRead=0; $scriptsRead=0
    foreach($path in $paths | Where-Object { $_ -like "ard/$language/*" } | Sort-Object) {
        foreach($script in Entries $assets[$path] | Where-Object Type -eq AreaDataScript) {
            $scriptsRead++
            foreach($prog in [OpenKh.Kh2.Ard.AreaDataScript]::Read($script.Stream)) {
                $programsRead++
                foreach($site in Mission-Sites $prog.Functions) {
                    $cmd=$site.command
                    $loads+="$([IO.Path]::GetFileName($path))/$($script.Name)/$($prog.ProgramId)$($site.branch)/$($cmd.Unk00)/$($cmd.Value)"
                }
            }
        }
    }
    $diffs=@(Compare-Object @($usMissionCommands | Sort-Object) @($loads | Sort-Object))
    $regionalCommands[$language]=[ordered]@{areas=@($paths | Where-Object { $_ -like "ard/$language/*" }).Count; scripts=$scriptsRead; programs=$programsRead; loads=$loads.Count; differences=@($diffs | Select-Object InputObject,SideIndicator)}
}
$ctxAssets=[ordered]@{}
foreach($key in $paths | Where-Object { $_ -notlike 'ard/*' -and $_ -notlike 'msn/*' } | Sort-Object) { $ctxAssets[$key]=Digest $assets[$key] }
[ordered]@{format=1; permission=[ordered]@{originalGetterRva='0x3A3BD0'; descriptorType=2; littleEndian16Offset=4; mask=512};
    inventoryBasis='Locally extracted path names, MD5 name lookup in retail HED indexes, original bytes decoded from matching retail PKG';
    regionCounts=$counts; areaCount=@($paths | Where-Object { $_ -like 'ard/us/*' }).Count; areaScriptCount=$scriptCount; areaProgramCount=$programCount;
    areaMissionCommands=$missionLoads; failedScripts=$problems; additionalAreaRegions=$regionalCommands; referenceAssetSha256=$ctxAssets;
    permitted=@($catalog.Keys | Sort-Object | ForEach-Object { $catalog[$_] });
    allUsDescriptors=@($archives.Keys | Sort-Object | ForEach-Object { [ordered]@{name=$_; descriptor=$archives[$_]} })} | ConvertTo-Json -Depth 12
