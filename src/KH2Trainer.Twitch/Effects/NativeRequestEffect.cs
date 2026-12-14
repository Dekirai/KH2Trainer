using System.Security.Cryptography;
using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public sealed partial class EffectContext
{
    private sealed class RequestIntent(NativeRequestKind kind, ulong bridge, uint serial, uint previousSerial, uint nonce, int combatKind, int routeDirection)
    {
        public NativeRequestKind Kind { get; } = kind;
        public ulong Bridge { get; } = bridge;
        public uint Serial { get; } = serial;
        public uint PreviousSerial { get; } = previousSerial;
        public uint Nonce { get; } = nonce;
        public int CombatKind { get; } = combatKind;
        public bool PendingCleanup { get; set; } = kind is NativeRequestKind.Combat or NativeRequestKind.TargetImpulse or NativeRequestKind.GummiRoll;
        public bool Matches(NativeRequestSnapshot s) => s.Available && s.BridgeInstance == Bridge &&
            s.Nonce == Nonce && (Kind is not (NativeRequestKind.Combat or NativeRequestKind.GummiMechanics or NativeRequestKind.RuntimeRules or NativeRequestKind.GummiRoll or NativeRequestKind.SidecarRoute) || s.Kind == CombatKind) &&
            (Kind != NativeRequestKind.SidecarRoute || s.RouteDirection == routeDirection);
    }
    private RequestIntent? requestIntent;
    internal bool HasNativeRequestIntent => requestIntent != null;
    internal bool HasNativeRequestCleanup => requestIntent?.PendingCleanup == true;
    internal Readiness NativeRequestReadiness(NativeRequestKind kind)
    {
        var sample = game.NativeRequest(kind);
        return !sample.Available ? Readiness.Wait("Waiting for a fresh action result") :
            sample.Outcome == 1 ? Readiness.Wait("Waiting until the previous native action finishes") : Readiness.Ready;
    }
    internal async Task StartNativeRequestAsync(NativeRequestKind kind, string featureId, params double[] arguments)
    {
        RequireControl();
        var before = game.NativeRequest(kind);
        if (!before.Available) throw new EffectDeferredException("Waiting for a fresh action result.");
        if (requestIntent != null) throw new EffectRejectedException("This request has already been sent.");
        uint next = unchecked(before.Serial + 1); if (next == 0) next = 1;
        uint nonce = NewRequestNonce(before.Nonce);
        int combatKind = kind == NativeRequestKind.Combat ? features.Get(featureId).CommandId - 1559 : kind == NativeRequestKind.GummiMechanics ? features.Get(featureId).CommandId - 1849 : kind == NativeRequestKind.RuntimeRules ? features.Get(featureId).CommandId - 1879 : kind is NativeRequestKind.GummiRoll or NativeRequestKind.SidecarRoute ? 1 : 0;
        if (kind == NativeRequestKind.Combat && combatKind is < 1 or > 5) throw new EffectRejectedException("Invalid combat request kind.");
        if (kind == NativeRequestKind.GummiMechanics && combatKind is < 1 or > 3) throw new EffectRejectedException("Invalid Gummi request kind.");
        if (kind == NativeRequestKind.RuntimeRules && combatKind is < 1 or > 3) throw new EffectRejectedException("Invalid runtime rule request kind.");
        int routeDirection = 0;
        if (kind == NativeRequestKind.SidecarRoute)
        {
            if (arguments is not [1 or -1]) throw new EffectRejectedException("Invalid flight route direction.");
            routeDirection = (int)arguments[0];
        }
        requestIntent = new(kind, before.BridgeInstance, next, before.Serial, nonce, combatKind, routeDirection);
        Established = false;
        double[] sent = kind == NativeRequestKind.Combat ? [arguments.Length > 0 ? arguments[0] : 0, nonce, 10] : [..arguments, nonce];
        try { await game.ExecuteAsync(features.Get(featureId).CommandId, sent, "Twitch · " + Definition.Title); }
        catch (Exception e)
        {
            throw new EffectRejectedException("The action was not confirmed and will not be sent again. " + e.Message);
        }
    }
    internal EffectProgress ObserveNativeRequest()
    {
        if (requestIntent is not { } intent) return EffectProgress.Failed("No request was recorded.");
        var current = game.NativeRequest(intent.Kind);
        if (current.Available && current.BridgeInstance != intent.Bridge)
            return EffectProgress.Failed("The game connection changed before the request was confirmed.");
        if (intent.Matches(current))
        {
            // Sound start already verifies a newly admitted playback entry. Other
            // actions wait for the native consumer or native fade completion.
            if (current.Outcome == 2 || intent.Kind == NativeRequestKind.Sound && current.Outcome == 1)
            {
                intent.PendingCleanup = false;
                Established = true;
                return EffectProgress.Ended(intent.Kind == NativeRequestKind.Combat
                    ? "The game accepted the requested action." : intent.Kind == NativeRequestKind.SidecarRoute ? "The native flight-route transition started." : "The requested action was confirmed.");
            }
            if (current.Outcome >= 3) return EffectProgress.Failed("The game cancelled, replaced or rejected the action.");
        }
        else if (current.Available && current.Serial != intent.PreviousSerial)
            return EffectProgress.Failed("Another action replaced the result before it could be confirmed.");
        return SinceStart > TimeSpan.FromSeconds(15)
            ? EffectProgress.Failed("The action could not be confirmed in time.") : EffectProgress.Running;
    }
    internal async Task CancelNativeRequestAsync()
    {
        if (requestIntent is not { PendingCleanup: true } intent || !game.IsConnected) return;
        var current = game.NativeRequest(intent.Kind);
        if (current.Available && current.BridgeInstance != intent.Bridge) { intent.PendingCleanup = false; return; }
        try
        {
            // A nonce-specific cancellation is ordered after a possibly unacknowledged
            // acquire. Zero serial never permits cancelling a different nonce.
            await game.ExecuteAsync(intent.Kind == NativeRequestKind.Combat ? 1565 : intent.Kind == NativeRequestKind.GummiRoll ? 1963 : 1640,
                intent.Kind is NativeRequestKind.Combat or NativeRequestKind.GummiRoll ? [intent.Nonce, 0] : [intent.Nonce], "Twitch · cancel this pending action");
            current = game.NativeRequest(intent.Kind);
            if (current.Available && (!intent.Matches(current) || current.Outcome != 1))
                intent.PendingCleanup = false;
            else Detail = "Waiting to confirm that this pending action was cancelled.";
        }
        catch (Exception e) { Detail = "Waiting to cancel this pending action: " + e.Message; }
    }
    private static uint NewRequestNonce(uint previous)
    {
        uint value;
        do { value = BitConverter.ToUInt32(RandomNumberGenerator.GetBytes(4)); } while (value == 0 || value == previous);
        return value;
    }
}

