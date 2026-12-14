using System.Windows.Controls;

namespace KH2Trainer;

public partial class SynthesisPlannerView : UserControl
{
    public SynthesisPlannerView() => InitializeComponent();

    private void IngredientSources_Click(object sender, System.Windows.RoutedEventArgs e)
    {
        if (sender is Button { DataContext: SynthesisCostLine row } && DataContext is SynthesisPlannerVm planner)
            planner.ShowIngredientSources(row.ItemId);
    }
}
