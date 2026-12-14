using System.IO;
using System.Text;
using System.Reflection;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using KH2Trainer;
using KH2Trainer.Core;
using KH2Trainer.Twitch;

internal static class ExpansionUiChecks
{
    private sealed class AdapterHost : ITwitchHost
    {
        public string UserFolder => "";
        public IReadOnlyList<FeatureDefinition> Catalog => [];
        public bool IsConnected { get; set; } = true;
        public TrainerSnapshot Snapshot { get; set; } = TrainerSnapshot.Disconnected;
        public int Reads { get; private set; }
        public Action? OnExecute { get; set; }
        public bool FailExecute { get; set; }
        public TrainerSnapshot ReadGameSnapshot() { ++Reads; return Snapshot; }
        public Task Execute(int command, IReadOnlyList<double> arguments, string label)
        { OnExecute?.Invoke(); return FailExecute ? Task.FromException(new IOException("Uncertain fixture ACK")) : Task.CompletedTask; }
        public void Log(string message) { }
        public void Notify(string message, bool isError) { }
    }
    private sealed class Host : IFeatureHost
    {
        public bool Busy { get; set; }
        public bool ShowDescriptions => true;
        public bool Fail { get; set; }
        public List<(int Command, double[] Arguments)> Calls { get; } = [];
        public bool IsFavorite(string id) => false;
        public void ToggleFavorite(FeatureVm feature) { }
        public Task Execute(int command, IReadOnlyList<double> arguments, string label)
        {
            Calls.Add((command, arguments.ToArray()));
            return Fail ? Task.FromException(new IOException("Synthetic uncertain acknowledgement")) : Task.CompletedTask;
        }
    }
    private static void Set(TrainerSnapshot s, int slot, double value)
    {
        s.Values[slot] = value; s.Valid[slot / 64] |= 1UL << (slot % 64); s.Supported[slot / 64] |= 1UL << (slot % 64);
    }
    public static object Run(string output, Application app)
    {
        Directory.CreateDirectory(output);
        using var stream = typeof(FeatureVm).Assembly.GetManifestResourceStream("KH2Trainer.Data.features.json")!;
        var catalog = FeatureCatalog.Load(stream);
        var host = new Host(); var errors = new List<Exception>(); AsyncCommand.ReportError = errors.Add;
        var features = catalog.Where(f => f.CapabilitySlot is >= 520 and <= 715)
            .Select(f => new FeatureVm(f, host, new Dictionary<string, IReadOnlyList<FeatureChoice>>())).ToArray();
        FeatureVm Feature(string id) => features.Single(f => f.Id == id);
        int checks = 0; void Check(bool ok, string message) { ++checks; if (!ok) throw new InvalidDataException(message); }
        TrainerSnapshot Frame()
        {
            var s = new TrainerSnapshot { Connected = true, ProtocolVersion = BridgeProtocol.Version, Status = 1, SceneReady = true };
            foreach (var f in features) { Set(s, f.Definition.CapabilitySlot, 0); if (f.Definition.ValueSlot >= 0) Set(s, f.Definition.ValueSlot, 0); }
            Set(s, 463, unchecked((uint)Environment.TickCount)); Set(s, 51, 0);
            Set(s, 506, 0x12345678); Set(s, 507, 0xABCD1234); Set(s, 536, 0x12345678); Set(s, 537, 0xABCD1234);
            Set(s, 660, 0x12345678); Set(s, 661, 0xABCD1234);
            foreach (int slot in new[] { 652, 653, 654, 655, 656, 659 }) Set(s, slot, 0);
            foreach (int slot in new[] { 534, 539, 543, 608, 609, 610, 611, 612, 613, 634, 635, 636, 637, 638, 639 }) Set(s, slot, 0);
            foreach (int slot in new[] { 525, 526, 527, 528, 529, 566, 567, 569, 570, 578 }) Set(s, slot, 0);
            foreach (int slot in new[] { 532, 541, 572, 573, 575, 576, 577, 604, 605, 606, 633, 658 }) Set(s, slot, 1);
            foreach (int slot in Enumerable.Range(682, 34).Where(n => n != 686)) Set(s, slot, 0);
            Set(s, 683, 1); Set(s, 714, 0x12345678); Set(s, 715, 0xABCD1234);
            for (int slot = 615; slot <= 630; ++slot) Set(s, slot, 0);
            return s;
        }
        void UpdateAll(TrainerSnapshot frame) { foreach (var f in features) f.Update(frame); }
        var sections = CategoryLayout.Build(features);
        var placed = sections.SelectMany(s => s.Tabs).SelectMany(t => t.Groups).SelectMany(g => g.Controls.Concat(g.Readouts)).ToArray();
        Check(features.Length >= 40 && sections.All(s => s.Key != "more") && placed.Length == features.Length && placed.Distinct().Count() == features.Length,
            "Every expansion entry must be embedded and mapped exactly once into a named navigation category.");
        Check(features.All(f => f.Arguments.All(a => !a.Name.Contains("nonce", StringComparison.OrdinalIgnoreCase) &&
            !a.Name.Contains("serial", StringComparison.OrdinalIgnoreCase))), "Transport ownership fields must never become user inputs.");
        Check(catalog.Single(f => f.Id == "camera.follow_distance").CapabilitySlot == 247 && Feature("camera.follow_preset").Definition.CommandId == 1522,
            "The existing follow-distance readout is retained and the new action has a unique ID.");
        var summon = Feature("combat.summon");
        Check(summon.Arguments.Single().Choices.Select(c => c.Label).Any(x => x.Contains("Chicken Little")) &&
            summon.Arguments.Single().Choices.Select(c => c.Label).Any(x => x.Contains("Genie")) &&
            Feature("combat.limit").Arguments.Single().Choices.Count == 16, "Summon and Limit choices use names with an automatic choice.");

