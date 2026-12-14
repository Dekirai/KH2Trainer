using System.Globalization;
using KH2Trainer.Core;

namespace KH2Trainer;

/// <summary>What a feature row needs from the shell. Keeps rows testable without a game session.</summary>
public interface IFeatureHost
{
    bool Busy { get; }
    bool ShowDescriptions { get; }
    bool IsFavorite(string featureId);
    void ToggleFavorite(FeatureVm feature);
    Task Execute(int command, IReadOnlyList<double> arguments, string label);
}

public sealed class ArgumentVm : Observable
{
    public FeatureArgument Definition { get; }
    public string Name => Definition.Name;
    public IReadOnlyList<FeatureChoice> Choices { get; }
    public bool IsChoice => Choices.Count > 0;
    public bool IsNumber => !IsChoice;
    /// <summary>Large catalogs and long labels get a wider, searchable picker.</summary>
    public double InputWidth => IsChoice ? Choices.Count > 24 || Choices.Any(c => c.Label.Length > 22) ? 260 : 170 : 110;
    public string RangeText => $"{Definition.Minimum:g} – {Definition.Maximum:g}";
    private string valueText;
    public string ValueText { get => valueText; set => Set(ref valueText, value); }
    private FeatureChoice? choice;
    public FeatureChoice? SelectedChoice { get => choice; set => Set(ref choice, value); }
    public ArgumentVm(FeatureArgument definition, IReadOnlyDictionary<string, IReadOnlyList<FeatureChoice>> catalogs)
    {
        Definition = definition; valueText = definition.DefaultValue.ToString(CultureInfo.InvariantCulture);
        Choices = (definition.Choices.Count > 0 ? definition.Choices : catalogs.GetValueOrDefault(definition.Catalog) ?? [])
            .Where(c => c.Value >= definition.Minimum && c.Value <= definition.Maximum).ToArray();
        choice = Choices.FirstOrDefault(c => c.Value == definition.DefaultValue) ?? Choices.FirstOrDefault();
    }
    public double Read()
    {
        double value = IsChoice ? SelectedChoice?.Value ?? throw new ArgumentException($"Choose {Name}.") :
            double.TryParse(ValueText, NumberStyles.Float, CultureInfo.InvariantCulture, out double parsed) ? parsed : throw new ArgumentException($"Enter a number for {Name}.");
        if (!double.IsFinite(value) || value < Definition.Minimum || value > Definition.Maximum) throw new ArgumentException($"{Name} must be between {Definition.Minimum} and {Definition.Maximum}.");
        return value;
    }
}

/// <summary>One catalog feature: a control (number, switch, choice or action) or a live readout.</summary>
public sealed class FeatureVm : Observable
{
    private readonly IFeatureHost host;
    private string valueText, liveValue = "—", availability = "Connect to the game to use this feature.";
    private bool toggleValue, available, dirty, applying, lastCanToggle;
    private uint manualCombatSerial;
    private TrainerSnapshot? choicePublication;
    private FeatureChoice? choice;

    public FeatureDefinition Definition { get; }
    public string Id => Definition.Id;
    private readonly MagicPlannerVm? magicGroup;
    public ShortcutLoadoutVm? Shortcuts { get; }
    public ShortcutPickerVm? ShortcutPicker { get; }
    public string Name => Shortcuts?.German == true ? Id switch
    {
        ShortcutLoadout.Edit => "Kurzbefehle ändern",
        ShortcutLoadout.Challenge => "Kurzbefehle für 30 Sekunden",
        ShortcutLoadout.Owned => "Aktuelle Runde",
        _ => "Deine Kurzbefehle"
    } : Id == ShortcutLoadout.Challenge ? "30-second shortcut challenge" : magicGroup?.German == true ? Id switch
    {
        MagicPlanner.Rule => "MP-Aufladung pro Zauber",
        MagicPlanner.Pulse => "MP einmalig ändern",
        _ => "Magie und MP"
    } : Definition.Name;
    public string Description => Shortcuts?.German == true ? Id switch
    {
        ShortcutLoadout.Edit => "Wähle für Sora in Grundform einen Zauber, ein angelegtes Item oder einen Platz zum Tauschen.",
        ShortcutLoadout.Challenge => "Tausche zwei Kurzbefehle oder sperre alle vier. Du kannst deine eigene Runde jederzeit beenden.",
        ShortcutLoadout.Owned => "Hier siehst du, wer die Runde gestartet hat und ob sie gerade wirkt.",
        _ => "Vergleiche die gespeicherte Belegung mit den Befehlen der aktuellen Form."
    } : magicGroup?.German == true ? Id switch
    {
        MagicPlanner.Rule => "Lege für Sora in Grundform fest, ob ein Zauber bei zu wenig MP die Aufladung auslöst. Vita verbraucht immer alle MP.",
        MagicPlanner.Pulse => "Gib Sora in Grundform bis zu 30 MP, halbiere seine aktuellen MP oder verkürze die restliche Aufladung um die Hälfte.",
        _ => "Vergleiche Zauberstufen, MP-Kosten und Aufladeregeln. Die Vorschau funktioniert auch offline."
    } : Definition.Description;
    public string Category => Definition.Category;
    public SynthesisPlannerVm? RecipePlanner { get; }
    public MerchantGuideVm? Merchants { get; }
    public EnemyExperienceVm? EnemyForecast { get; }
    public AccessoryApVm? AccessoryGuide { get; }
    public ElementScanVm? Elements { get; }
    public FormTrainingVm? Training { get; }
    public MagicPlannerVm? Magic { get; }
    public MagicPickerVm? MagicPicker { get; }
    public MovementGrowthVm? Movement { get; }
    public AbilityPlannerVm? AbilityPlanner { get; }
    public SupportPickerVm? SupportPicker { get; }
    public PartyLevelVm? PartyPlanner { get; }
    public LevelRoadmapVm? LevelRoadmap { get; }
    public WorldLevelVm? WorldLevels { get; }
    public BattleBonusVm? BattleBonus { get; }
    public ChestChecklistVm? ChestChecklist { get; }
    public MaterialSourcesVm? MaterialGuide { get; }
    public MinigameJournalVm? Minigames { get; }

    public bool IsNumber => Definition.Kind == FeatureKind.Number;
    public bool IsToggle => Definition.Kind == FeatureKind.Toggle;
    public bool IsChoice => Definition.Kind == FeatureKind.Choice;
    public bool IsAction => Definition.Kind == FeatureKind.Action;
    public bool IsReadOnly => Definition.Kind == FeatureKind.ReadOnly;
    public bool IsEditable => !IsReadOnly;
    public bool HasArguments => Arguments.Count > 0;
    public bool ShowValueInput => IsNumber && !HasArguments;
    public bool ShowChoiceInput => IsChoice && !HasArguments;
    /// <summary>Switches apply as soon as they are flipped; everything else has an explicit button.</summary>
    public bool ShowApplyButton => IsEditable && !IsToggle;
    public bool ShowLiveValue => (Definition.ValueSlot >= 0 && !IsToggle) || Id is TrainingGift.DriveFeature or TrainingGift.SummonFeature;
    public bool ShowUnit => ShowValueInput && UnitText.Length > 0;
    public bool ChangesProgression => Definition.ChangesProgression;
    public bool ShowDescription => host.ShowDescriptions;
    public bool WrapLiveValue => Id is "mission.id" or "journal.minigame_hint" or "journal.treasure_hint" or "journal.treasure_world" or "journal.puzzle_hint" or "journal.puzzle_solved" or "inventory.moogle_crate_mask" or "combat.command_challenge_status" or "combat.request_summons" or "combat.request_limits" or "target.action_name";

