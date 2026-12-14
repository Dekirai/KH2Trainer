using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class MissionBonusRewardTests
{
    private const string Joker = "mission-counter-joker";
    private const string Bonus = "gummi-flight-bonus";

    private const string Ward = "antiform-ward", FinalStep = "final-form-step";
    private const string Wager = "antiform-wager";
    private const string Rescue = "mickey-rescue-reserve";

    public static void SetUpGame(FakeGame game, string key)
    {
        if (key == Ward) game.Set("drive.anti_points", 6);
        if (key == FinalStep)
        {
            game.Set("drive.final_attempts", 1); game.Set("drive.final_threshold", 9); game.Set("drive.final_boost", 18);
        }
        if (key == Wager) game.Set("drive.anti_points", 2);
        if (key == Rescue)
        {
            game.Set("rescue.use_count", 2);
            game.Set("rescue.roll_threshold", 64);
            game.Set("rescue.game_over_active", 0);
            game.AfterExecute = (feature, _) =>
            {
                if (feature == "rescue.use_count" && game.Get(feature) == 0)
                    game.Set("rescue.roll_threshold", 100);
            };
        }
        if (key == Joker)
        {
            game.StartMission(60);
            game.Set("mission.id", 23);
            game.Set("mission.counter2.value", 4);
            game.Set("mission.counter2.maximum", 5);
        }
        if (key == Bonus)
        {
            game.Set("gummi.mission_phase", 8);
            game.Set("gummi.ship_phase", 2);
            game.Set("gummi.hp", 50);
            game.Set("gummi.route", 3);
            game.Set("gummi.mission_variant", 1);
            game.Set("gummi.score_locked", 0);
            game.Set("gummi.score", 1209);
            game.AfterExecute = (feature, args) =>
            {
                if (feature == "gummi.add_points") game.Set("gummi.score", game.Get("gummi.score")!.Value + args[0]);
            };
        }
    }

    private sealed class Harness
    {
        public FakeGame Game { get; }
        public readonly FakeSink Sink = new();
        public readonly TwitchSettings Settings = new();
        public readonly EffectEngine Engine;
        public DateTimeOffset Now = new(2026, 12, 8, 12, 0, 0, TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> features, string key)
        {
            Game = new(features);
            SetUpGame(Game, key);
            Engine = new(Game, new(features), EffectCatalog.All, k => RewardResolver.Options(EffectCatalog.Find(k)!, Settings),
                () => RewardResolver.Engine(Settings), Sink, _ => { }, _ => Task.CompletedTask, new Random(2));
            Engine.Submit(new("r", key, "Viewer", "", Now));
        }
        public Task Tick(double seconds = .25) => Engine.TickAsync(Now = Now.AddSeconds(seconds));
    }

    private static EffectContext Context(FakeGame game, IReadOnlyList<FeatureDefinition> features, string key)
    {
        var d = EffectCatalog.Find(key)!;
        return new(d, new("r", key, "Viewer", "", DateTimeOffset.UnixEpoch), 0, d.Amount, game, new(features),
            new Random(2), _ => Task.CompletedTask);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        foreach (var (key, action) in new[] { (Ward, "drive.clear_anti_tier"), (FinalStep, "drive.final_boost") })
        {
            var h = new Harness(features, key);
            await h.Tick();
            check(h.Sink.IsFulfilled("r") && h.Game.Count(action) == 1 && h.Game.Get("player.form.id") == 0 &&
                  (key == Ward ? h.Game.Get("drive.anti_points") == 0 :
                   h.Game.Get("drive.final_attempts") == 2 && h.Game.Get("drive.final_threshold") == 27),
                "one confirmed Drive counter action with no forced transformation");
            var changed = new Harness(features, key);
            changed.Game.Reject = (f, _) =>
            {
                if (f == action) changed.Game.Set(key == Ward ? "drive.anti_points" : "drive.final_boost", key == Ward ? 2 : 0);
                return false;
            };
            await changed.Tick(); await changed.Tick();
            check(changed.Sink.IsRefunded("r") && changed.Game.Count(action) == 1 &&
                  (key != Ward || changed.Game.Get("drive.anti_points") == 2), "changed context declines the reward without replay");
            var paused = new Harness(features, key);
            paused.Game.Set("player.form.id", 2); await paused.Tick();
            check(!paused.Sink.IsFulfilled("r") && paused.Game.Commands.Count == 0, "active form keeps the reward pending");
        }
        foreach (var (key, feature, bad) in new[] { (Ward, "drive.anti_points", 4d), (Ward, "drive.anti_points", 6.5),
                 (FinalStep, "drive.final_attempts", -1d), (FinalStep, "drive.final_threshold", 111d),
                 (FinalStep, "drive.final_boost", 0d), (FinalStep, "drive.final_boost", double.NaN) })
        {
            var h = new Harness(features, key); h.Game.Set(feature, bad); await h.Tick();
            check(!h.Sink.IsFulfilled("r") && h.Game.Commands.Count == 0, "no ineffective or malformed reward dispatched");
        }
        var wager = new Harness(features, Wager);
        await wager.Tick();
        check(wager.Sink.IsFulfilled("r") && wager.Game.Get("drive.anti_points") == 10 &&
            wager.Game.Commands.Count == 1 && wager.Game.Calls("drive.raise_anti_tier").Single().Length == 0 &&
            wager.Game.Get("player.form.id") == 0, "Anti wager raises the saved tier in one action and leaves Sora in base form");
        foreach (double old in new[] { 10d, 15d, -1d, double.NaN, 1.5d })
        {
            var h = new Harness(features, Wager);
            h.Game.Set("drive.anti_points", old);
            await h.Tick();
            check(!h.Sink.IsFulfilled("r") && h.Game.Commands.Count == 0, "Anti wager skips higher, full or invalid counters");
        }
        var activeForm = new Harness(features, Wager);
        activeForm.Game.Set("player.form.id", 4);
        await activeForm.Tick();
        check(!activeForm.Sink.IsFulfilled("r") && activeForm.Game.Commands.Count == 0, "Anti wager waits through an active form");
        var concurrent = new Harness(features, Wager);
        concurrent.Game.Reject = (feature, _) =>
        {
            if (feature == "drive.raise_anti_tier") concurrent.Game.Set("drive.anti_points", 12);
            return false;
        };
        await concurrent.Tick();
        await concurrent.Tick();
        check(concurrent.Sink.IsRefunded("r") && concurrent.Game.Count("drive.raise_anti_tier") == 1 &&
            concurrent.Game.Get("drive.anti_points") == 12, "native refusal at dispatch preserves newly earned points and never reissues");
        var rescue = EffectCatalog.Find(Rescue)!;
        check(rescue.ChangesSaveData && rescue.AllowedRoles == EffectPlayerRoles.Sora, "rescue reserve declares save changes and Sora control");
        var restored = new Harness(features, Rescue);
        restored.Game.Set("rescue.appearances", 12);
        await restored.Tick();
        check(restored.Sink.IsFulfilled("r") && restored.Game.Calls("rescue.use_count").Single().SequenceEqual([0d]) &&
            restored.Game.Get("rescue.appearances") == 12, "one rescue reset restores the full roll, preserving appearances");
        foreach (var (count, chance) in new[] { (0d, 100d), (2d, 100d), (-1d, 20d), (0.5d, 50d), (1000d, 50d), (1d, double.NaN) })
        {
            var h = new Harness(features, Rescue);
            h.Game.Set("rescue.use_count", count);
            h.Game.Set("rescue.roll_threshold", chance);
            await h.Tick();
            check(!h.Sink.IsFulfilled("r") && h.Game.Commands.Count == 0, "rescue reserve skips invalid or full rolls");
        }
        var gameOver = new Harness(features, Rescue);
        gameOver.Game.Set("rescue.game_over_active", 1);
        await gameOver.Tick();
        check(gameOver.Engine.PendingEffects.Count == 1 && gameOver.Game.Commands.Count == 0, "an ongoing game over delays a rescue reserve");
        var stale = new Harness(features, Rescue);
        stale.Game.AfterExecute = null;
        await stale.Tick();
        await stale.Tick();
        check(stale.Sink.IsRefunded("r") && stale.Game.Count("rescue.use_count") == 1, "an unconfirmed roll is never credited or reissued");

        var joker = EffectCatalog.Find(Joker)!;
        var bonus = EffectCatalog.Find(Bonus)!;
        check(joker.ChangesSaveData && bonus.ChangesSaveData && !joker.IsTimed && !bonus.RequiresPlayerControl,
            "mission gifts: native mission consequences and Gummi-only context declared");

        for (int selected = 0; selected < 3; selected++)
        {
            var h = new Harness(features, Joker);
            for (int i = 0; i < 3; i++)
            {
                h.Game.Set($"mission.counter{i + 1}.maximum", 5);
                h.Game.Set($"mission.counter{i + 1}.value", selected == i ? 4 : 5);
            }
            h.Game.AfterExecute = (_, _) => h.Game.EndMission(); // The boundary can immediately change scene.
            await h.Tick();
            check(h.Sink.IsFulfilled("r") && h.Game.Calls("mission.counter.add").Single().SequenceEqual([(double)selected,1]) &&
                h.Engine.RecentEvents.First().Detail == $"Counter {selected + 1} (+1)", $"joker targets native counter {selected} once; threshold may end mission");
        }
        foreach (var bad in new[] { -1d, 0.25, 5, 6, double.NaN, double.PositiveInfinity })
        {
            var h = new Harness(features, Joker);
            h.Game.Set("mission.counter2.value", bad);
            await h.Tick();
            check(h.Sink.IsRefunded("r") && h.Game.Commands.Count == 0, $"joker refuses invalid or full counter ({bad})");
        }
        foreach (bool changeMission in new[] { false, true })
        {
            var h = new Harness(features, Joker);
            var context = Context(h.Game, features, Joker);
            check(joker.Check!(context).Kind == ReadinessKind.Ready, "joker selects the available counter");
            h.Game.Set("mission.counter1.value", 1); h.Game.Set("mission.counter1.maximum", 5);
            if (changeMission) h.Game.Set("mission.id", 24);
            else h.Game.Set("mission.counter2.value", 5);
            try { await joker.Start(context); check(false, "joker should reject changed target"); }
            catch (EffectRejectedException) { check(h.Game.Commands.Count == 0, "joker never redirects points to a different counter or mission after selection"); }
        }
        {
            var h = new Harness(features, Joker);
            h.Game.Set("mission.counter3.value", 0); h.Game.Set("mission.counter3.maximum", 5);
            var selected = new HashSet<int>();
            for (int seed = 0; seed < 32; seed++)
            {
                var context = new EffectContext(joker, new($"r{seed}", Joker, "Viewer", "", h.Now),
                    0, 0, h.Game, new(features), new Random(seed), _ => Task.CompletedTask);
                await joker.Start(context);
                selected.Add((int)h.Game.Calls("mission.counter.add").Last()[0]);
            }
            check(selected.SetEquals([1, 2]), "joker can draw each eligible counter and never the missing first counter");
        }
        {
            var h = new Harness(features, Joker);
            h.Game.AfterExecute = (_, _) => throw new IOException("Acknowledgement lost after dispatch.");
            await h.Tick(); await h.Tick(5);
            check(h.Sink.IsRefunded("r") && h.Game.Count("mission.counter.add") == 1, "joker lost acknowledgement refunds without re-rolling or repeating");
        }
        foreach (var (before, bundles, expected) in new[] { (1209, 100, 1000), (99_999_977, 100, 20), (0, 9_999_999, 99_999_990), (2343, 1, 10) })
        {
            var h = new Harness(features, Bonus);
            h.Game.SceneReady = false;
            h.Game.Set("gummi.score", before);
            h.Settings.For(Bonus).Amount = bundles;
            await h.Tick();
            check(h.Sink.IsFulfilled("r") && h.Game.Calls("gummi.add_points").Single().SequenceEqual([(double)expected]) &&
                h.Game.Get("gummi.score") == before + expected && (int)h.Game.Get("gummi.score")! % 10 == before % 10,
                $"flight bonus: {before}, {bundles} sets grants {expected} once without altering damage digit");
        }
        foreach (string blocked in new[] { "locked", "saturated", "fractional", "invalid-phase", "ship-dead", "missing-route" })
        {
            var h = new Harness(features, Bonus);
            switch (blocked)
            {
                case "locked": h.Game.Set("gummi.score_locked", 1); break;
                case "saturated": h.Game.Set("gummi.score", 99_999_991); break;
                case "fractional": h.Game.Set("gummi.score", 900.5); break;
                case "invalid-phase": h.Game.Set("gummi.mission_phase", 7); break;
                case "ship-dead": h.Game.Set("gummi.hp", 0); break;
                case "missing-route": h.Game.Set("gummi.route", double.NaN); break;
            }
            await h.Tick(); await h.Tick(16);
            check(h.Sink.IsRefunded("r") && h.Game.Commands.Count == 0, $"flight bonus: {blocked} refunds without dispatch");
        }
        foreach (string changed in new[] { "damage digit", "other route", "other variant", "lost ack" })
        {
            var h = new Harness(features, Bonus);
            h.Game.Set("gummi.score", 1200);
            h.Game.AfterExecute = (_, _) =>
            {
                h.Game.Set("gummi.score", changed == "damage digit" ? 1209 : 2200);
                if (changed == "other route") h.Game.Set("gummi.route", 4);
                if (changed == "other variant") h.Game.Set("gummi.mission_variant", 2);
                if (changed == "lost ack") throw new IOException("ack lost");
            };
            await h.Tick(); await h.Tick(5);
            check(h.Sink.IsRefunded("r") && !h.Sink.IsFulfilled("r") && h.Game.Count("gummi.add_points") == 1,
                $"flight bonus: {changed} cannot confirm an increase in the original flight or replay points");
        }
        {
            var h = new Harness(features, Bonus);
            var context = Context(h.Game, features, Bonus);
            check(bonus.Check!(context).Kind == ReadinessKind.Ready, "flight bonus selects original route");
            h.Game.Set("gummi.mission_variant", 2);
            try { await bonus.Start(context); check(false, "changed route cannot receive points"); }
            catch (EffectRejectedException) { check(h.Game.Commands.Count == 0, "flight bonus checks flight identity again before dispatch"); }
        }
    }
}
