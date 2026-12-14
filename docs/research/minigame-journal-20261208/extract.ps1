param([string]$Game='E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-')
$ErrorActionPreference='Stop'
foreach($dll in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $Game "Modding/openkh/$dll.dll")) }
function Digest([byte[]]$data){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data)).ToLowerInvariant()}
$names=@('menu/us/jiminy.bar','menu/gr/jiminy.bar','msg/us/jm.bar','msg/gr/jm.bar')
$wanted=@{}; $assets=@{}
foreach($name in $names){$wanted[[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))]=$name}
foreach($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed'){
    $idx=$hed.OpenRead(); $pkg=[IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
    try {foreach($r in [OpenKh.Egs.Hed]::Read($idx)){
        $name=$wanted[[Convert]::ToHexString($r.MD5)];if(!$name){continue}
        $pkg.Position=$r.Offset;$raw=[byte[]]::new($r.DataLength);$pkg.ReadExactly($raw)
        $data=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw,$false)).OriginalData
        if($assets.ContainsKey($name) -and (Digest $assets[$name]) -ne (Digest $data)){throw "Conflicting $name"}
        $assets[$name]=$data
    }}finally{$idx.Dispose();$pkg.Dispose()}
}
foreach($name in $names){if(!$assets.ContainsKey($name)){throw "Missing $name"}}
function Entry($name,$entry){
    $hit=@([OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($assets[$name],$false))|Where-Object Name -eq $entry)
    if($hit.Count -ne 1){throw "Missing $name/$entry"}
    $hit[0].Stream
}
function Table($name,$entry) {
    $s=Entry $name $entry; $buffer=[IO.MemoryStream]::new()
    try{$s.CopyTo($buffer); return ,($buffer.ToArray())}finally{$s.Dispose();$buffer.Dispose()}
}
$msgs=@{}
foreach($lang in 'us','gr'){
    $dict=@{};foreach($r in [OpenKh.Kh2.Msg]::Read((Entry "msg/$lang/jm.bar" jm))){$dict.Add([int]$r.Id,$r.Data)}
    $msgs[$lang]=$dict
}
function Label($lang,$id){
    $num=[int]$id -band 32767
    if(!$num){return $null}
    $d=$msgs[$lang];if(!$d.ContainsKey($num)){throw "Unexpected missing $lang/jm message $id"}
    return [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($d[$num]))
}
foreach($tab in 'ques','mini','worl'){
    if((Digest (Table 'menu/us/jiminy.bar' $tab)) -ne (Digest (Table 'menu/gr/jiminy.bar' $tab))){throw "Regional $tab bytes differ"}
}
$questRows=[OpenKh.Kh2.Jiminy.Ques]::new().Read((Entry 'menu/us/jiminy.bar' ques))
$quests=@(foreach($q in $questRows){
    [ordered]@{world=[int]$q.World; category=[int]$q.CategoryText; title=[int]$q.Title; status=[int]$q.Status; storyFlag=[int]$q.StoryFlag;
        gameId=[int]$q.GameId; score=[int]$q.Score; clearCondition=[int]$q.ClearCondition;
        categoryEn=(Label us $q.CategoryText);categoryDe=(Label gr $q.CategoryText);
        titleEn=(Label us $q.Title);titleDe=(Label gr $q.Title)}
})
$miniRows=[OpenKh.Kh2.Jiminy.Mini]::new().Read((Entry 'menu/us/jiminy.bar' mini))
$mini=@(foreach($m in $miniRows){
    [ordered]@{world=[int]$m.World; gameId=[int]$m.GameId; title=[int]$m.Title; highscore=[int]$m.HighscoreText;
        titleEn=(Label us $m.Title);titleDe=(Label gr $m.Title); highscoreEn=(Label us $m.HighscoreText);highscoreDe=(Label gr $m.HighscoreText)}
})
$scoreRows=@($quests|Where-Object score -gt 0)
if ($quests.Count -ne 118 -or $scoreRows.Count -ne 40 -or $mini.Count -ne 40){throw 'Unexpected original-table census'}
$out=[ordered]@{files=@($names|ForEach-Object {[ordered]@{name=$_;sha256=(Digest $assets[$_])}});
    sections=@('ques','mini','worl'|ForEach-Object{[ordered]@{name=$_;sha256=(Digest (Table 'menu/us/jiminy.bar' $_))}});
    rendererMessages=@(0x4b71,0x4b80|ForEach-Object{[ordered]@{id=$_;en=(Label us $_);de=(Label gr $_)}});
    questRows=$quests; minigames=$mini}
$dest=Join-Path $PSScriptRoot 'score-originals.json'
[IO.File]::WriteAllText($dest,($out|ConvertTo-Json -Depth 6),[Text.UTF8Encoding]::new($false))
"$($quests.Count) quest rows; $($scoreRows.Count) score thresholds; $($mini.Count) minigame rows"
