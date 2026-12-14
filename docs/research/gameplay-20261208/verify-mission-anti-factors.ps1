param([Parameter(Mandatory = $true)][string]$Game)
$ErrorActionPreference = 'Stop'
$tools = Join-Path $Game 'Modding/openkh'
[void][Reflection.Assembly]::LoadFrom((Join-Path $tools 'OpenKh.Egs.dll'))
[void][Reflection.Assembly]::LoadFrom((Join-Path $tools 'OpenKh.Kh2.dll'))
$names = @{}
foreach ($file in Get-ChildItem (Join-Path $tools 'data/kh2/msn/us') -File -Filter '*.bar') {
    $name = 'msn/us/' + $file.Name
    $key = [Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))
    $names.Add($key, $name)
}
$rates = @{}
$digests = @{}
foreach ($hed in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $index = $hed.OpenRead()
    $pkg = [IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName, '.pkg'))
    try {
        foreach ($entry in [OpenKh.Egs.Hed]::Read($index)) {
            $name = $names[[Convert]::ToHexString($entry.MD5)]
            if (!$name) { continue }
            $pkg.Position = $entry.Offset
            $raw = [byte[]]::new($entry.DataLength)
            $pkg.ReadExactly($raw)
            $original = [OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($raw, $false)).OriginalData
            $sha = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($original))
            if ($digests.ContainsKey($name) -and $digests[$name] -ne $sha) { throw "Conflicting retail bytes for $name" }
            $digests[$name] = $sha
            # 3A4550 selects the first type-2 BAR entry. 3F0040 returns its data pointer.
            $bar = [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($original, $false))
            $row = $bar | Where-Object { [int]$_.Type -eq 2 } | Select-Object -First 1
            if ($null -eq $row -or $row.Stream.Length -lt 28) { throw "Missing mission descriptor in $name" }
            $row.Stream.Position = 14
            $rates[$name] = $row.Stream.ReadByte()
        }
    } finally { $index.Dispose(); $pkg.Dispose() }
}
if ($rates.Count -ne $names.Count -or $rates.Count -eq 0) { throw "Matched $($rates.Count) of $($names.Count) mission names" }
$histogram = foreach ($group in $rates.GetEnumerator() | Group-Object Value | Sort-Object { [int]$_.Name }) {
    [ordered]@{ multiplier = [int]$group.Name; count = $group.Count; examples = @($group.Group.Key | Sort-Object | Select-Object -First 4) }
}
[ordered]@{ originalMissionFiles = $rates.Count; basis = 'US mission filenames from the local extraction, values from retail HED/PKG';
    groups = @($histogram) } | ConvertTo-Json -Depth 4

