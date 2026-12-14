using KH2Trainer.Core;

internal sealed partial class FakeGame
{
    public readonly List<ReinforcementEntry> ReinforcementEntries = [];
    public bool ReinforcementReady { get; set; } = true;
    public bool ReinforcementSnapshotAvailable { get; set; } = true;
    public bool ReinforcementAutoInitialize { get; set; } = true;
    public bool ReinforcementAcceptWithoutApplying { get; set; }
    public bool ReinforcementReleasePending { get; set; }
    public bool ReinforcementLoseNextAck { get; set; }
    public bool ReinforcementQueueWithoutAck { get; set; }
    public ulong ReinforcementGeneration { get; set; } = 10;
    public ReinforcementSnapshot Reinforcements => IsConnected && ReinforcementSnapshotAvailable && ExpansionBridge != 0 &&
        Enumerable.Range(682, 34).Where(s => s != 686).All(Supports)
        ? new(true, ExpansionBridge, ReinforcementReady && ReinforcementEntries.Count < 3, 1, 2, ReinforcementEntries.ToArray()) : ReinforcementSnapshot.Unavailable;
    public void AddManualReinforcement() => ReinforcementEntries.Add(new(2, 0, 30, 301, ++ReinforcementGeneration));
    public void FinishReinforcementRetirement() => ReinforcementEntries.RemoveAll(e => e.State == 3);
    private void DispatchReinforcement(int command, double[] args)
    {
        bool stop = command == 1681; int start = stop ? 0 : 1;
        if (args.Length != (stop ? 4 : 5)) throw new ArgumentException("Wrong reinforcement wire argument count.");
        ulong owner = Token(args[start], args[start + 1]), bridge = Token(args[start + 2], args[start + 3]);
        if (owner == 0 || bridge != ExpansionBridge) throw new InvalidOperationException("Wrong reinforcement identity.");
        if (stop)
        {
            int index = ReinforcementEntries.FindIndex(e => e.Owner == owner);
            if (index < 0) return;
            if (ReinforcementReleasePending)
            { ReinforcementEntries[index] = ReinforcementEntries[index] with { State = 3, RemainingSeconds = 0 }; throw new InvalidOperationException("Normal retirement pending."); }
            ReinforcementEntries.RemoveAt(index); return;
        }
        if (!SceneReady || !Gameplay.IsControllable || !ReinforcementReady || ReinforcementEntries.Count >= 3 ||
            ReinforcementEntries.Any(e => e.Owner == owner) || args[0] < 1 || args[0] > 120)
            throw new InvalidOperationException("Reinforcement admission unavailable.");
        if (!ReinforcementAcceptWithoutApplying) ReinforcementEntries.Add(new(ReinforcementAutoInitialize ? 2 : 1, owner,
            ReinforcementAutoInitialize ? args[0] : 0, 303, ++ReinforcementGeneration));
    }
}