        var cancel = Feature("combat.cancel_request"); var manual = Frame();
        Set(manual, 566, 3); Set(manual, 567, 1); Set(manual, 570, uint.MaxValue); Set(manual, 578, 3);
        cancel.Update(manual); Check(cancel.IsAvailable && cancel.ApplyCommand.CanExecute(null), "A fresh manual request exposes cancellation.");
        cancel.ApplyCommand.Execute(null);
        Check(host.Calls.Count == 1 && host.Calls[0].Command == 1565 && host.Calls[0].Arguments.SequenceEqual([0d, (double)uint.MaxValue]),
            "Manual cancellation sends exactly nonce0 plus the observed request serial.");
        Set(manual, 569, 77); cancel.Update(manual);
        Check(!cancel.IsAvailable && !cancel.ApplyCommand.CanExecute(null) && cancel.Availability.Contains("Twitch"), "A Twitch-owned request cannot be cancelled through the manual control.");
        Set(manual, 569, 0); Set(manual, 578, 4); cancel.Update(manual);
        Check(!cancel.IsAvailable, "An inconsistent receipt cannot become a manual release opportunity.");
        var stale = Frame(); Set(stale, 566, 1); Set(stale, 567, 1); Set(stale, 570, 1); Set(stale, 578, 1);
        Set(stale, 463, unchecked((uint)Environment.TickCount - 2000)); cancel.Update(stale);
        Check(!cancel.IsAvailable, "Stale cancellation identity is not actionable.");
        var impulseCancel = Feature("target.impulse_cancel"); var impulse = Frame();
        Set(impulse, 634, 12); Set(impulse, 635, 1); Set(impulse, 639, 0); impulseCancel.Update(impulse);
        Check(impulseCancel.IsAvailable && impulseCancel.ApplyCommand.CanExecute(null), "A pending manual target impulse offers cancellation.");
        int beforeImpulseCancel = host.Calls.Count; impulseCancel.ApplyCommand.Execute(null);
        Check(host.Calls.Count == beforeImpulseCancel + 1 && host.Calls[^1].Command == 1640 && host.Calls[^1].Arguments.SequenceEqual([0d]),
            "Manual impulse cancellation sends only its manual nonce0.");
        Set(impulse, 639, 999); impulseCancel.Update(impulse);
        Check(!impulseCancel.IsAvailable && impulseCancel.Availability.Contains("Twitch"), "Manual impulse cancellation cannot stop a Twitch-owned request.");
        Set(impulse, 639, 0); Set(impulse, 635, 2); impulseCancel.Update(impulse);
        Check(!impulseCancel.IsAvailable, "An already consumed impulse is not presented as cancellable.");

