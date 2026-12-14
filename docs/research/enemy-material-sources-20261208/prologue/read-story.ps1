param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$OpenKh,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference='Stop'
foreach($lib in 'OpenKh.Egs','OpenKh.Kh2'){
    [void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$lib.dll"))
}
$names=@('dbg/progress-tt.dbg','ard/us/tt32.ard','ard/gr/tt32.ard','menu/us/jiminy.bar','msg/us/jm.bar','msg/gr/jm.bar')
function Hash([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
$wanted=@{}
$assets=@{}
foreach($name in $names){
    $wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name
}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $index=$hed.OpenRead()
    $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try{
        foreach($row in [OpenKh.Egs.Hed]::Read($index)){
            $name=$wanted[[Convert]::ToHexString($row.MD5)]
            if(!$name){continue}
            $pkg.Position=$row.Offset
            $buffer=[byte[]]::new($row.DataLength)
            $pkg.ReadExactly($buffer)
            $bytes=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($buffer,$false)).OriginalData
            if($assets.ContainsKey($name) -and (Hash $assets[$name]) -ne (Hash $bytes)){throw "Conflicting $name"}
            $assets[$name]=$bytes
        }
    }finally{$pkg.Dispose();$index.Dispose()}
}
foreach($name in $names){if(!$assets.ContainsKey($name)){throw "Missing $name"}}
function Member($name,$entry){
    $rows=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false)) | Where-Object Name -eq $entry)
    if($rows.Count -ne 1){throw "Missing or ambiguous $name/$entry"}
    $rows[0].Stream
}
$dbg=$assets['dbg/progress-tt.dbg']
if((Hash $dbg) -ne '2bc34fbd61a4112ae85010e8b746df23d05e1d4088db4f4185aaec47e9323352'){throw 'Unknown TT progress index'}
$flags=@(for($i=0;$i -lt [BitConverter]::ToUInt32($dbg,0);$i++){
    $start=4+36*$i
    $id=[BitConverter]::ToUInt32($dbg,$start)
    if($id -in 2267,2256,2091,2122){
        [ordered]@{row=$i;id=$id;label=[Text.Encoding]::ASCII.GetString($dbg,$start+4,32).Split([char]0)[0]}
    }
})
$method=[OpenKh.Kh2.Jiminy.Stor].GetMethod('Read')
$target=if(!$method.IsStatic){[OpenKh.Kh2.Jiminy.Stor]::new()}
$matches=@($method.Invoke($target,@((Member 'menu/us/jiminy.bar' 'stor'))) | Where-Object StoryFlag -eq 2122)
if($matches.Count -ne 1 -or $matches[0].SummaryText -ne 18258){throw 'Ambiguous journal event'}
$entry=$matches[0]
$regions=@(foreach($lang in 'us','gr'){
    $events=@([OpenKh.Kh2.Ard.AreaDataScript]::Read((Member "ard/$lang/tt32.ard" 'evt')) | Where-Object ProgramId -eq 155)
    if($events.Count -ne 1){throw "Missing room event in $lang"}
    $commands=$events[0].ToString()
    if(([regex]::Matches($commands,'SetProgressFlag 0x84A')).Count -ne 2 -or ([regex]::Matches($commands,'SetEvent "313"')).Count -ne 2){throw "Different room event in $lang"}
    $messages=@([OpenKh.Kh2.Msg]::Read((Member "msg/$lang/jm.bar" 'jm')) | Where-Object Id -eq $entry.SummaryText)
    if($messages.Count -ne 1){throw "Missing journal text in $lang"}
    $caption=[OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($messages[0].Data))
    [ordered]@{region=$lang;summary=$caption;program=155;area='tt32';eventScript=$commands.Trim()}
})
$result=[ordered]@{sources=@(foreach($name in $names){[ordered]@{name=$name;sha256=(Hash $assets[$name])}});flags=$flags;storyFlag=[int]$entry.StoryFlag;summaryId=[int]$entry.SummaryText;regions=$regions}
[IO.File]::WriteAllText($Output,(ConvertTo-Json -Depth 7 -InputObject $result),[Text.UTF8Encoding]::new($false))

