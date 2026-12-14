namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> MissionGaugePauseEffects()
    {
        yield return new()
        {
            Key="mission-gauge-pause",Title="Pause Mission Gauges",TitleDe="Missionsleisten pausieren",Category=RewardCategory.Funny,Cost=1400,
            Prompt="Temporarily blocks normal increases and decreases of the active mission gauges. Scripted reinitialization and other meters remain independent; skipped changes are not replayed.",
            PromptDe="Pausiert normale Zu- und Abnahmen aktiver Missionsleisten. Script-Neustarts und andere Anzeigen bleiben unabhängig. Übersprungene Änderungen werden nicht nachgeholt.",
            DurationSeconds=20,MaxDurationSeconds=120,CanExtend=false,MaxWaitSeconds=30,Group="mission-gauge-pause",
            Features=["mission.gauge_pause","mission.gauge_resume","mission.gauge_pause_state"],
            Check=ctx=>ctx.MissionGaugePauseStartReadiness,
            CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group=="mission-gauge-pause"?Readiness.Ready:ctx.MissionGaugePauseStartReadiness,
            ActiveCheck=ctx=>ctx.MissionGaugePauseActiveReadiness,Start=ctx=>ctx.StartMissionGaugePauseAsync(),
        };
    }
}
