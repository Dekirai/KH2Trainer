param(
    [string]$TrainerRoot=(Join-Path $PSScriptRoot '../..'),
    [Parameter(Mandatory)][string]$Output,
    [string]$ChromeBinary=$env:CHROME_BINARY
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $TrainerRoot).Path
$out=[IO.Directory]::CreateDirectory([IO.Path]::GetFullPath($Output)).FullName
if($ChromeBinary){$env:CHROME_BINARY=$ChromeBinary}
$project=Join-Path $PSScriptRoot 'OverlaySamples.csproj'
$artifacts=Join-Path $out 'dotnet'
$fixture=Join-Path $out 'combined-source-text.json'
$env:DOTNET_CLI_TELEMETRY_OPTOUT='1'
dotnet build $project -c Release --artifacts-path $artifacts --disable-build-servers -m:1 -p:UseSharedCompilation=false -p:NuGetAudit=false "-p:TrainerRoot=$root" -v:q
if($LASTEXITCODE){throw "Fixture build failed ($LASTEXITCODE)."}
& (Join-Path $artifacts 'bin/OverlaySamples/release/OverlaySamples.exe') $fixture
if($LASTEXITCODE){throw 'Source fixture generation failed.'}
Write-Output ("Fixture SHA-256 " + (Get-FileHash -LiteralPath $fixture -Algorithm SHA256).Hash.ToLowerInvariant())
$groups=@(Get-Content -Raw -LiteralPath $fixture -Encoding utf8 | ConvertFrom-Json)
if($groups.Count -ne 48){throw 'Expected 24 combined rewards in two languages.'}
$overlay=Join-Path $root 'src/KH2Trainer.Twitch/Overlay/overlay.html'
node (Join-Path $PSScriptRoot 'check-combined.cjs') $overlay $fixture (Join-Path $out 'screenshots')
if($LASTEXITCODE){throw 'Full Chromium layout checks failed.'}
node (Join-Path $PSScriptRoot 'check-combined.cjs') $overlay $fixture (Join-Path $out 'party-screenshots') --party-longest
if($LASTEXITCODE){throw 'Numeric party-odds layout checks failed.'}
$rounds="$fixture.rounds.json"
Write-Output ("Timed SHA-256 " + (Get-FileHash -LiteralPath $rounds -Algorithm SHA256).Hash.ToLowerInvariant())
node (Join-Path $root 'tests/KH2Trainer.Twitch.Tests/OverlayLayoutTest.cjs') $fixture $rounds
if($LASTEXITCODE){throw 'Standard Chromium layout checks failed.'}
