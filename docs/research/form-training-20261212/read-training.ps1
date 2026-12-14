#Requires -Version 7.4
# Read from the Steam archives without extracting or changing any game files.
param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$PeItemIds,
    [string]$OpenKh = (Join-Path $Game 'Modding/openkh')
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
foreach ($dll in 'OpenKh.Egs','OpenKh.Kh2') {
    [void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$dll.dll"))
}
function Get-Digest([byte[]]$Data) {
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Data)).ToLowerInvariant()
}
function Read-Member([byte[]]$Data, [string]$Name) {
    $stream = [IO.MemoryStream]::new($Data,$false)
    try {
        $members = @([OpenKh.Kh2.Bar]::Read($stream) |
            Where-Object { [int]$_.Type -eq 2 -and $_.Name -ceq $Name })
        if ($members.Count -ne 1) { throw "Expected one type-2 BAR entry named $Name" }
        $part = $members[0].Stream
        $bytes = [byte[]]::new($part.Length)
        $part.Position = 0
        $part.ReadExactly($bytes)
        return ,$bytes
    } finally { $stream.Dispose() }
}
$assets = @{}
$wanted = @{}
$digests = [ordered]@{}
foreach ($name in '00battle.bin','03system.bin','msg/us/sys.bar','msg/gr/sys.bar') {
    $key = [Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))
    $wanted[$key] = $name
}
foreach ($hed in Get-ChildItem -LiteralPath (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $index = $hed.OpenRead()
    $pkg = $null
    try {
        $pkg = [IO.File]::OpenRead([IO.Path]::ChangeExtension($hed.FullName,'.pkg'))
        foreach ($row in [OpenKh.Egs.Hed]::Read($index)) {
            $name = $wanted[[Convert]::ToHexString($row.MD5)]
            if (!$name) { continue }
            if ($row.Offset -lt 0 -or $row.DataLength -le 0 -or
                $row.Offset -gt $pkg.Length - $row.DataLength) { throw "Invalid entry for $name" }
            $pkg.Position = $row.Offset
            $raw = [byte[]]::new($row.DataLength)
            $pkg.ReadExactly($raw)
            $stream = [IO.MemoryStream]::new($raw,$false)
            try { $asset = [OpenKh.Egs.EgsHdAsset]::new($stream).OriginalData }
            finally { $stream.Dispose() }
            $hash = Get-Digest $asset
            if ($assets.ContainsKey($name) -and $digests[$name] -cne $hash) { throw "Conflicting $name" }
            $assets[$name] = $asset
            $digests[$name] = $hash
        }
    } finally {
        if ($pkg) { $pkg.Dispose() }
        $index.Dispose()
    }
}
foreach ($name in $wanted.Values) {
    if (!$assets.ContainsKey($name)) { throw "Missing $name in kh2*.hed" }
}
$messages = @{}
foreach ($lang in 'us','gr') {
    $name = "msg/$lang/sys.bar"
    $sys = Read-Member $assets[$name] 'sys'
    $digests["$name/sys"] = Get-Digest $sys
    $messages[$lang] = @{}
    $stream = [IO.MemoryStream]::new($sys,$false)
    try {
        foreach ($entry in [OpenKh.Kh2.Msg]::Read($stream)) {
            $messages[$lang].Add([int]$entry.Id, $entry.Data)
        }
    } finally { $stream.Dispose() }
}
function Get-Label([string]$Lang,[int]$Title) {
    $msgId = $Title -band 0x7fff
    if (!$messages[$Lang].ContainsKey($msgId)) { throw "Missing $Lang message $msgId" }
    $decoded = [OpenKh.Kh2.Messages.Encoders]::InternationalSystem.Decode($messages[$Lang][$msgId])
    $label = [OpenKh.Kh2.Messages.MsgSerializer]::SerializeText($decoded)
    if ([string]::IsNullOrWhiteSpace($label)) { throw "Empty $Lang message $msgId" }
    return $label
}
$tables = @{}
foreach ($spec in @(
    @('00battle.bin','fmlv',2,45,8),
    @('00battle.bin','sumn',2,4,64),
    @('03system.bin','item',6,535,24),
    @('03system.bin','cmd',2,751,48)
)) {
    $name, $tag, $ver, $count, $stride = $spec
    $buf = Read-Member $assets[$name] $tag
    $digests["$name/$tag"] = Get-Digest $buf
    $rowEnd = 8 + $count * $stride
    # The item member also contains a second table beyond its primary rows.
    if ([BitConverter]::ToUInt32($buf,0) -ne $ver -or [BitConverter]::ToUInt32($buf,4) -ne $count -or
        $buf.Length -lt $rowEnd -or ($tag -ne 'item' -and $buf.Length -ne $rowEnd)) {
        throw "Unexpected $tag structure"
    }
    $tables[$tag] = $buf
}
$ids = [Collections.Generic.HashSet[int]]::new()
foreach ($v in $PeItemIds.Split(',')) { [void]$ids.Add([int]$v) }
$f = $tables['fmlv']
$levels = @(for ($i=0; $i -lt 45; $i++) {
    $p = 8 + 8*$i
    $grant = [BitConverter]::ToUInt16($f,$p+2)
    if ($grant) { [void]$ids.Add($grant) }
    [ordered]@{
        row=$i; group=($f[$p] -shr 4); level=($f[$p] -band 15)
        rankOrPercent=$f[$p+1]; grant=$grant; value=[BitConverter]::ToInt32($f,$p+4)
    }
})
$summons = @(for ($i=0; $i -lt 4; $i++) {
    $id = [BitConverter]::ToUInt16($tables['sumn'],8 + 64*$i + 2)
    [void]$ids.Add($id)
    $id
})
function Read-Titles([string]$Tag,[int]$Stride,[int[]]$Selection) {
    $data = $tables[$Tag]
    $count = [BitConverter]::ToInt32($data,4)
    for ($i=0; $i -lt $count; $i++) {
        $pos = 8 + $Stride*$i
        $id = [BitConverter]::ToUInt16($data,$pos)
        if ($id -notin $Selection) { continue }
        $title = [BitConverter]::ToUInt16($data,$pos+8)
        $record = [ordered]@{
            row=$i; id=$id; title=$title; en=Get-Label 'us' $title; de=Get-Label 'gr' $title
        }
        if ($Tag -eq 'item') {
            $record.kind = $data[$pos+2]
            $record.flags = $data[$pos+3]
            $record.slot = [BitConverter]::ToUInt16($data,$pos+18)
        }
        $record
    }
}
[ordered]@{
    sha256=$digests
    fmlv=$levels
    summonItems=$summons
    itemCount=[BitConverter]::ToInt32($tables['item'],4)
    items=@(Read-Titles 'item' 24 @($ids))
    commandCount=[BitConverter]::ToInt32($tables['cmd'],4)
    commands=@(Read-Titles 'cmd' 48 @(686,700,703,706))
} | ConvertTo-Json -Depth 6 -Compress
