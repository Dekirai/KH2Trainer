using System.Text.Json;
using KH2Trainer.Core;
using KH2Trainer.Twitch;

if (args.Length != 1) throw new ArgumentException("Expected output JSON path.");
const int stock = 998;
var groups = new Dictionary<(string Key, bool German), HashSet<string>>();
int materialCount = 0, gearCount = 0, chestPatterns = 0;

void Add(string key, bool german, string detail)
{
    if (!groups.TryGetValue((key,german),out var values)) groups[(key,german)] = values = [];
    if (string.IsNullOrWhiteSpace(detail)) throw new InvalidDataException("Empty overlay detail for "+key);
    values.Add(detail);
}

MaterialField Field(int world,int room)
{
    const uint tick = 84000;
    var s = new TrainerSnapshot { Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true };
    void Put(int slot, double value)
    {
        s.Supported[slot/64] |= 1UL<<(slot%64);
        s.Valid[slot/64] |= 1UL<<(slot%64);
        s.Values[slot]=value;
    }
    Put(GameplayState.PublicationTickSlot,tick);
    Put(66,world); Put(67,room); Put(307,0);
    ulong packed = 0;
    for (int i=0;i<5;i++) packed |= (ulong)stock<<(10*i);
    for (int i=0;i<12;i++) Put(308+i,packed);
    return MaterialField.FromSnapshot(s,tick);
}

// Captures retail base rates and all formatter branches. Quantity 998 is the last
// warehouse quantity that can be recommended. These odds are display boundaries,
// including strict inequalities; the 1.5 example models an ordinary group bonus.
IEnumerable<PartyDropOdds> Odds(int[] rates)
{
    if (rates.Length != 1) throw new InvalidDataException("Revisit combined probability display boundaries for a multi-rate ordinary reward.");
    int rate = rates[0];
    yield return default;
    yield return new(false,null);
    foreach(float p in new float[] { 1,1.5f,0,100f/rate,0.001f/rate,99.999f/rate,99.99f/rate })
        yield return new(true,p);
}

var materialSeen = new HashSet<(int,string,string)>();
var gearSeen = new HashSet<(int,string,string)>();
// An out-of-room location makes the actual selection paths return every ordinary room in that world.
for (int world=1;world<=18;world++)
{
    var all=Field(world,63);
    foreach (var hunt in MaterialSources.LocalHunts(all))
    {
        materialSeen.Add((hunt.Material.Id,hunt.Enemy.En,hunt.Room.Key));
        foreach (var odds in Odds(hunt.Enemy.Rates)) foreach (bool de in new[]{true,false})
            Add("material-hunt",de,(hunt with {Odds=odds}).Hint(de));
    }
    foreach (var hunt in MaterialSources.LocalRareGear(all))
    {
        gearSeen.Add((hunt.Item.Id,hunt.Enemy.En,hunt.Room.Key));
        foreach (var odds in Odds(hunt.Enemy.Rates)) foreach (bool de in new[]{true,false})
            Add("rare-gear-hunt",de,(hunt with {Odds=odds}).Hint(de));
    }
}
materialCount = materialSeen.Count; gearCount = gearSeen.Count;
using(var source = typeof(MaterialSources).Assembly.GetManifestResourceStream("KH2Trainer.Core.MaterialSources.json")!)
{
    var t=JsonSerializer.Deserialize<MaterialTables>(source,new JsonSerializerOptions {PropertyNameCaseInsensitive=true})!;
    var materials=t.Materials.Select(m=>m.Id).ToHashSet();
    var equipment=t.Equipment.Select(e=>e.Id).ToHashSet();
    var original=t.Drops.Where(e=>string.IsNullOrEmpty(e.ConditionEn));
    var allMaterials=original.Where(e=>materials.Contains(e.Item)).SelectMany(e=>e.Rooms.Select(room=>(e.Item,e.En,room)));
    var allGear=original.Where(e=>equipment.Contains(e.Item) && e.Rates.All(rate=>rate<=5))
        .SelectMany(e=>e.Rooms.Select(room=>(e.Item,e.En,room)));
    if(t.Rooms.Any(r=>r.Room>=63) || !materialSeen.SetEquals(allMaterials) || !gearSeen.SetEquals(allGear))
        throw new InvalidDataException("A retail enemy or room fell outside the tested reward surface.");
}
foreach (int world in MaterialChestChecklist.Worlds)
foreach (var room in MaterialChestChecklist.Rooms(world))
{
    if(room.Chests.Count>15) throw new InvalidDataException("Unexpected chest subset enumeration cost.");
    for(int bits=0;bits<(1<<room.Chests.Count)-1;bits++)
    {
        ulong[] words=new ulong[4];
        for(int i=0;i<room.Chests.Count;i++) if((bits & (1<<i))!=0)
        {
            int index=room.Chests[i].MaskIndex;
            words[index/40] |= 1UL<<(index%40);
        }
        var flags=new MaterialChestFlags(words[0],words[1],words[2],words[3]);
        foreach(bool de in new[]{true,false}) Add("chest-sweep",de,room.Assignment(flags,de));
        chestPatterns++;
    }
}
foreach(var r in RecipeSources.All)
foreach(bool de in new[]{true,false}) Add("recipe-lead",de,r.Hint(de));

