<#
.SYNOPSIS
  Builds and runs the native bridge test suites with the MSVC toolchain.
.DESCRIPTION
  Each suite compiles one test source, which includes the bridge sources it checks,
  and runs it against synthetic memory. Some suites also compile the production
  variant of their feature to prove it builds without the test hooks.
  Outputs default to bin\. Returns one object per suite and throws if any suite fails.
.PARAMETER LogDirectory
  Optional folder that receives one native-<suite>.txt log per suite.
.PARAMETER Suite
  Optional suite names to run; all suites run by default.
.PARAMETER OutputDirectory
  Optional isolated folder for compiler outputs and test executables.
#>
param(
    [string]$LogDirectory,
    [string[]]$Suite,
    [string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'

# ProductionSource/ProductionDefine: extra compile-only check of the shipping code path.
$suites = @(
    @{ Name = 'FormTrainingTests'; Libraries = @('user32.lib') }
    @{ Name = 'PartyLevelTests'; Libraries = @('user32.lib') }
    @{ Name = 'AbilityPlannerTests'; Libraries = @('user32.lib') }
    @{ Name = 'MovementRankTests'; Libraries = @('user32.lib') }
    @{ Name = 'MagicPlannerTests'; Libraries = @('user32.lib') }
    @{ Name = 'MagicPulseTests'; Libraries = @('user32.lib') }
    @{ Name = 'ShortcutPlannerTests'; Libraries = @('user32.lib') }
    @{ Name = 'ShortcutRoundTests'; Libraries = @('user32.lib') }
    @{ Name = 'WorldLevelTests'; Libraries = @('user32.lib') }
    @{ Name = 'BattleBonusTests'; Libraries = @('user32.lib') }
    @{ Name = 'MinigameJournalTests'; Libraries = @('user32.lib') }
    @{ Name = 'MerchantGuideTests'; Libraries = @('user32.lib') }
    @{ Name = 'TreasureProgressTests'; Libraries = @('user32.lib') }
    @{ Name = 'SynthesisPlannerTests'; Libraries = @('user32.lib') }
    @{ Name = 'PuzzleJournalTests'; Libraries = @('user32.lib') }
    @{ Name = 'MoogleCrateTests'; Libraries = @('user32.lib') }
    @{ Name = 'PartyGateTests'; Libraries = @('user32.lib') }
    @{ Name = 'AntiPointTests'; Libraries = @('user32.lib') }
    @{ Name = 'ContactWindowTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'ContactWindowRouterTests'; Libraries = @('user32.lib') }
    @{ Name = 'GummiMechanicsTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'RuntimeRulesTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'TargetStasisTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'TargetStasisRouterTests'; Libraries = @('user32.lib') }
    @{ Name = 'JafarRouteSnapshotTests'; Libraries = @('user32.lib') }
    @{ Name = 'SidecarRouteTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'LaserBarrageTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'MissionGaugePauseTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'OrbPullTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'GummiInputTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'GummiInputRouterTests'; Libraries = @('user32.lib') }
    @{ Name = 'ActorLifetimeTests'; ProductionDefine = 'ACTOR_LIFETIME_PRODUCTION_COMPILE' }
    @{ Name = 'ActorContactDiagnosticsTests'; Libraries = @('user32.lib') }
    @{ Name = 'ActorMovementGuardTests' }
    @{ Name = 'AudioGuardTests' }
    @{ Name = 'AudioRequestGuardTests'; ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'CameraExtraGuardTests' }
    @{ Name = 'CollisionGuardTests' }
    @{ Name = 'CombatGuardTests'; Libraries = @('user32.lib') }
    @{ Name = 'CommandChallengeTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'DiscoveryWorldTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'CombatExpansionTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'ScriptExpansionTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'MechanicsAttackTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'MechanicsGiftTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'MechanicsCombatTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'ScreenSpinTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'ReinforcementTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'ReinforcementAdmissionTests'; Libraries = @('user32.lib'); ProductionSource = '../../src/KH2Trainer.Bridge/TrainerBridge.cpp' }
    @{ Name = 'EnemyExperienceTests'; Libraries = @('user32.lib') }
    @{ Name = 'AccessoryTests'; Libraries = @('user32.lib') }
    @{ Name = 'ElementScanTests'; Libraries = @('user32.lib') }
    @{ Name = 'DamageTuningTests' }
    @{ Name = 'DisplayGuardTests'; ProductionSource = 'DisplayProductionCompile.cpp' }
    @{ Name = 'DriveGuardTests' }
    @{ Name = 'DriveRevertBridgeTests'; Libraries = @('user32.lib') }
    @{ Name = 'GameplayStateGuardTests' }
    @{ Name = 'GummiEditorGuardTests' }
    @{ Name = 'GummiExtraGuardTests' }
    @{ Name = 'GummiGuardTests' }
    @{ Name = 'GummiHistoryGuardTests' }
    @{ Name = 'GummiProjectileGuardTests' }
    @{ Name = 'GummiRequestBridgeTests'; Libraries = @('user32.lib') }
    @{ Name = 'LootGuardTests' }
    @{ Name = 'MissionEventGuardTests' }
    @{ Name = 'MissionGuardTests' }
    @{ Name = 'MotionGuardTests' }
    @{ Name = 'MotionEntryPlanTests' }
    @{ Name = 'MotionObserverTests' }
    @{ Name = 'MotionOriginalTrampolineTests'; ProductionDefine = 'MOTION_ORIGINAL_PRODUCTION_COMPILE' }
    @{ Name = 'MotionBreakpointRouterTests'; ProductionDefine = 'MOTION_BREAKPOINT_PRODUCTION_COMPILE' }
    @{ Name = 'MotionObservationRuntimeTests'; ProductionDefine = 'MOTION_RUNTIME_PRODUCTION_COMPILE' }
    @{ Name = 'MotionPayloadCopyTests'; ProductionDefine = 'MOTION_PAYLOAD_COPY_PRODUCTION_COMPILE' }
    @{ Name = 'MotionReadGateTests'; ProductionDefine = 'MOTION_READ_GATE_PRODUCTION_COMPILE' }
    @{ Name = 'MovementTransactionTests' }
    @{ Name = 'PlayerBridgeTests'; Libraries = @('user32.lib') }
    @{ Name = 'PlayerHealthGuardTests'; Libraries = @('user32.lib') }
    @{ Name = 'ProgressionTests' }
    @{ Name = 'RenderGuardTests' }
    @{ Name = 'RendererAaTests'; ProductionDefine = 'AA_PRODUCTION_COMPILE' }
    @{ Name = 'RendererDiagnosticsTests'; ProductionDefine = 'RENDERER_PRODUCTION_COMPILE' }
    @{ Name = 'ShortcutTests'; Libraries = @('user32.lib') }
    @{ Name = 'SpatialAudioGuardTests' }
    @{ Name = 'StatusBootstrapContractTests'; ProductionSource = 'StatusBootstrapContractProductionCompile.cpp' }
    @{ Name = 'StatusBreakpointTests'; ProductionSource = 'StatusBreakpointProductionCompile.cpp' }
    @{ Name = 'StatusEntryPlanTests' }
    @{ Name = 'StatusFieldTransactionTests'; ProductionDefine = 'STATUS_FIELDS_PRODUCTION_COMPILE' }
    @{ Name = 'StatusObservationRuntimeTests'; ProductionSource = 'StatusObservationRuntimeProductionCompile.cpp' }
    @{ Name = 'StatusObserverTests' }
    @{ Name = 'StatusOriginalTrampolinesTests'; ProductionDefine = 'STATUS_ORIGINALS_PRODUCTION_COMPILE' }
    @{ Name = 'StatusRevisionLedgerTests' }
    @{ Name = 'StatusThreadDrainTests'; ProductionSource = 'StatusThreadDrainProductionCompile.cpp' }
    @{ Name = 'TargetingGuardTests' }
    @{ Name = 'TrainerPerformanceTests'; Libraries = @('user32.lib') }
    @{ Name = 'WindowDisplayTests'; ProductionDefine = 'WINDOW_DISPLAY_PRODUCTION_COMPILE' }
    @{ Name = 'WorldGuardTests'; Libraries = @('user32.lib') }
)
if ($Suite) {
    $unknown = @($Suite | Where-Object { $_ -notin $suites.Name })
    if ($unknown) { throw "Unknown native test suite: $($unknown -join ', ')" }
    $suites = @($suites | Where-Object { $_.Name -in $Suite })
}

$root = $PSScriptRoot
$output = if ($OutputDirectory) { [IO.Path]::GetFullPath($OutputDirectory) } else { Join-Path $root 'bin' }
New-Item -ItemType Directory -Path $output -Force | Out-Null
if ($LogDirectory) { New-Item -ItemType Directory -Path $LogDirectory -Force | Out-Null }

# Runs a native program, mirrors its output to the console and a UTF-8 log, and returns its exit code.
function Invoke-Native([string]$Program, [string[]]$Arguments, [string]$Log) {
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue' # Compiler diagnostics on stderr are not script errors.
    try {
        & $Program @Arguments 2>&1 | ForEach-Object { $line = "$_"; Write-Host $line; $line } | Out-File -LiteralPath $Log -Append -Encoding utf8
        return $LASTEXITCODE
    }
    finally { $ErrorActionPreference = $previous }
}

# The MSVC developer environment is imported for this run only and restored afterwards, so the
# caller's session (for example a later "dotnet build") never inherits PATH, INCLUDE or Platform=x64.
$savedEnvironment = [Environment]::GetEnvironmentVariables('Process')
try {
    # An x86 developer prompt also has cl.exe on PATH; the bridge and its tests need the x64 compiler.
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or $env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
        $toolchain = [IO.Path]::GetFullPath((Join-Path $root '..\..\scripts\setup-toolchain.cmd'))
        $environment = & cmd.exe /d /c call $toolchain '>nul' '2>&1' '&&' set
        if ($LASTEXITCODE -ne 0) { throw 'The MSVC toolchain was not found. Install Visual Studio Build Tools with the C++ workload and a Windows SDK.' }
        foreach ($line in $environment) {
            $separator = $line.IndexOf('=')
            if ($separator -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0, $separator), $line.Substring($separator + 1), 'Process') }
        }
    }

    $common = @('/nologo', '/std:c++17', '/O2', '/W4', '/MT', '/EHsc', '/DUNICODE', '/D_UNICODE')
    $linker = @('/link', '/INCREMENTAL:NO', '/DYNAMICBASE', '/NXCOMPAT')
    $results = foreach ($test in $suites) {
        $name = $test.Name
        $log = if ($LogDirectory) { Join-Path $LogDirectory "native-$name.txt" } else { Join-Path $output "$name.log" }
        Set-Content -LiteralPath $log -Value "Native test suite $name" -Encoding utf8
        Write-Host "== $name"
        $source = Join-Path $root "$name.cpp"
        $exe = Join-Path $output "$name.exe"
        $code = 0
        if ($test.ProductionSource) {
            $code = Invoke-Native 'cl.exe' ($common + @('/c', (Join-Path $root $test.ProductionSource), "/Fo$(Join-Path $output "$name.Production.obj")")) $log
        }
        elseif ($test.ProductionDefine) {
            $code = Invoke-Native 'cl.exe' ($common + @("/D$($test.ProductionDefine)", '/c', $source, "/Fo$(Join-Path $output "$name.Production.obj")")) $log
        }
        if ($code -eq 0) { $code = Invoke-Native 'cl.exe' ($common + @($source, "/Fo$(Join-Path $output "$name.obj")", "/Fe$exe") + $linker + @($test.Libraries | Where-Object { $_ })) $log }
        if ($code -eq 0) { $code = Invoke-Native $exe @() $log }
        [pscustomobject]@{ Name = $name; Passed = ($code -eq 0); ExitCode = $code; Log = $log }
    }

    $failed = @($results | Where-Object { -not $_.Passed })
    $results
    if ($failed) { throw "Native test suites failed: $($failed.Name -join ', ')" }
    Write-Host "All $(@($results).Count) native test suites passed."
}
finally {
    foreach ($name in @([Environment]::GetEnvironmentVariables('Process').Keys)) {
        if (-not $savedEnvironment.Contains($name)) { [Environment]::SetEnvironmentVariable($name, $null, 'Process') }
    }
    foreach ($entry in $savedEnvironment.GetEnumerator()) { [Environment]::SetEnvironmentVariable($entry.Key, $entry.Value, 'Process') }
}
