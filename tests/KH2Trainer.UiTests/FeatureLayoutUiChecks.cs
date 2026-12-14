using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using KH2Trainer;
using KH2Trainer.Core;

/// <summary>
/// Checks the redesigned feature pages: every catalog entry is reachable from the
/// sidebar sections, rows and readouts render the right controls, switches apply
/// immediately and roll back on failure, and every tab renders on a dark background.
/// Synthetic snapshots only; no game process, window or input.
/// </summary>
internal static class FeatureLayoutUiChecks
{
    private sealed class FakeHost : IFeatureHost
    {
        public bool Busy { get; set; }
        public bool ShowDescriptions { get; set; }
        public HashSet<string> Favorites { get; } = new(StringComparer.Ordinal);
        public List<(int Command, double[] Arguments)> Calls { get; } = [];
        public bool Fail { get; set; }
        public bool IsFavorite(string featureId) => Favorites.Contains(featureId);
        public void ToggleFavorite(FeatureVm feature) { if (!Favorites.Remove(feature.Id)) Favorites.Add(feature.Id); feature.RefreshPresentation(); }
        public Task Execute(int command, IReadOnlyList<double> arguments, string label)
        {
            Calls.Add((command, arguments.ToArray()));
            return Fail ? Task.FromException(new InvalidOperationException("Synthetic rejection")) : Task.CompletedTask;
        }
    }

    public static object Run(string output, Application app)
    {
        Directory.CreateDirectory(output);
        int checks = 0;
        void Check(bool value, string message) { ++checks; if (!value) throw new InvalidDataException(message); }

        using var source = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")
            ?? throw new InvalidDataException("Embedded feature catalog missing.");
        var catalog = FeatureCatalog.Load(source);
        var host = new FakeHost();
        var errors = new List<Exception>();
        AsyncCommand.ReportError = errors.Add;
        var features = catalog.Select(f => new FeatureVm(f, host, new Dictionary<string, IReadOnlyList<FeatureChoice>>())).ToArray();

        // Navigation: a few sections with tabs, and nothing lost in the regrouping.
        var sections = CategoryLayout.Build(features);
        var placed = sections.SelectMany(s => s.Tabs).SelectMany(t => t.Groups).SelectMany(g => g.Controls.Concat(g.Readouts)).ToArray();
        Check(placed.Length == features.Length && placed.Distinct().Count() == features.Length, "Every catalog feature must appear exactly once in the sections.");
        Check(sections.All(s => s.Key != "more"), "Unmapped categories: " + string.Join(", ", sections.Where(s => s.Key == "more").SelectMany(s => s.Tabs).Select(t => t.Title)));
        Check(sections.Count <= 9, $"Too many sidebar sections ({sections.Count}).");
        Check(sections.All(s => s.Tabs.Count <= 7), "A section has more than seven tabs.");
        Check(sections.SelectMany(s => s.Tabs).SelectMany(t => t.Groups).All(g => g.Controls.All(f => f.IsEditable) && g.Readouts.All(f => f.IsReadOnly)), "Controls and readouts must be separated.");
        Check(sections.SelectMany(s => s.Tabs).All(t => t.Groups.All(g => g.ShowTitle == (t.Groups.Count > 1))), "Group titles appear only in shared tabs.");