    private TrainingGift? trainingGift;
    public string ApplyLabel => Definition.Id switch
    {
        TrainingGift.DriveFeature or TrainingGift.SummonFeature => trainingGift is {} gift ? $"Lv. {gift.Level+1}" : "Level up",
        MagicPlanner.Rule or MagicPlanner.Pulse => magicGroup?.German == true ? "Anwenden" : "Apply",
        ShortcutLoadout.Edit or ShortcutLoadout.Challenge => ShortcutPicker!.ApplyLabel,
        AbilityLoadout.Action => "Enable",
        "drive.trigger" => "Transform",
        "drive.revert" => "Revert",
        "drive.cancel" => "Cancel",
        "audio.reset" => "Apply",
        _ => IsAction ? "Run" : "Apply"
    };
    public string UnitText => Definition.Unit;
    public string RangeText => $"Allowed: {Definition.Minimum:g} – {Definition.Maximum:g}{(UnitText.Length > 0 ? " " + UnitText : "")}. Press Enter to apply.";
    public IReadOnlyList<FeatureChoice> Choices => Definition.Choices;
    public IReadOnlyList<ArgumentVm> Arguments { get; }

    public string ValueText { get => valueText; set { if (Set(ref valueText, value)) dirty = true; } }
    public FeatureChoice? SelectedChoice { get => choice; set { if (Set(ref choice, value)) dirty = true; } }
    public bool ToggleValue
    {
        get => toggleValue;
        set
        {
            if (!Set(ref toggleValue, value)) return;
            if (ApplyCommand.CanExecute(null)) { dirty = true; ApplyCommand.Execute(null); }
            else dirty = false; // The next snapshot restores the actual state.
        }
    }
    public string LiveValue { get => liveValue; private set => Set(ref liveValue, value); }
    public string Availability { get => availability; private set { if (Set(ref availability, value)) Changed(nameof(ToolTipText)); } }
    public bool IsAvailable { get => available; private set => Set(ref available, value); }
    public bool CanToggle => available && !applying && !host.Busy;
    public string ToolTipText => Description + (Availability.Length > 0 ? "\n\n" + Availability : "");

    public bool IsFavorite => host.IsFavorite(Id);
    public AsyncCommand ApplyCommand { get; }
    public RelayCommand ToggleFavoriteCommand { get; }

    public FeatureVm(FeatureDefinition definition, IFeatureHost host, IReadOnlyDictionary<string, IReadOnlyList<FeatureChoice>> catalogs,
        MagicPlannerVm? spellView = null, ShortcutLoadoutVm? shortcutView = null)
    {
        Definition = definition; this.host = host;
        if (Id == "synthesis.planner") RecipePlanner = new();
        if (Id == "shops.guide") Merchants = new();
        if (Id == "combat.enemy_exp") EnemyForecast = new();
        if (Id == "player.accessory_ap") AccessoryGuide = new();
        if (Id == "combat.element_scan") Elements = new();
        if (Id == "form.training") Training = new();
        if (Id is MagicPlanner.Feature or MagicPlanner.Rule or MagicPlanner.Pulse)
        {
            magicGroup = spellView ?? new();
            if (Id == MagicPlanner.Feature) Magic = magicGroup;
            magicGroup.LanguageChanged += () =>
            {
                MagicPicker?.Translate();
                if (MagicPicker != null) RefreshMagic();
                Changed(nameof(Name),nameof(Description),nameof(ApplyLabel),nameof(ToolTipText));
            };
        }
        if (Id == MovementGrowth.Feature) Movement = new();
        if (Id == AbilityLoadout.Feature) AbilityPlanner = new();
        if (Id == "party.next_levels") PartyPlanner = new();
        if (Id == "player.level_roadmap") LevelRoadmap = new();
        if (Id == "world.battle_levels") WorldLevels = new();
        if (Id == "mission.battle_bonus") BattleBonus = new();
        if (Id == "journal.material_chest_checklist") ChestChecklist = new();
        if (Id == "materials.sources") MaterialGuide = new();
        if (Id == "journal.minigame_records") Minigames = new();
        valueText = definition.DefaultValue.ToString(CultureInfo.InvariantCulture);
        choice = Choices.FirstOrDefault(c => c.Value == definition.DefaultValue) ?? Choices.FirstOrDefault();
        Arguments = definition.Arguments.Select(a => new ArgumentVm(a, catalogs)).ToArray();
        ApplyCommand = new AsyncCommand(Apply, () => available && !host.Busy);
        if (Id is ShortcutLoadout.Feature or ShortcutLoadout.Edit or ShortcutLoadout.Challenge or ShortcutLoadout.Owned)
        {
            Shortcuts = shortcutView ?? new();
            if (Id is ShortcutLoadout.Edit or ShortcutLoadout.Challenge)
                ShortcutPicker = new(Id == ShortcutLoadout.Edit, Shortcuts, RefreshShortcut);
            Shortcuts.LanguageChanged += () =>
            {
                ShortcutPicker?.Translate();
                RefreshShortcut();
                Changed(nameof(Name),nameof(Description),nameof(ToolTipText));
            };
        }
        if (Id == AbilityLoadout.Action) SupportPicker = new(RefreshSupport);
        if (Id is MagicPlanner.Rule or MagicPlanner.Pulse) MagicPicker = new(Id == MagicPlanner.Rule, magicGroup!, RefreshMagic);
        ToggleFavoriteCommand = new RelayCommand(() => host.ToggleFavorite(this));
        if (Id is "sidecar.route_move" or "inventory.moogle_crate")
            Arguments[0].PropertyChanged += (_, change) =>
            {
                if (change.PropertyName == nameof(ArgumentVm.SelectedChoice) && choicePublication is { } snapshot)
                    Update(snapshot);
            };
    }

    public bool Matches(string query) =>
        Name.Contains(query, StringComparison.OrdinalIgnoreCase) || Description.Contains(query, StringComparison.OrdinalIgnoreCase) ||
        Category.Contains(query, StringComparison.OrdinalIgnoreCase) || Id.Contains(query, StringComparison.OrdinalIgnoreCase);

    public double ReadValue()
    {
        double value = IsToggle ? ToggleValue ? 1 : 0 : IsChoice ? SelectedChoice?.Value ?? throw new ArgumentException($"Choose a value for {Name}.") :
            double.TryParse(ValueText, NumberStyles.Float, CultureInfo.InvariantCulture, out var number) ? number : throw new ArgumentException($"Enter a number for {Name}.");
        if (!Definition.IsValidValue(value)) throw new ArgumentException($"{Name}: use a value between {Definition.Minimum} and {Definition.Maximum}.");
        return value;
    }

