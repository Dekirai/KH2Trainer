using KH2Trainer.Core;

internal static class NativeRequestSnapshotTests
{
    private const uint Tick = 123456;
    private static void Set(TrainerSnapshot s, int slot, double value)
    {
        s.Values[slot] = value;
        s.Valid[slot / 64] |= 1UL << (slot % 64);
        s.Supported[slot / 64] |= 1UL << (slot % 64);
    }
    private static TrainerSnapshot Publication()
    {
        var s = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = true };
        Set(s, 463, Tick); Set(s, 506, 0xFEDCBA98u); Set(s, 507, 0x89ABCDEFu);
        Set(s,864,0xFEDCBA98u); Set(s,865,0x89ABCDEFu);
        Set(s,938,0xFEDCBA98u); Set(s,939,0x89ABCDEFu);
        Set(s,969,0xFEDCBA98u); Set(s,970,0x89ABCDEFu);
        Set(s, 909, 0xFEDCBA98u); Set(s, 923, 0x89ABCDEFu);
        Set(s,895,0xFEDCBA98u); Set(s,896,0x89ABCDEFu);
        Set(s, 759, 0xFEDCBA98u); Set(s, 760, 0x89ABCDEFu);
        return s;
    }
    private static (int Serial, int Outcome, int Nonce, uint Maximum) Slots(NativeRequestKind kind) => kind switch
    {
        NativeRequestKind.FollowCamera => (539, 534, 543, 3),
        NativeRequestKind.Combat => (570, 567, 569, 6),
        NativeRequestKind.ScreenPulse => (608, 609, 636, 6),
        NativeRequestKind.Sound => (610, 611, 637, 6),
        NativeRequestKind.TargetAction => (612, 613, 638, 6),
        NativeRequestKind.TargetImpulse => (634, 635, 639, 6),
        NativeRequestKind.Gift => (752, 753, 754, 6),
        NativeRequestKind.GummiMechanics => (858,859,861,6),
        NativeRequestKind.RuntimeRules => (889,890,892,6),
        NativeRequestKind.OrbPull => (932,933,934,6),
        NativeRequestKind.GummiRoll => (973,974,975,6),
        NativeRequestKind.SidecarRoute => (905, 906, 907, 6),
        _ => throw new ArgumentOutOfRangeException(nameof(kind))
    };
    private static TrainerSnapshot Sample(NativeRequestKind kind, uint serial = 42, uint outcome = 1, uint combatKind = 2, uint nonce = 0xFEDCBA98u)
    {
        var s = Publication(); var slots = Slots(kind);
        Set(s, slots.Serial, serial); Set(s, slots.Outcome, outcome);
        Set(s, slots.Nonce, serial == 0 ? 0 : nonce);
        if (kind == NativeRequestKind.Combat)
        {
            Set(s, 566, outcome == 1 ? combatKind : 0);
            Set(s, 569, serial == 0 ? 0 : nonce); Set(s, 578, serial == 0 ? 0 : combatKind);
        }
        if(kind==NativeRequestKind.GummiMechanics) Set(s,860,serial==0?0:combatKind);
        if(kind==NativeRequestKind.RuntimeRules) Set(s,891,serial==0?0:combatKind);
        if(kind==NativeRequestKind.OrbPull){Set(s,936,serial==0?0:8);Set(s,937,outcome==2?3:0);}
        if(kind==NativeRequestKind.GummiRoll){Set(s,978,serial==0?0:1);Set(s,979,outcome==1?1:0);}
        if (kind == NativeRequestKind.SidecarRoute)
        {
            Set(s, 908, serial == 0 ? 0 : 1);
            Set(s, 924, serial == 0 ? 0 : 3);
            Set(s, 925, serial == 0 ? 0 : 1);
            Set(s, 926, serial == 0 ? 0 : 2);
        }
        return s;
    }
    internal static void Run(Action<bool, string> check)
    {
        foreach (var kind in Enum.GetValues<NativeRequestKind>())
        {
            var slots = Slots(kind);
            for (uint outcome = 0; outcome <= slots.Maximum; outcome++)
            {
                var s = Sample(kind, outcome == 0 ? 0u : uint.MaxValue, outcome);
                var result = NativeRequestSnapshot.FromSnapshot(s, Tick, kind);
                check(result.Available && result.Outcome == outcome && result.Serial == (outcome == 0 ? 0u : uint.MaxValue) &&
                    result.BridgeInstance == 0x89ABCDEFFEDCBA98UL &&
                    result.Nonce == (outcome == 0 ? 0u : 0xFEDCBA98u) &&
                    (kind != NativeRequestKind.Combat || result.Kind == (outcome == 0 ? 0 : 2)),
                    $"request receipt preserves {kind}/{outcome} and exact uint/ulong identity");
            }
            var sample = Sample(kind);
            check(!NativeRequestSnapshot.FromSnapshot(sample with { ProtocolVersion = BridgeProtocol.Version - 1 }, Tick, kind).Available,
                $"{kind} refuses stale wire layout");
            check(!NativeRequestSnapshot.FromSnapshot(sample, Tick + 1001, kind).Available &&
                !NativeRequestSnapshot.FromSnapshot(sample, Tick - 1, kind).Available,
                $"{kind} refuses expired or future publication");
            check(!NativeRequestSnapshot.FromSnapshot(sample with { Connected = false }, Tick, kind).Available &&
                !NativeRequestSnapshot.FromSnapshot(sample with { ErrorCode = 4 }, Tick, kind).Available,
                $"{kind} refuses a failed connection");
            check(!NativeRequestSnapshot.FromSnapshot(Sample(kind, 0, 1), Tick, kind).Available &&
                !NativeRequestSnapshot.FromSnapshot(Sample(kind, 9, 0), Tick, kind).Available,
                $"{kind} rejects contradictory serial/outcome pairs");
            int bl = kind == NativeRequestKind.Gift ? 759 : kind == NativeRequestKind.GummiMechanics ? 864 : kind == NativeRequestKind.RuntimeRules ? 895 : kind==NativeRequestKind.OrbPull ? 938 : kind==NativeRequestKind.GummiRoll ? 969 : 506, bh = kind == NativeRequestKind.Gift ? 760 : kind == NativeRequestKind.GummiMechanics ? 865 : kind == NativeRequestKind.RuntimeRules ? 896 : kind==NativeRequestKind.OrbPull ? 939 : kind==NativeRequestKind.GummiRoll ? 970 : 507;
            int[] required = kind == NativeRequestKind.Combat ? [463, bl, bh, slots.Serial, slots.Outcome, 566, 569, 578] : kind == NativeRequestKind.GummiMechanics ? [463,bl,bh,slots.Serial,slots.Outcome,slots.Nonce,860] : kind == NativeRequestKind.RuntimeRules ? [463,bl,bh,slots.Serial,slots.Outcome,slots.Nonce,891] : kind==NativeRequestKind.OrbPull ? [463,bl,bh,slots.Serial,slots.Outcome,slots.Nonce,936,937] : kind==NativeRequestKind.GummiRoll ? [463,bl,bh,slots.Serial,slots.Outcome,slots.Nonce,978,979] : [463, bl, bh, slots.Serial, slots.Outcome, slots.Nonce];
            if (kind == NativeRequestKind.SidecarRoute)
            {
                (bl, bh) = (909, 923);
                required = [463, bl, bh, slots.Serial, slots.Outcome, slots.Nonce, 908, 924, 925, 926];
            }
            foreach (int slot in required)
            {
                var missing = Sample(kind); missing.Valid[slot / 64] &= ~(1UL << (slot % 64));
                var unsupported = Sample(kind); unsupported.Supported[slot / 64] &= ~(1UL << (slot % 64));
                check(!NativeRequestSnapshot.FromSnapshot(missing, Tick, kind).Available &&
                    !NativeRequestSnapshot.FromSnapshot(unsupported, Tick, kind).Available, $"{kind} requires supported published slot {slot}");
                foreach (double bad in new[] { double.NaN, double.PositiveInfinity, -1, 0.5, (double)uint.MaxValue + 1 })
                {
                    if (kind == NativeRequestKind.SidecarRoute && slot == 925 && bad == -1) continue;
                    var malformed = Sample(kind); malformed.Values[slot] = bad;
                    check(!NativeRequestSnapshot.FromSnapshot(malformed, Tick, kind).Available, $"{kind} rejects malformed slot {slot}/{bad}");
                }
            }
            var unknown = Sample(kind); Set(unknown, slots.Outcome, slots.Maximum + 1);
            check(!NativeRequestSnapshot.FromSnapshot(unknown, Tick, kind).Available, $"{kind} rejects future outcome enum");
            var noBridge = Sample(kind); Set(noBridge, bl, 0); Set(noBridge, bh, 0);
            check(!NativeRequestSnapshot.FromSnapshot(noBridge, Tick, kind).Available, $"{kind} requires a nonzero bridge instance");
            var idleNonce = Sample(kind, 0, 0); Set(idleNonce, slots.Nonce, 17);
            check(!NativeRequestSnapshot.FromSnapshot(idleNonce, Tick, kind).Available, $"{kind} idle receipt cannot retain an owner nonce");
            check(NativeRequestSnapshot.FromSnapshot(Sample(kind, nonce: 0), Tick, kind).Available, $"{kind} manual requests preserve the zero nonce convention");
            var wrap = Sample(kind); Set(wrap, 463, uint.MaxValue - 99);
            check(NativeRequestSnapshot.FromSnapshot(wrap, 50, kind).Available, $"{kind} publication survives uptime wrap");
        }
        foreach (uint action in Enumerable.Range(1, 5).Select(i => (uint)i))
        foreach (uint outcome in Enumerable.Range(1, 6).Select(i => (uint)i))
        {
            var result = NativeRequestSnapshot.FromSnapshot(Sample(NativeRequestKind.Combat, 1, outcome, action, 0), Tick, NativeRequestKind.Combat);
            check(result.Available && result.Kind == action && result.Nonce == 0 && result.PendingKind == (outcome == 1 ? action : 0),
                $"manual combat action {action} has consistent pending/terminal receipt {outcome}");
        }
        foreach (var (slot, value, outcome) in new[] { (566, 0, 1u), (566, 3, 1u), (566, 2, 2u), (578, 0, 1u), (578, 6, 2u) })
        {
            var s = Sample(NativeRequestKind.Combat, outcome: outcome); Set(s, slot, value);
            check(!NativeRequestSnapshot.FromSnapshot(s, Tick, NativeRequestKind.Combat).Available,
                $"combat pending kind and retained request kind must agree at {slot}/{value}/{outcome}");
        }
        foreach (int slot in new[] { 566, 569, 578 })
        {
            var s = Sample(NativeRequestKind.Combat, 0, 0); Set(s, slot, 1);
            check(!NativeRequestSnapshot.FromSnapshot(s, Tick, NativeRequestKind.Combat).Available, $"idle combat receipt cannot retain field {slot}");
        }
        check(!NativeRequestSnapshot.FromSnapshot(Publication(), Tick, (NativeRequestKind)99).Available,
            "unknown request family is not silently mapped to another native request");
        foreach (uint action in new uint[]{1,2,3})
        {
            var sample=Sample(NativeRequestKind.GummiMechanics,combatKind:action);
            check(NativeRequestSnapshot.FromSnapshot(sample,Tick,NativeRequestKind.GummiMechanics).Kind==action,"Gummi receipt keeps exact action kind");
            check(NativeRequestSnapshot.FromSnapshot(sample with{SceneReady=false},Tick,NativeRequestKind.GummiMechanics).Available,"Gummi receipt does not require field scene data");
        }
        foreach(int kind in new[]{0,4})
        {
            var sample=Sample(NativeRequestKind.GummiMechanics);Set(sample,860,kind);
            check(!NativeRequestSnapshot.FromSnapshot(sample,Tick,NativeRequestKind.GummiMechanics).Available,"Non-idle Gummi receipt requires a known action");
        }
        foreach (uint action in new uint[]{1,2,3})
        {
            var s=Sample(NativeRequestKind.RuntimeRules,combatKind:action);
            check(NativeRequestSnapshot.FromSnapshot(s with{SceneReady=false},Tick,NativeRequestKind.RuntimeRules) is {Available:true,Kind:var k} && k==action,"Runtime rule receipt retains action identity without requiring field Sora");
        }
        foreach (int invalid in new[]{0,4})
        {
            var s=Sample(NativeRequestKind.RuntimeRules);Set(s,891,invalid);
            check(!NativeRequestSnapshot.FromSnapshot(s,Tick,NativeRequestKind.RuntimeRules).Available,"Runtime rule receipt rejects unknown non-idle action");
        }
        foreach(var(slot,value,outcome) in new[]{(936,0,2u),(936,33,2u),(937,0,2u),(937,9,2u),(937,1,1u),(937,1,6u)})
        {var s=Sample(NativeRequestKind.OrbPull,outcome:outcome);Set(s,slot,value);check(!NativeRequestSnapshot.FromSnapshot(s,Tick,NativeRequestKind.OrbPull).Available,"Orb receipt requires a consistent real moved count");}
        foreach(var(slot,value,outcome) in new[]{(978,0,2u),(978,2,2u),(979,0,1u),(979,1,2u)})
        {var s=Sample(NativeRequestKind.GummiRoll,outcome:outcome);Set(s,slot,value);check(!NativeRequestSnapshot.FromSnapshot(s,Tick,NativeRequestKind.GummiRoll).Available,"Roll receipt requires exact kind and pending state");}
        SidecarRoute(check);
        CameraOrbit(check);
    }
    private static void SidecarRoute(Action<bool, string> check)
    {
        const NativeRequestKind kind = NativeRequestKind.SidecarRoute;
        TrainerSnapshot Route(int ready, int section, int phase, int cursor, double position = 100)
        {
            var sample = Sample(kind, 0, 0);
            foreach (var (slot, value) in new (int, double)[] {
                (898, ready), (899, section), (900, phase), (901, cursor), (902, position), (903, 0), (904, 300) })
                Set(sample, slot, value);
            return sample;
        }
        var absent = Sample(kind, 0, 0);
        Set(absent, 898, 0);
        check(SidecarRouteSnapshot.FromSnapshot(absent, Tick) is { Available: true, ContextKnown: false },
            "An absent flight encounter publishes no section or directions");
        Set(absent, 898, 1);
        check(!SidecarRouteSnapshot.FromSnapshot(absent, Tick).Available, "A readiness bit without a flight route cannot enable travel");
        var lower = SidecarRouteSnapshot.FromSnapshot(Route(1, 1, 0, 0), Tick);
        var upper = SidecarRouteSnapshot.FromSnapshot(Route(2, 5, 0, 5), Tick);
        check(lower.CanMove(1) && !lower.CanMove(-1) && !upper.CanMove(1) && upper.CanMove(-1),
            "The route endpoints allow movement only toward an existing section");
        var both = SidecarRouteSnapshot.FromSnapshot(Route(3, 3, 0, 3) with { SceneReady = false }, Tick);
        check(both.CanMove(-1) && both.CanMove(1) && !both.CanMove(0) && !both.CanMove(2),
            "Both real directions are available in the flight encounter without a field player");
        foreach (var invalid in new[] { Route(3,1,0,0), Route(3,5,0,5), Route(1,1,1,1), Route(1,0,0,1),
            Route(1,6,0,1), Route(1,3,0,1,301), Route(1,3,0,1,double.NaN) })
            check(!SidecarRouteSnapshot.FromSnapshot(invalid, Tick).Available, "Impossible route bounds or movement state are rejected");
        var busy = SidecarRouteSnapshot.FromSnapshot(Route(0, 2, 2, 1), Tick);
        check(busy.ContextKnown && !busy.CanMove(1) && !busy.CanMove(-1), "A currently moving route can be observed but cannot start again");
        foreach (int missing in Enumerable.Range(899, 6))
        {
            var partial = Route(3, 3, 0, 3);
            partial.Valid[missing / 64] &= ~(1UL << (missing % 64));
            check(!SidecarRouteSnapshot.FromSnapshot(partial, Tick).Available, $"Flight context requires published field {missing}");
        }
        var backward = Sample(kind);
        Set(backward, 925, -1);
        check(NativeRequestSnapshot.FromSnapshot(backward, Tick, kind).RouteDirection == -1 &&
              NativeRequestSnapshot.FromSnapshot(Sample(kind), Tick, kind).RouteDirection == 1,
              "The native receipt preserves the viewer's flight direction");
    }
    private static TrainerSnapshot Orbit(bool active = true, uint source = 2, ulong owner = 0xFEDCBA9876543210UL)
    {
        var s = Publication(); Set(s, 525, active ? 1 : 0); Set(s, 526, active ? 5.125 : 0);
        Set(s, 527, active ? (uint)owner : 0); Set(s, 528, active ? (uint)(owner >> 32) : 0);
        Set(s, 529, active ? source : 0); Set(s, 536, 0xFEDCBA98u); Set(s, 537, 0x89ABCDEFu);
        return s;
    }
    private static void CameraOrbit(Action<bool, string> check)
    {
        var active = CameraOrbitSnapshot.FromSnapshot(Orbit(), Tick);
        check(active.Available && active.Active && active.Owner == 0xFEDCBA9876543210UL &&
            active.BridgeInstance == 0x89ABCDEFFEDCBA98UL && active.Source == 2 && active.RemainingSeconds == 5.125,
            "orbit decodes exact owner halves and finite fractional remaining duration");
        check(CameraOrbitSnapshot.FromSnapshot(Orbit(false), Tick).Available &&
            CameraOrbitSnapshot.FromSnapshot(Orbit(source: 1, owner: 0), Tick).Available, "idle and ownerless manual orbit are valid");
        foreach (var (slot, value) in new[] { (525, 2d), (529, 3d), (526, -1d), (526, 120.01), (527, .5), (536, double.NaN) })
        {
            var s = Orbit(); Set(s, slot, value);
            check(!CameraOrbitSnapshot.FromSnapshot(s, Tick).Available, $"orbit rejects malformed field {slot}/{value}");
        }
        foreach (int slot in new[] { 525, 526, 527, 528, 529, 536, 537, 463 })
        {
            var s = Orbit(); s.Valid[slot / 64] &= ~(1UL << (slot % 64));
            var u = Orbit(); u.Supported[slot / 64] &= ~(1UL << (slot % 64));
            check(!CameraOrbitSnapshot.FromSnapshot(s, Tick).Available && !CameraOrbitSnapshot.FromSnapshot(u, Tick).Available,
                $"orbit requires supported coherent slot {slot}");
        }
        foreach (int slot in new[] { 526, 527, 528, 529 })
        {
            var s = Orbit(false); Set(s, slot, 1);
            check(!CameraOrbitSnapshot.FromSnapshot(s, Tick).Available, $"idle orbit cannot retain active field {slot}");
        }
        check(!CameraOrbitSnapshot.FromSnapshot(Orbit(source: 1), Tick).Available &&
            !CameraOrbitSnapshot.FromSnapshot(Orbit(owner: 0), Tick).Available &&
            !CameraOrbitSnapshot.FromSnapshot(Orbit(source: 0), Tick).Available, "orbit source and ownership must agree");
        check(!CameraOrbitSnapshot.FromSnapshot(Orbit() with { ProtocolVersion = BridgeProtocol.Version - 1 }, Tick).Available &&
            !CameraOrbitSnapshot.FromSnapshot(Orbit(), Tick + 1001).Available &&
            !CameraOrbitSnapshot.FromSnapshot(Orbit() with { Connected = false }, Tick).Available, "orbit refuses old, stale or disconnected transport");
        var zeroBridge = Orbit(); Set(zeroBridge, 536, 0); Set(zeroBridge, 537, 0);
        check(!CameraOrbitSnapshot.FromSnapshot(zeroBridge, Tick).Available, "orbit requires a bridge instance");
    }
}
