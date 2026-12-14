using KH2Trainer.Core;

internal sealed partial class FakeGame
{
    public ulong ChallengeBridge { get; set; } = 0x98765432FEDCBA10;
    public ulong ChallengeOwner { get; set; }
    public CommandChallengeMode ChallengeMode { get; set; }
    public int ChallengeState { get; set; }
    public int ChallengeSource { get; set; }
    public bool ChallengeSnapshotAvailable { get; set; } = true;
    public bool ChallengeEffective { get; set; } = true;
    public bool ChallengeLoseNextAck { get; set; }
    public bool ChallengeQueueWithoutAck { get; set; }
    public bool ChallengeAcceptWithoutApplying { get; set; }
    public bool ChallengeReleasePending { get; set; }
    public Action<double[]>? BeforeChallengeDispatch { get; set; }
    private double[]? queuedChallenge;
    public int ChallengeWrites { get; private set; }

    private bool ChallengePlayable => SceneReady && Gameplay.IsControllable && Gameplay.Role == PlayerRole.Sora && Get("player.form.id") == 0 && Get("drive.phase") == 0;
    public CommandChallengeSnapshot CommandChallenge => IsConnected && ChallengeSnapshotAvailable && Enumerable.Range(501, 9).All(Supports)
        ? new(true, ChallengeMode, ChallengeState, ChallengeSource, ChallengeOwner, ChallengeBridge,
            ChallengeState == 1 && ChallengeEffective && ChallengePlayable, ChallengeState == 0 ? 1 : ChallengePlayable ? 0 : 6)
        : CommandChallengeSnapshot.Unavailable;

    public void SetManualChallenge(CommandChallengeMode mode)
    {
        ChallengeMode = mode; ChallengeOwner = 0; ChallengeSource = mode == CommandChallengeMode.Off ? 0 : 1;
        ChallengeState = mode == CommandChallengeMode.Off ? 0 : 1;
    }

    private async Task ExecuteCommandChallengeAsync(double[] args)
    {
        if (args.Length != 8 || args.Any(v => !double.IsFinite(v) || v < 0 || v > uint.MaxValue || v != Math.Truncate(v)) ||
            args[0] > 1 || args[1] is < 1 or > 3 || args[6] != 0 || args[7] != 0)
            throw new ArgumentException("Invalid command challenge arguments.");
        if (Hold is { } hold) await hold.Task;
        BeforeChallengeDispatch?.Invoke(args);
        if (!IsConnected) throw new InvalidOperationException("Disconnected.");
        if (Reject?.Invoke("combat.command_challenge_owned", args) == true) throw new InvalidOperationException("Challenge rejected.");
        if (queuedChallenge != null) throw new InvalidOperationException("An earlier command still lacks its ACK.");
        if (ChallengeQueueWithoutAck && args[0] == 1)
        {
            ChallengeQueueWithoutAck = false; queuedChallenge = args;
            throw new IOException("Acquire was published without an ACK.");
        }
        DispatchCommandChallenge(args);
        AfterExecute?.Invoke("combat.command_challenge_owned", args);
        if (ChallengeLoseNextAck) { ChallengeLoseNextAck = false; throw new IOException("Challenge applied but ACK lost."); }
    }

    public void CompleteQueuedChallenge()
    {
        var args = queuedChallenge ?? throw new InvalidOperationException("No queued Challenge Acquire.");
        queuedChallenge = null; DispatchCommandChallenge(args);
    }

    private void DispatchCommandChallenge(double[] args)
    {
        ulong owner = (uint)args[2] | ((ulong)(uint)args[3] << 32), bridge = (uint)args[4] | ((ulong)(uint)args[5] << 32);
        var mode = (CommandChallengeMode)args[1];
        if (owner == 0 || bridge == 0 || bridge != ChallengeBridge) throw new InvalidOperationException("Wrong Challenge identity.");
        if (args[0] == 0)
        {
            if (ChallengeSource != 2 || ChallengeOwner != owner) return;
            if (ChallengeReleasePending) { ChallengeState = 2; return; }
            SetManualChallenge(CommandChallengeMode.Off); ChallengeWrites++;
            return;
        }
        if (!ChallengePlayable || RevertLockState != 0 || ChallengeState == 2 ||
            ChallengeState != 0 && (ChallengeSource != 2 || ChallengeOwner != owner || ChallengeMode != mode))
            throw new InvalidOperationException("Cannot acquire Challenge now.");
        if (ChallengeAcceptWithoutApplying) return;
        if (ChallengeState == 1 && ChallengeOwner == owner) return;
        ChallengeMode = mode; ChallengeState = 1; ChallengeSource = 2; ChallengeOwner = owner; ChallengeWrites++;
    }
}