    /// <summary>
    /// Shows a value for review (for example from a profile) without applying it.
    /// Switches keep mirroring the game, because flipping one applies it at once.
    /// </summary>
    public void SetInput(double value)
    {
        if (IsToggle) return;
        valueText = value.ToString(CultureInfo.InvariantCulture);
        choice = Choices.FirstOrDefault(c => c.Value == value); dirty = true;
        Changed(nameof(ValueText), nameof(SelectedChoice));
    }

    /// <summary>The value was sent by other means (a profile); follow the game again.</summary>
    public void MarkApplied() => dirty = false;

    public void RefreshCanToggle()
    {
        bool canToggle = CanToggle;
        if (canToggle != lastCanToggle) { lastCanToggle = canToggle; Changed(nameof(CanToggle)); }
    }

    public void RefreshPresentation() { lastCanToggle = CanToggle; Changed(nameof(IsFavorite), nameof(ShowDescription), nameof(CanToggle)); }

    private void RefreshShortcut()
    {
        if (Shortcuts == null) return;
        if (ShortcutPicker != null)
        {
            IsAvailable = ShortcutPicker.CanApply;
            Availability = ShortcutPicker.Hint;
            Changed(nameof(ApplyLabel));
            ApplyCommand.Refresh();
            return;
        }
        bool owned = Id == ShortcutLoadout.Owned;
        IsAvailable = owned ? Shortcuts.Round.Available : Shortcuts.Live;
        LiveValue = !IsAvailable ? "—" : owned ? Shortcuts.Mode : Shortcuts.Summary;
        Availability = owned ? Shortcuts.Effect : Shortcuts.Guidance;
    }

    private void RefreshMagic()
    {
        IsAvailable = MagicPicker?.Selected != null;
        Availability = MagicPicker?.Hint ?? "";
        ApplyCommand.Refresh();
    }

    private void RefreshSupport()
    {
        IsAvailable = SupportPicker?.Selected != null;
        Availability = SupportPicker?.Hint ?? "";
        ApplyCommand.Refresh();
    }

