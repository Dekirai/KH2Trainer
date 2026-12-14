param([string]$Game,$ShopRows,$Commands,[string]$AreaLocale='us')
$ErrorActionPreference='Stop'
# These original area IDs were located by comparing shop interaction command IDs across the retail ARDs.
$rooms='al02','al15','bb01','ca00','ca04','ca06','dc01','eh04','eh09','hb10','he03','he10','lk09','mu00','mu04','mu12','nm05','tr00','tt06','tt07','wi00'
$paths=@('msg/us/place.bin','msg/gr/place.bin')+@($rooms | ForEach-Object {"ard/$AreaLocale/$_.ard"})
$wanted=@{}; $payload=@{}
foreach($name in $paths) {$key=[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name))); $wanted[$key]=$name}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $idx=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {foreach($h in [OpenKh.Egs.Hed]::Read($idx)){
        $name=$wanted[[Convert]::ToHexString($h.MD5)]; if(!$name){continue}
        $pkg.Position=$h.Offset; $b=[byte[]]::new($h.DataLength); $pkg.ReadExactly($b)
        $bytes=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($b,$false)).OriginalData
        if($payload.ContainsKey($name) -and (Digest $payload[$name]) -ne (Digest $bytes)){throw "Conflicting $name"}
        $payload[$name]=$bytes
    }}finally{$idx.Dispose();$pkg.Dispose()}
}
if($payload.Count -ne $paths.Count){throw 'Missing retail shop location sources'}
$places=@{}
foreach($locale in 'us','gr'){$places[$locale]=[OpenKh.Kh2.Place]::Read([IO.MemoryStream]::new($payload["msg/$locale/place.bin"],$false))}
$worlds=@('zz','es','tt','di','hb','bb','he','al','mu','po','lk','lm','dc','wi','nm','wm','ca','tr','eh')
$routes=@{}; $verified=@{}
foreach($s in $ShopRows){
    $cmd=@($Commands | Where-Object { $_.Execute -eq 127 -and $_.Argument -eq $s.CommandArgument })
    if($cmd.Count -ne 1){throw "Ambiguous command for shop $($s.ShopID)"}
    $routes[[int]$cmd[0].Id]=[int]$s.ShopID
}
function SpawnSets($commands) {
    foreach($cmd in $commands) {
        if($cmd -is [OpenKh.Kh2.Ard.AreaDataScript+If]) {SpawnSets $cmd.Commands}
        elseif ($cmd.PSObject.Properties['SpawnSet']) {foreach($set in $cmd.SpawnSet){[string]$set}}
    }
}
foreach($room in $rooms) {
    $w=$room.Substring(0,2); $roomId=[int]$room.Substring(2)
    $enId=[int]$places['us'][$w][$roomId].MessageId -band 0x7fff
    $deId=[int]$places['gr'][$w][$roomId].MessageId -band 0x7fff
    $source="ard/$AreaLocale/$room.ard"; $area=[OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($payload[$source],$false))
    $active=@{}
    foreach($script in $area | Where-Object Type -eq AreaDataScript) {
        foreach($prog in [OpenKh.Kh2.Ard.AreaDataScript]::Read($script.Stream)){
            foreach($key in SpawnSets $prog.Functions){ $active[$key]=@($active[$key]|Where-Object {$_})+@("$($script.Name)/$($prog.ProgramId)") }
        }
    }
    foreach($entry in $area | Where-Object Type -eq AreaDataSpawn) {
        if(!$active.ContainsKey($entry.Name)){continue}
        foreach($group in [OpenKh.Kh2.Ard.SpawnPoint]::Read($entry.Stream)){
            foreach($entity in $group.Entities) {
                $cmdId=[int]$entity.Command; if(!$routes.ContainsKey($cmdId)){continue}
                $shop=$routes[$cmdId]; $key="$shop/$room"
                if(!$verified.ContainsKey($key)) {
                    $verified[$key]=[ordered]@{Shop=$shop; World=[array]::IndexOf($worlds,$w); Room=$room; En=(DisplayText us $enId);
                        De=(DisplayText gr $deId); MessageEn=$enId; MessageDe=$deId; AreaSha256=(Digest $payload[$source]); Sites=@()}
                }
                $verified[$key].Sites+=@([ordered]@{Set=$entry.Name; Object=[int]$entity.ObjectId; Command=$cmdId; Programs=@($active[$entry.Name]|Sort-Object -Unique)})
            }
        }
    }
}
if(@($verified.Values.Shop|Sort-Object -Unique).Count -ne 21){throw 'At least one shop is missing a room, command or referenced spawn'}
$verified.Values|Sort-Object @{expression={$_.Shop}},@{expression={$_.Room}}
