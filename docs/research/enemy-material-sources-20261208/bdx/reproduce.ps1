param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$Work,
    [string]$OpenKh,
    [string]$Python='python'
)
$ErrorActionPreference='Stop'
if($PSVersionTable.PSVersion.Major -lt 7){throw 'Use PowerShell 7 or later.'}
$gameFolder=(Resolve-Path -LiteralPath $Game).Path
if(!$OpenKh){$OpenKh=Join-Path $gameFolder 'Modding/openkh'}
$decoder=(Resolve-Path -LiteralPath (Join-Path $OpenKh 'OpenKh.Command.Bdxio.exe')).Path
$workFolder=[IO.Path]::GetFullPath($Work)
if((Test-Path -LiteralPath $workFolder) -and (Get-ChildItem -LiteralPath $workFolder -Force |Select-Object -First 1)){
    throw 'Choose an empty output folder for a fresh original-data verification.'
}
[void][IO.Directory]::CreateDirectory($workFolder)
$oldWork=$env:KH2_DROP_WORK
try{
    $env:KH2_DROP_WORK=$workFolder
    & (Join-Path $PSScriptRoot 'read-enemy-models.ps1') -Game $gameFolder -OpenKh $OpenKh -Output (Join-Path $workFolder 'originals')
    & (Join-Path $PSScriptRoot 'read-retail-tables.ps1') -Game $gameFolder -OpenKh $OpenKh -Output $workFolder
    foreach($script in 'decode-enemy-scripts.py','verify-catalogue.py','verify-conditional.py','check-reference.py'){
        $arguments=@('-B',(Join-Path $PSScriptRoot $script))
        if($script -eq 'decode-enemy-scripts.py'){$arguments+=$decoder}
        & $Python @arguments
        if($LASTEXITCODE -ne 0){throw "$script failed with exit code $LASTEXITCODE"}
    }
}finally{$env:KH2_DROP_WORK=$oldWork}