    public void Update(TrainerSnapshot snapshot)
    {
        if (Shortcuts != null)
        {
            Shortcuts.Publish(snapshot);
            if (ShortcutPicker != null) ShortcutPicker.Publish(snapshot);
            else RefreshShortcut();
            return;
        }
        if (Magic != null)
        {
            Magic.Publish(snapshot);
            IsAvailable = Magic.Live;
            Availability = IsAvailable ? "" : "Offline spell catalog";
            LiveValue = IsAvailable ? Magic.Summary : "—";
            return;
        }
        if (MagicPicker != null)
        {
            MagicPicker.Publish(snapshot);
            RefreshMagic();
            return;
        }
        if (Movement != null)
        {
            Movement.Publish(snapshot);
            IsAvailable = Movement.Live;
            Availability = IsAvailable ? "" : "Offline movement comparison";
            LiveValue = IsAvailable ? Movement.Summary : "—";
            return;
        }
        if (AbilityPlanner != null)
        {
            AbilityPlanner.Publish(snapshot);
            IsAvailable = AbilityPlanner.Live;
            Availability = IsAvailable ? "" : "Offline catalog";
            LiveValue = IsAvailable ? AbilityPlanner.Summary : "—";
            return;
        }
        if (SupportPicker != null)
        {
            LiveValue = "—";
            SupportPicker.Publish(snapshot);
            RefreshSupport();
            return;
        }
        if (EnemyForecast is not null)
        {
            EnemyForecast.Publish(snapshot);
            IsAvailable = EnemyForecast.HasTarget;
            Availability = IsAvailable ? "" : EnemyForecast.Summary;
            LiveValue = IsAvailable ? EnemyForecast.Summary : "—";
            return;
        }
        if (AccessoryGuide is not null)
        {
            AccessoryGuide.Publish(snapshot);
            IsAvailable = AccessoryGuide.HasPlayer;
            Availability = IsAvailable ? "" : AccessoryGuide.Summary;
            LiveValue = IsAvailable ? AccessoryGuide.Summary : "—";
            return;
        }
        if (Elements is not null)
        {
            Elements.Publish(snapshot);
            IsAvailable = Elements.HasTarget;
            Availability = IsAvailable ? "" : Elements.Summary;
            LiveValue = IsAvailable ? Elements.Summary : "—";
            return;
        }
        if (Id is TrainingGift.DriveFeature or TrainingGift.SummonFeature)
        {
            var offer = TrainingGift.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount));
            trainingGift = offer?.Feature == Id ? offer : null;
            IsAvailable = trainingGift.HasValue;
            LiveValue = trainingGift?.Detail(false) ?? "—";
            Availability = trainingGift is {} gift ? $"{gift.Detail(false)} · Saving makes this permanent."
                : Id == TrainingGift.DriveFeature ? "Enter an unlocked form normally, below its current level limit."
                : "Use base Sora or a summon with at least one charm, below the current level limit.";
            Changed(nameof(ApplyLabel));
            ApplyCommand.Refresh();
            return;
        }
        if (Training is not null)
        {
            Training.Publish(snapshot);
            IsAvailable = Training.HasProgress;
            Availability = IsAvailable ? "" : "Original Drive and summon routes";
            LiveValue = IsAvailable ? Training.Summary : "—";
            return;
        }
        if (PartyPlanner is not null)
        {
            PartyPlanner.Publish(snapshot);
            IsAvailable = PartyPlanner.Live;
            Availability = IsAvailable ? "" : "Original party levels";
            LiveValue = IsAvailable ? PartyPlanner.Summary : "—";
            return;
        }
        if (LevelRoadmap is not null)
        {
            LevelRoadmap.Publish(snapshot);
            IsAvailable = LevelRoadmap.HasProgress;
            Availability = IsAvailable ? "" : "Original level rewards";
            LiveValue = IsAvailable ? LevelRoadmap.Summary : "—";
            return;
        }
        if (WorldLevels is not null)
        {
            WorldLevels.Publish(snapshot);
            IsAvailable = WorldLevels.Live;
            Availability = IsAvailable ? "" : "Original EXP lookup";
            LiveValue = IsAvailable ? WorldLevels.Summary : "—";
            return;
        }
        if (BattleBonus is not null)
        {
            BattleBonus.Publish(snapshot);
            IsAvailable = !BattleBonus.Offline;
            Availability = IsAvailable ? "" : "Original battle bonus table";
            LiveValue = IsAvailable ? BattleBonus.Summary : "—";
            return;
        }
        if (ChestChecklist is not null)
        {
            ChestChecklist.Publish(snapshot);
            IsAvailable = ChestChecklist.HasProgress;
            Availability = IsAvailable ? "" : "Original material chest list";
            LiveValue = IsAvailable ? ChestChecklist.Summary : "—";
            return;
        }
        if (MaterialGuide is not null)
        {
            MaterialGuide.Publish(snapshot);
            IsAvailable = MaterialGuide.HasChestStatus;
            Availability = IsAvailable ? "" : "Original material sources";
            LiveValue = IsAvailable ? MaterialGuide.Summary ?? "—" : "—";
            return;
        }
        if (Merchants is not null)
        {
            Merchants.Publish(snapshot);
            IsAvailable = Merchants.HasShopStatus;
            Availability = IsAvailable ? "" : "Offline merchant catalogue";
            LiveValue = IsAvailable ? Merchants.Price : "—";
            return;
        }
        if (Minigames is not null)
        {
            Minigames.Publish(snapshot);
            IsAvailable = Minigames.HasRecords;
            Availability = IsAvailable ? "" : "Offline target preview";
            LiveValue = IsAvailable ? Minigames.Summary : "—";
            return;
        }
        if (RecipePlanner is not null)
        {
            RecipePlanner.Publish(snapshot);
            IsAvailable = RecipePlanner.HasWorkshopStock;
            Availability = IsAvailable ? "" : "Offline recipe preview";
            LiveValue = IsAvailable ? RecipePlanner.Result : "—";
            return;
        }
        if (Id is "sidecar.route_move" or "inventory.moogle_crate") choicePublication = snapshot;
        bool isCommandChallenge = Id is "combat.command_challenge" or "combat.command_challenge_status" or "combat.command_challenge_source";
        var challenge = isCommandChallenge ? CommandChallengeSnapshot.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount)) : CommandChallengeSnapshot.Unavailable;
        IsAvailable = snapshot.Connected && snapshot.Status >= 1 && snapshot.Supports(Definition.CapabilitySlot) && (!Definition.RequiresScene || snapshot.SceneReady);
        if (isCommandChallenge) IsAvailable &= challenge.Available && (IsReadOnly || challenge.Source != 2);
        bool hasValue = isCommandChallenge ? challenge.Available : snapshot.HasValue(Definition.ValueSlot);
        LiveValue = !hasValue ? "—" : Id == "combat.command_challenge_status" ? FeatureFormatting.CommandChallengeStatus(challenge)
            : FeatureFormatting.Format(Definition, snapshot.Values[Definition.ValueSlot]);
        if (Definition.Category is "Puzzle journal" or "Treasure journal" or "Minigame journal" || Id.StartsWith("jafar.route_", StringComparison.Ordinal) || Id is "drive.final_attempts" or "drive.final_threshold" or "drive.anti_party_gate" or "rescue.party_gate" or "inventory.moogle_crate_mask" or "drive.final_boost")
        {
            IsAvailable &= hasValue && snapshot.ProtocolVersion == BridgeProtocol.Version &&
                GameplayState.HasFreshPublication(snapshot, unchecked((uint)Environment.TickCount));
            if (!IsAvailable) LiveValue = "—";
        }
        if (Id == "target.action_name") LiveValue = TargetActionName(snapshot);
        if (Id == "combat.mechanics_action_name") LiveValue = TargetActionName(snapshot, 807, 814);
        if (IsReadOnly && Definition.Category=="Xemnas flight route" && !SidecarRouteSnapshot.FromSnapshot(snapshot,unchecked((uint)Environment.TickCount)).Available) LiveValue="—";
        if (IsReadOnly && Definition.Category=="Target stasis")
        {
            var stasis=TargetStasisSnapshot.FromSnapshot(snapshot,unchecked((uint)Environment.TickCount));
            if(!stasis.Available || stasis.State==0 && Id=="target.stasis_object") LiveValue="—";
        }
        if (IsReadOnly && Definition.Category=="Laser barrage")
        {
            var laser=LaserBarrageSnapshot.FromSnapshot(snapshot,unchecked((uint)Environment.TickCount),Id.StartsWith("laser.damage")?LaserBarrageKind.Damage:LaserBarrageKind.Pace);
            if(!laser.Available) LiveValue="—";
            else if(Id.EndsWith("_value") && laser.State==0) LiveValue="Original";
            else if(Id.EndsWith("_remaining") && laser.Manual && laser.Active && laser.RemainingSeconds==0) LiveValue="Until stopped";
        }
        if (IsReadOnly && Definition.Category=="Gummi abilities" && !GummiDrainSnapshot.FromSnapshot(snapshot,unchecked((uint)Environment.TickCount)).Available)LiveValue="—";
        if (IsReadOnly && Definition.Category=="Orb pull" && !NativeRequestSnapshot.FromSnapshot(snapshot,unchecked((uint)Environment.TickCount),NativeRequestKind.OrbPull).Available)LiveValue="—";
        if (IsReadOnly && Definition.Category=="Mission gauge pause")
        {
            var gaugePause=MissionGaugePauseSnapshot.FromSnapshot(snapshot,unchecked((uint)Environment.TickCount));
            if(!gaugePause.Available)LiveValue="—";
            else if(Id=="mission.gauge_pause_remaining"&&gaugePause.Manual&&gaugePause.Active&&gaugePause.RemainingSeconds==0)LiveValue="Until stopped";
        }
        if (IsReadOnly && Id.StartsWith("contact."))
        {
            var window = ContactWindowSnapshot.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount));
            if (!window.Available) LiveValue = "—";
            else if (window.State == 0 && Id is "contact.receiver" or "contact.object_id") LiveValue = "—";
            else if (window.State == 0 && Id is "contact.factor" or "contact.repeat_percent") LiveValue = "Original";
        }
        if (IsReadOnly && Id.StartsWith("attack.") && (Id.EndsWith(".first") || Id.EndsWith(".follow") || Id.EndsWith(".interval")))
        {
            var kind = Id.StartsWith("attack.brush.") ? MechanicKind.Brush : Id.StartsWith("attack.dice.") ? MechanicKind.Dice : MechanicKind.Card;
            var profile = MechanicsSnapshot.FromSnapshot(snapshot, unchecked((uint)Environment.TickCount), kind);
            if (!profile.Available) LiveValue = "—";
            else if (profile.State == 0) LiveValue = "Original";
        }
        if (!dirty && hasValue)
        {
            // Mirror the game's value into the inputs, raising events only for real changes.
            double current = snapshot.Values[Definition.ValueSlot];
            string text = current.ToString("0.###", CultureInfo.InvariantCulture);
            var currentChoice = Choices.FirstOrDefault(c => c.Value == current);
            if (valueText != text) { valueText = text; Changed(nameof(ValueText)); }
            if (toggleValue != (current != 0)) { toggleValue = current != 0; Changed(nameof(ToggleValue)); }
            if (choice != currentChoice) { choice = currentChoice; Changed(nameof(SelectedChoice)); }
        }
        Availability = !snapshot.Connected ? "Connect to the game to use this feature."
            : !snapshot.Supports(Definition.CapabilitySlot) ? "This bridge does not provide this feature."
            : isCommandChallenge && !challenge.Available ? "Waiting for a fresh challenge status."
            : isCommandChallenge && challenge.Source == 2 ? "A Twitch reward controls this challenge. End it in the Twitch live effects panel, or use Reset All."
            : Definition.RequiresScene && !snapshot.SceneReady ? "Load a playable scene first."
            : Definition.ChangesProgression ? "Changes the loaded game state. Saving in the game can make it permanent."
            : Definition.RestoreBehavior;
        UpdateExpansionAvailability(snapshot);
        RefreshCanToggle();
        ApplyCommand.Refresh();
    }

    private uint manualGummiRollSerial;

    private async Task Apply()
    {
        var arguments = Arguments.Count > 0 ? Arguments.Select(a => a.Read()).ToArray() : IsAction ? Array.Empty<double>() : [ReadValue()];
        if (Id is TrainingGift.DriveFeature or TrainingGift.SummonFeature)
        {
            if (trainingGift is not {} gift || gift.Feature != Id) return;
            arguments = gift.Arguments;
            trainingGift = null;
            LiveValue = "—";
            IsAvailable = false;
            Changed(nameof(ApplyLabel));
        }
        if (ShortcutPicker != null)
            arguments = ShortcutPicker.Take() ?? throw new InvalidOperationException(Shortcuts!.German
                ? "Die Belegung ist veraltet. Prüfe die Kurzbefehle erneut."
                : "Shortcut selection expired. Check the current layout.");
        if (MagicPicker != null)
            arguments = MagicPicker.Take() ?? throw new InvalidOperationException("MP selection expired. Check the latest gauge.");
        if (SupportPicker != null)
        {
            if (SupportPicker.Take() is not { } selected)
                throw new InvalidOperationException("The selected copy has expired. Check the latest AP budget.");
            arguments = selected.Arguments();
        }
        if (Id is "contact.group" or "contact.repeat") arguments = [arguments[0], arguments[1], 0, arguments[2]];
        if (Id == "contact.single") arguments = [0, arguments[0], 0, arguments[1]];
        if (Id == "gummi.roll_cancel") arguments = [0, manualGummiRollSerial];
        if (Id == "combat.cancel_request") arguments = [0, manualCombatSerial];
        if (Id == "target.impulse_cancel") arguments = [0];
        applying = true; lastCanToggle = false; Changed(nameof(CanToggle));
        try { await host.Execute(Definition.CommandId, arguments, Name); dirty = false; }
        catch { if (IsToggle) dirty = false; throw; } // A failed switch snaps back to the game's state.
        finally { applying = false; lastCanToggle = CanToggle; Changed(nameof(CanToggle)); }
    }

    private void UpdateExpansionAvailability(TrainerSnapshot s)
    {
        if (!IsEditable || !IsAvailable || Definition.CapabilitySlot < 520) return;
        bool Has(int slot, Func<double, bool> test) => s.HasValue(slot) && s.Supports(slot) && double.IsFinite(s.Values[slot]) && test(s.Values[slot]);
        string? reason = null;
        var orbit = CameraOrbitSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount));
        switch (Id)
        {
            case "inventory.moogle_crate":
                int selectedEquipment = Arguments[0].SelectedChoice?.Value switch { 0 => 15, 8 => 1, 11 => 2, 67 => 4, 78 => 8, _ => 0 };
                if (!s.Gameplay.IsControllable || s.Gameplay.Role != PlayerRole.Sora ||
                    !Has(1020, mask => mask >= 0 && mask <= 15 && mask == Math.Truncate(mask) && ((int)mask & selectedEquipment) != 0))
                    reason = "Wait for controllable Sora and space in the selected equipment stack.";
                break;
            case "drive.clear_anti_tier":
                if (!s.Gameplay.IsControllable || s.Gameplay.Role != PlayerRole.Sora || !Has(462, v => v == 0) || !Has(1010, v => v >= 5 && v == Math.Truncate(v)))
                    reason = "Wait for base Sora with at least five Anti Points.";
                break;
            case "drive.final_boost":
                if (!s.Gameplay.IsControllable || s.Gameplay.Role != PlayerRole.Sora || !Has(462, v => v == 0) || !Has(1023, v => v > 0 && v <= 100))
                    reason = "Wait for base Sora and an eligible first Final Form roll with room to improve.";
                break;
            case "attack.brush.start": case "attack.dice.start": case "attack.card.start":
            case "attack.brush.stop": case "attack.dice.stop": case "attack.card.stop":
                var profileKind = Id.Contains("brush") ? MechanicKind.Brush : Id.Contains("dice") ? MechanicKind.Dice : MechanicKind.Card;
                var profile = MechanicsSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), profileKind);
                if (Id.EndsWith(".stop"))
                { if (!profile.Available || !profile.Manual) reason = "No manual profile is active. End Twitch profiles from live effects."; }
                else if (!profile.Available || profile.State != 0 || !profile.Ready) reason = "Waiting for the attack data and an unused profile.";
                break;
            case "combat.mechanics_movement": case "combat.mechanics_contact": case "combat.mechanics_combined": case "combat.mechanics_stop":
                var mechanicKind = Id == "combat.mechanics_contact" ? MechanicKind.ContactEcho : Id == "combat.mechanics_combined" ? MechanicKind.Combined : MechanicKind.HitMovement;
                var mechanic = MechanicsSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), mechanicKind);
                if (Id.EndsWith("_stop"))
                { if (!mechanic.Available || !mechanic.Manual) reason = "No manual reaction session is active. End Twitch sessions from live effects."; }
                else if (!mechanic.Available || mechanic.State != 0 || !mechanic.Ready) reason = "Lock a supported enemy and wait for the current session to end.";
                break;
            case "contact.group": case "contact.repeat": case "contact.single": case "contact.stop":
                var window = ContactWindowSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount));
                if (Id == "contact.stop")
                { if (!window.Available || !window.Manual) reason = "No manual hit-window session is active. End Twitch sessions from live effects."; }
                else
                {
                    var mode = Id == "contact.group" ? ContactWindowMode.GroupWindow : Id == "contact.repeat" ? ContactWindowMode.RepeatInterval : ContactWindowMode.SingleContact;
                    var receiver = (ContactReceiver)(Arguments[Id == "contact.single" ? 0 : 1].SelectedChoice?.Value ?? 0);
                    if (!window.Available || window.State != 0 || !window.Ready(mode, receiver)) reason = "Waiting for a supported recipient and an unused hit-window session.";
                }
                break;
            case "sidecar.route_move":
                uint routeNow = unchecked((uint)Environment.TickCount);
                var route = SidecarRouteSnapshot.FromSnapshot(s, routeNow);
                var routeReceipt = NativeRequestSnapshot.FromSnapshot(s, routeNow, NativeRequestKind.SidecarRoute);
                int direction = (int)(Arguments[0].SelectedChoice?.Value ?? 0);
                if (!routeReceipt.Available || routeReceipt.Outcome == 1 || !route.CanMove(direction))
                    reason = "Waiting for an idle Xemnas flight route with that neighboring section available.";
                break;
            case "target.stasis_start": case "target.stasis_stop":
                var stasis=TargetStasisSnapshot.FromSnapshot(s,unchecked((uint)Environment.TickCount));
                if(Id.EndsWith("_stop"))
                {if(!stasis.Available||!stasis.Manual)reason="No manual target stasis is active. End Twitch effects in live effects.";}
                else if(!stasis.Available||stasis.State!=0||!stasis.Ready)reason="Lock a living initialized enemy and wait for an unused target stasis.";
                break;
            case "laser.pace_start": case "laser.pace_stop": case "laser.damage_start": case "laser.damage_stop":
                var laser=LaserBarrageSnapshot.FromSnapshot(s,unchecked((uint)Environment.TickCount),Id.StartsWith("laser.pace")?LaserBarrageKind.Pace:LaserBarrageKind.Damage);
                if(Id.EndsWith("_stop"))
                {if(!laser.Available||!laser.Manual)reason="No matching manual laser control is active. End Twitch effects in live effects.";}
                else if(!laser.Available||laser.State!=0||!laser.Ready||laser.Phase!=4)reason="Waiting for the existing final laser barrage's primary sequence and a free control.";
                break;
            case "mission.gauge_pause": case "mission.gauge_resume":
                var gaugePause=MissionGaugePauseSnapshot.FromSnapshot(s,unchecked((uint)Environment.TickCount));
                if(Id=="mission.gauge_resume")
                {if(!gaugePause.Available||!gaugePause.Manual)reason="No manual mission gauge pause is active. End Twitch pauses in live effects.";}
                else if(!gaugePause.Available||gaugePause.State!=0||!gaugePause.Ready)reason="Waiting for active mission gauges and an unused pause.";
                break;
            case "loot.orb_pull":
                if(NativeRequestSnapshot.FromSnapshot(s,unchecked((uint)Environment.TickCount),NativeRequestKind.OrbPull) is not {Available:true,Outcome:not 1}||!Has(935,v=>v==1)||!Has(931,v=>v>=1&&v<=256&&v==Math.Truncate(v)))reason="Waiting for settled loose orbs that can be moved.";
                break;
            case "gummi.drain_hold": case "gummi.drain_hold_stop":
                var drain=GummiDrainSnapshot.FromSnapshot(s,unchecked((uint)Environment.TickCount));
                if(Id=="gummi.drain_hold_stop")
                {if(!drain.Available||!drain.Manual)reason="No manual Drain hold is active. End Twitch holds in live effects.";}
                else if(!drain.Available||drain.State!=0||(drain.ReadyMask&1)==0)reason="Waiting for an installed, idle Drain ability with its input released.";
                break;
            case "gummi.barrel_roll": case "gummi.roll_cancel":
                var roll=NativeRequestSnapshot.FromSnapshot(s,unchecked((uint)Environment.TickCount),NativeRequestKind.GummiRoll);
                if(Id=="gummi.roll_cancel")
                {
                    manualGummiRollSerial=roll.Available&&roll.Nonce==0&&roll.Outcome==1?roll.Serial:0;
                    if(manualGummiRollSerial==0)reason="No manual roll is pending. End Twitch requests in live effects.";
                }
                else if(!roll.Available||roll.Outcome==1||!Has(964,v=>v>=0&&v<=3&&v==Math.Truncate(v)&&((int)v&2)!=0))reason="Waiting for a Gummi ship ready to roll.";
                break;
            case "gift.drop":
                if (!NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.Gift).Available ||
                    !Has(755, v => v == 1) || !Has(751, v => v >= 1)) reason = "Waiting for carried gifts in a supported Halloween Town scene.";
                break;
            case "camera.orbit":
                if (!orbit.Available || orbit.Active || !Has(51, v => v == 0)) reason = "Release the held camera or running orbit first.";
                break;
            case "camera.orbit_stop":
                if (!orbit.Available || !orbit.Active || orbit.Source != 1) reason = "No manual orbit is active. Twitch orbits are managed from live effects.";
                break;
            case "camera.orbit_step": case "camera.dolly_step":
                if (!orbit.Available || orbit.Active || !Has(51, v => v == 1)) reason = "Hold the camera first. A running orbit owns its camera until it ends.";
                break;
            case "camera.follow_preset":
                if (!orbit.Available || orbit.Active || !Has(51, v => v == 0)) reason = "Return to the normal camera first.";
                else if (NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.FollowCamera) is not { Available: true, Outcome: not 1 }) reason = "Waiting for the previous camera request or a fresh result.";
                break;
            case "mission.combo.reset": case "mission.combo.add":
                if (!Has(532, v => v == 1)) reason = "Waiting for an active mission combo widget.";
                break;
            case "gummi.medal_boost": case "gummi.medal_penalty": case "gummi.drain_release":
                var gummiReceipt = NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.GummiMechanics);
                int bit = Id == "gummi.medal_boost" ? 1 : Id == "gummi.medal_penalty" ? 2 : 4;
                if (!gummiReceipt.Available || gummiReceipt.Outcome == 1 || !Has(853, v => v >= 0 && v <= 7 && v == Math.Truncate(v) && ((int)v & bit) != 0)) reason = "Waiting for a playable Gummi flight and the action's requirements.";
                break;
            case "gummi.formation_step": case "gummi.auto_repair": case "mission.drive_factor":
                var rulesReceipt = NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.RuntimeRules);
                int ruleBit = Id == "gummi.formation_step" ? 1 : Id == "gummi.auto_repair" ? 2 : 4;
                if (!rulesReceipt.Available || rulesReceipt.Outcome == 1 || !Has(883, v => v >= 0 && v <= 7 && v == Math.Truncate(v) && ((int)v & ruleBit) != 0)) reason = "Waiting for a suitable flight or active mission and a fresh rule result.";
                break;
            case "gummi.turbulence":
                if (!Has(541, v => v == 1)) reason = "Waiting for a playable Gummi flight.";
                break;
            case "combat.cancel_request":
                var receipt = NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.Combat);
                manualCombatSerial = receipt.Available && receipt.Nonce == 0 && receipt.Outcome == 1 ? receipt.Serial : 0;
                if (manualCombatSerial == 0) reason = "No manual request is pending. Twitch requests are managed from live effects.";
                break;
            case "target.impulse_cancel":
                var impulse = NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.TargetImpulse);
                if (!impulse.Available || impulse.Outcome != 1 || impulse.Nonce != 0) reason = "No manual target impulse is pending. Twitch requests are managed from live effects.";
                break;
            case "combat.summon": case "combat.limit": case "combat.reaction": case "combat.distract": case "combat.cancel_attack":
                int slot = Id switch { "combat.summon" => 572, "combat.limit" => 573, "combat.reaction" => 575, "combat.distract" => 576, _ => 577 };
                if (!Has(566, v => v == 0)) reason = "Another combat action is pending.";
                else if (!Has(slot, v => v > 0)) reason = "The current battle does not offer this action.";
                break;
            case "screen.whiteout": case "screen.blackout":
                if (!Has(604, v => v == 1)) reason = "Waiting for the current screen fade to finish.";
                break;
            case "screen.spin":
                var spinStart = ScreenSpinSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount));
                if (!spinStart.Available || spinStart.Active || !spinStart.Ready) reason = "Waiting for the normal screen draw; story effects have priority.";
                break;
            case "combat.reinforcements":
                var reinforcement = ReinforcementSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount));
                if (!reinforcement.Available || !reinforcement.Ready || reinforcement.Count >= 3) reason = "Lock on to a supported loaded enemy and wait for a reinforcement slot.";
                break;
            case "combat.reinforcements_stop":
                var reinforcementStop = ReinforcementSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount));
                if (!reinforcementStop.Available || reinforcementStop.ManualCount == 0) reason = "No manual reinforcement is active. Twitch reinforcements are managed from live effects.";
                break;
            case "screen.spin_stop":
                var spinStop = ScreenSpinSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount));
                if (!spinStop.Available || !spinStop.Active || spinStop.Source != 1) reason = "No manual screen spin is active. Twitch spins are managed from live effects.";
                break;
            case "sound.play":
                if (!Has(605, v => v > 0)) reason = "Waiting for a loaded sound bank.";
                else if (NativeRequestSnapshot.FromSnapshot(s, unchecked((uint)Environment.TickCount), NativeRequestKind.Sound) is not { Available: true, Outcome: not 1 }) reason = "Waiting for the trainer sound to finish or a fresh result.";
                break;
            case "target.replay_action":
                if (!Has(606, v => v == 1)) reason = "Lock on to an eligible enemy with an empty action queue.";
                break;
            case "target.push": case "target.pull":
                if (!Has(633, v => v == 1)) reason = "Lock on to an eligible living enemy with normal movement and collision.";
                break;
        }
        if (reason != null) { IsAvailable = false; Availability = reason; }
    }
    private static string TargetActionName(TrainerSnapshot s, int first = 615, int last = 630)
    {
        if (!s.Connected || s.ProtocolVersion != BridgeProtocol.Version || !GameplayState.HasFreshPublication(s, unchecked((uint)Environment.TickCount))) return "—";
        var bytes = new List<byte>(64);
        for (int slot = first; slot <= last; ++slot)
        {
            if (!s.Supports(slot) || !s.HasValue(slot)) return "—";
            double n = s.Values[slot];
            if (!double.IsFinite(n) || n < 0 || n > uint.MaxValue || n != Math.Truncate(n)) return "—";
            uint packed = (uint)n;
            for (int j = 0; j < 4; ++j)
            {
                byte b = (byte)(packed >> (8 * j));
                if (b == 0) return bytes.Count == 0 ? "—" : System.Text.Encoding.ASCII.GetString(bytes.ToArray());
                if (b < 32 || b > 126) return "—";
                bytes.Add(b);
            }
        }
        return "—";
    }
}

