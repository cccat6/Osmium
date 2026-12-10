using Microsoft.UI;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Osmium.App.Services;

namespace Osmium.App.Controls;

public sealed partial class DevicePresenceLabel : UserControl
{
    private static readonly SolidColorBrush OnlineBrush = new(ColorHelper.FromArgb(255, 40, 157, 79));
    private static readonly SolidColorBrush OfflineBrush = new(ColorHelper.FromArgb(255, 125, 125, 125));

    public DevicePresenceLabel() => InitializeComponent();

    internal void Update(string name, bool online, bool isLocal = false)
    {
        Dot.Fill = online ? OnlineBrush : OfflineBrush;
        DeviceIcon.Opacity = online || isLocal ? 1.0 : 0.55;
        DeviceName.Text = name;
        DeviceName.Opacity = online || isLocal ? 1.0 : 0.65;
        LocalBadge.Visibility = isLocal ? Visibility.Visible : Visibility.Collapsed;
        LocalLabel.Text = isLocal ? LocalizationService.GetString("Nav_LocalDeviceBadge") : string.Empty;
        var status = LocalizationService.GetString(online ? "Status_Online" : "Status_Offline");
        AutomationProperties.SetName(this, isLocal ? $"{name}, {LocalLabel.Text}, {status}" : $"{name}, {status}");
    }
}
