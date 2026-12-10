using System.Runtime.InteropServices;
using Microsoft.UI.Xaml;
using Osmium.App.Services;
using Osmium.Core.Interop;
using Osmium.Core.Models;
using Osmium.Core.Network;
using Osmium.Core.Services;

namespace Osmium.App.Views;

public sealed partial class RemoteSessionWindow : Window
{
    private const uint WmClipboardUpdate = 0x031D;

    private OsmiumAuxDataDelegate? _auxDataDel;
    private AuxTransferChannel? _auxChannel;
    private PortMappingClient? _portMapping;
    private ShellAssistanceWindow? _shellAssistance;
    private int _uploadRoute;
    internal string MappingDeviceId => _launchArgs.TargetDeviceId;
    internal string MappingDeviceName => string.IsNullOrEmpty(_launchArgs.TargetDeviceName)
        ? _launchArgs.HostName
        : _launchArgs.TargetDeviceName;
    internal bool TransferSessionReady => !_isClosed && !_remoteSessionEnded && _clientHandle != IntPtr.Zero;
    internal PortMappingClient? PortMapping => TransferSessionReady && !_launchArgs.IsLan ? _portMapping : null;
    private PortMappingClient? ShellMapping => TransferSessionReady ? _portMapping : null;
    internal bool IsDirectTransferRoute => TransferSessionReady && Volatile.Read(ref _uploadRoute) is >= 1 and <= 3;
    private bool _clipboardListenerRegistered;

    private volatile bool _sharedClipboardEnabled;

    private WindowsClipboardSync? _clipboardSync;
    private long _clipboardSequenceOnDeactivation = -1;
    private AuxFeatureConfig? _lastSentFeatureConfig;

    private void InitializeClipboardAndTransferDefaults()
    {
        var s = App.Engine.SettingsService.Settings;
        _sharedClipboardEnabled = _savedProfile?.SharedClipboard ?? s.EnableSharedClipboard;

        SharedClipboardMenuItem.IsChecked = _sharedClipboardEnabled;
    }

    private void AttachClipboardListener()
    {
        if (_hwnd == IntPtr.Zero || _clipboardListenerRegistered) return;
        try
        {
            _clipboardListenerRegistered = AddClipboardFormatListener(_hwnd);
        }
        catch
        {
            _clipboardListenerRegistered = false;
        }
    }

    private void DetachClipboardListener()
    {
        if (_hwnd == IntPtr.Zero || !_clipboardListenerRegistered) return;
        try
        {
            RemoveClipboardFormatListener(_hwnd);
        }
        catch
        {
        }

        _clipboardListenerRegistered = false;
    }

    private void SetupAuxTransferChannel()
    {
        DisposeAuxTransferChannel();
        _lastSentFeatureConfig = null;
        RememberClipboardOnDeactivation();
        Volatile.Write(ref _uploadRoute, _launchArgs.TransportRoute);
        _ = Task.Run(() => WindowsClipboardHelper.CleanupOldStagingDirs(TimeSpan.FromHours(6)));

        var channel = new AuxTransferChannel(
            isController: true,
            sendRaw: (data, len) =>
            {
                IntPtr h = Volatile.Read(ref _clientHandle);
                if (h == IntPtr.Zero || _isClosed || _remoteSessionEnded) return false;
                return NativeMethods.Osmium_ClientSendAuxData(h, data, len) != 0;
            },
            log: App.Engine.Logging,
            reliableUnderlyingTransport: _launchArgs.TransportRoute == 4 || _launchArgs.KcpEnabled);

        _auxDataDel = (dataPtr, length) =>
        {
            if (dataPtr == IntPtr.Zero || length <= 0 || _isClosed || _remoteSessionEnded) return;
            var ch = Volatile.Read(ref _auxChannel);
            if (ch == null) return;
            byte[] copy = new byte[length];
            Marshal.Copy(dataPtr, copy, 0, length);
            ch.HandleIncomingPacket(copy);
        };
        if (_launchArgs.IsLan)
        {
            channel.ValidateIncomingTransfer = (_, _) => AuxTransferRejectReason.Disabled;
            _portMapping = new PortMappingClient(channel);
            Volatile.Write(ref _auxChannel, channel);
            return;
        }

        channel.GetIncomingClipboardSequence = GetControllerClipboardSequenceForIncoming;
        channel.ValidateIncomingTransfer = (type, totalBytes) =>
        {
            if (type == AuxTransferType.DesktopWallpaper)
            {
                return totalBytes is > 0 and <= DeviceWallpaperStore.MaxWallpaperBytes
                    ? AuxTransferRejectReason.None
                    : AuxTransferRejectReason.TooLarge;
            }

            return AuxTransferRejectReason.Disabled;
        };

        var clipboard = new WindowsClipboardSync(channel,
            isActive: () => !_isClosed && !_remoteSessionEnded && _clientHandle != IntPtr.Zero,
            canShare: () => _sharedClipboardEnabled,
            imagesEnabled: () => App.Engine.SettingsService.Settings.SharedClipboardSyncImages,
            maxBytes: () => (long)Math.Clamp(App.Engine.SettingsService.Settings.SharedClipboardMaxSizeMb, 1, 64) * 1024 * 1024,
            canWatch: () => IsSessionWindowForeground(out _));

        channel.ClipboardChanged += update => DispatcherQueue.TryEnqueue(() =>
        {
            if (_isClosed || _remoteSessionEnded || !_sharedClipboardEnabled ||
                !ReferenceEquals(Volatile.Read(ref _auxChannel), channel)) return;
            ClipboardStatus.Apply(update);
        });
        clipboard.Bind(action => App.CurrentApp?.DispatchClipboardAsync(action) ?? Task.FromResult(false));

        channel.DesktopWallpaperReceived += wallpaperBytes =>
        {
            if (_isClosed || _remoteSessionEnded) return;
            string targetId = _launchArgs.TargetDeviceId;
            if (string.IsNullOrWhiteSpace(targetId) || wallpaperBytes == null || wallpaperBytes.Length == 0) return;

            _ = Task.Run(() =>
            {
                string? savedPath = App.Engine.DeviceWallpapers.SaveWallpaper(targetId, wallpaperBytes);
                if (!string.IsNullOrEmpty(savedPath))
                {
                    App.Engine.Logging.Info(
                        $"Client cached remote desktop wallpaper for {targetId} ({wallpaperBytes.Length} bytes)");
                }
            });
        };

        if (_launchArgs.Encrypted)
        {
            _portMapping = new PortMappingClient(channel);
        }
        Volatile.Write(ref _clipboardSync, clipboard);
        Volatile.Write(ref _auxChannel, channel);
    }

