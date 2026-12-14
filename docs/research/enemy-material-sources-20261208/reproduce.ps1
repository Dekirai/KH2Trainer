param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$Work,
    [string]$OpenKh,
    [string]$TrainerSource,
    [string]$Python='python'
)
$ErrorActionPreference='Stop'
if($PSVersionTable.PSVersion.Major -lt 7){throw 'Use PowerShell 7 or later.'}
$gameFolder=(Resolve-Path -LiteralPath $Game).Path
if(!$OpenKh){$OpenKh=Join-Path $gameFolder 'Modding/openkh'}
if(!$TrainerSource){$TrainerSource=Join-Path $PSScriptRoot '../../..'}
$source=(Resolve-Path -LiteralPath $TrainerSource).Path
$embedded=Join-Path $source 'src/KH2Trainer.Core/Data/MaterialSources.json'
if(!(Test-Path -LiteralPath $embedded -PathType Leaf)){throw 'Supply -TrainerSource pointing at the extracted Source.zip or the source checkout.'}
$workFolder=[IO.Path]::GetFullPath($Work)
if((Test-Path -LiteralPath $workFolder) -and (Get-ChildItem -LiteralPath $workFolder -Force | Select-Object -First 1)){throw 'Select an empty output folder.'}
[void][IO.Directory]::CreateDirectory($workFolder)
$bdx=Join-Path $workFolder 'bdx'
$locations=Join-Path $workFolder 'locations'
$tables=Join-Path $workFolder 'members'
$recipe=Join-Path $workFolder 'synthesis-recipes.json'
$merged=Join-Path $workFolder 'MaterialSources.json'
$audit=Join-Path $workFolder 'merge-evidence.json'
& (Join-Path $PSScriptRoot 'bdx/reproduce.ps1') -Game $gameFolder -OpenKh $OpenKh -Work $bdx -Python $Python
& (Join-Path $PSScriptRoot 'locations/reproduce.ps1') -Game $gameFolder -OpenKh $OpenKh -Output $locations -Python $Python
& (Join-Path $PSScriptRoot 'read-merge-members.ps1') -Game $gameFolder -OpenKh $OpenKh -Output $tables
function Invoke-Proof([string[]]$Arguments){
    & $Python -B @Arguments
    if($LASTEXITCODE -ne 0){throw "Failed to verify $($Arguments[0])"}
}
Invoke-Proof @((Join-Path $PSScriptRoot '../journal-20261208/synthesis/make-recipe-data.py'), (Join-Path $locations 'recipe-evidence.json'), $recipe)
$story=Join-Path $workFolder 'roxas-story.json'
$storyProof=Join-Path $workFolder 'prologue-evidence.json'
$conditional=Join-Path $workFolder 'all-conditional.json'
& (Join-Path $PSScriptRoot 'prologue/read-story.ps1') -Game $gameFolder -OpenKh $OpenKh -Output $story
Invoke-Proof @((Join-Path $PSScriptRoot 'prologue/prove-prologue.py'), '--game', $gameFolder, '--bdx', $bdx, '--locations', (Join-Path $locations 'material-sources.json'), '--story', $story, '--evidence', $storyProof, '--conditional', $conditional)
Invoke-Proof @((Join-Path $PSScriptRoot 'merge-sources.py'), (Join-Path $locations 'material-sources.json'), (Join-Path $bdx 'katalog.json'), $recipe, (Join-Path $tables 'item.bin'), $merged, $audit, '--conditional', $conditional)
Invoke-Proof @((Join-Path $PSScriptRoot 'prologue/check-material-rows.py'), '--locations', (Join-Path $locations 'material-sources.json'), '--merged', $merged, '--evidence', $storyProof)
Invoke-Proof @((Join-Path $PSScriptRoot 'native/verify-shadow-soldier.py'), '--game', $gameFolder, '--bdx', $bdx, '--tables', $tables, '--output', (Join-Path $workFolder 'native.json'))
Invoke-Proof @((Join-Path $PSScriptRoot 'native/verify-material-rows.py'), '--trainer-source', $source, '--locations', $locations, '--tables', $tables)
$reference=Get-Content -Raw (Join-Path $PSScriptRoot 'expected.json')|ConvertFrom-Json -AsHashtable
$receipt=Get-Content -Raw $audit |ConvertFrom-Json -AsHashtable
foreach($field in 'verifiedScripts','namedEnemies','exactObjects','unnamedObjects','itemEnemyRows','enemyMaterials','enemyEquipment','enemyRoomLinks','chestMaterials','sha256'){
    if($receipt[$field] -ne $reference[$field]){throw "Original-source total differs: $field"}
}
if((Get-FileHash $merged).Hash -ne $reference.sha256 -or (Get-FileHash $embedded).Hash -ne $reference.sha256){throw 'Embedded source data differs from the original reconstruction.'}
"Original data and embedded MaterialSources.json match: $($reference.sha256)"
