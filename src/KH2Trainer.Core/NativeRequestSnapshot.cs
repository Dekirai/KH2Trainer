namespace KH2Trainer.Core;

public enum NativeRequestKind { FollowCamera = 1, Combat = 2, ScreenPulse = 3, Sound = 4, TargetAction = 5, TargetImpulse = 6, Gift = 7, GummiMechanics = 8, RuntimeRules = 9, OrbPull = 10, GummiRoll = 11, SidecarRoute = 12 }

/// <summary>Correlates one native request result without reading fields from different publications.</summary>
public readonly record struct NativeRequestSnapshot(bool Available, uint Serial, int Outcome, uint Nonce,
    int PendingKind, ulong BridgeInstance, int Kind = 0)
{
    public static readonly NativeRequestSnapshot Unavailable = new(false, 0, 0, 0, 0, 0);
    public int RouteDirection { get; init; }
    public static NativeRequestSnapshot FromSnapshot(TrainerSnapshot s, uint now, NativeRequestKind kind)
    {
        if (s.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(s, now) ||
            !Integer(s, kind == NativeRequestKind.Gift ? 759 : kind == NativeRequestKind.GummiMechanics ? 864 : kind == NativeRequestKind.RuntimeRules ? 895 : kind == NativeRequestKind.OrbPull ? 938 : kind == NativeRequestKind.GummiRoll ? 969 : kind == NativeRequestKind.SidecarRoute ? 909 : 506, uint.MaxValue, out uint bl) ||
            !Integer(s, kind == NativeRequestKind.Gift ? 760 : kind == NativeRequestKind.GummiMechanics ? 865 : kind == NativeRequestKind.RuntimeRules ? 896 : kind == NativeRequestKind.OrbPull ? 939 : kind == NativeRequestKind.GummiRoll ? 970 : kind == NativeRequestKind.SidecarRoute ? 923 : 507, uint.MaxValue, out uint bh))
            return Unavailable;
        var (serialSlot, outcomeSlot, nonceSlot, maxOutcome) = kind switch
        {
            NativeRequestKind.FollowCamera => (539, 534, 543, 3u),
            NativeRequestKind.Combat => (570, 567, 569, 6u),
            NativeRequestKind.ScreenPulse => (608, 609, 636, 6u),
            NativeRequestKind.Sound => (610, 611, 637, 6u),
            NativeRequestKind.TargetAction => (612, 613, 638, 6u),
            NativeRequestKind.TargetImpulse => (634, 635, 639, 6u),
            NativeRequestKind.Gift => (752, 753, 754, 6u),
            NativeRequestKind.GummiMechanics => (858, 859, 861, 6u),
            NativeRequestKind.RuntimeRules => (889, 890, 892, 6u),
            NativeRequestKind.OrbPull => (932, 933, 934, 6u),
            NativeRequestKind.GummiRoll => (973, 974, 975, 6u),
            NativeRequestKind.SidecarRoute => (905, 906, 907, 6u),
            _ => (-1, -1, -1, 0u)
        };
        if (serialSlot < 0 || !Integer(s, serialSlot, uint.MaxValue, out uint serial) ||
            !Integer(s, outcomeSlot, maxOutcome, out uint outcome) ||
            !Integer(s, nonceSlot, uint.MaxValue, out uint nonce)) return Unavailable;
        uint pending = 0, requestKind = 0;
        if (kind == NativeRequestKind.Combat &&
            (!Integer(s, 566, 5, out pending) ||
             !Integer(s, 578, 5, out requestKind))) return Unavailable;
        if (kind == NativeRequestKind.GummiMechanics && (!Integer(s,860,3,out requestKind) || (serial == 0 ? requestKind != 0 : requestKind == 0))) return Unavailable;
        if (kind == NativeRequestKind.RuntimeRules && (!Integer(s,891,3,out requestKind) || (serial == 0 ? requestKind != 0 : requestKind == 0))) return Unavailable;
        if (kind == NativeRequestKind.OrbPull &&
            (!Integer(s,936,32,out uint requested)||!Integer(s,937,32,out uint moved)||
             (serial==0 ? requested!=0||moved!=0 : requested==0||moved>requested)||
             outcome==2&&moved==0||(outcome is 1 or 6)&&moved!=0))return Unavailable;
        if (kind == NativeRequestKind.GummiRoll &&
            (!Integer(s,978,1,out requestKind)||!Integer(s,979,1,out pending)||
             (serial==0 ? requestKind!=0||pending!=0 : requestKind!=1||(outcome==1 ? pending!=1 : pending!=0))))return Unavailable;
        int routeDirection = 0;
        if (kind == NativeRequestKind.SidecarRoute)
        {
            if (!Integer(s, 908, 1, out requestKind) || !Integer(s, 924, 5, out uint section) ||
                !Integer(s, 926, 5, out uint previous) || !s.Supports(925) || !s.HasValue(925))
                return Unavailable;
            double direction = s.Values[925];
            if (serial == 0 ? requestKind != 0 || section != 0 || previous != 0 || direction != 0
                            : requestKind != 1 || section < 1 || previous < 1 || direction is not (-1 or 1))
                return Unavailable;
            routeDirection = (int)direction;
        }
        ulong bridge = bl | ((ulong)bh << 32);
        if (bridge == 0 || (serial == 0) != (outcome == 0) || serial == 0 && nonce != 0) return Unavailable;
        if (kind == NativeRequestKind.Combat)
        {
            // A terminal receipt retains its kind and nonce while the pending
            // slot clears. The idle receipt is the all-zero pre-request state.
            if (serial == 0 ? nonce != 0 || pending != 0 || requestKind != 0 :
                requestKind == 0 || (outcome == 1 ? pending != requestKind : pending != 0))
                return Unavailable;
        }
        return new(true, serial, (int)outcome, nonce, (int)pending, bridge, (int)requestKind) { RouteDirection = routeDirection };
    }
    private static bool Integer(TrainerSnapshot s, int slot, uint max, out uint value)
    {
        value = 0;
        if (!s.Supports(slot) || !s.HasValue(slot)) return false;
        double n = s.Values[slot];
        if (!double.IsFinite(n) || n < 0 || n > max || n != Math.Truncate(n)) return false;
        value = (uint)n; return true;
    }
}