// Every pre-cap level on every path, at both ends of its valid EXP interval.
foreach (var path in Enum.GetValues<DreamPath>())
foreach (var step in LevelRoutes.Steps.Take(98))
foreach (int exp in new[] { step.Total, LevelRoutes.Steps[step.Level].Total - 1 })
{
    const uint tick = 84000;
    var frame = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = true };
    void Value(int slot, double value)
    {
        frame.Supported[slot / 64] |= 1UL << (slot % 64);
        frame.Valid[slot / 64] |= 1UL << (slot % 64);
        frame.Values[slot] = value;
    }
    Value(GameplayState.PublicationTickSlot, tick);
    Value(GameplayState.KnownSlot, 1); Value(GameplayState.RoleSlot, (int)PlayerRole.Sora);
    Value(GameplayState.BlockersSlot, 0); Value(GameplayState.ControllableSlot, 1);
    Value(40, step.Level); Value(LevelRoutes.RouteSlot, (int)path); Value(81, exp);
    var progress = SoraProgress.FromSnapshot(frame, tick) ?? throw new InvalidDataException("Level observation rejected.");
    foreach (bool de in new[] { true, false }) Add("next-ability", de, progress.Tip(de));
}
foreach (bool de in new[] { true, false })
    if (groups[("next-ability", de)].Count != 588) throw new InvalidDataException("Incomplete Sora path coverage.");


// Battle bonuses have two display branches, depending on the difficulty.
foreach (var battle in BattleBonuses.Missions)
foreach (bool critical in new[] { false, true })
foreach (bool de in new[] { false, true })
    Add("battle-bonus", de, battle.Hint(critical, de));

// Enumerate every remaining amount, including the last point before each level-up.
int trainingCases = 0;
for (int id = 0; id <= 5; id++)
for (int level = 1; level < 7; level++)
{
    int requirement = FormTraining.Requirement(id, level);
    if (requirement < 1) throw new InvalidDataException("Invalid Drive training requirement.");
    for (int exp = 0; exp < requirement; exp++)
    {
        var training = new TrainingProgress(id, level, exp, 7);
        foreach (bool de in new[] { false, true })
            Add("drive-training", de, training.Assignment(de));
        trainingCases++;
    }
}
foreach (bool de in new[] { false, true })
{
    if (groups[("battle-bonus", de)].Count != 85 || groups[("drive-training", de)].Count != 5040)
        throw new InvalidDataException("Battle or training variants are missing.");
}

