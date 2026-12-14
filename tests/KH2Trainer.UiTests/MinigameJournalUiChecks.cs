using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using KH2Trainer;
using KH2Trainer.Core;

internal static class MinigameJournalUiChecks
{
    public static object Run()
    {
        int count=0;
        void Check(bool ok,string name){++count;if(!ok)throw new InvalidDataException(name);}
        var vm=new MinigameJournalVm {Language=0};
        var snapshot=new TrainerSnapshot {Connected=true,Status=1,ProtocolVersion=BridgeProtocol.Version,SceneReady=true};
        void Set(int slot,double value)
        {
            snapshot.Values[slot]=value;snapshot.Valid[slot/64]|=1UL<<(slot%64);snapshot.Supported[slot/64]|=1UL<<(slot%64);
        }
        Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount));
        var view=new MinigameJournalView{DataContext=vm,Width=550};
        void Layout(){view.Measure(new Size(550,750));view.Arrange(new Rect(0,0,550,view.DesiredSize.Height));view.UpdateLayout();}
        IEnumerable<DependencyObject> Descendants(DependencyObject parent)
        {
            for(int i=0;i<VisualTreeHelper.GetChildrenCount(parent);++i){
                var child=VisualTreeHelper.GetChild(parent,i);yield return child;foreach(var sub in Descendants(child))yield return sub;
            }
        }
        Layout();var boxes=Descendants(view).OfType<ComboBox>().ToDictionary(AutomationProperties.GetName);
        Check(vm.Choices.Count==40&&vm.Choices[0].Label.Contains("Briefpost")&&vm.Best=="—","all original targets available offline");
        var mail=MinigameJournal.Targets[0];Set(mail.Slot,(1L<<40)|(4L<<32)|841L);
        var cup=MinigameJournal.Targets.Single(t=>t.Id==0);Set(cup.Slot,(1L<<40)|(2L<<32)|7L);
        vm.Publish(snapshot);Check(vm.Best=="0:14,01"&&vm.Status=="Offen"&&vm.Summary=="0 erreicht · 2 offen","fresh scores and summary");
        boxes["Minigame"].SelectedIndex=MinigameJournal.Targets.ToList().IndexOf(cup);Layout();
        Check(vm.Best=="Runde 7"&&vm.Target.Contains("2.000"),"selection distinguishes interim round from point target");
        boxes["Language"].SelectedIndex=1;Layout();
        Check(vm.Best=="Round 7"&&vm.Target.Contains("2,000")&&boxes["Minigame"].SelectedItem is MinigameChoice c&&c.Label.Contains("Pain and Panic"),
            "switching language retains the actual selected entry and relabels it");
        Set(GameplayState.PublicationTickSlot,unchecked((uint)Environment.TickCount-60000));vm.Publish(snapshot);
        Check(!vm.HasRecords&&vm.Best=="—"&&vm.Target.Contains("2,000"),"stale progress disappears while target remains browsable");
        var materialSection=(StackPanel)view.FindName("MaterialSection");
        var tierList=(ItemsControl)view.FindName("MaterialTierList");
        var limitNote=(TextBlock)view.FindName("MaterialLimit");
        for(int i=0;i<MinigameJournal.Targets.Count;++i)
        {
            boxes["Minigame"].SelectedIndex=i;Layout();
            var task=MinigameJournal.Targets[i];
            bool mushroom=task.Id is >=28 and <=39;
            int reachableTiers=task.Id==31?4:mushroom?5:0;
            Check(materialSection.Visibility==(mushroom?Visibility.Visible:Visibility.Collapsed) &&
                tierList.Items.Count==reachableTiers &&
                limitNote.Visibility==(task.Id==31?Visibility.Visible:Visibility.Collapsed),
                "Only reachable mushroom tiers and the applicable attempt limit are displayed");
        }
        boxes["Minigame"].SelectedIndex=MinigameJournal.Targets.ToList().FindIndex(t=>t.Id==31);
        foreach(int language in new[]{0,1})
        {
            boxes["Language"].SelectedIndex=language;Layout();
            var lines=tierList.Items.Cast<string>().ToArray();
            string unit=language==0?"Punkte":"points";
            string crystal=language==0?"Ruhekristall":"Tranquility Crystal";
            Check(lines.Length==4&&lines.All(line=>!line.Contains("999",StringComparison.Ordinal)) &&
                lines[^1].StartsWith($"≥ 85 {unit}",StringComparison.Ordinal) &&
                lines[^1].Contains($"1× {crystal}",StringComparison.Ordinal),
                "Mushroom IV caps out at the 85-point one-crystal bracket in both languages");
            Check(limitNote.Visibility==Visibility.Visible&&limitNote.Text==MushroomPrizes.LimitNote(31,language==0) &&
                limitNote.Text.Contains("100",StringComparison.Ordinal)&&!limitNote.Text.Contains("999",StringComparison.Ordinal) &&
                limitNote.TextWrapping==TextWrapping.Wrap,
                "Mushroom IV explains the actual 100-point stopping condition in the selected language");
        }
        int firstMushroom=MinigameJournal.Targets.ToList().FindIndex(t=>t.Id==28);
        boxes["Minigame"].SelectedIndex=firstMushroom;boxes["Language"].SelectedIndex=0;Layout();
        Check(vm.Index==firstMushroom&&vm.MaterialsLabel=="Materialstufen im normalen Spiel" &&
            tierList.Items.Cast<string>().First()=="≥ 40 Punkte · 1× Ruhesplitter" &&
            tierList.Items.Cast<string>().Last().Contains("2× Ruhekristall",StringComparison.Ordinal) &&
            Descendants(tierList).OfType<TextBlock>().Any(t=>t.Text=="≥ 40 Punkte · 1× Ruhesplitter"&&t.TextWrapping==TextWrapping.Wrap),
            "offline German material thresholds and quantities are visible and wrap");
        boxes["Language"].SelectedIndex=1;Layout();
        Check(vm.Index==firstMushroom&&vm.MaterialsLabel=="Standard material rewards" &&
            tierList.Items.Cast<string>().First().Contains("Tranquility Shard",StringComparison.Ordinal) &&
            tierList.Items.Cast<string>().All(line=>!line.Contains("Punkte",StringComparison.Ordinal)) &&
            limitNote.Visibility==Visibility.Collapsed,
            "language selection replaces each tier without changing the selected mushroom");
        boxes["Minigame"].SelectedIndex=MinigameJournal.Targets.ToList().FindIndex(t=>t.Id==32);Layout();
        Check(tierList.Items.Cast<string>().First().StartsWith("≤ 100 s",StringComparison.Ordinal),
            "the time-based mushroom displays a descending time threshold");
        boxes["Minigame"].SelectedIndex=0;Layout();
        Check(vm.MaterialTiers.Count==0&&tierList.Items.Count==0&&materialSection.Visibility==Visibility.Collapsed,
            "switching back removes all material lines and the heading");
        return new{checks=count};
    }
}