        // Readable live values (renderer, audio, editor, window and MSAA readouts).
        var formatted = features.Where(f => f.Definition.CapabilitySlot is >= 392 and <= 418 or >= 424 and <= 438 or >= 447 and <= 455).ToArray();
        Check(formatted.Length == 51, "The renderer, audio, editor, window and MSAA features are incomplete.");
        var snapshot = new TrainerSnapshot { Connected = true, Status = 1, SceneReady = true };
        var references = features.Where(f => f.Definition.CapabilitySlot is >= 493 and <= 498).ToArray();
        var referenceTab = sections.Single(s => s.Key == "advanced").Tabs.Single(t => t.Title == "Actor references");
        Check(references.Length == 6 && referenceTab.Groups.SelectMany(g => g.Readouts).SequenceEqual(references) &&
            !referenceTab.Groups.SelectMany(g => g.Controls).Any(), "Actor references must expose six readouts in Advanced with no action controls.");
        foreach (var feature in references)
        {
            int slot = feature.Definition.ValueSlot;
            snapshot.Supported[slot / 64] |= 1UL << (slot % 64);
            feature.Update(snapshot);
            Check(feature.IsReadOnly && !feature.IsEditable && !feature.ShowApplyButton && feature.LiveValue == "—",
                "An absent actor reference observation is unavailable, never a fabricated zero: " + feature.Id);
            snapshot.Valid[slot / 64] |= 1UL << (slot % 64);
            foreach (double value in slot is 493 or 496 ? new[] { 0d, 2d, (double)uint.MaxValue } : new[] { 0d, 1d })
            {
                snapshot.Values[slot] = value; feature.Update(snapshot);
                Check(feature.LiveValue == value.ToString(System.Globalization.CultureInfo.InvariantCulture),
                    "Actor reference readout retains exact unsigned counter/flag value: " + feature.Id);
            }
            snapshot.Valid[slot / 64] &= ~(1UL << (slot % 64)); feature.Update(snapshot);
            Check(feature.LiveValue == "—", "Losing an actor clears its previous actor reference readout: " + feature.Id);
        }
        Check(host.Calls.Count == 0, "Actor reference readout updates issue no game commands.");
        foreach (var feature in formatted)
        {
            int slot = feature.Definition.CapabilitySlot;
            snapshot.Supported[slot / 64] |= 1UL << (slot % 64);
            feature.Update(snapshot);
            Check(feature.LiveValue == "—", "Unavailable values must not appear as measured zero: " + feature.Name);
            if (feature.Definition.ValueSlot >= 0)
            {
                int valueSlot = feature.Definition.ValueSlot;
                snapshot.Valid[valueSlot / 64] |= 1UL << (valueSlot % 64);
                feature.Update(snapshot);
                Check(feature.LiveValue != "—", "A valid zero disappeared: " + feature.Name);
                snapshot.Valid[valueSlot / 64] &= ~(1UL << (valueSlot % 64));
            }
            Check(feature.IsEditable == (slot is 424 or 425 or 431 or 432 or 447 or 448), "Unexpected feature editability: " + feature.Name);
        }
        foreach (var feature in formatted.Where(f => f.Definition.ValueSlot >= 0))
        {
            int slot = feature.Definition.ValueSlot;
            snapshot.Valid[slot / 64] |= 1UL << (slot % 64);
            snapshot.Values[slot] = slot switch
            {
                392 => 8.456, 393 => 0.032, 394 => 0.004, 395 => 11.67,
                396 => 4, 397 => 8, 398 or 400 => 3840, 399 or 401 => 2160,
                402 => 512, 403 => 2048, 404 => 2,
                405 or 406 or 407 => 64, 408 => 1, 409 => 3, 410 => 16,
                411 => 5, 412 => 2, 413 => 4294967295, 414 => 3, 415 => 4294967295,
                416 => -12345.678, 417 => 0, 418 => 98765.432,
                425 or 427 => 60, 426 => 4, 428 => -30, 429 => 180, 430 => 0,
                433 => 1920, 434 => 1080, 435 => 2, 436 => 1, 437 => 1600, 438 => 900,
                449 => 1, 450 => 4, 451 => 8, 452 => 4, 453 => 2, 454 => 4, 455 => 1, _ => 0
            };
            feature.Update(snapshot);
        }
        string Live(int slot) => formatted.Single(f => f.Definition.CapabilitySlot == slot).LiveValue;
        Check(Live(408) == "Available", "Audio readiness needs a readable label.");
        Check(Live(414) == "Line", "Listener kind needs a readable label.");
        Check(Live(426) == "Preview", "Editor phase needs a readable label.");
        Check(Live(435) == "Maximized", "Window mode needs a readable label.");
        Check(Live(436) == "Pending", "Queued resize must be distinguished from completion.");
        Check(Live(449) == "Fixed", "MSAA policy mode needs a readable label.");
        Check(Live(455) == "Resident", "Installed MSAA dispatch needs a readable status.");
        Check(Live(415).StartsWith("4294967295", StringComparison.Ordinal), "Unsigned listener priority must not become negative or lose precision.");