/// <summary>Readable labels for enumerated readouts. Unknown values never show as a measured zero.</summary>
public static class FeatureFormatting
{
    public static string Format(FeatureDefinition definition, double value)
    {
        if (definition.Id == "mission.id")
        {
            string id = value.ToString("0.###", CultureInfo.InvariantCulture);
            var boss = definition.Choices.FirstOrDefault(c => c.Value == value);
            return boss is null ? id : $"{id} · {boss.Label}";
        }
        string? label = definition.CapabilitySlot switch
        {
            259 => MinigameJournal.HintText(value, TreasureHints.GermanUi),
            260 => TreasureHints.WorldName((int)value, TreasureHints.GermanUi),
            265 => TreasureHints.HintValue(value, TreasureHints.GermanUi),
            256 => Mask(value, TreasureHints.GermanUi ? ["Erwachen", "Herz", "Zwiespalt", "EDGE", "Morgengrauen", "Abenddämmerung"] : ["Awakening", "Heart", "Duality", "Frontier", "Daylight", "Sunset"]),
            257 => value == 0 ? (TreasureHints.GermanUi ? "Alle derzeit gelisteten Teile gefunden" : "No missing story-listed pieces") : PuzzleJournal.Hint(value, TreasureHints.GermanUi) ?? "—",
            1020 => Mask(value, ["Ability Ring", "Expert's Ring", "Elven Bandanna", "Protect Belt"]),
            1008 when value == -1 => "No target",
            1009 => value switch { 0 => "Backward", 1 => "Forward", 2 => "Backward (locked)", 3 => "Forward (locked)", _ => "Unknown" },
            726 or 733 or 740 => value switch { 0 => "Original", 1 => "Active", 2 => "Restoring", _ => "Unknown" },
            853 => Mask(value, ["Medal progress", "Medal penalty", "Drain release"]),
            784 => value switch { 0 => "Off", 1 => "Hit movement", 2 => "Contact repeat", 3 => "Movement + contact", _ => "Unknown" },
            755 or 785 or 786 => value == 1 ? "Ready" : "Unavailable or busy",
            758 => value == 1 ? "Active" : "Not active",
            753 => value switch { 0 => "None", 1 => "Accepted", 2 => "Dropped", 3 => "Context changed", 4 => "Scene ended", 5 => "Timed out", 6 => "Rejected", _ => "Unknown" },
            792 => value switch { 0 => "None", 1 => "Time elapsed", 2 => "Context changed", 3 => "Another mod took control", 4 => "Stopped", 5 => "Reset", 6 => "Connection lost", 7 => "Native error", _ => "Unknown" },
            525 or 652 => value == 1 ? "Active" : "Inactive",
            529 or 656 => value switch { 0 => "None", 1 => "Manual", 2 => "Twitch reward", _ => "Unknown" },
            532 or 541 or 575 or 604 or 606 or 633 or 658 or 683 => value == 1 ? "Ready" : "Unavailable or busy",
            685 => value switch { 0 => "None", 1 => "Accepted", 2 => "Initialized", 3 => "Cancelled", 4 => "Scene ended", 5 => "Timed out", 6 => "Rejected", _ => "Unknown" },
            657 => value switch { 0 => "None", 1 => "Time elapsed", 2 => "Scene or connection changed", 3 => "Native effect took over", 4 => "Stopped", 5 => "Reset", _ => "Ended" },
            534 => value switch { 0 => "None", 1 => "Pending", 2 => "Applied", 3 => "Cancelled", _ => "Unknown" },
            538 => value switch { 0 => "None", 1 => "Time elapsed", 2 => "Scene or connection changed", 3 => "Camera changed", 4 => "Stopped", 5 => "Reset", _ => "Unknown" },
            566 => value switch { 0 => "None", 1 => "Summon", 2 => "Limit", 3 => "Reaction", 4 => "Distraction", 5 => "Attack cancellation", _ => "Unknown" },
            567 => value switch { 0 => "None", 1 => "Queued", 2 => "Accepted by game", 3 => "Cancelled", 4 => "Expired", 5 => "Rejected", 6 => "Scene changed", _ => "Unknown" },
            572 => Mask(value, ["Chicken Little", "Genie", "Stitch", "Peter Pan"]),
            573 => Mask(value, ["Auron", "Beast", "Mulan", "Goofy A", "Goofy B", "Donald A", "Donald B", "Aladdin", "Jack Sparrow", "Simba", "Jack Skellington", "Tron", "Riku", "Trinity", "Solo Trinity"]),
            576 => Mask(value, ["First ally", "Second ally"]),
            609 or 611 or 613 or 635 => value switch { 0 => "None", 1 => "Accepted", 2 => definition.CapabilitySlot == 613 ? "Consumed by game" : "Completed", 3 => "Changed", 4 => "Scene ended", 5 => "Timed out", 6 => "Rejected", _ => "Unknown" },
            124 => value switch { 0 => "None", 1 => "Valor", 2 => "Wisdom", 3 => "Limit", 4 => "Master", 5 => "Final", 6 => "Antiform", _ => "Unknown" },
            125 => value switch { 0 => "Idle", 1 => "Reverting to switch", 2 => "Transforming", 3 => "Reverting", _ => "Unknown" },
            127 => value switch { 0 => "—", 1 => "Queued", 2 => "Completed", 3 => "Cancelled", 4 => "Scene changed", 5 => "Disconnected", 6 => "Timed out", 7 => "Conditions changed", 8 => "Transition not started", _ => "Unknown" },
            159 or 408 => value == 1 ? "Available" : "Unavailable or busy",
            414 => value switch { 1 => "Base", 2 => "Point", 3 => "Line", _ => "Unknown" },
            426 => value switch { 1 => "Edit", 4 => "Preview", _ => "Unknown" },
            435 => value switch { 0 => "Windowed", 1 => "Fullscreen", 2 => "Maximized", _ => "Unknown" },
            436 => value == 1 ? "Pending" : "Idle",
            449 => value switch { 0 => "Native", 1 => "Fixed", 2 => "Maximum", _ => "Unknown" },
            455 => value switch { 0 => "Not installed", 1 => "Resident", 2 => "Restart required", _ => "Unknown" },
            456 => value == 1 ? "Verified" : "Unavailable",
            457 => value switch { 1 => "Sora", 2 => "Roxas", 3 => "Rescue Mickey", 4 => "Other actor", _ => "Unknown" },
            458 => FormatControlBlockers(value),
            459 => value == 1 ? "Controllable" : "Waiting",
            465 => FormatColorState(value),
            484 => value switch
            {
                0 => "No sampled admission limit",
                1 => "New requests inhibited",
                2 => "Pool reserve reached",
                3 => "New requests inhibited; pool reserve reached",
                4 => "Per-pass limit reached",
                5 => "New requests inhibited; per-pass limit reached",
                6 => "Pool reserve reached; per-pass limit reached",
                7 => "New requests inhibited; pool reserve reached; per-pass limit reached",
                _ => "Unknown"
            },
            460 => value switch { 0 => "Inactive", 1 => "Running", 2 => "Paused", 3 => "Closing", _ => "Unknown" },
            462 => value switch { 0 => "Base", 1 => "Valor", 2 => "Wisdom", 3 => "Limit", 4 => "Master", 5 => "Final", 6 => "Antiform", 10 => "Dual-wield Roxas", 11 => "Rescue Mickey", _ => "Unknown" },
            169 => value switch { 0 => "Prototype", 1 => "RAW", _ => "Unknown" },
            170 => value switch { 0 => "Off", 1 => "Active", 2 => "Disabled", 3 => "Changed by game script", 4 => "Changed externally", 5 => "Player or scene changed", 6 => "Disconnected", 7 => "Game or mod took control", 8 => "Animation data unavailable", 9 => "Animation override unavailable", _ => "Unknown" },
            195 or 196 => FormatDuration(value),
            179 or 183 or 199 or 229 or 246 or 331 or 332 => value == 1 ? "Yes" : "No",
            471 => value switch { 0 => "Not installed", 1 => "Observing", 2 => "Fault", _ => "Unknown" },
            500 => value switch { 0 => "Off", 1 => "Full", 2 => "Lethal only", _ => "Unknown" },
            501 => value switch { 0 => "Off", 1 => "Attack blocked", 2 => "Magic blocked", 3 => "Items blocked", _ => "Unknown" },
            502 => value switch { 0 => "Off", 1 => "Challenge retained", 2 => "Restoring…", _ => "Unknown" },
            503 => value switch { 0 => "None", 1 => "Trainer", 2 => "Twitch reward", _ => "Unknown" },
            180 => value == 1 ? "Active" : "Inactive",
            211 => value switch { 0 => "Count up", 1 => "Count down", _ => "Unknown" },
            212 => value switch { 0 => "Stopped", 1 => "Armed", 2 => "Running", _ => "Unknown" },
            241 => value switch { 0 => "Follow", 1 => "Script", 2 => "Minigame", _ => "Unknown" },
            245 => value switch { 0 => "None", 1 => "Recenter queued", 2 => "Snap queued", _ => "Unknown" },
            _ => null
        };
        if (label != null) return label;
        if ((definition.Id is "drive.anti_party_gate" or "rescue.party_gate" || definition.Id.StartsWith("contact.") || definition.Category is "Gummi mechanics" or "Runtime rule results" or "Mission gauge pause" or "Gummi abilities" or "Orb pull" or "Target stasis" or "Laser barrage" or "Xemnas flight route") && definition.Choices.Count > 0)
            return definition.Choices.FirstOrDefault(c => c.Value == value)?.Label ?? "Unknown";
        if (definition.Id == "player.form.id")
            return value switch { 0 => "Base Sora", 1 => "Valor", 2 => "Wisdom", 3 => "Limit", 4 => "Master", 5 => "Final", 6 => "Antiform", _ => value.ToString("0.###", CultureInfo.InvariantCulture) };
        return value.ToString("0.###", CultureInfo.InvariantCulture) + (definition.Unit.Length > 0 ? " " + definition.Unit : "");
    }

