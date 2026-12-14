using KH2Trainer.Core;

internal sealed partial class FakeGame
{
    private readonly Dictionary<int, MechanicsSnapshot> mechanicStates = [];
    public bool MechanicsAvailable { get; set; } = true;
    public bool MechanicsReady { get; set; } = true;
    public bool MechanicsAcceptWithoutApplying { get; set; }
    public bool MechanicsReleasePending { get; set; }
    public Action? AfterMechanicsRead { get; set; }
    private static int MechanicIndex(MechanicKind kind) => kind <= MechanicKind.Card ? (int)kind : 3;
    public MechanicsSnapshot Mechanics(MechanicKind kind)
    {
        var s = mechanicStates.GetValueOrDefault(MechanicIndex(kind), new(true, 0, 0, 0, 0, ExpansionBridge, MechanicsReady, 0, 0, 0));
        var result = IsConnected && MechanicsAvailable ? s with { BridgeInstance = ExpansionBridge, Ready = MechanicsReady } : MechanicsSnapshot.Unavailable;
        AfterMechanicsRead?.Invoke(); return result;
    }
    public void SetMechanic(MechanicKind kind, int state = 1, ulong owner = 0, int mode = 1)
    { mechanicStates[MechanicIndex(kind)] = new(true, state, mode, owner, 10, ExpansionBridge, MechanicsReady, 1, 1, 1); }
    public void EndMechanic(MechanicKind kind) => mechanicStates.Remove(MechanicIndex(kind));
    private void DispatchMechanics(int command, double[] args)
    {
        bool attack = command < 1780;
        bool stop = attack ? (command & 1) != 0 : command == 1783;
        var kind = attack ? (MechanicKind)((command - 1720) / 2) : (MechanicKind)(3 + Math.Min(command - 1780, 2));
        int paramCount = command == 1781 ? 0 : 3;
        int token = stop ? 0 : paramCount + 1;
        if (args.Length != (stop ? 4 : paramCount + 5)) throw new ArgumentException("Wrong mechanic wire argument count.");
        ulong owner = Token(args[token], args[token + 1]), bridge = Token(args[token + 2], args[token + 3]);
        if (owner == 0 || bridge != ExpansionBridge) throw new InvalidOperationException("Wrong mechanic owner or bridge.");
        var current = Mechanics(kind);
        if (stop)
        {
            if (current.State != 0 && current.Owner == owner)
            {
                if (MechanicsReleasePending) mechanicStates[MechanicIndex(kind)] = current with { State = 2 };
                else EndMechanic(kind);
            }
            return;
        }
        if (!SceneReady || !Gameplay.IsControllable || !current.Available || !current.Ready || current.State != 0)
            throw new InvalidOperationException("Mechanic unavailable.");
        double seconds = args[paramCount];
        if (seconds < 1 || seconds > (attack ? 120 : 30)) throw new ArgumentOutOfRangeException(nameof(args));
        if (!MechanicsAcceptWithoutApplying)
            mechanicStates[MechanicIndex(kind)] = new(true, 1, attack ? 1 : command - 1779, owner, seconds, bridge, true,
                paramCount == 0 ? 1 : args[0], paramCount == 0 ? 1 : args[1], paramCount == 0 ? 1 : args[2]);
    }
}