// All 90 unambiguous object names and the unnamed fallback. Exercise numeric extremes and source conditions.
foreach (int id in EnemyExperience.NamedObjects.Append(65535))
foreach (int mode in new[]{0,1,2,3})
{
    const uint tick = 84000;
    var sample = new TrainerSnapshot { Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true };
    void SetXp(int slot, double value)
    {
        sample.Supported[slot / 64] |= 1UL << (slot % 64);
        sample.Valid[slot / 64] |= 1UL << (slot % 64);
        sample.Values[slot] = value;
    }
    SetXp(GameplayState.PublicationTickSlot,tick);
    SetXp(GameplayState.KnownSlot,1); SetXp(GameplayState.RoleSlot,(int)PlayerRole.Sora);
    SetXp(GameplayState.BlockersSlot,0); SetXp(GameplayState.ControllableSlot,1);
    SetXp(40,98);SetXp(47,1);SetXp(81,LevelRoutes.Steps[97].Total);
    SetXp(294,mode == 0 ? 5 : 4);
    ulong value = (uint)id | ((mode==0?1UL:99UL)<<16) | ((mode==0?15UL:1000UL)<<23)
        | ((mode==2?255UL:mode==3?3UL:1UL)<<33) | (mode==3?1UL<<41:0UL) | (mode>=2?1UL<<42:0UL);
    SetXp(EnemyExperience.Slot,value);
    var xp = EnemyExperience.FromSnapshot(sample,tick) ?? throw new InvalidDataException("Enemy EXP observation rejected.");
    foreach (bool de in new[]{true,false}) Add("enemy-exp",de,xp.Tip(de));
}

foreach (var place in WorldLevels.Places)
foreach (int level in Enumerable.Range(1,99))
foreach (bool de in new[]{ false, true })
    Add("training-world", de, WorldLevels.Tip(place, level, de));
foreach (bool de in new[]{ false, true })
    if (groups[("training-world", de)].Count != 1287) throw new InvalidDataException("Incomplete training world templates.");

// Emit the exact level-up label for every eligible target and next level.
foreach (bool de in new[] { true, false })
for (int form = 0; form <= 5; form++)
for (int level = 1; level < 7; level++)
    Add(form == 0 ? "summon-level-gift" : "form-level-gift", de, new TrainingGift(42,form,level).Detail(de));
foreach (bool de in new[] { false, true })
{
    if (groups[("enemy-exp", de)].Count != 364 || groups[("form-level-gift", de)].Count != 30 ||
        groups[("summon-level-gift", de)].Count != 6)
        throw new InvalidDataException("Enemy EXP or promotion samples missing.");
}

// All 15 names and 98 actual transitions. Maximal remaining EXP at each rank.
// Include both difficulty modes and the largest possible group tie.
// The two difficulties emit the same text except for 33 AP gains each for Sora and Roxas.
int partyCalls = 0;
foreach (int who in Enumerable.Range(1, 15))
foreach (int rank in Enumerable.Range(2, 98))
foreach (bool veteran in new[] { false, true })
foreach (bool de in new[] { false, true })
{
    int left = PartyLevels.Total(who, rank) - PartyLevels.Total(who, rank - 1);
    int ties = who is 4 or 5 or >= 6 and <= 13 or 15 ? 2 : rank == 2 ? 3 : 0;
    Add("party-levels", de, PartyLevels.Tip(who, rank, left, veteran, ties, de));
    partyCalls++;
}
foreach (bool de in new[] { false, true })
    if (partyCalls != 2 * 2940 || groups[("party-levels", de)].Count != 1536) throw new InvalidDataException("Incomplete party progression templates.");

// Six elements, each strongest, ineffective or intermediate. Include ties and an all-zero damage profile.
foreach (bool de in new[] { false, true })
{
    foreach (int topMask in Enumerable.Range(1, 63))
    foreach (int zeroMask in Enumerable.Range(0, 64))
    {
        if ((topMask & zeroMask) != 0) continue;
        foreach (int basisPoints in new[] { 1, 10000, 65025 })
            Add("element-scan", de, ElementScan.Describe(topMask, zeroMask, basisPoints, de));
    }
    Add("element-scan", de, ElementScan.Describe(0, 63, 0, de));
    if (groups[("element-scan", de)].Count != 1996) throw new InvalidDataException("Incomplete element scan templates.");
}

