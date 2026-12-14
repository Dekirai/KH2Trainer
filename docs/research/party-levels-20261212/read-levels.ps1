param([Parameter(Mandatory)][string]$Game)
$ErrorActionPreference='Stop'
# Verify the Steam image, threshold table and Sora's three ability paths first.
. (Join-Path $PSScriptRoot '../level-routes-20261212/verify.ps1') -Game $Game | Out-Null
$lvup=(Entry '00battle.bin' 'lvup').ToArray()
if ($lvup.Length -ne 20708 -or [BitConverter]::ToInt32($lvup,4) -ne 14) { throw 'Unexpected lvup header' }
function ReadTitle([string]$lang,[int]$index) {
    $data=$text[$lang][$index]
    if(!$data){throw "Missing title $lang $index"}
    ([OpenKh.Kh2.Messages.MsgSerializer]::SerializeText([OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($data)) -replace '\{:width [^}]*\}','').Trim()
}
$ids=@(1311,1312,1313,1314,1315,1317,1318,1319,1320,1321,1322,1323,1324,1325,1316)
$titles=@(foreach($msg in $ids){[ordered]@{En=ReadTitle us $msg;De=ReadTitle gr $msg;Msg=$msg}})
$decoder=[OpenKh.Kh2.Battle.Lvup]::Read([IO.MemoryStream]::new($lvup,$false))
for($id=1;$id -le 13;$id++){
    $start=4*[BitConverter]::ToInt32($lvup,8+4*$id)
    $lvls=$decoder.Characters[$id-1].Levels
    if($lvls.Count -ne 99 -or $start -ne (64+1588*($id-1))) {throw "Character layout $id"}
    for($i=0;$i -lt 99;$i++){
        $r=$lvls[$i]
        $p=$start+4+16*$i
        if($r.Exp -ne [BitConverter]::ToInt32($lvup,$p) -or $r.Strength -ne $lvup[$p+4] -or $r.Magic -ne $lvup[$p+5] -or
           $r.Defense -ne $lvup[$p+6] -or $r.Ap -ne $lvup[$p+7]) {throw "Decoder disagreement $id $i"}
    }
}
[ordered]@{Names=$titles;Table=[Convert]::ToBase64String($lvup)} | ConvertTo-Json -Depth 5 -Compress