        // Play time, frame timing, prize mode, enemy parameter, Gummi protection and lifetime readouts.
        var readouts = new (string Id, int Slot, string Section, string Tab)[]
        {
            ("playtime.total", 195, "world", "Time & Field"), ("playtime.world", 196, "world", "Time & Field"),
            ("timing.unscaled_delta", 197, "advanced", "Renderer"), ("timing.late_frames", 198, "advanced", "Renderer"),
            ("loot.mickey_prize_mode", 199, "combat", "Loot"),
            ("damage.target.param_id", 294, "combat", "Damage"), ("damage.target.param_level", 295, "combat", "Damage"),
            ("damage.target.status_users", 296, "combat", "Damage"),
            ("gummi.protection_timer", 330, "gummi", "Ship"), ("gummi.protection_active", 331, "gummi", "Ship"),
            ("gummi.destroyed", 332, "gummi", "Ship"), ("gummi.attenuation_count", 333, "gummi", "Ship"),
            ("gummi.attenuation_factor", 334, "gummi", "Ship"), ("gameplay.lifetime_observer", 471, "advanced", "Player control"),
        };
        foreach (var (id, slot, section, tab) in readouts)
        {
            var readout = catalog.SingleOrDefault(f => f.Id == id);
            Check(readout is { Kind: FeatureKind.ReadOnly, CommandId: 0, Arguments.Count: 0, CanSaveInProfile: false, ChangesProgression: false } &&
                readout.ValueSlot == slot && readout.CapabilitySlot == slot && catalog.Count(f => f.CapabilitySlot == slot || f.ValueSlot == slot) == 1,
                "Readout missing, editable or sharing its slot: " + id);
            Check(readout != null && CategoryLayout.Place(readout.Category) is var place && place.Section == section && place.Tab == tab,
                "Readout placed outside its tab: " + id);
        }
        Check(catalog.SingleOrDefault(f => f.Id == "damage.target.reset") is
            { Kind: FeatureKind.Action, CommandId: 1297, ValueSlot: -1, CapabilitySlot: 297, Arguments.Count: 0,
              RequiresScene: true, CanSaveInProfile: false, ChangesProgression: false, Category: "Damage Tuning" } &&
            catalog.Count(f => f.CapabilitySlot == 297) == 1, "Target damage reset must be one parameterless native action.");
        string Format(string id, double value) => FeatureFormatting.Format(catalog.Single(f => f.Id == id), value);
        Check(Format("playtime.total", 3661.5) == "1:01:01" && Format("playtime.total", 0) == "0:00:00" &&
            Format("playtime.world", 59.99) == "0:00:59" && Format("playtime.world", 3599999) == "999:59:59",
            "Play time must read as h:mm:ss, truncated to whole seconds and without wrapping hours.");
        foreach (double invalid in new[] { -1, double.NaN, double.PositiveInfinity, 1e300 })
            Check(Format("playtime.total", invalid) == "Unknown", "Invalid play time must not look like a measured value.");
        Check(Format("timing.unscaled_delta", 2) == "2 ticks" && Format("timing.late_frames", 12) == "12 frames" &&
            Format("gummi.attenuation_factor", 0.55) == "0.55 x" && Format("damage.target.param_id", 69) == "69",
            "Numeric readouts keep their value and unit.");
        foreach (string id in new[] { "loot.mickey_prize_mode", "gummi.protection_active", "gummi.destroyed" })
        {
            var flag = catalog.Single(f => f.Id == id);
            Check(flag.Choices.Select(c => (c.Label, c.Value)).SequenceEqual(new[] { ("No", 0.0), ("Yes", 1.0) }) &&
                FeatureFormatting.Format(flag, 0) == "No" && FeatureFormatting.Format(flag, 1) == "Yes", "Flag readouts need No/Yes labels: " + id);
        }
        var observer = catalog.Single(f => f.Id == "gameplay.lifetime_observer");
        Check(observer.Choices.Select(c => (c.Label, c.Value)).SequenceEqual(new[] { ("Not installed", 0.0), ("Observing", 1.0), ("Fault", 2.0) }) &&
            observer.Choices.All(c => FeatureFormatting.Format(observer, c.Value) == c.Label) && FeatureFormatting.Format(observer, 3) == "Unknown",
            "Lifetime observer states need their catalog labels.");
        // Use shipped rows to check the native, catalog and formatter slot contract together.
        var guardMode = catalog.Single(f => f.Id == "combat.damage_guard_mode");
        var lethalGuard = catalog.Single(f => f.Id == "player_damage_guard_lethal");
        Check(guardMode is { Kind: FeatureKind.ReadOnly, CommandId: 0, ValueSlot: 500, CapabilitySlot: 500 } &&
            lethalGuard is { Kind: FeatureKind.Toggle, CommandId: 1499, ValueSlot: 499, CapabilitySlot: 499 } &&
            catalog.Count(f => f.CapabilitySlot == 499) == 1 && catalog.Count(f => f.CapabilitySlot == 500) == 1,
            "Guard toggle and mode use their own exact native slots and command.");
        Check(new[] { 0.0, 1, 2, 3 }.Select(v => FeatureFormatting.Format(guardMode, v)).SequenceEqual(new[] { "Off", "Full", "Lethal only", "Unknown" }),
            "Damage guard mode needs readable labels.");
        var audioInterval = catalog.Single(f => f.Id == "audio.requests.interval");
        Check(new[] { 0.0, 1, 2, 17, 24, 25 }.Select(v => FeatureFormatting.Format(audioInterval, v))
            .SequenceEqual(new[] { "0", "1", "2", "17", "24", "25" }),
            "Audio request intervals remain numeric instead of inheriting guard mode labels.");
        var playTime = features.Single(f => f.Id == "playtime.total");
        var playTimeSnapshot = new TrainerSnapshot { Connected = true, Status = 1, SceneReady = true };
        playTimeSnapshot.Supported[195 / 64] |= 1UL << (195 % 64);
        playTime.Update(playTimeSnapshot);
        Check(playTime.LiveValue == "—", "Unpublished play time must not appear as zero.");
        playTimeSnapshot.Valid[195 / 64] |= 1UL << (195 % 64); playTimeSnapshot.Values[195] = 3661.5;
        playTime.Update(playTimeSnapshot);
        Check(playTime.LiveValue == "1:01:01" && playTime.IsReadOnly && !playTime.ShowApplyButton, "The play time row must show h:mm:ss as a readout.");

