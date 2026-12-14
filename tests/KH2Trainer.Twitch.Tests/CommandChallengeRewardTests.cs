using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class CommandChallengeRewardTests
{
    private const string Owned = "combat.command_challenge_owned";
    private static readonly (string Key, CommandChallengeMode Mode)[] Modes =
        [("attack-lock", CommandChallengeMode.Attack), ("magic-lock", CommandChallengeMode.Magic), ("item-lock", CommandChallengeMode.Items)];

    private sealed class Harness
    {
        public readonly FakeGame Game;
        public readonly FakeSink Sink = new();
        public readonly TwitchSettings Settings = new();
        public readonly EffectEngine Engine;
        public DateTimeOffset Now = new(2026, 11, 1, 20, 0, 0, TimeSpan.Zero);
        public Harness(IReadOnlyList<FeatureDefinition> features)
        {
            Game = new(features);
            foreach (var (key, _) in Modes) Settings.For(key).DurationSeconds = 4;
            Engine = new(Game, new(features), EffectCatalog.All,
                key => RewardResolver.Options(EffectCatalog.Find(key)!, Settings), () => RewardResolver.Engine(Settings),
                Sink, _ => { }, _ => Task.CompletedTask);
        }
        public void Redeem(string key = "attack-lock", string id = "a") => Engine.Submit(new(id, key, "Viewer", "", Now));
        public Task Tick(double seconds = .25) { Now = Now.AddSeconds(seconds); return Engine.TickAsync(Now); }
        public async Task Start(string key = "attack-lock") { Redeem(key); await Tick(); }
        public Task End(string key = "attack-lock") => Engine.EndEffectAsync(key, Now);
        public double Remaining(string key = "attack-lock") => Engine.ActiveEffects.Single(e => e.Key == key).RemainingSeconds;
        public int Acquires => Game.Calls(Owned).Count(a => a[0] == 1);
    }

    public static async Task RunAsync(IReadOnlyList<FeatureDefinition> features, Action<bool, string> check)
    {
        var map = new FeatureMap(features);
        DecoderChecks(check);
        foreach (var (key, mode) in Modes)
        {
            var h = new Harness(features); await h.Start(key);
            var args = h.Game.Calls(Owned).Single();
            check(h.Sink.IsFulfilled("a") && h.Game.CommandChallenge.Effective && h.Game.ChallengeMode == mode && h.Game.ChallengeSource == 2,
                $"challenge {key}: charges only a confirmed effective native Twitch owner");
            check(args.Length == 8 && args[0] == 1 && args[1] == (int)mode && args[6] == 0 && args[7] == 0 &&
                args.All(a => double.IsFinite(a) && a >= 0 && a <= uint.MaxValue && a == Math.Truncate(a)) &&
                ((uint)args[2] | ((ulong)(uint)args[3] << 32)) == h.Game.ChallengeOwner && h.Game.ChallengeOwner != 0 &&
                ((uint)args[4] | ((ulong)(uint)args[5] << 32)) == h.Game.ChallengeBridge && h.Game.Count("combat.command_challenge") == 0,
                $"challenge {key}: exact split identities use only Cmd1502, never manual Cmd1501");
            await h.End(key);
            check(h.Game.ChallengeState == 0 && h.Engine.PendingCleanupCount == 0 && h.Game.Count(Owned) == 2,
                $"challenge {key}: stopping releases only the original lease");

            foreach (PlayerRole role in Enum.GetValues<PlayerRole>().Where(r => r != PlayerRole.Sora))
            {
                var other = new Harness(features); other.Game.Gameplay = new(true, role, GameplayBlockers.None); await other.Start(key);
                check(other.Game.Commands.Count == 0 && !other.Sink.IsFulfilled("a"), $"challenge {key}: {role} cannot acquire a Sora restriction");
            }
            foreach (double? form in new double?[] { null, 1, 2, 3, 4, 5, 6, 7, 12 })
            {
                var other = new Harness(features);
                if (form.HasValue) other.Game.Set("player.form.id", form.Value); else other.Game.Values.Remove(map.Get("player.form.id").ValueSlot);
                await other.Start(key);
                check(other.Game.Commands.Count == 0 && other.Engine.PendingEffects.Count == 1, $"challenge {key}: form {form} waits for known base Sora");
            }
        }
        {
            var h = new Harness(features); await h.Start(); h.Redeem(id: "b"); await h.Tick();
            check(h.Acquires == 1 && h.Sink.IsFulfilled("b") && h.Engine.ActiveEffects.Single().DurationSeconds == 8,
                "challenge: extension keeps one owner and adds useful duration");
            for (int i = 0; i < 34; i++) await h.Tick();
            check(h.Engine.ActiveEffects.Count == 0 && h.Game.ChallengeState == 0 && h.Engine.PendingCleanupCount == 0,
                "challenge: duration expiry releases its native restriction");
        }
        foreach (bool replace in new[] { false, true })
        {
            var h = new Harness(features); h.Settings.Conflict = replace ? ConflictBehavior.Replace : ConflictBehavior.Queue;
            await h.Start(); ulong owner = h.Game.ChallengeOwner; h.Redeem("item-lock", "b"); await h.Tick();
            if (!replace)
            {
                check(h.Game.ChallengeOwner == owner && h.Engine.PendingEffects.Count == 1, "challenge: modes queue without overlapping");
                await h.End(); await h.Tick();
            }
            check(h.Sink.IsFulfilled("b") && h.Game.ChallengeMode == CommandChallengeMode.Items && h.Game.ChallengeOwner != owner &&
                h.Game.Calls(Owned).Select(a => a[0]).SequenceEqual([1.0, 0.0, 1.0]),
                $"challenge: {(replace ? "replace" : "queue")} releases old ownership before a new mode");
        }
        foreach (string gap in new[] { "publication", "effective", "form", "menu" })
        {
            var h = new Harness(features); h.Settings.PauseTimersWhileNotReady = false; await h.Start(); double before = h.Remaining();
            if (gap == "publication") h.Game.ChallengeSnapshotAvailable = false;
            if (gap == "effective") h.Game.ChallengeEffective = false;
            if (gap == "form") h.Game.Set("player.form.id", 5);
            if (gap == "menu") h.Game.Gameplay = new(true, PlayerRole.Sora, GameplayBlockers.Menu);
            for (int i = 0; i < 24; i++) await h.Tick();
            h.Redeem(id: "extension"); await h.Tick();
            check(h.Remaining() == before && h.Engine.ActiveEffects.Single().Paused && !h.Sink.IsFulfilled("extension") && h.Acquires == 1,
                $"challenge: {gap} pauses time and extensions without losing or reacquiring its lease");
            h.Game.ChallengeSnapshotAvailable = h.Game.ChallengeEffective = true; h.Game.Set("player.form.id", 0);
            h.Game.Gameplay = new(true, PlayerRole.Sora, GameplayBlockers.None); await h.Tick();
            check(h.Remaining() == before + 4 && h.Acquires == 1 && h.Sink.IsFulfilled("extension"),
                $"challenge: {gap} recovery resumes without billing the unavailable interval");
        }
        foreach (GameplayBlockers blocker in new[] { GameplayBlockers.Menu, GameplayBlockers.Loading, GameplayBlockers.NoPlayer, GameplayBlockers.TrainerFieldPause })
        {
            var h = new Harness(features); await h.Start(); h.Game.Gameplay = new(true, PlayerRole.Sora, blocker);
            h.Game.SceneReady = blocker != GameplayBlockers.Loading; await h.End();
            check(h.Game.ChallengeState == 0 && h.Engine.ActiveEffects.Count == 0 && h.Engine.PendingCleanupCount == 0,
                $"challenge: {blocker} never blocks its token-only release");
        }
        {
            var h = new Harness(features); h.Game.ChallengeAcceptWithoutApplying = true; await h.Start();
            check(!h.Sink.IsFulfilled("a") && h.Engine.ActiveEffects.Count == 0 && h.Game.ChallengeOwner == 0,
                "challenge: ACK without effective own publication cannot charge");
        }
        {
            var h = new Harness(features); h.Game.ChallengeLoseNextAck = true; await h.Start();
            check(!h.Sink.IsFulfilled("a") && h.Game.ChallengeState == 0 && h.Engine.PendingCleanupCount == 0,
                "challenge: applied Acquire with lost ACK retains intent long enough to release it");
        }
        {
            var h = new Harness(features); h.Game.ChallengeQueueWithoutAck = true; await h.Start();
            check(h.Engine.PendingCleanupCount == 1 && !h.Sink.IsFulfilled("a"), "challenge: unacknowledged queued Acquire retains cleanup intent");
            await h.Engine.StopAllAsync("stop", h.Now); await h.Tick(4);
            check(h.Sink.IsRefunded("a") && h.Engine.PendingCleanupCount == 1 && h.Acquires == 1,
                "challenge: stopping an uncertain Acquire never publishes a replacement");
            h.Game.CompleteQueuedChallenge(); await h.Tick(1);
            check(h.Game.ChallengeState == 0 && h.Engine.PendingCleanupCount == 0, "challenge: late Acquire is released after its channel settles");
        }
        {
            var h = new Harness(features); await h.Start(); h.Game.ChallengeReleasePending = true; await h.End();
            h.Redeem("magic-lock", "b"); h.Redeem("final", "form");
            for (int i = 0; i < 200; i++) await h.Tick(1);
            check(h.Engine.PendingCleanupCount == 1 && h.Game.ChallengeState == 2 && h.Acquires == 1 && h.Game.Count("drive.trigger") == 0,
                "challenge: durable native cleanup survives the ordinary restore window and blocks challenges/forms");
            h.Game.ChallengeReleasePending = false; await h.Tick(1);
            check(h.Engine.PendingCleanupCount == 0 && h.Game.ChallengeState == 0,
                "challenge: pending cleanup resolves only after confirmed release");
        }
        foreach (string replacement in new[] { "idle", "manual", "owner", "mode", "bridge" })
        {
            var h = new Harness(features); await h.Start();
            if (replacement == "idle") h.Game.SetManualChallenge(CommandChallengeMode.Off);
            if (replacement == "manual") h.Game.SetManualChallenge(CommandChallengeMode.Items);
            if (replacement == "owner") h.Game.ChallengeOwner = 77;
            if (replacement == "mode") h.Game.ChallengeMode = CommandChallengeMode.Items;
            if (replacement == "bridge") { h.Game.ChallengeBridge++; h.Game.ChallengeOwner = 77; }
            await h.Tick(); await h.Tick(5);
            check(h.Engine.ActiveEffects.Count == 0 && h.Acquires == 1, $"challenge: fresh {replacement} takeover ends without reacquisition");
            if (replacement is "manual" or "owner" or "bridge")
                check(h.Game.ChallengeState == 1 && (replacement == "manual" ? h.Game.ChallengeSource == 1 : h.Game.ChallengeOwner == 77),
                    $"challenge: cleanup preserves the {replacement} replacement");
        }
        {
            var h = new Harness(features); await h.Start(); h.Game.IsConnected = false; await h.End();
            check(h.Engine.PendingCleanupCount == 1, "challenge: disconnect retains owned cleanup instead of assuming release");
            h.Game.ChallengeBridge++; h.Game.ChallengeOwner = 77; h.Game.IsConnected = true; h.Game.ChallengeSnapshotAvailable = false;
            await h.Tick(1); int calls = h.Game.Count(Owned); h.Game.ChallengeSnapshotAvailable = true; await h.Tick(1);
            check(h.Engine.PendingCleanupCount == 0 && h.Game.ChallengeOwner == 77 && h.Game.Count(Owned) == calls,
                "challenge: only a fresh different bridge retires the unreachable old intent without a write");
        }
        {
            var h = new Harness(features); h.Game.SetManualChallenge(CommandChallengeMode.Magic); await h.Start();
            check(h.Sink.IsRefunded("a") && h.Game.Commands.Count == 0 && h.Game.ChallengeSource == 1,
                "challenge: an existing manual restriction is preserved and the reward refunded");
        }
        foreach (string first in new[] { "attack-lock", "final" })
        {
            string second = first == "final" ? "attack-lock" : "final";
            var h = new Harness(features); await h.Start(first); h.Redeem(second, "b"); await h.Tick();
            check(!h.Sink.IsFulfilled("b") && h.Engine.PendingEffects.Any(p => p.Key == second),
                $"challenge/Drive: {second} waits behind {first}");
            await h.End(first); await h.Tick(); await h.Tick();
            check(h.Sink.IsFulfilled("b"), $"challenge/Drive: {second} starts after {first} releases");
        }
        foreach (string first in new[] { "magic-lock", "infinite-mp" })
        {
            string second = first == "magic-lock" ? "infinite-mp" : "magic-lock";
            var h = new Harness(features); await h.Start(first); h.Redeem(second, "b"); await h.Tick();
            check(!h.Sink.IsFulfilled("b") && h.Engine.PendingEffects.Any(p => p.Key == second),
                $"challenge/MP: {second} waits behind {first}");
            await h.End(first); await h.Tick();
            check(h.Sink.IsFulfilled("b"), $"challenge/MP: {second} starts after {first} releases");
        }
        foreach (string key in new[] { "attack-lock", "item-lock" })
        {
            foreach (bool mpFirst in new[] { false, true })
            {
                var h = new Harness(features); await h.Start(mpFirst ? "infinite-mp" : key);
                h.Redeem(mpFirst ? key : "infinite-mp", "b"); await h.Tick();
                check(h.Sink.IsFulfilled("a") && h.Sink.IsFulfilled("b") && h.Engine.ActiveEffects.Count == 2,
                    $"challenge/MP: {key} remains compatible in order MP-first={mpFirst}");
            }
        }
        {
            var h = new Harness(features); await h.Start("infinite-mp"); double before = h.Remaining("infinite-mp");
            h.Game.SetManualChallenge(CommandChallengeMode.Magic); h.Game.Set("combat.fullmp", 0);
            for (int i = 0; i < 24; i++) await h.Tick();
            check(h.Remaining("infinite-mp") == before && h.Game.Count("combat.fullmp") == 1 && h.Game.ChallengeSource == 1,
                "challenge/MP: later manual magic restriction pauses paid MP time and sustain without changing the manual owner");
            await h.End("infinite-mp");
            check(h.Game.ChallengeSource == 1 && h.Engine.PendingCleanupCount == 0,
                "challenge/MP: paused MP cleanup does not release a manual restriction");
        }
        {
            var h = new Harness(features); h.Game.Set("combat.fullmp", 1); await h.Start("magic-lock"); await h.End("magic-lock");
            check(h.Sink.IsFulfilled("a") && h.Game.Get("combat.fullmp") == 1 && h.Game.Count("combat.fullmp") == 0,
                "challenge/MP: a manual unlimited-MP toggle is never changed by the challenge");
        }
        foreach (double? maximum in new double?[] { null, 0, -1, 256, .5, double.NaN })
        {
            var h = new Harness(features);
            if (maximum.HasValue) h.Game.Set("player.mp.max", maximum.Value); else h.Game.Values.Remove(map.Get("player.mp.max").ValueSlot);
            await h.Start("magic-lock");
            check(h.Game.Commands.Count == 0 && !h.Sink.IsFulfilled("a") && h.Sink.IsRefunded("a") == (maximum == 0),
                $"challenge magic: missing/invalid/no MP gauge {maximum} cannot charge");
        }
        {
            var h = new Harness(features); await h.Start("magic-lock"); double before = h.Remaining("magic-lock");
            h.Game.Set("player.mp.max", 0); for (int i = 0; i < 24; i++) await h.Tick();
            check(h.Remaining("magic-lock") == before && h.Acquires == 1,
                "challenge magic: losing the usable MP gauge pauses useful time without reacquiring");
            await h.End("magic-lock");
            check(h.Game.ChallengeState == 0 && h.Engine.PendingCleanupCount == 0,
                "challenge magic: zero MP gauge cannot block owner release");
        }
        foreach (PlayerRole role in new[] { PlayerRole.Roxas, PlayerRole.Mickey })
        {
            var h = new Harness(features); await h.Start(); h.Game.Gameplay = new(true, role, GameplayBlockers.None);
            // Native cleanup ends the shared base-form mask when a known unsupported player takes over.
            h.Game.SetManualChallenge(CommandChallengeMode.Off); await h.Tick(); await h.Tick(5);
            check(h.Engine.ActiveEffects.Count == 0 && h.Engine.PendingCleanupCount == 0 && h.Acquires == 1,
                $"challenge: native retirement on {role} replacement ends the reward without reacquiring");
        }
    }

    private static void DecoderChecks(Action<bool, string> check)
    {
        static void Set(TrainerSnapshot s, int slot, double value)
        { s.Values[slot] = value; s.Valid[slot / 64] |= 1UL << (slot % 64); s.Supported[slot / 64] |= 1UL << (slot % 64); }
        static TrainerSnapshot Fresh()
        {
            var s = new TrainerSnapshot { ProtocolVersion = BridgeProtocol.Version, Connected = true, Status = 1, SceneReady = false };
            Set(s, 463, 100); Set(s, 501, 2); Set(s, 502, 1); Set(s, 503, 2); Set(s, 504, 0xFEDCBA98);
            Set(s, 505, 0x87654321); Set(s, 506, 0x12345678); Set(s, 507, 0xABCDEF01); Set(s, 508, 1); Set(s, 509, 0);
            return s;
        }
        var parsed = CommandChallengeSnapshot.FromSnapshot(Fresh(), 101);
        check(parsed.Available && parsed.Effective && parsed.Mode == CommandChallengeMode.Magic &&
            parsed.Owner == 0x87654321FEDCBA98 && parsed.BridgeInstance == 0xABCDEF0112345678,
            "challenge decoder: one publication preserves exact high-bit identities independently of scene readiness");
        foreach (int slot in new[] { 463, 501, 502, 503, 504, 505, 506, 507, 508, 509 })
        {
            var s = Fresh(); s.Valid[slot / 64] &= ~(1UL << (slot % 64));
            check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, $"challenge decoder: missing valid bit {slot} fails closed");
            s = Fresh(); s.Supported[slot / 64] &= ~(1UL << (slot % 64));
            check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, $"challenge decoder: missing capability {slot} fails closed");
            foreach (double invalid in new[] { double.NaN, double.PositiveInfinity, -.1, .5, (double)uint.MaxValue + 1 })
            {
                s = Fresh(); Set(s, slot, invalid);
                check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, $"challenge decoder: invalid slot{slot} value{invalid} fails closed");
            }
        }
        foreach (int state in new[] { 0, 1, 2, 3 }) foreach (int source in new[] { 0, 1, 2, 3 }) foreach (bool owned in new[] { false, true })
        {
            var s = Fresh(); Set(s, 501, state == 0 ? 0 : 1); Set(s, 502, state); Set(s, 503, source);
            Set(s, 504, owned ? 1 : 0); Set(s, 505, 0); Set(s, 508, 0);
            bool expected = state == 0 ? source == 0 && !owned : state <= 2 && (source == 1 && !owned || source == 2 && owned);
            check(CommandChallengeSnapshot.FromSnapshot(s, 101).Available == expected,
                $"challenge decoder: state{state}/source{source}/owner{owned} consistency");
        }
        foreach (int mode in new[] { 0, 4 }) { var s = Fresh(); Set(s, 501, mode); check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, $"challenge decoder: active mode{mode} rejected"); }
        foreach (int reason in new[] { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 })
        { var s = Fresh(); Set(s, 509, reason); check(CommandChallengeSnapshot.FromSnapshot(s, 101).Available == (reason <= 11), $"challenge decoder: bounded reason{reason}"); }
        { var s = Fresh(); Set(s, 502, 2); check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, "challenge decoder: cleanup cannot advertise effective=true"); }
        { var s = Fresh(); Set(s, 506, 0); Set(s, 507, 0); check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, "challenge decoder: zero bridge identity rejected"); }
        foreach (var s in new[] { Fresh() with { ProtocolVersion = 3 }, Fresh() with { Connected = false }, Fresh() with { Status = 0 }, Fresh() with { ErrorCode = 1 } })
            check(!CommandChallengeSnapshot.FromSnapshot(s, 101).Available, "challenge decoder: incompatible or disconnected publication rejected");
        check(!CommandChallengeSnapshot.FromSnapshot(Fresh(), 1101).Available && !CommandChallengeSnapshot.FromSnapshot(Fresh(), 99).Available,
            "challenge decoder: stale and future publications rejected");
        { var s = Fresh(); Set(s, 463, uint.MaxValue - 20); check(CommandChallengeSnapshot.FromSnapshot(s, 20).Available, "challenge decoder: uptime wrap remains valid"); }
    }
}