        var orbit = Feature("camera.orbit"); var stop = Feature("camera.orbit_stop");
        var step = Feature("camera.orbit_step"); var dolly = Feature("camera.dolly_step"); var follow = Feature("camera.follow_preset");
        var camera = Frame(); UpdateAll(camera);
        Check(orbit.IsAvailable && follow.IsAvailable && !step.IsAvailable && !dolly.IsAvailable && !stop.IsAvailable,
            "Normal camera offers a new orbit or follow preset; held-camera operations wait.");
        Set(camera, 51, 1); UpdateAll(camera);
        Check(!orbit.IsAvailable && !follow.IsAvailable && step.IsAvailable && dolly.IsAvailable, "Held camera exposes step/dolly and blocks another owner.");
        camera.Valid[51 / 64] &= ~(1UL << (51 % 64)); UpdateAll(camera);
        Check(!orbit.IsAvailable && !follow.IsAvailable && !step.IsAvailable && !dolly.IsAvailable, "Missing camera-held observation does not look like normal camera.");
        camera = Frame(); Set(camera, 51, 1); Set(camera, 525, 1); Set(camera, 526, 3); Set(camera, 529, 1); UpdateAll(camera);
        Check(stop.IsAvailable && !orbit.IsAvailable && !step.IsAvailable && !dolly.IsAvailable && !follow.IsAvailable,
            "A manual orbit owns its camera until explicitly stopped.");
        Set(camera, 527, 88); Set(camera, 529, 2); UpdateAll(camera);
        Check(!stop.IsAvailable && stop.Availability.Contains("Twitch"), "Twitch orbit is stopped through its owning live effect.");
        camera = Frame(); camera.Valid[536 / 64] &= ~(1UL << (536 % 64)); UpdateAll(camera);
        Check(!orbit.IsAvailable && !follow.IsAvailable && !step.IsAvailable && !dolly.IsAvailable, "Unavailable orbit identity never admits camera mutations.");

        var spin = Feature("screen.spin"); var spinStop = Feature("screen.spin_stop"); var spinFrame = Frame(); UpdateAll(spinFrame);
        Check(spin.IsAvailable && !spinStop.IsAvailable, "A fresh idle screen compositor offers spin but no manual stop.");
        int beforeSpin = host.Calls.Count; spin.ApplyCommand.Execute(null);
        Check(host.Calls.Count == beforeSpin + 1 && host.Calls[^1].Command == 1650 && host.Calls[^1].Arguments.SequenceEqual([25d, 10d]),
            "Manual screen spin sends only named speed and duration inputs.");
        Set(spinFrame, 652, 1); Set(spinFrame, 653, 8); Set(spinFrame, 656, 1); Set(spinFrame, 658, 0); UpdateAll(spinFrame);
        Check(!spin.IsAvailable && spinStop.IsAvailable, "A manual screen spin blocks reacquisition and exposes its stop action.");
        beforeSpin = host.Calls.Count; spinStop.ApplyCommand.Execute(null);
        Check(host.Calls.Count == beforeSpin + 1 && host.Calls[^1].Command == 1651 && host.Calls[^1].Arguments.Count() == 0,
            "Manual screen stop carries no foreign owner token.");
        Set(spinFrame, 654, 99); Set(spinFrame, 656, 2); UpdateAll(spinFrame);
        Check(!spin.IsAvailable && !spinStop.IsAvailable && spinStop.Availability.Contains("Twitch"), "A Twitch screen spin cannot be stopped through the manual control.");
        spinFrame = Frame(); spinFrame.Valid[660 / 64] &= ~(1UL << (660 % 64)); UpdateAll(spinFrame);
        Check(!spin.IsAvailable && !spinStop.IsAvailable, "Missing screen bridge identity blocks both actions.");
        spinFrame = Frame(); Set(spinFrame, 463, unchecked((uint)Environment.TickCount - 2000)); UpdateAll(spinFrame);
        Check(!spin.IsAvailable && !spinStop.IsAvailable, "Stale screen ownership cannot admit a new action.");