    private static string Mask(double value, string[] labels)
    {
        if (!double.IsFinite(value) || value < 0 || value != Math.Truncate(value) || value >= (1 << labels.Length)) return "Unknown";
        var names = labels.Where((_, i) => ((uint)value & (1u << i)) != 0).ToArray();
        return names.Length == 0 ? "None" : string.Join(", ", names);
    }

    public static string CommandChallengeStatus(CommandChallengeSnapshot challenge)
    {
        if (!challenge.Available) return "—";
        if (challenge.CleanupPending) return "Restoring…";
        if (challenge.Effective) return "Blocking commands";
        if (challenge.Mode == CommandChallengeMode.Off && challenge.Reason is 0 or 1) return "Off";
        string reason = challenge.Reason switch
        {
            0 => "Ready", 1 => "No challenge", 2 => "Challenge unavailable", 3 => "Trainer connection unavailable",
            4 => "Waiting for a playable scene", 5 => "Base Sora required", 6 => "Base form required",
            7 => "Command data unavailable", 8 => "Game code changed", 9 => "Commands changed externally",
            10 => "Waiting to restore commands", 11 => "Connection unavailable", _ => "Status unavailable"
        };
        return (challenge.Mode == CommandChallengeMode.Off ? "Unavailable · " : "Paused · ") + reason;
    }