        // One challenge picker, with coherent status and human-readable ownership.
        var challengeDefinition = catalog.Single(f => f.Id == "combat.command_challenge");
        Check(challengeDefinition is { Kind: FeatureKind.Choice, CommandId: 1501, ValueSlot: 501, CapabilitySlot: 501,
            Arguments.Count: 0, RequiresScene: false, CanSaveInProfile: false, ChangesProgression: false } &&
            challengeDefinition.Choices.Select(c => (c.Label, c.Value)).SequenceEqual(new[]
                { ("Off", 0.0), ("Attack blocked", 1.0), ("Magic blocked", 2.0), ("Items blocked", 3.0) }),
            "Command challenges need one explicit picker with exactly four modes and a cleanup-capable manual command.");
        var challengeDefinitions = catalog.Where(f => f.Id.StartsWith("combat.command_challenge", StringComparison.Ordinal)).ToArray();
        Check(challengeDefinitions.Length == 3 && challengeDefinitions.Count(f => f.Kind != FeatureKind.ReadOnly) == 1 &&
            challengeDefinitions.All(f => CategoryLayout.Place(f.Category) is { Section: "combat", Tab: "Practice" }) &&
            !catalog.Any(f => f.CommandId == 1502 || f.CapabilitySlot is >= 504 and <= 507 || f.ValueSlot is >= 504 and <= 507),
            "Challenge ownership must stay internal, with one control and two readouts in Combat Practice.");
        var challengeHost = new FakeHost();
        var challengeRows = challengeDefinitions.Select(f => new FeatureVm(f, challengeHost, new Dictionary<string, IReadOnlyList<FeatureChoice>>())).ToArray();
        var challengeControl = challengeRows.Single(f => f.Id == "combat.command_challenge");
        var challengeStatus = challengeRows.Single(f => f.Id == "combat.command_challenge_status");
        var challengeSource = challengeRows.Single(f => f.Id == "combat.command_challenge_source");
        TrainerSnapshot ChallengeFrame(int mode = 0, int state = 0, int ownerSource = 0, bool effective = false, int reason = 1, bool scene = true)
        {
            var frame = new TrainerSnapshot { Connected = true, Status = 1, ProtocolVersion = BridgeProtocol.Version, SceneReady = scene };
            foreach (int slot in Enumerable.Range(501, 9).Append(GameplayState.PublicationTickSlot))
            { frame.Supported[slot / 64] |= 1UL << (slot % 64); frame.Valid[slot / 64] |= 1UL << (slot % 64); }
            frame.Values[501] = mode; frame.Values[502] = state; frame.Values[503] = ownerSource;
            frame.Values[504] = ownerSource == 2 ? 123 : 0; frame.Values[506] = 456;
            frame.Values[508] = effective ? 1 : 0; frame.Values[509] = reason;
            frame.Values[GameplayState.PublicationTickSlot] = unchecked((uint)Environment.TickCount);
            return frame;
        }
        void ShowChallenge(TrainerSnapshot frame) { foreach (var row in challengeRows) row.Update(frame); }
        ShowChallenge(ChallengeFrame());
        Check(challengeControl.IsAvailable && challengeControl.SelectedChoice?.Value == 0 && challengeStatus.LiveValue == "Off" &&
            challengeSource.LiveValue == "None", "A fresh idle challenge must show Off and no owner.");
        challengeControl.SelectedChoice = challengeControl.Choices.Single(c => c.Value == 2);
        Check(challengeHost.Calls.Count == 0, "Choosing a challenge must wait for explicit Apply.");
        challengeControl.ApplyCommand.Execute(null);
        Check(challengeHost.Calls.Count == 1 && challengeHost.Calls[0].Command == 1501 && challengeHost.Calls[0].Arguments.SequenceEqual([2.0]),
            "A manual challenge sends only its selected mode, without Twitch ownership arguments.");
        ShowChallenge(ChallengeFrame(2, 1, 1, true, 0));
        Check(challengeControl.LiveValue == "Magic blocked" && challengeStatus.LiveValue == "Blocking commands" &&
            challengeSource.LiveValue == "Trainer", "A retained and effective manual challenge must show its actual mode and source.");
        ShowChallenge(ChallengeFrame(2, 1, 1, false, 6));
        Check(challengeStatus.LiveValue == "Paused · Base form required" && challengeControl.LiveValue == "Magic blocked",
            "Entering a Drive Form must show paused enforcement while preserving the retained challenge mode.");
        ShowChallenge(ChallengeFrame(2, 2, 1, false, 10, false));
        challengeControl.SelectedChoice = challengeControl.Choices.Single(c => c.Value == 0);
        Check(challengeStatus.LiveValue == "Restoring…" && challengeControl.IsAvailable && challengeControl.ApplyCommand.CanExecute(null),
            "Manual Off must remain available during cleanup, including while a scene is unavailable.");
        challengeControl.ApplyCommand.Execute(null);
        Check(challengeHost.Calls.Count == 2 && challengeHost.Calls[1].Arguments.SequenceEqual([0.0]), "Manual cleanup must send Off.");
        ShowChallenge(ChallengeFrame(3, 1, 2, true, 0));
        Check(!challengeControl.IsAvailable && !challengeControl.ApplyCommand.CanExecute(null) && challengeControl.LiveValue == "Items blocked" &&
            challengeSource.LiveValue == "Twitch reward" && challengeControl.Availability.Contains("Twitch live effects", StringComparison.Ordinal),
            "A Twitch-owned challenge needs a clear owner label and must lock the manual picker and Apply.");
        ShowChallenge(ChallengeFrame(3, 2, 2, false, 10, false));
        Check(!challengeControl.ApplyCommand.CanExecute(null) && challengeStatus.LiveValue == "Restoring…",
            "Twitch cleanup must not become a manual release opportunity.");
        foreach (var badFrame in new[] { ChallengeFrame() with { ProtocolVersion = 3 }, ChallengeFrame() with { Connected = false },
            ChallengeFrame() with { ErrorCode = 1 } })
        {
            ShowChallenge(badFrame);
            Check(challengeRows.All(f => f.LiveValue == "—") && !challengeControl.ApplyCommand.CanExecute(null),
                "An older, disconnected or failed bridge must not leave actionable challenge data.");
        }
        foreach (int slot in Enumerable.Range(501, 9))
        {
            var missing = ChallengeFrame(); missing.Valid[slot / 64] &= ~(1UL << (slot % 64)); ShowChallenge(missing);
            Check(challengeRows.All(f => f.LiveValue == "—") && !challengeControl.IsAvailable,
                "Missing challenge fields must hide the whole coherent status: " + slot);
        }
        var staleChallenge = ChallengeFrame(); staleChallenge.Values[GameplayState.PublicationTickSlot] = unchecked((uint)Environment.TickCount - 2000);
        ShowChallenge(staleChallenge);
        Check(challengeRows.All(f => f.LiveValue == "—") && !challengeControl.ApplyCommand.CanExecute(null), "Stale challenge data must clear the status and disable Apply.");
        var unknownChallenge = ChallengeFrame(); unknownChallenge.Values[509] = 12; ShowChallenge(unknownChallenge);
        Check(challengeRows.All(f => f.LiveValue == "—"), "An unknown challenge reason must not look like Off or effective enforcement.");
        Check(new[] { double.NaN, -1, 1.5, 4 }.All(v => FeatureFormatting.Format(challengeDefinition, v) == "Unknown"),
            "Unknown challenge modes must not be formatted as a known restriction.");

