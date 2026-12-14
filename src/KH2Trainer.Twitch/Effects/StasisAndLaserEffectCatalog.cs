using KH2Trainer.Core;
namespace KH2Trainer.Twitch;
public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> TargetStasisEffects()
    {
        yield return new()
        {
            Key="target-stasis", Title="Stop the Target", TitleDe="Ziel einfrieren", Category=RewardCategory.Funny, Cost=1600,
            Prompt="Pauses the targeted enemy's actions and their script timers. Other actors and existing projectiles keep moving. Ends when the target disappears or the scene changes.",
            PromptDe="Pausiert die Aktionen und Skripttimer des Gegners. Andere Figuren und abgefeuerte Projektile bewegen sich weiter. Endet, wenn der Gegner verschwindet oder die Szene wechselt.",
            DurationSeconds=10, MaxDurationSeconds=30, CanExtend=false, MaxWaitSeconds=30, Group="target-stasis",
            Features=["target.stasis_start","target.stasis_stop","target.stasis_state"],
            Check=ctx=>ctx.TargetStasisStartReadiness,
            CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group=="target-stasis"?Readiness.Ready:ctx.TargetStasisStartReadiness,
            ActiveCheck=ctx=>ctx.TargetStasisActiveReadiness, Start=ctx=>ctx.StartTargetStasisAsync()
        };
    }
    private static IEnumerable<EffectDefinition> LaserBarrageEffects()
    {
        foreach (var (key,title,de,kind,value,category,cost,description,descriptionDe) in new[]
        {
            ("laser-barrage-slow","Slower Laser Barrage","Langsamere Lasersalven",LaserBarrageKind.Pace,200,RewardCategory.Funny,1800,
                "Doubles the spacing of the existing final laser barrage's primary sequence. Secondary patterns remain independent. Only works during that running sequence.",
                "Verdoppelt die Abstände der Hauptfolge im laufenden finalen Laserhagel. Nebenmuster bleiben unabhängig. Funktioniert nur während dieser Sequenz."),
            ("laser-barrage-gentle","Gentler Lasers","Sanftere Laser",LaserBarrageKind.Damage,10,RewardCategory.Funny,1800,
                "Temporarily changes the existing final barrage's laser power from 25 to 10. This is an attack coefficient, not fixed HP damage.",
                "Ändert die Laserstärke im laufenden finalen Laserhagel vorübergehend von 25 auf 10. Das ist ein Angriffswert, kein fester LP-Schaden."),
            ("laser-barrage-brutal","Brutal Lasers","Brutale Laser",LaserBarrageKind.Damage,50,RewardCategory.Funny,2400,
                "Temporarily changes the existing final barrage's laser power from 25 to 50. This is an attack coefficient, not fixed HP damage.",
                "Ändert die Laserstärke im laufenden finalen Laserhagel vorübergehend von 25 auf 50. Das ist ein Angriffswert, kein fester LP-Schaden.")
        })
        {
            string feature=kind==LaserBarrageKind.Pace?"laser.pace":"laser.damage";
            string group=kind==LaserBarrageKind.Pace?"laser-barrage-pace":"laser-barrage-damage";
            yield return new()
            {
                Key=key,Title=title,TitleDe=de,Category=category,Cost=cost,Prompt=description,PromptDe=descriptionDe,
                DurationSeconds=15,MaxDurationSeconds=120,CanExtend=false,MaxWaitSeconds=30,Group=group,RequiresPlayerControl=false,
                Features=[feature+"_start",feature+"_stop",feature+"_state"],
                Check=ctx=>ctx.LaserBarrageStartReadiness(kind),
                CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group==group?Readiness.Ready:ctx.LaserBarrageStartReadiness(kind),
                ActiveCheck=ctx=>ctx.LaserBarrageActiveReadiness,Start=ctx=>ctx.StartLaserBarrageAsync(kind,value)
            };
        }
    }
}
