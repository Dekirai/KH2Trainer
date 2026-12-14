using System.Security.Cryptography;
using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

/// <summary>One Twitch command restriction. A stopped or superseded intent is never acquired again.</summary>
internal sealed class CommandChallengeEffectLease(IGameControl game, CommandChallengeMode mode)
{
    private readonly ulong owner = NewOwner();
    private ulong intentBridge;
    private bool stopping, confirmed, ownershipLost;
    public bool PendingCleanup => intentBridge != 0;
    public string? Detail { get; private set; }
    public Readiness Readiness
    {
        get
        {
            var sample = game.CommandChallenge;
            return !stopping && !ownershipLost && game.IsConnected && Owns(sample) && sample.Effective
                ? Readiness.Ready : Readiness.Wait("Waiting for this reward's command restriction to be effective");
        }
    }

    private bool Owns(CommandChallengeSnapshot sample) => sample.Available && sample.State == 1 && sample.Source == 2 &&
        sample.Mode == mode && intentBridge != 0 && sample.BridgeInstance == intentBridge && sample.Owner == owner;

    public static Readiness StartReadiness(IGameControl game, CommandChallengeEffectLease? releasing)
        => StartReadiness(game, game.CommandChallenge, releasing);

    private static Readiness StartReadiness(IGameControl game, CommandChallengeSnapshot sample, CommandChallengeEffectLease? releasing)
    {
        if (!game.IsConnected || !game.Supports(502) || !sample.Available)
            return Readiness.Wait("Waiting for fresh command restriction ownership");
        if (sample.CleanupPending) return Readiness.Wait("Waiting until the previous command restriction is released");
        if (sample.State != 0 && !(releasing?.Owns(sample) == true && !releasing.stopping && !releasing.ownershipLost))
            return Readiness.Reject("Command restrictions are already controlled by another action.");
        return Readiness.Ready;
    }

    public async Task AcquireAsync()
    {
        if (stopping || intentBridge != 0 || ownershipLost || mode is < CommandChallengeMode.Attack or > CommandChallengeMode.Items)
            throw new EffectRejectedException("This command restriction cannot be acquired again.");
        var sample = game.CommandChallenge;
        var readiness = StartReadiness(game, sample, null);
        if (readiness.Kind != ReadinessKind.Ready) throw new EffectDeferredException(readiness.Reason);
        intentBridge = sample.BridgeInstance; // Record intent before a possibly uncertain publication or ACK.
        await game.ExecuteAsync(1502, Arguments(1), "Twitch · acquire command restriction");
    }

    public bool Confirm()
    {
        if (Readiness.Kind != ReadinessKind.Ready) return false;
        confirmed = true;
        return true;
    }

    public EffectProgress ObserveProgress(bool established)
    {
        if (stopping || !confirmed || !game.IsConnected) return EffectProgress.Running;
        var sample = game.CommandChallenge;
        if (!sample.Available) return EffectProgress.Running;
        // A retained but ineffective lease (menu/form gap) is still ours; only fresh identity/state loss ends it.
        if (!Owns(sample)) ownershipLost = true;
        if (!ownershipLost) return EffectProgress.Running;
        const string reason = "The reward no longer owns its command restriction.";
        return established ? EffectProgress.Ended(reason) : EffectProgress.Failed(reason);
    }

    public async Task ReleaseAsync()
    {
        stopping = true;
        if (!game.IsConnected || intentBridge == 0) return;
        var sample = game.CommandChallenge;
        if (sample.Available && sample.BridgeInstance != intentBridge)
        {
            intentBridge = 0; Detail = null;
            return; // Fresh different bridge identity makes the old intent unreachable.
        }
        try
        {
            // Release has no player-control requirement and is serialized behind an uncertain Acquire.
            await game.ExecuteAsync(1502, Arguments(0), "Twitch · release command restriction");
            sample = game.CommandChallenge;
            if (sample.Available && (sample.BridgeInstance != intentBridge || sample.Source != 2 || sample.Owner != owner))
            { intentBridge = 0; Detail = null; }
            else Detail = "Waiting to confirm that the command restriction was released.";
        }
        catch (Exception error) { Detail = "Waiting to release the command restriction: " + error.Message; }
    }

    private double[] Arguments(uint operation) =>
        [operation, (int)mode, (uint)owner, (uint)(owner >> 32), (uint)intentBridge, (uint)(intentBridge >> 32), 0, 0];

    private static ulong NewOwner()
    {
        ulong value;
        do { value = BitConverter.ToUInt64(RandomNumberGenerator.GetBytes(sizeof(ulong))); } while (value == 0);
        return value;
    }
}