        // Switches apply as soon as they are flipped and snap back when the game rejects them.
        var toggle = features.First(f => f.IsToggle && f.Definition.ValueSlot >= 0 && !f.Definition.RequiresScene);
        int toggleSlot = toggle.Definition.ValueSlot, toggleCapability = toggle.Definition.CapabilitySlot;
        var toggleSnapshot = new TrainerSnapshot { Connected = true, Status = 1 };
        toggleSnapshot.Supported[toggleCapability / 64] |= 1UL << (toggleCapability % 64);
        toggleSnapshot.Valid[toggleSlot / 64] |= 1UL << (toggleSlot % 64);
        toggle.Update(toggleSnapshot);
        Check(toggle.IsAvailable && toggle.CanToggle && !toggle.ToggleValue, "The test switch must start available and off.");
        toggle.ToggleValue = true;
        Check(host.Calls.Count == 1 && host.Calls[0].Command == toggle.Definition.CommandId && host.Calls[0].Arguments.SequenceEqual([1.0]), "Flipping a switch must send exactly one command with value 1.");
        host.Fail = true;
        toggleSnapshot.Values[toggleSlot] = 1; toggle.Update(toggleSnapshot);
        toggle.ToggleValue = false;
        Check(errors.Count == 1 && host.Calls.Count == 2, "A rejected switch must report one error.");
        toggle.Update(toggleSnapshot);
        Check(toggle.ToggleValue, "A rejected switch must return to the game's state on the next snapshot.");
        host.Fail = false; errors.Clear();
        host.Busy = true; toggle.Update(toggleSnapshot);
        Check(!toggle.CanToggle && !toggle.ApplyCommand.CanExecute(null), "Switches lock while the trainer is busy.");
        host.Busy = false; toggle.Update(toggleSnapshot);

