using KH2Trainer.Core;

internal sealed partial class FakeGame
{
    public ulong ExpansionBridge { get => ChallengeBridge; set { if (value != ChallengeBridge) nativeResults.Clear(); ChallengeBridge = value; } }
    public ulong OrbitOwner { get; set; }
    public int OrbitSource { get; set; }
    public double OrbitRemaining { get; set; }
    public bool OrbitSnapshotAvailable { get; set; } = true;
    public bool OrbitAcceptWithoutApplying { get; set; }
    public bool OrbitReleasePending { get; set; }
    public bool OrbitLoseNextAck { get; set; }
    public bool OrbitQueueWithoutAck { get; set; }
    public bool NativeSnapshotsAvailable { get; set; } = true;
    public bool NativeAutoComplete { get; set; } = true;
    public bool NativeAcceptWithoutApplying { get; set; }
    public bool NativeLoseNextAck { get; set; }
    public bool NativeQueueWithoutAck { get; set; }
    public bool NativeCancelPending { get; set; }
    public Action<int, double[]>? BeforeExpansionDispatch { get; set; }
    private (int Command, string Feature, double[] Args)? queuedExpansion;
    private readonly Dictionary<NativeRequestKind, NativeRequestSnapshot> nativeResults = [];
    public CameraOrbitSnapshot CameraOrbit => IsConnected && OrbitSnapshotAvailable && ExpansionBridge != 0 &&
        new[] { 525, 526, 527, 528, 529, 536, 537 }.All(Supports)
        ? new(true, OrbitSource != 0, OrbitRemaining, OrbitOwner, OrbitSource, ExpansionBridge) : CameraOrbitSnapshot.Unavailable;
    private NativeRequestSnapshot NativeState(NativeRequestKind kind) =>
        nativeResults.GetValueOrDefault(kind, new(true, 0, 0, 0, 0, ExpansionBridge)) with { BridgeInstance = ExpansionBridge };
    public NativeRequestSnapshot NativeRequest(NativeRequestKind kind) => IsConnected && NativeSnapshotsAvailable && ExpansionBridge != 0
        ? NativeState(kind)
        : NativeRequestSnapshot.Unavailable;
    public void SetNativeResult(NativeRequestKind kind, uint serial, int outcome, uint nonce = 0, int requestKind = 0, int routeDirection = 0)
    {
        nativeResults[kind] = new(true, serial, outcome, nonce, outcome == 1 && kind is NativeRequestKind.Combat or NativeRequestKind.GummiRoll ? requestKind : 0, ExpansionBridge, requestKind) { RouteDirection = routeDirection };
        if (kind == NativeRequestKind.Combat) Set("combat.request_pending", outcome == 1 ? requestKind : 0);
    }
    private void InitializeExpansion()
    {
        InitializeOrbPull(); Set("gummi.input_ready",3);
        Set("mission.combo.current", 10); Set("mission.combo.peak", 20); Set("mission.combo.allowance", 60);
        Set("mission.combo.ready", 1); Set("mission.combo.maximum", 1000); Set("gummi.turbulence_ready", 1);
        Set("combat.request_pending", 0); Set("combat.request_summons", 15); Set("combat.request_limits", 15);
        Set("combat.request_reaction_ready", 1); Set("combat.request_allies", 3); Set("combat.request_attacks", 1);
        Set("screen.pulse_ready", 1); Set("sound.loaded_count", 100); Set("target.replay_ready", 1);
        Set("target.impulse_ready", 1); Set("gummi.mechanics_ready",7);
        Set("rules.ready",7);Set("gummi.auto_repair_amount",1);Set("gummi.max_hp",100);Set("mission.drive_factor_current",1);
    }
    public void FinishNative(NativeRequestKind kind, int outcome = 2)
    {
        var value = NativeState(kind);
        SetNativeResult(kind, value.Serial, outcome, value.Nonce, value.Kind, value.RouteDirection);
    }
    public void SetManualOrbit(bool active)
    {
        OrbitOwner = 0; OrbitSource = active ? 1 : 0; OrbitRemaining = active ? 10 : 0;
        Set("camera.free", active ? 1 : 0);
    }
    public void EndNativeOrbit() { OrbitOwner = 0; OrbitSource = 0; OrbitRemaining = 0; Set("camera.free", 0); }
    private static bool IsExpansionCommand(int command) => command is 1897 or 1522 or 1523 or 1524 or 1530 or 1531 or 1540 or
        >= 1560 and <= 1565 or >= 1600 and <= 1603 or 1614 or 1631 or 1632 or 1640 or 1650 or 1651 or 1680 or 1681 or >= 1720 and <= 1725 or 1750 or >= 1780 and <= 1783 or >= 1820 and <= 1823 or >= 1850 and <= 1852 or >= 1880 and <=1882 or 1910 or 1911 or 1930 or >=1960 and <=1963 or 1940 or 1941 or 1982 or 1983 or 1993 or 1994;
    private async Task ExecuteExpansionAsync(int command, string feature, double[] args)
    {
        if (args.Any(v => !double.IsFinite(v))) throw new ArgumentException("Nonfinite expansion argument.");
        var definition = byCommand[command];
        var catalogArgs = command switch {
            1523 or 1650 => args.Take(2).ToArray(), 1524 or 1565 or 1640 or 1651 or 1681 => [],
            1680 or 1750 or 1897 => args.Take(1).ToArray(),
            1720 or 1722 or 1724 or 1780 or 1782 => args.Take(4).ToArray(),
            1781 => args.Take(1).ToArray(),
            1820 or 1821 => [args[0],args[1],args[3]],
            1822 => [args[1],args[3]],
            1823 or 1851 or 1852 => [],
            1850 or >=1880 and <=1882 or 1910 or 1930 or 1960 or 1940 => args.Take(1).ToArray(),
            1911 or 1961 or 1962 or 1963 or 1941 or 1983 or 1994 => [],
            1982 or 1993 => args.Take(2).ToArray(),
            1721 or 1723 or 1725 or 1783 => [],
            >= 1560 and <= 1564 => args.Take(definition.Arguments.Count).ToArray(),
            1522 or >= 1600 and <= 1603 or 1631 or 1632 => args.Take(Math.Max(0,args.Length-1)).ToArray(),
            _ => args };
        Validate(definition,catalogArgs);
        if (Hold is { } hold) await hold.Task;
        BeforeExpansionDispatch?.Invoke(command, args);
        if (!IsConnected) throw new InvalidOperationException("Disconnected.");
        if (Reject?.Invoke(feature, args) == true) throw new InvalidOperationException("Expansion request rejected.");
        if (queuedExpansion != null) throw new IOException("Earlier command is still awaiting its ACK.");
        if (command == 1523 && OrbitQueueWithoutAck || command == 1650 && SpinQueueWithoutAck || command == 1680 && ReinforcementQueueWithoutAck || command != 1523 && command != 1524 && NativeQueueWithoutAck)
        {
            OrbitQueueWithoutAck = SpinQueueWithoutAck = ReinforcementQueueWithoutAck = NativeQueueWithoutAck = false; queuedExpansion = (command, feature, args);
            throw new IOException("Request published but ACK not received.");
        }
        DispatchExpansion(command, args);
        AfterExecute?.Invoke(feature, args);
        if (command is 1523 or 1524 ? OrbitLoseNextAck : command is 1650 or 1651 ? SpinLoseNextAck : command is 1680 or 1681 ? ReinforcementLoseNextAck : NativeLoseNextAck)
        {
            OrbitLoseNextAck = SpinLoseNextAck = ReinforcementLoseNextAck = NativeLoseNextAck = false;
            throw new IOException("Native operation applied but ACK lost.");
        }
    }
    public void CompleteQueuedExpansion()
    {
        var queued = queuedExpansion ?? throw new InvalidOperationException("No queued expansion request.");
        queuedExpansion = null; DispatchExpansion(queued.Command, queued.Args);
    }
    private static ulong Token(double low, double high)
    {
        if (low < 0 || high < 0 || low > uint.MaxValue || high > uint.MaxValue || low != Math.Truncate(low) || high != Math.Truncate(high))
            throw new ArgumentException("Invalid identity half.");
        return (uint)low | ((ulong)(uint)high << 32);
    }
    private void DispatchExpansion(int command, double[] args)
    {
        if(command is 1940 or 1941 or 1982 or 1983 or 1993 or 1994){DispatchStasisAndLaser(command,args);return;}
        if(command==1930){DispatchOrbPull(args);return;}
        if(command is >=1960 and <=1963){DispatchGummiInput(command,args);return;}
        if (command is 1910 or 1911) { DispatchMissionGaugePause(command,args); return; }
        if (command is >= 1820 and <= 1823) { DispatchContactWindow(command,args); return; }
        if (command is >= 1720 and <= 1725 or >= 1780 and <= 1783) { DispatchMechanics(command, args); return; }
        if (command is 1650 or 1651) { DispatchSpin(command,args); return; }
        if (command is 1680 or 1681) { DispatchReinforcement(command,args); return; }
        if (command is 1523 or 1524)
        {
            bool stop = command == 1524; int start = stop ? 0 : 2;
            if (args.Length != (stop ? 4 : 6)) throw new ArgumentException("Wrong orbit wire argument count.");
            ulong owner = Token(args[start], args[start + 1]), bridge = Token(args[start + 2], args[start + 3]);
            if (owner == 0 || bridge != ExpansionBridge) throw new InvalidOperationException("Wrong orbit identity.");
            if (stop)
            {
                if (OrbitOwner == owner && OrbitSource == 2 && !OrbitReleasePending) EndNativeOrbit();
                return; // A foreign owner receives a successful ordered no-op ACK.
            }
            if (!SceneReady || !Gameplay.IsControllable || OrbitSource != 0 || Get("camera.free") == 1 ||
                Math.Abs(args[0]) < 1 || Math.Abs(args[0]) > 90 || args[1] < 1 || args[1] > 120)
                throw new InvalidOperationException("Camera not available.");
            if (!OrbitAcceptWithoutApplying) { OrbitOwner = owner; OrbitSource = 2; OrbitRemaining = args[1]; Set("camera.free", 1); }
            return;
        }
        if (command == 1565)
        {
            if (args.Length != 2) throw new ArgumentException("Cancel requires nonce and serial.");
            var current = NativeState(NativeRequestKind.Combat);
            if (!NativeCancelPending && current.Outcome == 1 && current.Nonce == args[0] && (args[1] == 0 || current.Serial == args[1]))
                FinishNative(NativeRequestKind.Combat, 3);
            return;
        }
        if (command == 1640)
        {
            if (args.Length != 1 || args[0] < 0 || args[0] > uint.MaxValue || args[0] != Math.Truncate(args[0]))
                throw new ArgumentException("Impulse cancellation requires an exact nonce.");
            var current = NativeState(NativeRequestKind.TargetImpulse);
            if (!NativeCancelPending && current.Outcome == 1 && current.Nonce == args[0])
                FinishNative(NativeRequestKind.TargetImpulse, 3);
            return;
        }
        if (command == 1530) { Set("mission.combo.current", 0); Set("mission.combo.allowance", 0); return; }
        if (command == 1531)
        {
            if (args.Length is < 1 or > 2 || args[0] < 1 || args[0] > 999) throw new ArgumentException("Combo arguments.");
            Set("mission.combo.current", (Get("mission.combo.current") ?? 0) + args[0]);
            return;
        }
        if (command == 1540) { Set("gummi.turbulence_remaining", 30); return; }
        if (command == 1614) { FinishNative(NativeRequestKind.Sound, 3); return; }
        var kind = command switch { 1522 => NativeRequestKind.FollowCamera, >= 1560 and <= 1564 => NativeRequestKind.Combat,
            1600 or 1601 => NativeRequestKind.ScreenPulse, 1602 => NativeRequestKind.Sound, 1603 => NativeRequestKind.TargetAction,
            1631 or 1632 => NativeRequestKind.TargetImpulse,
            1750 => NativeRequestKind.Gift,
            1897 => NativeRequestKind.SidecarRoute,
            >=1850 and <=1852 => NativeRequestKind.GummiMechanics,
            >=1880 and <=1882 => NativeRequestKind.RuntimeRules,
            _ => throw new InvalidOperationException("Unknown native request.") };
        if (kind is not (NativeRequestKind.GummiMechanics or NativeRequestKind.SidecarRoute) && command is not (1880 or 1881) && (!SceneReady || !Gameplay.IsControllable)) throw new InvalidOperationException("No playable scene.");
        var before = NativeState(kind);
        if (before.Outcome == 1) throw new InvalidOperationException("Native request is busy.");
        uint next = unchecked(before.Serial + 1); if (next == 0) next = 1;
        uint nonce = 0; int requestKind = 0;
        if (kind == NativeRequestKind.Combat)
        {
            if (args.Length != 3 || args[1] < 1 || args[1] > uint.MaxValue || args[1] != Math.Truncate(args[1]) || args[2] != 10)
                throw new ArgumentException("Invalid nonce-specific combat wire.");
            nonce = (uint)args[1]; requestKind = command - 1559;
        }
        else
        {
            int expected = kind == NativeRequestKind.TargetAction || kind == NativeRequestKind.GummiMechanics && command != 1850 ? 1 : 2;
            if (args.Length != expected || args[^1] < 1 || args[^1] > uint.MaxValue || args[^1] != Math.Truncate(args[^1]))
                throw new ArgumentException("Missing exact request nonce.");
            nonce = (uint)args[^1];
            if (kind == NativeRequestKind.GummiMechanics)
            {
                requestKind = command - 1849;
                if (((int)(Get("gummi.mechanics_ready") ?? 0) & (1 << (requestKind - 1))) == 0) throw new InvalidOperationException("Gummi mechanic is not ready.");
            }
        }
        if (kind == NativeRequestKind.RuntimeRules)
        {
            requestKind=command-1879;
            if (((int)(Get("rules.ready")??0)&(1<<(requestKind-1)))==0 || args.Length!=2 || command==1880 && Math.Abs(args[0])!=1 || command==1881 && (args[0]!=Math.Truncate(args[0]) || args[0]>(Get("gummi.max_hp")??0))) throw new InvalidOperationException("Runtime rule is not eligible.");
        }
        if (NativeAcceptWithoutApplying) return;
        int direction = 0;
        if (kind == NativeRequestKind.SidecarRoute)
        {
            if (args[0] is not (-1 or 1) || !SidecarRoute.CanMove((int)args[0]))
                throw new InvalidOperationException("No adjacent flight section is available in that direction.");
            direction = (int)args[0];
            requestKind = 1;
        }
        SetNativeResult(kind, next, NativeAutoComplete && kind != NativeRequestKind.Sound ? 2 : 1, nonce, requestKind, direction);
    }
    public SidecarRouteSnapshot SidecarRoute { get; set; } = new(true, true, 3, 3, 0, 3, 100, 0, 300);
}
