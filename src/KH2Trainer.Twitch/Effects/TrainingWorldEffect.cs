using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition TrainingWorld() => new()
    {
        Key = "training-world", Group = "training-world", Title = "Training World", TitleDe = "Trainingswelt",
        Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15, AllowedRoles = EffectPlayerRoles.Sora,
        Features = ["world.battle_levels","world.current_world","world.current_room","player.level_roadmap","player.level","experience"],
        Prompt = "Suggest a world within five levels of Sora and an example area. Access and enemies depend on story progress. Points return if no suitable world is known.",
        PromptDe = "Schlage eine Welt mit höchstens fünf Stufen Abstand zu Sora und ein Beispielgebiet vor. Zugang und Gegner hängen von der Story ab. Ohne passende Welt gibt es die Punkte zurück.",
        Check = ctx => TrainingWorldReady(ctx, out _),
        Start = ctx =>
        {
            var ready = TrainingWorldReady(ctx, out var suggestion);
            if (ready.Kind != ReadinessKind.Ready) throw new EffectRejectedException(ready.Reason);
            ctx.Detail = suggestion!.Tip(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static Readiness TrainingWorldReady(EffectContext ctx, out WorldLevelRow? suggestion)
    {
        suggestion = null;
        bool de = ctx.Language == RewardLanguage.German;
        var data = ctx.WorldLevels;
        if (data?.Sora is not int level)
            return Readiness.Wait(de ? "Warte auf Soras Stufe und die Originaltabellen." : "Waiting for Sora’s level and original world data.");
        if (level >= 99) return Readiness.Reject(de ? "Sora ist auf Stufe 99." : "Sora is already at level 99.");
        suggestion = data.Nearest();
        return suggestion != null ? Readiness.Ready : Readiness.Reject(de ?
            "Keine passende Trainingswelt mit Orts- oder Truhennachweis." : "No suitable world with current location or chest evidence.");
    }
}