// Every AP gain compared with an empty slot and every other accessory, across all eight slots.
foreach (bool de in new[] { false, true })
{
    foreach (var old in AccessoryAp.Catalog.Prepend(AccessoryAp.Empty))
    foreach (var candidate in AccessoryAp.Catalog)
    {
        if (candidate.Ap <= old.Ap) continue;
        foreach (int slot in Enumerable.Range(1, 8))
            Add("accessory-ap", de, AccessoryAp.Describe(slot, old, candidate, de));
    }
    if (groups[("accessory-ap", de)].Count != 3896) throw new InvalidDataException("Incomplete accessory previews.");
}

// Reach both count extremes for each learned-slot count. 439 AP is the native cap.
// 65535 is a formatter-only stress value, not a valid published AP total.
foreach (bool de in new[] { false, true })
{
    foreach (bool roxas in new[] { false, true })
    foreach (int maximum in new[] { 0, 99, 100, 199, 439, 65535 })
    foreach (int learned in Enumerable.Range(0, AbilityLoadout.Capacity + 1))
    foreach (int used in new[] { 0, learned * 5 }.Distinct())
        Add("ap-check", de, AbilityLoadout.Describe(roxas, used, maximum, learned, de));

    // Every affordable balance for every eligible support, including exact cost.
    foreach (var ability in AbilityCatalog.All.Where(x => x.Support))
    foreach (int free in Enumerable.Range(ability.Cost, 440 - ability.Cost).Append(65535))
        Add("support-draw", de, new SupportOffer(1234, 79, ability, free).Tip(de));

    if (groups[("ap-check", de)].Count != 1932 || groups[("support-draw", de)].Count != 8308)
        throw new InvalidDataException("Incomplete ability budget or support draw samples.");
}

// Five effective ranks, including zero, and the shared rank-five override.
foreach (bool de in new[] { false, true })
{
    for (int pattern=0; pattern<3125; pattern++)
        Add("movement-ranks", de, MovementGrowth.Describe(pattern%5, pattern/5%5, pattern/25%5,
            pattern/125%5, pattern/625, false, de));
    Add("movement-ranks", de, MovementGrowth.Describe(5,5,5,5,5,true,de));
    // Base and table branches on both sides of each documented High Jump height.
    foreach (float basis in new[] { 0f,0.1f,9.9f,10f,99.9f,100f,159.9f,160f,234.9f,235f,235.1f,
                                     309.9f,310f,310.1f,384.9f,385f,385.1f,584.9f,585f,585.1f,999.9f,1000f })
    for (int rank=0; rank<=5; rank++)
    {
        Add("jump-check", de, MovementGrowth.DescribeJump(rank, false, basis, de));
        if (rank>0) Add("jump-check", de, MovementGrowth.DescribeJump(rank, true, basis, de));
    }
    if (groups[("movement-ranks", de)].Count != 3126 || groups[("jump-check", de)].Count != 154)
        throw new InvalidDataException("Incomplete effective movement rank samples.");
}

// Every remaining EXP total to the next normal-form growth reward. No route substitution.
foreach (bool de in new[] { false, true })
{
    for (int form=1; form<=5; form++)
    foreach (int target in new[] { 3, 5, 7 })
    {
        int maximum = FormTraining.Requirement(form,target-2) + FormTraining.Requirement(form,target-1);
        for (int left=1; left<=maximum; left++)
            Add("growth-goal", de, MovementTraining.Describe(form,target,left,de));
    }
    if (groups[("growth-goal", de)].Count != 4790)
        throw new InvalidDataException("Incomplete remaining EXP for active form growth goals.");
}

