using KH2Trainer.Core;

namespace KH2Trainer.Twitch;

public static partial class EffectCatalog
{
    private static IEnumerable<EffectDefinition> Expansion()
    {
        yield return new()
        {
            Key="enemy-reinforcements", Category=RewardCategory.Harm, Cost=1800,
            Title="Enemy Reinforcements", TitleDe="Gegnerverstärkung",
            Prompt="Calls a temporary reinforcement of a supported loaded target. Four enemy types; maximum three reinforcements. Defeating them can grant normal EXP and drops.",
            PromptDe="Ruft eine befristete Verstärkung passend zum geladenen Ziel. Vier Gegnertypen, höchstens drei Verstärkungen. Besiegen kann normale EXP und Beute geben.",
            DurationSeconds=30, MaxDurationSeconds=120, CanExtend=false, Group="enemy-reinforcements", MaxWaitSeconds=30, ChangesSaveData=true,
            Features=["combat.reinforcements","combat.reinforcements_stop"],
            Check=ctx=>ctx.ReinforcementStartReadiness, ActiveCheck=ctx=>ctx.ReinforcementActiveReadiness,
            Start=ctx=>ctx.StartReinforcementAsync(),
        };
        yield return Orbit("orbit-left", "Camera Carousel Left", "Kamerakarussell links", -20);
        yield return Orbit("orbit-right", "Camera Carousel Right", "Kamerakarussell rechts", 20);
        yield return Spin("screen-spin-left", "Screen Spin Left", "Bildrotation links", -25);
        yield return Spin("screen-spin-right", "Screen Spin Right", "Bildrotation rechts", 25);
        yield return NativeAction("camera-close", RewardCategory.Funny, 600, "Close Camera", "Kamera nah heran",
            "Applies a close normal-camera distance once. The game's camera can adjust it afterwards.",
            "Stellt die normale Kamera einmal nah ein. Das Spiel kann sie danach wieder anpassen.",
            "camera", NativeRequestKind.FollowCamera, "camera.follow_preset", [15], ["camera.free"],
            ctx => ctx.Read("camera.free") == 0 ? Readiness.Ready : Readiness.Wait("Release the held camera first."));
        yield return NativeAction("camera-wide", RewardCategory.Help, 600, "Wide Camera", "Kamera weit zurück",
            "Applies a wide normal-camera distance once, preserving the native camera collision checks.",
            "Stellt die normale Kamera einmal weit ein. Ihre Kollisionsprüfung bleibt aktiv.",
            "camera", NativeRequestKind.FollowCamera, "camera.follow_preset", [90], ["camera.free"],
            ctx => ctx.Read("camera.free") == 0 ? Readiness.Ready : Readiness.Wait("Release the held camera first."));
        yield return new()
        {
            Key="combo-boost", Category=RewardCategory.Help, Cost=1000, Title="Mission Combo Boost", TitleDe="Missionskombo erhöhen",
            Prompt="Adds points to the active mission combo, up to its native limit. Keeps the current timeout.",
            PromptDe="Erhöht die laufende Missionskombo bis zu ihrem Limit. Behält die verbleibende Zeit bei.",
            Amount=5, MinAmount=1, MaxAmount=999, AmountLabel="combo points", AmountLabelDe="Kombopunkte",
            Group="mission-combo", Features=["mission.combo.add","mission.combo.ready","mission.combo.current","mission.combo.maximum"],
            Check=ctx => ctx.Read("mission.combo.ready") != 1 ? Readiness.Wait("Waiting for an active mission combo.") :
                ctx.Read("mission.combo.current") is double current && ctx.Read("mission.combo.maximum") is double maximum && current < maximum ? Readiness.Ready : Readiness.Reject("The mission combo is already at its limit."),
            Start=AddMissionCombo,
        };
        yield return new()
        {
            Key="combo-break", Category=RewardCategory.Harm, Cost=1200, Title="Break Mission Combo", TitleDe="Missionskombo unterbrechen",
            Prompt="Clears the current mission combo while preserving its recorded peak. Does not affect attack combos.",
            PromptDe="Löscht die aktuelle Missionskombo und behält ihren Rekord. Betrifft keine Angriffskombos.",
            Group="mission-combo", Features=["mission.combo.reset","mission.combo.ready","mission.combo.current"],
            Check=ctx => ctx.Read("mission.combo.ready") != 1 ? Readiness.Wait("Waiting for an active mission combo.") :
                ctx.Read("mission.combo.current") > 0 ? Readiness.Ready : Readiness.Reject("There is no mission combo to break."),
            Start=ctx => DispatchOnce(ctx,"mission.combo.reset"),
        };
        yield return new()
        {
            Key="gummi-turbulence", Category=RewardCategory.Funny, Cost=1000, Title="Gummi Turbulence", TitleDe="Gummi-Turbulenzen",
            Prompt="Shoves the ship in a random direction with its native displacement and spin reaction.",
            PromptDe="Versetzt das Schiff in eine zufällige Richtung, mit seiner normalen Stoß- und Drehreaktion.",
            RequiresPlayerControl=false, Group="gummi-turbulence", Amount=50, MinAmount=1, MaxAmount=100, AmountLabel="% strength", AmountLabelDe="% Stärke",
            Features=["gummi.turbulence","gummi.turbulence_ready"],
            Check=ctx => ctx.Read("gummi.turbulence_ready") == 1 ? Readiness.Ready : Readiness.Wait("Waiting for a playable Gummi flight."),
            Start=ctx => DispatchOnce(ctx,"gummi.turbulence",ctx.Random.Next(4),ctx.Amount),
        };
        string[] summonKeys=["chicken","genie","stitch","peter-pan"];
        string[] summonNames=["Chicken Little","Genie","Stitch","Peter Pan"];
        string[] summonDe=["Hühnchen Junior","Dschinni","Stitch","Peter Pan"];
        for(int i=0;i<4;i++)
        {
            int choice=i+1, bit=1<<i;
            yield return NativeAction("summon-"+summonKeys[i],RewardCategory.Help,1800,"Summon "+summonNames[i],summonDe[i]+" beschwören",
                "Requests this summon when offered by the game. Normal costs and battle conditions apply.",
                "Fordert diese Beschwörung an, sobald das Spiel sie anbietet. Normale Kosten und Kampfbedingungen gelten.",
                "combat-request",NativeRequestKind.Combat,"combat.summon",[choice],["combat.request_summons","combat.request_pending"],
                ctx => CombatReady(ctx,"combat.request_summons",bit));
        }
        yield return NativeAction("partner-limit",RewardCategory.Help,1500,"Partner Limit", "Partner-Limit",
            "Requests the first currently available partner limit. Normal costs and party requirements apply.",
            "Fordert das erste verfügbare Partner-Limit an. Normale Kosten und Gruppenbedingungen gelten.",
            "combat-request",NativeRequestKind.Combat,"combat.limit",[0],["combat.request_limits","combat.request_pending"],
            ctx=>CombatReady(ctx,"combat.request_limits"));
        yield return NativeAction("reaction-assist",RewardCategory.Help,800,"Reaction Assist","Reaktionshilfe",
            "Uses the eligible combat reaction currently offered against the locked enemy.",
            "Nutzt das gerade angebotene, geeignete Reaktionskommando gegen den anvisierten Gegner.",
            "combat-request",NativeRequestKind.Combat,"combat.reaction",[],["combat.request_reaction_ready","combat.request_pending"],
            ctx=>CombatReady(ctx,"combat.request_reaction_ready"));
        yield return NativeAction("enemy-distraction",RewardCategory.Help,1200,"Distract Enemy","Gegner ablenken",
            "Redirects the locked enemy's eligible automatic target to a living ally. Scripted decisions can take over again.",
            "Lenkt die automatische Zielwahl des anvisierten Gegners auf einen lebenden Partner. Skripte können sie wieder ändern.",
            "combat-request",NativeRequestKind.Combat,"combat.distract",[0],["combat.request_allies","combat.request_pending"],
            ctx=>CombatReady(ctx,"combat.request_allies"));
        yield return NativeAction("cancel-enemy-attack",RewardCategory.Help,1500,"Stop One Enemy Attack","Einen Gegnerangriff stoppen",
            "Removes one eligible attack object from the locked enemy. The enemy's animation may continue.",
            "Entfernt ein geeignetes Angriffsobjekt des anvisierten Gegners. Seine Animation kann weiterlaufen.",
            "combat-request",NativeRequestKind.Combat,"combat.cancel_attack",[],["combat.request_attacks","combat.request_pending"],
            ctx=>CombatReady(ctx,"combat.request_attacks"));
        yield return NativeAction("whiteout",RewardCategory.Annoying,1000,"Whiteout","Weißblende",
            "An opaque white screen pulse that automatically fades away. Waits for story fades to finish.",
            "Eine deckende Weißblende, die selbstständig ausklingt. Wartet laufende Story-Blenden ab.",
            "screen-pulse",NativeRequestKind.ScreenPulse,"screen.whiteout",[15],["screen.pulse_ready"],
            ctx=>Available(ctx,"screen.pulse_ready","Waiting for the screen fade to finish."));
        yield return NativeAction("blackout",RewardCategory.Annoying,1000,"Blackout","Schwarzblende",
            "An opaque black screen pulse that automatically fades away. Waits for story fades to finish.",
            "Eine deckende Schwarzblende, die selbstständig ausklingt. Wartet laufende Story-Blenden ab.",
            "screen-pulse",NativeRequestKind.ScreenPulse,"screen.blackout",[15],["screen.pulse_ready"],
            ctx=>Available(ctx,"screen.pulse_ready","Waiting for the screen fade to finish."));
        yield return new()
        {
            Key="surprise-sound",Category=RewardCategory.Funny,Cost=500,Title="Surprise Sound",TitleDe="Überraschungssound",
            Prompt="Plays a random sound from the current effect bank for up to three seconds. Other game sounds remain alone.",
            PromptDe="Spielt bis zu drei Sekunden einen zufälligen Sound aus der geladenen Bank. Andere Spielsounds bleiben unberührt.",
            Group="sound-pulse",MaxWaitSeconds=15,Features=["sound.play","sound.loaded_count"],
            Check=ctx=>ctx.Read("sound.loaded_count") is double count && count>=1 && count<=10000 && count==Math.Truncate(count)
                ? ctx.NativeRequestReadiness(NativeRequestKind.Sound) : Readiness.Wait("Waiting for a loaded sound bank."),
            Start=ctx=>ctx.StartNativeRequestAsync(NativeRequestKind.Sound,"sound.play",ctx.Random.Next((int)ctx.Read("sound.loaded_count")!)),
            Monitor=ctx=>ctx.ObserveNativeRequest(),
        };
        yield return NativeAction("repeat-enemy-action",RewardCategory.Harm,1800,"Enemy Encore","Gegner-Zugabe",
            "Queues the locked enemy's current registered action once. Confirmed when its native queue consumes the request.",
            "Stellt die aktuelle Aktion des anvisierten Gegners einmal erneut an. Bestätigt, sobald seine Aktionswarteschlange sie übernimmt.",
            "target-action",NativeRequestKind.TargetAction,"target.replay_action",[],["target.replay_ready"],
            ctx=>Available(ctx,"target.replay_ready","Waiting for an eligible locked enemy with an empty action queue."));
        yield return NativeAction("enemy-push",RewardCategory.Help,800,"Push Enemy Away","Gegner wegschubsen",
            "Applies one bounded horizontal push to the locked enemy through its normal collision path.",
            "Schubst den anvisierten Gegner einmal begrenzt horizontal weg, durch seine normale Kollisionsprüfung.",
            "target-impulse",NativeRequestKind.TargetImpulse,"target.push",[40],["target.impulse_ready"],
            ctx=>Available(ctx,"target.impulse_ready","Waiting for an eligible locked enemy."));
        yield return NativeAction("enemy-pull",RewardCategory.Harm,800,"Pull Enemy Closer","Gegner heranziehen",
            "Applies one bounded horizontal pull toward Sora through the locked enemy's normal collision path.",
            "Zieht den anvisierten Gegner einmal begrenzt zu Sora, durch seine normale Kollisionsprüfung.",
            "target-impulse",NativeRequestKind.TargetImpulse,"target.pull",[40],["target.impulse_ready"],
            ctx=>Available(ctx,"target.impulse_ready","Waiting for an eligible locked enemy."));
    }

