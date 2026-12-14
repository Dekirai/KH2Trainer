param([Parameter(Mandatory)][string]$Game)
$ErrorActionPreference='Stop'
[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
. (Join-Path $PSScriptRoot '../level-routes-20261212/verify.ps1') -Game $Game | Out-Null
[ordered]@{
    item=[Convert]::ToBase64String((Entry '03system.bin' 'item').ToArray())
    cmd=[Convert]::ToBase64String((Entry '03system.bin' 'cmd').ToArray())
    magc=[Convert]::ToBase64String((Entry '00battle.bin' 'magc').ToArray())
} | ConvertTo-Json -Compress
