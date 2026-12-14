using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition PuzzleHint() => new()
    {
        Key = "puzzle-hint", Title = "Puzzle Compass", TitleDe = "Puzzle-Kompass",
        Prompt = "Shows a room containing a missing, story-listed puzzle piece. Your current room and world take priority.",
        PromptDe = "Verrät einen Raum mit einem noch fehlenden, bereits in der Story gelisteten Puzzleteil. Dein aktueller Raum und deine Welt haben Vorrang.",
        Category = RewardCategory.Help, Cost = 300, MaxWaitSeconds = 15,
        AllowedRoles = EffectPlayerRoles.FieldPlayers, Features = ["journal.puzzle_hint"],
        Check = ctx => ctx.Read("journal.puzzle_hint") switch
        {
            0 => Readiness.Reject(ctx.Language == RewardLanguage.German ? "Alle derzeit gelisteten Puzzleteile wurden gefunden." : "No story-listed puzzle pieces are missing."),
            double id when PuzzleJournal.Hint(id, false) != null => Readiness.Ready,
            _ => Readiness.Wait(ctx.Language == RewardLanguage.German ? "Warte auf Puzzledaten und einen geladenen Spielstand." : "Waiting for the puzzle placements and a loaded save."),
        },
        Start = ctx =>
        {
            ctx.Detail = PuzzleJournal.Hint(ctx.Read("journal.puzzle_hint"), ctx.Language == RewardLanguage.German)
                ?? throw new EffectRejectedException(ctx.Language == RewardLanguage.German ? "Der ausgewählte Puzzlehinweis ist nicht mehr verfügbar." : "The selected puzzle hint is no longer available.");
            return Task.CompletedTask;
        },
    };
}