    private static EffectDefinition Orbit(string key,string title,string de,double speed)=>new()
    {
        Key=key,Category=RewardCategory.Funny,Cost=1200,Title=title,TitleDe=de,
        Prompt="Temporarily orbits the normal camera around its focus, then releases it. Ends when the scene or camera owner changes.",
        PromptDe="Dreht die normale Kamera vorübergehend um ihren Fokus und gibt sie danach frei. Endet bei Szenen- oder Kamerawechsel.",
        DurationSeconds=15,MaxDurationSeconds=120,CanExtend=false,Group="camera",
        Features=["camera.orbit","camera.orbit_stop","camera.free"],
        Check=ctx=>ctx.Read("camera.free") !=0 ? Readiness.Wait("Release the held camera first.") : ctx.CameraOrbitStartReadiness,
        CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group=="camera" ? Readiness.Ready : ctx.CameraOrbitStartReadiness,
        ActiveCheck=ctx=>ctx.CameraOrbitActiveReadiness,
        Start=ctx=>ctx.StartCameraOrbitAsync(speed),
    };
    private static EffectDefinition Spin(string key,string title,string de,double speed)=>new()
    {
        Key=key,Category=RewardCategory.Funny,Cost=1400,Title=title,TitleDe=de,
        Prompt="Briefly rotates the captured screen image. Native story and transformation effects have priority.",
        PromptDe="Dreht kurz das aufgenommene Bildschirmbild. Story- und Verwandlungseffekte haben Vorrang.",
        DurationSeconds=10,MaxDurationSeconds=30,CanExtend=false,Group="screen-spin",
        Features=["screen.spin","screen.spin_stop"],
        Check=ctx=>ctx.ScreenSpinStartReadiness,
        CheckAfterRelease=(ctx,releasing)=>releasing.Definition.Group=="screen-spin" ? Readiness.Ready : ctx.ScreenSpinStartReadiness,
        ActiveCheck=ctx=>ctx.ScreenSpinActiveReadiness,
        Start=ctx=>ctx.StartScreenSpinAsync(speed),
    };
    private static EffectDefinition NativeAction(string key,RewardCategory category,int cost,string title,string de,string prompt,string promptDe,
        string group,NativeRequestKind kind,string feature,double[] arguments,string[] observations,Func<EffectContext,Readiness> check)=>new()
    {
        Key=key,Category=category,Cost=cost,Title=title,TitleDe=de,Prompt=prompt,PromptDe=promptDe,Group=group,MaxWaitSeconds=15,
        Features=[feature,..observations],
        Check=ctx=>check(ctx) is {Kind: not ReadinessKind.Ready} result ? result : ctx.NativeRequestReadiness(kind),
        Start=ctx=>ctx.StartNativeRequestAsync(kind,feature,arguments),
        Monitor=ctx=>ctx.ObserveNativeRequest(),
        CancelPending=kind is NativeRequestKind.Combat or NativeRequestKind.TargetImpulse ? ctx=>ctx.CancelNativeRequestAsync() : null,
    };
    private static Readiness Available(EffectContext ctx,string feature,string reason)=>ctx.Read(feature)>0 ? Readiness.Ready : Readiness.Wait(reason);
    private static Readiness CombatReady(EffectContext ctx,string feature,int mask=0)
    {
        if(ctx.Read("combat.request_pending")!=0) return Readiness.Wait("Waiting for the pending combat action.");
        var value=ctx.Read(feature);
        return value is >0 && (mask==0 || ((uint)value.Value&mask)!=0) ? Readiness.Ready : Readiness.Wait("Waiting for this action to become available in battle.");
    }
    private static async Task DispatchOnce(EffectContext ctx,string feature,params double[] args)
    {
        try { await ctx.RunAsync(feature,args); }
        catch(Exception error) { throw new EffectRejectedException("The action was not confirmed and will not be repeated. "+error.Message); }
    }
    private static Task AddMissionCombo(EffectContext ctx)
    {
        var current=ctx.Read("mission.combo.current"); var maximum=ctx.Read("mission.combo.maximum");
        if(current is not double count || maximum is not double limit || !double.IsFinite(count) || !double.IsFinite(limit) ||
            count<0 || limit<=count || count!=Math.Truncate(count) || limit!=Math.Truncate(limit))
            throw new EffectRejectedException("The mission combo no longer has room for more points.");
        return DispatchOnce(ctx,"mission.combo.add",Math.Min(ctx.Amount,limit-count));
    }
}