        var reinforcement = Feature("combat.reinforcements"); var dismiss = Feature("combat.reinforcements_stop");
        var reinforceFrame = Frame(); UpdateAll(reinforceFrame);
        Check(reinforcement.IsAvailable && !dismiss.IsAvailable, "Idle reinforcement slot offers a spawn without a manual dismissal.");
        int beforeReinforce = host.Calls.Count; reinforcement.ApplyCommand.Execute(null);
        Check(host.Calls.Count == beforeReinforce + 1 && host.Calls[^1].Command == 1680 && host.Calls[^1].Arguments.SequenceEqual([30d]),
            "Manual reinforcement action exposes only duration, never enemy IDs or ownership tokens.");
        Set(reinforceFrame, 682, 1); Set(reinforceFrame, 684, 1); Set(reinforceFrame, 685, 2); Set(reinforceFrame, 689, 1);
        Set(reinforceFrame, 690, 2); Set(reinforceFrame, 693, 30); Set(reinforceFrame, 694, 301); Set(reinforceFrame, 695, 1); UpdateAll(reinforceFrame);
        Check(reinforcement.IsAvailable && dismiss.IsAvailable, "One manual lease can be dismissed while another slot remains available.");
        beforeReinforce = host.Calls.Count; dismiss.ApplyCommand.Execute(null);
        Check(host.Calls.Count == beforeReinforce + 1 && host.Calls[^1].Command == 1681 && host.Calls[^1].Arguments.Length == 0,
            "Manual dismissal uses native zero-owner scope only.");
        Set(reinforceFrame, 689, 0); Set(reinforceFrame, 691, 77); UpdateAll(reinforceFrame);
        Check(!dismiss.IsAvailable && dismiss.Availability.Contains("Twitch"), "Manual dismissal cannot release a Twitch reinforcement.");
        Set(reinforceFrame, 689, 1); Set(reinforceFrame, 691, 0); Set(reinforceFrame, 690, 3); Set(reinforceFrame, 693, 0); Set(reinforceFrame, 688, 1); UpdateAll(reinforceFrame);
        Check(dismiss.IsAvailable, "A departing manual reinforcement remains owned and can be observed until cleanup finishes.");
        reinforceFrame = Frame(); reinforceFrame.Valid[714 / 64] &= ~(1UL << (714 % 64)); UpdateAll(reinforceFrame);
        Check(!reinforcement.IsAvailable && !dismiss.IsAvailable, "Missing reinforcement identity blocks both manual actions.");
        Check(FeatureFormatting.Format(Feature("combat.reinforcements_result").Definition, 2) == "Initialized" &&
            FeatureFormatting.Format(Feature("combat.reinforcements_result").Definition, double.NaN) == "Unknown",
            "Reinforcement receipt distinguishes initialization and malformed values.");
        var adapterHost = new AdapterHost { Snapshot = Frame() };
        var adapterType = typeof(TwitchVm).Assembly.GetType("KH2Trainer.TrainerGameControl", throwOnError: true)!;
        var adapter = (IGameControl)Activator.CreateInstance(adapterType, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic,
            binder: null, args: [adapterHost], culture: null)!;
        var idleReinforcement = adapter.Reinforcements;
        Check(idleReinforcement is { Available: true, Count: 0, Ready: true } && idleReinforcement.BridgeInstance == 0xABCD123412345678UL && adapterHost.Reads == 1,
            "Actual Twitch adapter decodes the complete reinforcement identity from one coherent publication.");
        adapterHost.OnExecute = () => { var s = Frame(); Set(s, 682, 1); Set(s, 684, 1); Set(s, 685, 2); Set(s, 690, 2);
            Set(s, 691, uint.MaxValue); Set(s, 692, 0xF1234567); Set(s, 693, 30); Set(s, 694, 303); Set(s, 695, uint.MaxValue); Set(s, 696, 0xE1234567); adapterHost.Snapshot = s; };
        adapterHost.FailExecute = true;
        try { adapter.ExecuteAsync(1680, [30], "fixture").GetAwaiter().GetResult(); } catch (IOException) { }
        var appliedReinforcement = adapter.Reinforcements;
        Check(appliedReinforcement.Available && appliedReinforcement.Find(0xF1234567FFFFFFFFUL) is { State: 2, Generation: 0xE1234567FFFFFFFFUL } && adapterHost.Reads == 2,
            "Actual Twitch adapter refreshes after uncertain ACK and preserves full owner/generation halves.");
        adapterHost.IsConnected = false;
        Check(!adapter.Reinforcements.Available && adapterHost.Reads == 2, "Disconnected Twitch host cannot retain reinforcement ownership from cache.");