// Feed the public decoder coherent mirrors of the current gauge and charge timer.
// Slots 664 and 666 grant permissions, which the text formatters do not need.
MagicPlanner MagicSample(int mp, int maximum, int ranks = 4095, int remainingPercent = -1, bool map = false)
{
    const uint tick = 84000;
    var packet = new TrainerSnapshot { Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true };
    void Put(int slot, double value)
    {
        packet.Supported[slot/64] |= 1UL<<(slot%64);
        packet.Valid[slot/64] |= 1UL<<(slot%64);
        packet.Values[slot] = value;
    }
    Put(GameplayState.PublicationTickSlot,tick);
    Put(GameplayState.KnownSlot,1); Put(GameplayState.RoleSlot,(int)PlayerRole.Sora);
    Put(GameplayState.BlockersSlot,0); Put(GameplayState.ControllableSlot,1);
    bool charging = remainingPercent >= 0;
    int left = charging ? remainingPercent * 36 : 0;
    long header = (uint)ranks | ((long)mp<<18) | ((long)maximum<<26) |
        (charging ? 1L<<34 : 0) | (map ? 1L<<40 : 0);
    Put(2,mp); Put(3,maximum); Put(19,0); Put(23,left); Put(501,0);
    Put(662,header); Put(663,charging ? 3600 : 0); Put(665,left);
    return MagicPlanner.FromSnapshot(packet,tick) ?? throw new InvalidDataException("Invalid MP fixture.");
}
foreach (bool de in new[]{false,true})
{
    // Every distinct reachable amount pair, including gifts capped below 30 MP.
    for (int current=0; current<255; current++)
        for (int maximum=current+1; maximum<=Math.Min(255,current+30); maximum++)
            Add("mp-gift",de,MagicSample(current,maximum).PulseTip(0,de));
    for (int current=2; current<=255; current++)
        Add("mp-halving",de,MagicSample(current,255).PulseTip(1,de));
    Add("charge-boost",de,MagicSample(0,255,remainingPercent:10).PulseTip(2,de));

    // All nonempty families and level combinations against each status format.
    for (int ranks=1; ranks<=4095; ranks++)
    {
        Add("spell-check",de,MagicSample(255,255,ranks).Tip(de));
        Add("spell-check",de,MagicSample(0,255,ranks,100).Tip(de));
        Add("spell-check",de,MagicSample(0,0,ranks).Tip(de));
        Add("spell-check",de,MagicSample(255,255,ranks,map:true).Tip(de));
    }
    for (int pct=0; pct<100; pct++)
        Add("spell-check",de,MagicSample(0,255,remainingPercent:pct).Tip(de));
    if (groups[("mp-gift",de)].Count != 7215 || groups[("mp-halving",de)].Count != 254 ||
        groups[("charge-boost",de)].Count != 1 || groups[("spell-check",de)].Count != 16480)
        throw new InvalidDataException("Incomplete spell names or MP amount pairs.");
}

// Decode real four-slot packets rather than constructing the OBS descriptions here.
void ShortcutTip(int[] commands, bool limit=false)
{
    const uint tick=84000;
    var packet=new TrainerSnapshot { Connected=true,ProtocolVersion=BridgeProtocol.Version,Status=1,SceneReady=true };
    void Put(int slot, double value)
    {
        packet.Supported[slot/64] |= 1UL<<(slot%64);
        packet.Valid[slot/64] |= 1UL<<(slot%64);
        packet.Values[slot] = value;
    }
    Put(GameplayState.PublicationTickSlot,tick);
    Put(GameplayState.KnownSlot,1); Put(GameplayState.RoleSlot,(int)PlayerRole.Sora);
    Put(GameplayState.BlockersSlot,0); Put(GameplayState.ControllableSlot,1);
    long saved=0,live=0,levels=0;
    for (int i=0;i<4;i++)
    {
        int command=commands[i];
        var entry=ShortcutCatalog.ByCommand(command);
        if (entry.Spell is { } spell) levels|=(long)spell.Level<<(2*spell.Family);
        saved|=(long)command<<(10*i);
        live|=(long)ShortcutCatalog.Effective(i,command,limit).Command<<(10*i);
    }
    Put(2,50); Put(3,100); Put(19,0); Put(23,0); Put(501,0);
    Put(662,levels | (50L<<18) | (100L<<26) | (limit?3L<<35:0));
    Put(663,0); Put(665,0);
    Put(667,saved); Put(668,live); Put(669,0x71111111); Put(670,0);
    var result=ShortcutLoadout.FromSnapshot(packet,tick) ?? throw new InvalidDataException("Invalid shortcut report.");
    foreach (bool de in new[]{false,true}) Add("shortcut-check",de,result.Tip(de));
}