        // Number inputs keep a typed value until it is applied.
        var number = features.First(f => f.IsNumber && f.Definition.ValueSlot >= 0 && !f.HasArguments);
        number.ValueText = "12345";
        var numberSnapshot = new TrainerSnapshot { Connected = true, Status = 1, SceneReady = true };
        int numberSlot = number.Definition.ValueSlot; numberSnapshot.Valid[numberSlot / 64] |= 1UL << (numberSlot % 64); numberSnapshot.Values[numberSlot] = 7;
        number.Update(numberSnapshot);
        Check(number.ValueText == "12345" && number.LiveValue.StartsWith('7'), "A typed value must survive live updates until applied.");

        // Profile review: numbers keep the loaded value; switches keep mirroring the game; applying resumes mirroring.
        int callsBeforeReview = host.Calls.Count;
        toggle.Update(toggleSnapshot); bool liveSwitch = toggle.ToggleValue;
        toggle.SetInput(liveSwitch ? 0 : 1);
        Check(toggle.ToggleValue == liveSwitch && host.Calls.Count == callsBeforeReview, "Reviewing a profile must neither flip nor send a switch.");
        number.SetInput(42); number.Update(numberSnapshot);
        Check(number.ValueText == "42", "A reviewed profile value must survive live updates until applied.");
        number.MarkApplied(); number.Update(numberSnapshot);
        Check(number.ValueText == "7", "An applied profile value must resume mirroring the game.");

        // Search spans every section.
        var locations = sections.SelectMany(s => s.Tabs.SelectMany(t => t.Groups.Select(g => (g.Title, Location: s.Title + " › " + t.Title))))
            .ToDictionary(x => x.Title, x => x.Location);
        var search = new SearchResultsVm("hp", features.Where(f => f.Matches("hp")).ToArray(), locations, 150);
        Check(search.Count > 3 && search.Groups.All(g => g.ShowTitle) && search.Groups.Any(g => g.Controls.Any(f => f.Id == "player.hp")), "Search must find HP controls across sections.");
        Check(new SearchResultsVm("___nothing___", [], locations, 150).IsEmpty, "An empty search needs an empty state.");

