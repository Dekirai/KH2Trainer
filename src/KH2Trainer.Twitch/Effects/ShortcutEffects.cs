using KH2Trainer.Core;
using System.Security.Cryptography;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static EffectDefinition ShortcutCheck() => new()
    {
        Key = "shortcut-check", Group = "shortcut-check", Cost = 300, MaxWaitSeconds = 15, Category = RewardCategory.Help,
        Title = "Shortcut Check", TitleDe = "Kurzbefehls-Check",
        Prompt = "Show Sora’s or Roxas’s four shortcut slots. Empty loadouts are refunded.",
        PromptDe = "Zeigt die vier Kurzbefehle von Sora oder Roxas. Bei leerer Belegung gibt es die Punkte zurück.",
        Features = [ShortcutLoadout.Feature], AllowedRoles = EffectPlayerRoles.Sora | EffectPlayerRoles.Roxas,
        Check = ctx => ctx.ShortcutCheckReady(out _),
        Start = ctx =>
        {
            var check = ctx.ShortcutCheckReady(out var data);
            if (check.Kind == ReadinessKind.Wait) throw new EffectDeferredException(check.Reason);
            if (check.Kind != ReadinessKind.Ready || data == null) throw new EffectRejectedException(check.Reason);
            ctx.Detail = data.Tip(ctx.Language == RewardLanguage.German);
            return Task.CompletedTask;
        }
    };

    private static EffectDefinition ShortcutChallenge(ShortcutMode mode)
    {
        bool swap = mode == ShortcutMode.Swap;
        return new()
        {
            Key = swap ? "shortcut-swap" : "shortcut-lock", Group = "shortcut-round",
            Cost = swap ? 1500 : 2000, MaxWaitSeconds = 60, DurationSeconds = 30,
            Category = swap ? RewardCategory.Funny : RewardCategory.Harm, AllowedRoles = EffectPlayerRoles.Sora,
            Title = swap ? "Shortcut Swap" : "Shortcut Lock",
            TitleDe = swap ? "Kurzbefehle tauschen" : "Kurzbefehle sperren",
            Prompt = swap ? "Swap two random, usable shortcuts for base Sora. The saved layout stays intact." :
                "Block base Sora’s four shortcuts for a while. The regular command menu stays available.",
            PromptDe = swap ? "Vertauscht bei Sora in Grundform zwei zufällige nutzbare Kurzbefehle. Die gespeicherte Belegung bleibt erhalten." :
                "Sperrt Soras vier Kurzbefehle in Grundform vorübergehend. Das normale Befehlsmenü bleibt verfügbar.",
            Features = [ShortcutLoadout.Feature, ShortcutLoadout.Owned, "combat.command_challenge", "player.form.id", "drive.phase"],
            Check = ctx => ctx.ShortcutStartReady(mode, out _, out _),
            ActiveCheck = ctx => ctx.ShortcutActiveReady(),
            Start = ctx => ctx.StartShortcutAsync(mode)
        };
    }
}

public sealed partial class EffectContext
{
    private sealed record ShortcutIntent(ShortcutMode Mode, ulong Bridge, ulong Owner, int Pair)
    {
        public bool Stopping, Confirmed, Lost;
        public bool Owns(ShortcutRoundSnapshot s) => s.Available && s.Source == 2 && s.Mode == Mode &&
            s.BridgeInstance == Bridge && s.Owner == Owner && s.First * 4 + s.Second == Pair;
        public double[] Args(bool start, long ticket = 0) =>
            [start ? 1 : 0, (int)Mode, (uint)Owner, (uint)(Owner >> 32), (uint)Bridge, (uint)(Bridge >> 32), ticket, Pair];
    }

    private ShortcutIntent? shortcutIntent;
    internal bool HasShortcutLease => shortcutIntent != null;
    internal bool HasShortcutCleanup => shortcutIntent is { Bridge: not 0 } && !shortcutReleased;
    private bool shortcutReleased;

    internal Readiness ShortcutCheckReady(out ShortcutLoadout? data)
    {
        data = game.Shortcuts;
        if (data == null || Gameplay.Role != (data.Magic.Roxas ? PlayerRole.Roxas : PlayerRole.Sora))
            return Readiness.Wait("Waiting for the shortcut list");
        for (int i = 0; i < 4; ++i)
            if (data.Active(i).Command != 0) return Readiness.Ready;
        return Readiness.Reject(Language == RewardLanguage.German ? "Alle vier Plätze sind leer." : "All four slots are empty.");
    }

