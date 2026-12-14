using KH2Trainer.Core;

internal sealed partial class FakeGame
{
    public ShortcutLoadout? Shortcuts { get; set; }
    public ulong ShortcutBridge { get; set; } = 0xfedcba9876543210UL;
    public ulong ShortcutOwner { get; set; }
    public ShortcutMode ShortcutRoundMode { get; set; }
    public int ShortcutSource { get; set; }
    public int ShortcutFirst { get; set; }
    public int ShortcutSecond { get; set; }
    public long ShortcutTicket { get; set; } = (1L<<52)-1;
    public bool ShortcutEffective { get; set; } = true;
    public bool ShortcutSnapshotAvailable { get; set; } = true;
    public bool ShortcutReleasePending { get; set; }
    public bool ShortcutAckWithoutApplying { get; set; }
    public bool ShortcutQueueWithoutAck { get; set; }
    public bool ShortcutLoseNextAck { get; set; }
    public Action<double[]>? BeforeShortcutDispatch { get; set; }
    private double[]? queuedShortcut;

    private bool ShortcutPlayable => SceneReady && Gameplay.IsControllable && Gameplay.Role == PlayerRole.Sora &&
        Get("player.form.id") == 0 && Get("drive.phase") == 0 && ChallengeState == 0 && RevertLockState == 0;
    public ShortcutRoundSnapshot ShortcutRound
    {
        get
        {
            if (!IsConnected || !ShortcutSnapshotAvailable || !Enumerable.Range(674,5).All(Supports)) return default;
            bool idle = ShortcutRoundMode == ShortcutMode.Off;
            long offer = idle && Supports(679) && ShortcutPlayable && Shortcuts != null &&
                Enumerable.Range(0,4).Any(Shortcuts.Usable) ? ShortcutTicket : 0;
            return new(true,ShortcutRoundMode,ShortcutFirst,ShortcutSecond,ShortcutSource,ShortcutOwner,ShortcutBridge,
                !idle && ShortcutEffective && ShortcutPlayable && !ShortcutReleasePending,offer);
        }
    }

    public void SetManualShortcut(ShortcutMode mode)
    {
        ShortcutRoundMode = mode;
        ShortcutOwner = 0;
        ShortcutSource = mode == ShortcutMode.Off ? 0 : 1;
        ShortcutFirst = 0;
        ShortcutSecond = mode == ShortcutMode.Swap ? 1 : 0;
    }

    private async Task ExecuteShortcutAsync(double[] args)
    {
        if (args.Length != 8 || args.Any(n=>!double.IsInteger(n) || n<0) ||
            args[0]>1 || args[1] is <1 or >2 || args[2..6].Any(n=>n>uint.MaxValue) ||
            (args[0]==0 ? args[6]!=0 : args[6] is <1 or >=(1L<<52)) ||
            (args[1]==1 ? args[7]>15 || (int)args[7]/4 >= (int)args[7]%4 : args[7]!=0))
            throw new ArgumentException("Expected a complete shortcut command with valid identities, ticket and pair.");
        if (Hold is { } hold) await hold.Task;
        BeforeShortcutDispatch?.Invoke(args);
        if (!IsConnected || Reject?.Invoke("shortcuts.owned",args)==true)
            throw new InvalidOperationException("Shortcut command rejected.");
        if (queuedShortcut != null) throw new InvalidOperationException("Previous shortcut command still outstanding.");
        if (ShortcutQueueWithoutAck && args[0]==1)
        {
            queuedShortcut=args;
            ShortcutQueueWithoutAck=false;
            throw new IOException("Shortcut request queued but not acknowledged.");
        }
        DispatchShortcut(args);
        AfterExecute?.Invoke("shortcuts.owned",args);
        if (ShortcutLoseNextAck) { ShortcutLoseNextAck=false; throw new IOException("Shortcut acknowledgment lost."); }
    }

    public void CompleteQueuedShortcut()
    {
        var request=queuedShortcut ?? throw new InvalidOperationException("No queued shortcut command.");
        queuedShortcut=null;
        DispatchShortcut(request);
    }

    private void DispatchShortcut(double[] args)
    {
        ulong owner=(uint)args[2] | ((ulong)(uint)args[3]<<32), bridge=(uint)args[4] | ((ulong)(uint)args[5]<<32);
        var mode=(ShortcutMode)args[1];
        int first=(int)args[7]/4, second=(int)args[7]%4;
        if (owner==0 || bridge==0 || bridge!=ShortcutBridge) throw new InvalidOperationException("Wrong shortcut identity.");
        if (args[0]==0)
        {
            if (ShortcutSource==2 && owner==ShortcutOwner && mode==ShortcutRoundMode && first==ShortcutFirst &&
                second==ShortcutSecond && !ShortcutReleasePending) SetManualShortcut(ShortcutMode.Off);
            return;
        }
        if (!ShortcutPlayable || ShortcutRoundMode!=ShortcutMode.Off || Shortcuts is not { } s ||
            args[6]!=ShortcutRound.Ticket || !Enumerable.Range(0,4).Any(s.Usable) ||
            (mode==ShortcutMode.Swap && (!s.Usable(first) || !s.Usable(second) || s.Active(first).Command==s.Active(second).Command)))
            throw new InvalidOperationException("No live shortcut candidate for this ticket.");
        ShortcutTicket = ShortcutTicket==(1L<<52)-1 ? 1 : ShortcutTicket+1;
        if (ShortcutAckWithoutApplying) return;
        ShortcutOwner=owner; ShortcutRoundMode=mode; ShortcutSource=2;
        ShortcutFirst=first; ShortcutSecond=second;
    }
}
