param([Parameter(Mandatory)][string]$Game)
$ErrorActionPreference='Stop'
[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
. (Join-Path $PSScriptRoot '../level-routes-20261212/verify.ps1') -Game $Game | Out-Null
$names=foreach ($id in ($titles.Keys | Sort-Object)) {
    [ordered]@{Id=$id;En=(LocalName us $id);De=(LocalName gr $id)}
}
[ordered]@{data=[Convert]::ToBase64String($item);names=$names} | ConvertTo-Json -Compress -Depth 6