        // Render every tab with the real templates and verify the controls each row shows.
        host.Favorites.Add(features[0].Id);
        var fullSnapshot = new TrainerSnapshot { Connected = true, Status = 1, SceneReady = true };
        foreach (var feature in features)
        {
            int capability = feature.Definition.CapabilitySlot, value = feature.Definition.ValueSlot;
            if (capability >= 0) fullSnapshot.Supported[capability / 64] |= 1UL << (capability % 64);
            if (value >= 0) fullSnapshot.Valid[value / 64] |= 1UL << (value % 64);
            feature.RefreshPresentation(); feature.Update(fullSnapshot);
        }
        foreach (var feature in features.Where(f => f.Id.StartsWith("combat.command_challenge", StringComparison.Ordinal)))
            feature.Update(ChallengeFrame(2, 1, 2, false, 4));
        var groupTemplate = (DataTemplate)app.Resources["FeatureGroupTemplate"];
        var renders = new List<object>();
        foreach (var descriptions in new[] { false, true })
        {
            host.ShowDescriptions = descriptions;
            foreach (var feature in features) feature.RefreshPresentation();
            foreach (var section in sections)
                foreach (var tab in section.Tabs)
                {
                    if (descriptions && !ReferenceEquals(tab, sections[0].Tabs[0])) continue; // One detailed render is enough.
                    var items = new ItemsControl { ItemsSource = tab.Groups, ItemTemplate = groupTemplate };
                    var root = new Border { Background = (Brush)app.Resources["BackgroundBrush"], Padding = new Thickness(24), Child = items };
                    root.SetValue(TextElement.ForegroundProperty, app.Resources["TextBrush"]);
                    root.SetValue(TextElement.FontFamilyProperty, new FontFamily("Segoe UI")); root.SetValue(TextElement.FontSizeProperty, 13.5);
                    double height = Layout(root, 1000);
                    Check(height > 60 && height < 12000, "Invalid tab height: " + section.Title + " › " + tab.Title);
                    var all = Descendants<FrameworkElement>(root).ToArray();
                    foreach (var feature in tab.Groups.SelectMany(g => g.Controls.Concat(g.Readouts)))
                    {
                        var mine = all.Where(e => ReferenceEquals(e.DataContext, feature)).ToArray();
                        var texts = mine.OfType<TextBlock>().ToArray();
                        Check(texts.Any(t => t.Name == "FeatureName" && t.Text == feature.Name), "A feature lost its name: " + feature.Name);
                        Check(texts.Any(t => t.Name == "FeatureLiveValue" && t.Text == feature.LiveValue) || !feature.ShowLiveValue && feature.IsEditable,
                            "A feature lost its live value: " + feature.Name);
                        var description = texts.Single(t => t.Name == "FeatureDescription");
                        Check(description.Text == feature.Description && description.Visibility == (descriptions ? Visibility.Visible : Visibility.Collapsed),
                            "Descriptions must follow the Descriptions switch: " + feature.Name);
                        var buttons = mine.OfType<Button>().Where(b => b.Visibility == Visibility.Visible).ToArray();
                        Check(buttons.Count(b => ReferenceEquals(b.Command, feature.ToggleFavoriteCommand)) == 1, "Every feature needs one pin button: " + feature.Name);
                        Check(buttons.Count(b => ReferenceEquals(b.Command, feature.ApplyCommand)) == (feature.ShowApplyButton ? 1 : 0),
                            (feature.IsReadOnly ? "Readouts must have no action button: " : "Controls need exactly one apply button: ") + feature.Name);
                        Check(mine.OfType<CheckBox>().Count(c => c.Visibility == Visibility.Visible) == (feature.IsToggle ? 1 : 0), "Only switches show a toggle: " + feature.Name);
                        if (feature.Id == "combat.command_challenge")
                            Check(mine.OfType<ComboBox>().Count(c => c.Visibility == Visibility.Visible && !c.IsEnabled && c.Items.Count == 4) == 1,
                                "The rendered Twitch-owned challenge must have one disabled four-mode picker.");
                        if (feature.Id == "combat.command_challenge_status")
                            Check(texts.Single(t => t.Name == "FeatureLiveValue") is { Text: "Paused · Waiting for a playable scene", TextWrapping: TextWrapping.Wrap,
                                TextTrimming: TextTrimming.None }, "The full paused reason must wrap visibly instead of being truncated.");
                        if (feature.HasArguments)
                            Check(all.Count(e => e is TextBlock t && feature.Arguments.Any(a => ReferenceEquals(t.DataContext, a) && t.Text == a.Name)) == feature.Arguments.Count,
                                "Every command argument needs a labelled input: " + feature.Name);
                    }
                    var bitmap = new RenderTargetBitmap(1000, (int)height, 96, 96, PixelFormats.Pbgra32); bitmap.Render(root);
                    var pixels = new byte[bitmap.PixelWidth * bitmap.PixelHeight * 4]; bitmap.CopyPixels(pixels, bitmap.PixelWidth * 4, 0);
                    int bright = 0; for (int i = 0; i < pixels.Length; i += 4) if (pixels[i] > 240 && pixels[i + 1] > 240 && pixels[i + 2] > 240) ++bright;
                    Check(bright < bitmap.PixelWidth * bitmap.PixelHeight * .02, "Unexpected white background: " + section.Title + " › " + tab.Title);
                    string name = Slug(section.Title) + "-" + Slug(tab.Title) + (descriptions ? "-descriptions" : "") + ".png";
                    var encoder = new PngBitmapEncoder(); encoder.Frames.Add(BitmapFrame.Create(bitmap));
                    using (var file = File.Create(Path.Combine(output, name))) encoder.Save(file);
                    renders.Add(new { section = section.Title, tab = tab.Title, width = 1000, height, file = name });
                }
        }
        Check(features[0].IsFavorite && !features[1].IsFavorite, "Pin state must come from the host.");