        foreach (var (id, readySlot) in new[] { ("mission.combo.add",532), ("mission.combo.reset",532), ("gummi.turbulence",541),
            ("combat.summon",572), ("combat.limit",573), ("combat.reaction",575), ("combat.distract",576), ("combat.cancel_attack",577),
            ("screen.whiteout",604), ("screen.blackout",604), ("screen.spin",658), ("sound.play",605), ("target.replay_action",606), ("target.push",633), ("target.pull",633), ("combat.reinforcements",683) })
        {
            var f = Feature(id); var s = Frame(); f.Update(s); Check(f.IsAvailable, "Ready expansion action is usable: " + id);
            Set(s, readySlot, 0); f.Update(s); Check(!f.IsAvailable && !f.ApplyCommand.CanExecute(null), "Native readiness0 blocks action: " + id);
            Set(s, readySlot, double.NaN); f.Update(s); Check(!f.IsAvailable, "Nonfinite readiness is unavailable: " + id);
            s = Frame(); s.Valid[readySlot / 64] &= ~(1UL << (readySlot % 64)); f.Update(s); Check(!f.IsAvailable, "Missing readiness blocks action: " + id);
        }
        foreach (string id in new[] { "combat.summon", "combat.limit", "combat.reaction", "combat.distract", "combat.cancel_attack" })
        {
            var s = Frame(); Set(s, 566, 1); Feature(id).Update(s);
            Check(!Feature(id).IsAvailable, "One pending native action blocks another combat click: " + id);
        }
        var ready = Frame(); summon.Update(ready); int calls = host.Calls.Count;
        summon.Arguments.Single().SelectedChoice = summon.Arguments.Single().Choices.Single(c => c.Value == 2);
        summon.ApplyCommand.Execute(null);
        Check(host.Calls.Count == calls + 1 && host.Calls[^1].Command == 1560 && host.Calls[^1].Arguments.SequenceEqual([2d]),
            "Named Genie selection emits one manual request with no owner or arbitrary command ID.");
        host.Fail = true; summon.ApplyCommand.Execute(null); summon.Update(Frame()); host.Fail = false;
        Check(host.Calls.Count == calls + 2 && errors.Count == 1, "Uncertain native request acknowledgement is reported once without snapshot retries.");

        foreach (var (id, value, labels) in new[] { ("combat.request_summons", 15d, new[] { "Chicken Little", "Genie", "Stitch", "Peter Pan" }),
            ("combat.request_limits", 32767d, new[] { "Auron", "Goofy A", "Donald B", "Riku", "Solo Trinity" }),
            ("combat.request_allies", 3d, new[] { "First ally", "Second ally" }) })
        {
            var definition = Feature(id).Definition; var text = FeatureFormatting.Format(definition, value);
            Check(labels.All(text.Contains) && FeatureFormatting.Format(definition, 0) == "None", "Availability bit masks display names: " + id);
            foreach (double bad in new[] { -1, .5, double.NaN, value + 1 })
                Check(FeatureFormatting.Format(definition, bad) == "Unknown", "Malformed availability masks are not invented selections: " + id);
        }
        var name = Feature("target.action_name");
        void Name(TrainerSnapshot s, string value, bool terminate = true)
        {
            var bytes = new byte[64]; if (!terminate) Array.Fill(bytes, (byte)'x'); Encoding.ASCII.GetBytes(value).CopyTo(bytes, 0);
            for (int i = 0; i < 16; ++i) Set(s, 615 + i, BitConverter.ToUInt32(bytes, 4 * i));
        }
        var named = Frame(); Name(named, "attack_rapid"); name.Update(named); Check(name.LiveValue == "attack_rapid", "Current registered action is decoded from native ASCII words.");
        Name(named, new string('a', 63)); name.Update(named); Check(name.LiveValue.Length == 63, "Maximum terminated63-byte action name is retained.");
        Name(named, "", false); name.Update(named); Check(name.LiveValue == "—", "Unterminated native action names are not displayed.");
        foreach (uint bad in new[] { 0u, 0x80u, 0x1Fu }) { Name(named, "attack"); Set(named, 615, bad); name.Update(named); Check(name.LiveValue == "—", "Empty or nonprintable action name is unavailable."); }
        Name(named, "attack"); named.Valid[616 / 64] &= ~(1UL << (616 % 64)); name.Update(named); Check(name.LiveValue == "—", "Missing action-name word clears stale text.");
        Name(named, "attack"); Set(named, 463, unchecked((uint)Environment.TickCount - 2000)); name.Update(named); Check(name.LiveValue == "—", "Stale action text is hidden.");