    private void StartAuxTransferAfterSessionReady()
    {
        SendAuxFeatureConfig();

        if (_sharedClipboardEnabled)
        {
            Volatile.Read(ref _clipboardSync)?.Check();
        }
    }

    private void DisposeAuxTransferChannel()
    {
        var shell = Interlocked.Exchange(ref _shellAssistance, null);
        if (shell != null)
        {
            if (DispatcherQueue.HasThreadAccess) shell.Close();
            else DispatcherQueue.TryEnqueue(shell.Close);
        }
        Interlocked.Exchange(ref _portMapping, null)?.Dispose();
        Interlocked.Exchange(ref _clipboardSync, null)?.Stop();
        var ch = Interlocked.Exchange(ref _auxChannel, null);
        if (ch != null)
        {
            ch.Dispose();
            if (DispatcherQueue.HasThreadAccess)
            {
                ClipboardStatus.Reset();
            }
            else
            {
                DispatcherQueue.TryEnqueue(() =>
                {
                    if (Volatile.Read(ref _auxChannel) == null) ClipboardStatus.Reset();
                });
            }
        }
    }

    private void OpenShellAssistance_Click(object sender, RoutedEventArgs args)
    {
        if (ShellMapping is not { } mapping) return;
        if (_shellAssistance is { } open)
        {
            open.Activate();
            return;
        }
        var window = new ShellAssistanceWindow(mapping, _launchArgs.TargetDeviceId);
        _shellAssistance = window;
        window.Closed += (_, _) => Interlocked.CompareExchange(ref _shellAssistance, null, window);
        window.Activate();
    }

    private void SendAuxFeatureConfig(bool force = true)
    {
        var ch = Volatile.Read(ref _auxChannel);
        if (ch == null || _isClosed || _remoteSessionEnded) return;

        var s = App.Engine.SettingsService.Settings;
        var cfg = new AuxFeatureConfig(
            SharedClipboardEnabled: _sharedClipboardEnabled,
            FileTransferEnabled: false,
            FileTransferDirection: s.FileTransferDirection,
            MaxFileTransferMb: Math.Clamp(s.FileTransferMaxSizeMb, 1, 4096),
            MaxClipboardMb: Math.Clamp(s.SharedClipboardMaxSizeMb, 1, 64));

        if (!force && Equals(_lastSentFeatureConfig, cfg)) return;
        _lastSentFeatureConfig = cfg;
        ch.SendFeatureConfig(cfg);
    }

    private void ShowClipboardStatusMenuItem_Click(object sender, RoutedEventArgs e) =>
        ClipboardStatus.SetIndicatorEnabled(ShowClipboardStatusMenuItem.IsChecked);

    private void SharedClipboardMenuItem_Click(object sender, RoutedEventArgs e)
    {
        if (_isUpdatingUi) return;
        _sharedClipboardEnabled = SharedClipboardMenuItem.IsChecked;

        var s = App.Engine.SettingsService.Settings;
        s.EnableSharedClipboard = _sharedClipboardEnabled;
        SaveSessionProfile();

        SendAuxFeatureConfig();

        Volatile.Read(ref _clipboardSync)?.Check(refresh: true, refreshFiles: true);
        if (!_sharedClipboardEnabled) ClipboardStatus.Reset();
    }

    private void OnLocalClipboardUpdated()
    {
        if (_isClosed || _remoteSessionEnded) return;
        if (!_sharedClipboardEnabled) return;
        Volatile.Read(ref _clipboardSync)?.Check();
    }

    internal bool OwnsClipboardWindow(IntPtr window) => _hwnd != IntPtr.Zero &&
        (window == _hwnd || GetAncestor(window, GaRoot) == _hwnd || GetAncestor(window, GaRootOwner) == _hwnd);

    private void RememberClipboardOnDeactivation() =>
        Volatile.Write(ref _clipboardSequenceOnDeactivation, WindowsClipboardHelper.GetSequenceNumber());

    private uint? GetControllerClipboardSequenceForIncoming()
    {
        uint sequence = WindowsClipboardHelper.GetSequenceNumber();
        if (IsSessionWindowForeground(out _) ||
            sequence == Volatile.Read(ref _clipboardSequenceOnDeactivation) ||
            Volatile.Read(ref _clipboardSync)?.IsOwnWrite(sequence) == true)
            return sequence;

        return null;
    }

    private void OnSessionWindowActivatedForClipboard()
    {
        if (_isClosed || _remoteSessionEnded || _launchArgs.IsLan) return;

        SendAuxFeatureConfig(force: false);


        if (_sharedClipboardEnabled)
        {
            Volatile.Read(ref _clipboardSync)?.Check();
        }
    }
}