    internal Readiness ShortcutStartReady(ShortcutMode mode, out ShortcutRoundSnapshot sample, out int[] pairs)
    {
        pairs = [];
        sample = game.ShortcutRound;
        if (!game.IsConnected || !sample.Available || sample.BridgeInstance == 0 || sample.Mode != ShortcutMode.Off ||
            sample.Ticket == 0 || !game.Supports(674) || game.CommandChallenge is not { Available: true, State: 0 } ||
            game.DriveRevertLock is not { Available: true, State: 0 } || Gameplay.Role != PlayerRole.Sora ||
            Read("player.form.id") != 0 || Read("drive.phase") != 0 || game.Shortcuts is not { Magic: { Roxas: false, Form: 0 } } data ||
            !data.CanLock || (mode == ShortcutMode.Swap && (pairs = data.Pairs.ToArray()).Length == 0))
            return Readiness.Wait(Language == RewardLanguage.German ? "Warte auf nutzbare Kurzbefehle in Soras Grundform." :
                "Waiting for usable shortcuts in base form");
        return Readiness.Ready;
    }

    internal Readiness ShortcutActiveReady()
    {
        var control = ControlReadiness();
        if (control.Kind != ReadinessKind.Ready) return control;
        var state = game.ShortcutRound;
        return shortcutIntent is { Stopping: false, Lost: false } intent && intent.Owns(state) && state.Effective &&
            Gameplay.Role == PlayerRole.Sora && Read("player.form.id") == 0 && Read("drive.phase") == 0
            ? Readiness.Ready : Readiness.Wait("Waiting for the shortcut challenge to be effective");
    }

    internal async Task StartShortcutAsync(ShortcutMode mode)
    {
        RequireControl();
        var check = ShortcutStartReady(mode, out var sample, out int[] pairs);
        if (check.Kind != ReadinessKind.Ready) throw new EffectDeferredException(check.Reason);
        if (shortcutIntent != null) throw new EffectRejectedException("Shortcut challenge already requested.");
        int pair = mode == ShortcutMode.Swap ? pairs[Random.Next(pairs.Length)] : 0;
        ulong owner;
        do { owner = BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(8)); } while (owner == 0);
        // Keep the intended owner even if the acknowledgement is lost. No second random draw.
        var intent = shortcutIntent = new(mode, sample.BridgeInstance, owner, pair);
        try
        {
            await game.ExecuteAsync(1674, intent.Args(true, sample.Ticket), "Twitch · shortcuts");
            if (await WaitUntilAsync(() => ShortcutActiveReady().Kind == ReadinessKind.Ready, TimeSpan.FromSeconds(2)))
            {
                intent.Confirmed = true;
                if (mode == ShortcutMode.Swap) Detail = $"{pair / 4 + 1} ↔ {pair % 4 + 1}";
                return;
            }
        }
        catch (Exception) { /* An uncertain start must follow the same release path as a timeout. */ }
        throw new EffectRejectedException(Language == RewardLanguage.German ?
            "Spiel hat die Kurzbefehle nicht bestätigt." : "The game did not confirm the shortcut challenge.");
    }

    internal EffectProgress ShortcutProgress
    {
        get
        {
            if (shortcutIntent is not { Confirmed: true, Stopping: false } intent || !game.IsConnected) return EffectProgress.Running;
            var state = game.ShortcutRound;
            if (state.Available && !intent.Owns(state)) intent.Lost = true;
            return intent.Lost ? EffectProgress.Ended("The shortcut challenge ended in game.") : EffectProgress.Running;
        }
    }

    internal async Task ReleaseShortcutAsync()
    {
        if (shortcutIntent is not { } intent || shortcutReleased) return;
        intent.Stopping = true;
        if (!game.IsConnected) return;
        var state = game.ShortcutRound;
        if (state.Available && state.BridgeInstance != intent.Bridge) { shortcutReleased = true; return; }
        try
        {
            await game.ExecuteAsync(1674, intent.Args(false), "Twitch · release shortcuts");
            state = game.ShortcutRound;
            if (state.Available && !intent.Owns(state)) shortcutReleased = true;
            else Detail = "Waiting for the shortcut challenge to end.";
        }
        catch (Exception ex) { Detail = "Shortcut release pending. " + ex.Message; }
    }
}