        var renderFrame = Frame(); Set(renderFrame, 572, 15); Set(renderFrame, 573, 32767); Set(renderFrame, 576, 3); Set(renderFrame, 605, 320); Name(renderFrame, "attack_rapid");
        UpdateAll(renderFrame);
        var renders = new List<string>();
        foreach (var section in sections) foreach (var tab in section.Tabs)
        {
            var items = new ItemsControl { ItemsSource = tab.Groups, ItemTemplate = (DataTemplate)app.Resources["FeatureGroupTemplate"] };
            var panel = new Border { Background = (Brush)app.Resources["BackgroundBrush"], Padding = new Thickness(24), Child = items };
            panel.SetValue(TextElement.ForegroundProperty, app.Resources["TextBrush"]); panel.SetValue(TextElement.FontFamilyProperty, new FontFamily("Segoe UI")); panel.SetValue(TextElement.FontSizeProperty, 13.5);
            double height = 0, previous = -1; bool stable = false;
            for (int pass = 0; pass < 10; ++pass)
            {
                panel.Dispatcher.Invoke(() => { }, DispatcherPriority.ApplicationIdle); panel.Measure(new Size(1000, double.PositiveInfinity)); height = Math.Ceiling(panel.DesiredSize.Height);
                panel.Arrange(new Rect(0, 0, 1000, height)); panel.UpdateLayout();
                if (height == previous && panel.IsMeasureValid && panel.IsArrangeValid) { stable = true; break; } previous = height;
            }
            Check(stable && height > 60 && height < 12000, "Expansion layout stabilizes: " + tab.Title);
            foreach (var f in tab.Groups.SelectMany(g => g.Readouts).Where(f => f.Id is "combat.request_summons" or "combat.request_limits" or "target.action_name"))
            {
                var label = Descendants(panel).OfType<TextBlock>().Single(t => t.Name == "FeatureLiveValue" && ReferenceEquals(t.DataContext, f));
                Check(label.Text == f.LiveValue && label.TextWrapping == TextWrapping.Wrap && label.TextTrimming == TextTrimming.None,
                    "Named availability and action strings remain fully visible without ellipses: " + f.Id);
            }
            var bitmap = new RenderTargetBitmap(1000, (int)height, 96, 96, PixelFormats.Pbgra32); bitmap.Render(panel);
            var pixels = new byte[bitmap.PixelWidth * bitmap.PixelHeight * 4]; bitmap.CopyPixels(pixels, bitmap.PixelWidth * 4, 0);
            int bright = 0; for (int i = 0; i < pixels.Length; i += 4) if (pixels[i] > 240 && pixels[i + 1] > 240 && pixels[i + 2] > 240) ++bright;
            Check(bright < bitmap.PixelWidth * bitmap.PixelHeight * .02, "Expansion page preserves the dark background: " + tab.Title);
            string fileName = section.Key + "-" + string.Concat(tab.Title.ToLowerInvariant().Select(c => char.IsLetterOrDigit(c) ? c : '-')) + ".png";
            var encoder = new PngBitmapEncoder(); encoder.Frames.Add(BitmapFrame.Create(bitmap)); using (var file = File.Create(Path.Combine(output, fileName))) encoder.Save(file); renders.Add(fileName);
        }
        return new { success = true, checks, features = features.Length, renders, gameAccess = false,
            scope = "Actual FeatureVm, embedded catalog and templates with synthetic native request/camera/availability/name snapshots. No visible window or game process." };
    }
    private static IEnumerable<DependencyObject> Descendants(DependencyObject parent)
    {
        for (int i = 0; i < VisualTreeHelper.GetChildrenCount(parent); ++i)
        {
            var child = VisualTreeHelper.GetChild(parent, i); yield return child;
            foreach (var nested in Descendants(child)) yield return nested;
        }
    }
}