        foreach (var feature in features)
        {
            feature.Update(TrainerSnapshot.Disconnected);
            Check(feature.LiveValue == "—" && !feature.ApplyCommand.CanExecute(null) && !feature.CanToggle, "Disconnect retained a live value or action: " + feature.Name);
        }

        // Adaptive columns follow the available width.
        var grid = new AdaptiveGrid { MinColumnWidth = 320, MaxColumns = 3 };
        for (int i = 0; i < 5; i++) grid.Children.Add(new Border { Height = 20 });
        grid.Measure(new Size(1000, double.PositiveInfinity)); Check(grid.DesiredSize.Height == 40, "Five tiles at 1000 px need two rows of three.");
        grid.Measure(new Size(500, double.PositiveInfinity)); Check(grid.DesiredSize.Height == 100, "Five tiles at 500 px need one column.");

        // Preferences survive a round trip and a damaged file falls back to defaults.
        string settingsPath = Path.Combine(output, "settings.json");
        var settings = new UserSettings { ShowDescriptions = true, SaveFolder = "C:\\Saves", Favorites = ["a", "b", "a"] };
        settings.Save(settingsPath);
        var loaded = UserSettings.Load(settingsPath);
        Check(loaded.ShowDescriptions && loaded.SaveFolder == "C:\\Saves" && loaded.Favorites.SequenceEqual(["a", "b"]), "Preferences must round-trip without duplicates.");
        File.WriteAllText(settingsPath, "{\"Version\":1,\"Favorites\":null}");
        Check(UserSettings.Load(settingsPath).Favorites.Count == 0, "A null favorites list must load as empty instead of crashing.");
        File.WriteAllText(settingsPath, "{ not json");
        Check(UserSettings.Load(settingsPath).Favorites.SequenceEqual(UserSettings.DefaultFavorites), "A damaged preferences file must fall back to defaults.");

        return new { success = true, checks, features = features.Length, sections = sections.Count, tabs = sections.Sum(s => s.Tabs.Count), renders,
            source = "Compiled FeatureGroupTemplate, navigation layout and embedded catalog; synthetic snapshots only" };
    }

    private static string Slug(string value) => new string(value.ToLowerInvariant().Select(c => char.IsLetterOrDigit(c) ? c : '-').ToArray()).Trim('-');

    private static double Layout(FrameworkElement element, double width)
    {
        double previous = -1;
        for (int pass = 0; pass < 10; ++pass)
        {
            element.Dispatcher.Invoke(() => { }, DispatcherPriority.ApplicationIdle);
            element.Measure(new Size(width, double.PositiveInfinity));
            double height = Math.Ceiling(element.DesiredSize.Height);
            element.Arrange(new Rect(0, 0, width, height)); element.UpdateLayout();
            if (height == previous && element.IsMeasureValid && element.IsArrangeValid) return height;
            previous = height;
        }
        throw new InvalidDataException("Feature layout did not stabilize.");
    }

    private static IEnumerable<T> Descendants<T>(DependencyObject root) where T : DependencyObject
    {
        for (int i = 0; i < VisualTreeHelper.GetChildrenCount(root); ++i)
        {
            var child = VisualTreeHelper.GetChild(root, i);
            if (child is T match) yield return match;
            foreach (var descendant in Descendants<T>(child)) yield return descendant;
        }
    }
}