int[] slotChoices=[0,..ShortcutCatalog.Items.Select(x=>x.Command)];
for (int n=0;n<4096;n++)
{
    int[] slots=Enumerable.Range(0,4).Select(i=>slotChoices[(n>>(3*i))&7]).ToArray();
    if (n!=0) ShortcutTip(slots);
    ShortcutTip(slots,limit:true);
}
foreach (var spell in MagicCatalog.All)
for (int index=0;index<4;index++)
foreach (int padding in new[]{0,244})
{
    int[] slots=Enumerable.Repeat(padding,4).ToArray();
    slots[index]=spell.Command;
    ShortcutTip(slots);
}
for (int level=1;level<=3;level++)
for (int pattern=0;pattern<1296;pattern++)
{
    int value=pattern;
    int[] slots=new int[4];
    for (int i=0;i<4;i++,value/=6) slots[i]=MagicCatalog.Get(value%6,level).Command;
    ShortcutTip(slots);
}
if (groups[("shortcut-check",false)].Count!=9822 || groups[("shortcut-check",true)].Count!=9822)
    throw new InvalidDataException("Incomplete item, Limit or magic shortcut reports.");

// Timed cards differ from the full-width, wrapping report toasts.
var rounds=new List<object>();
foreach (bool de in new[]{false,true})
foreach (string key in new[]{"shortcut-swap","shortcut-lock"})
{
    var definition=EffectCatalog.Find(key) ?? throw new InvalidDataException("Missing timed shortcut reward.");
    string title=RewardResolver.Title(definition,new TwitchSettings{Language=de?RewardLanguage.German:RewardLanguage.English});
    void Card(string? detail) => rounds.Add(new {key,lang=de?"de":"en",title,detail,duration=definition.DurationSeconds,color=definition.Color});
    if (key=="shortcut-lock") Card(null);
    else for (int a=1;a<4;a++) for (int b=a+1;b<=4;b++) Card($"{a} ↔ {b}");
}
File.WriteAllText(args[0]+".rounds.json",JsonSerializer.Serialize(rounds));

if (materialCount != 874 || gearCount != 41 || chestPatterns != 365 || RecipeSources.All.Count() != 16 ||
    BattleBonuses.Missions.Count != 62 || trainingCases != 5040 || groups.Count != 48)
    throw new InvalidDataException("Combined retail examples incomplete.");
var output=groups.OrderBy(g=>g.Key.Key).ThenBy(g=>g.Key.German).Select(group=>
{
    var (key,de)=group.Key;
    var definition=EffectCatalog.Find(key) ?? throw new InvalidDataException("Missing combined effect "+key);
    string title=RewardResolver.Title(definition,new TwitchSettings{Language=de?RewardLanguage.German:RewardLanguage.English});
    return new {key,lang=de?"de":"en",title,details=group.Value.Order(StringComparer.Ordinal).ToArray()};
});
File.WriteAllText(args[0],JsonSerializer.Serialize(output));
Console.WriteLine($"Actual formatters: {materialCount} material/enemy/room and {gearCount} gear/enemy/room triples; {chestPatterns} room/chest flag subsets; 16 recipe sources; 588 Sora path endpoints; 62 battle missions in two modes; {trainingCases} training states; 364 enemy observations; 1287 world levels; 36 promotions; 2940 party-level cases (1536 distinct tips); 1996 elemental profiles; 3896 accessory swaps; 1932 AP previews; 8308 support draws; 3126 movement patterns; 242 jump cases (154 distinct tips); 4790 active form goals; 7215 MP gifts; 254 MP halvings; 1 charge boost; 16480 magic reports; 9822 shortcut reports; 7 timed shortcut cards; two languages.");
