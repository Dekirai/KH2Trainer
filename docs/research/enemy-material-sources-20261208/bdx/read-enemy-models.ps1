param([Parameter(Mandatory)][string]$Game, [Parameter(Mandatory)][string]$OpenKh, [Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
$root=[IO.Directory]::CreateDirectory($Output).FullName
foreach($asm in 'OpenKh.Egs','OpenKh.Kh2') { [void][Reflection.Assembly]::LoadFrom((Join-Path $OpenKh "$asm.dll")) }
function Digest([byte[]]$bytes) { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
$entries=@{}
foreach($h in Get-ChildItem (Join-Path $Game 'Image/dt') -File -Filter 'kh2*.hed') {
    $stream=$h.OpenRead()
    try {foreach($row in [OpenKh.Egs.Hed]::Read($stream)){
        $name=[Convert]::ToHexString($row.MD5)
        $key=[IO.Path]::ChangeExtension($h.FullName,'.pkg')
        if(!$entries.ContainsKey($name)) {$entries[$name]=[Collections.Generic.List[object]]::new()}
        $entries[$name].Add([pscustomobject]@{package=$key;position=$row.Offset;length=$row.DataLength})
    }} finally {$stream.Dispose()}
}
function Original([string]$name) {
    $h=[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::UTF8.GetBytes($name)))
    $records=$entries[$h]
    if(!$records) { return }
    $hash=$null
    foreach($r in $records) {
        $fs=[IO.File]::OpenRead($r.package)
        try {$fs.Position=$r.position;$bytes=[byte[]]::new($r.length);$fs.ReadExactly($bytes)
            $data=[OpenKh.Egs.EgsHdAsset]::new([IO.MemoryStream]::new($bytes,$false)).OriginalData
            $d=Digest $data
            if($hash -and $hash -ne $d){throw "Conflicting resource $name"}
            $hash=$d
        } finally {$fs.Dispose()}
    }
    ,$data
}
$original=Original '00objentry.bin'
$objects=@([OpenKh.Kh2.Objentry]::Read([IO.MemoryStream]::new($original,$false)) | Where-Object { [string]$_.ObjectType -in ('ZAKO','BOSS','L_BOSS','L_ZAKO') })
$results=@(foreach($model in $objects | Group-Object ModelName) {
    $name='obj/'+$model.Name+'.mdlx'; $raw=Original $name
    $scripts=@()
    if($raw) {
        foreach($e in [OpenKh.Kh2.Bar]::Read([IO.MemoryStream]::new($raw,$false))) {
            if([string]$e.Type -ne 'Bdx' -or !$e.Stream.Length){continue}
            $s=[byte[]]::new($e.Stream.Length);$e.Stream.Position=0;$e.Stream.ReadExactly($s)
            $sha=Digest $s; $dest=Join-Path $root ($sha+'.bdx')
            if(![IO.File]::Exists($dest)){[IO.File]::WriteAllBytes($dest,$s)}
            $scripts += [ordered]@{name=$e.Name;sha256=$sha}
        }
    }
    [ordered]@{path=$name;found=[bool]$raw;sha256=$(if($raw){Digest $raw});actors=@($model.Group| ForEach-Object {[ordered]@{id=$_.ObjectId;class=[string]$_.ObjectType;status=$_.NeoStatus}});scripts=@($scripts)}
})
[ordered]@{objectTableSha256=Digest $original;models=$results} | ConvertTo-Json -Depth 7 | Set-Content -Encoding utf8 -LiteralPath (Join-Path $root 'models.json')
"Verified $($results.Count) enemy models for $($objects.Count) object records; $(@(Get-ChildItem $root -Filter '*.bdx').Count) distinct AI scripts."