    /// <summary>Whole seconds as h:mm:ss; hours are not wrapped (the save clock stops at 999:59:59).</summary>
    private static string FormatDuration(double value)
    {
        if (!double.IsFinite(value) || value < 0 || value > uint.MaxValue) return "Unknown";
        long seconds = (long)Math.Floor(value);
        return string.Create(CultureInfo.InvariantCulture, $"{seconds / 3600}:{seconds / 60 % 60:00}:{seconds % 60:00}");
    }

    private static string FormatColorState(double value)
    {
        if (value == 0) return "Off";
        if (!double.IsFinite(value) || value != Math.Truncate(value) || value < 17 || value > 58) return "Unknown";
        int mode = (int)value / 16, strength = (int)value % 16;
        return mode is >= 1 and <= 3 && strength is >= 1 and <= 10 ? $"Mode {mode} · {strength}/10" : "Unknown";
    }

    private static string FormatControlBlockers(double value)
    {
        if (!double.IsFinite(value) || value < 0 || value > 1023 || value != Math.Truncate(value)) return "Unknown";
        if (value == 0) return "None";
        string[] names = ["Unknown", "Loading", "Menu", "Event", "Transition", "No player", "Dead", "Input locked", "Trainer pause", "Trainer freeze"];
        return string.Join(", ", names.Where((_, bit) => ((uint)value & (1u << bit)) != 0));
    }
}
