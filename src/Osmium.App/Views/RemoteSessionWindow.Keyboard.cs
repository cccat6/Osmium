using System.Collections.Concurrent;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Osmium.App.Services;
using Osmium.Core.Interop;
using Osmium.Core.Models;
using Windows.System;
using Windows.Win32;
using Windows.Win32.UI.Input.KeyboardAndMouse;

namespace Osmium.App.Views;

public sealed partial class RemoteSessionWindow
{
    private const uint KeyboardHookExtended = 0x01;
    private const uint KeyboardHookInjected = 0x10;
    private const uint AltGrSyntheticControlScan = 0x21D;
    private const ushort PrintScreenVirtualKey = 0x2C;

    private enum KeyboardSource { Raw, Hook, Window }

    private readonly record struct PressedKey(ushort Scan, ushort Vk, KeyboardSource Source);

    private static IntPtr _rawKeyboardTarget;
    private readonly ConcurrentDictionary<ushort, PressedKey> _pressedKeyboardKeys = new();
    private readonly object _keyboardHookStateLock = new();
    private readonly HashSet<ushort> _localShortcutKeys = new();
    private readonly HashSet<ushort> _fallbackShortcutKeys = new();
    private readonly HashSet<ushort> _hookKeyboardKeys = new();
    private readonly Dictionary<(ushort Key, bool Down), uint> _hookKeyboardEdges = new();
    private RemoteKeyboardMapping _keyboardMapping;
    private bool _preferVirtualKeyboard;
    private bool? _sentVirtualKeyboardPreference;
    private volatile bool _keyboardForwarding;
    private volatile bool _captureKeyboardWithHook;
    private int _keyboardInputGeneration;
    private bool _keyboardTouched;
    private volatile bool _llLeftWinDown;
    private volatile bool _llRightWinDown;

    private bool HasPhysicalKeyboardProtocol => _hostStatus.Keyboard is { Protocol: 1 };
    private bool IsRawKeyboardTarget => Volatile.Read(ref _rawKeyboardTarget) == _hwnd && _hwnd != IntPtr.Zero;

    private bool CanForwardKeyboard => _keyboardForwarding && _isWindowFocused && !_isClosed &&
        !_remoteSessionEnded && _openFlyoutCount == 0 && GetForegroundWindow() == _hwnd;

    private bool CaptureSystemKeys => App.Engine.SettingsService.Settings.CaptureSysKeys switch
    {
        CaptureSysKeysMode.Always => true,
        CaptureSysKeysMode.FullscreenOnly => _isFullscreen,
        _ => false
    };

    private static ushort GetKeyboardKeyId(ushort scan, ushort vk) => scan == 0 ? (ushort)(0x300 + vk) : scan;

    private static ushort NormalizeKeyboardScan(ushort vk, ushort scan) => (VirtualKey)vk switch
    {
        VirtualKey.Pause => 0xE145,
        VirtualKey.Snapshot => 0xE037,
        VirtualKey.NumberKeyLock => 0xE045,
        VirtualKey.LeftWindows or VirtualKey.RightWindows or >= VirtualKey.LeftShift and <= VirtualKey.RightMenu
            when PInvoke.MapVirtualKeyW(vk, MAP_VIRTUAL_KEY_TYPE.MAPVK_VK_TO_VSC_EX) is var mapped && mapped != 0 => (ushort)mapped,
        _ => (scan & 0xff) == 0 ? (ushort)0 : scan
    };

    private void SendKeyboardEdge(PressedKey key, int edge)
    {
        IntPtr handle = _clientHandle;
        if (handle == IntPtr.Zero || _remoteSessionEnded) return;
        _keyboardTouched = true;
        if (HasPhysicalKeyboardProtocol)
            NativeMethods.Osmium_ClientSendKeyboardKey(handle, key.Scan, key.Vk, edge, (int)_keyboardMapping);
        else
            NativeMethods.Osmium_ClientSendKey(handle, key.Vk, (ushort)(key.Scan & 0xff), edge == 2 ? 0 : 1,
                key.Scan >> 8 == 0xE0 ? 1 : 0);
    }

    private void ForwardKeyboardEdge(ushort scan, ushort vk, bool down, KeyboardSource source)
    {
        if (vk is 0 or >= 255) return;
        ushort id = GetKeyboardKeyId(scan, vk);
        if (!down)
        {
            if (_pressedKeyboardKeys.TryRemove(id, out var released)) SendKeyboardEdge(released, 2);
            return;
        }
        if (!CanForwardKeyboard) return;

        if (_pressedKeyboardKeys.TryGetValue(id, out var held))
        {
            if (held.Source == source && held.Vk is not (>= 0xA0 and <= 0xA5 or 0x5B or 0x5C or 0x14 or 0x90 or 0x91))
                SendKeyboardEdge(held, 3);
            return;
        }

        var key = new PressedKey(scan, vk, source);
        SendKeyboardEdge(key, 1);
        if (vk == 0x13) SendKeyboardEdge(key, 2);
        else _pressedKeyboardKeys.TryAdd(id, key);
    }

    private void ReleaseSessionKeyboard()
    {
        Interlocked.Increment(ref _keyboardInputGeneration);
        _pressedKeyboardKeys.Clear();
        _fallbackShortcutKeys.Clear();
        if (!_keyboardTouched) return;
        _keyboardTouched = false;
        if (_clientHandle != IntPtr.Zero && !_remoteSessionEnded)
            NativeMethods.Osmium_ClientResetKeyboard(_clientHandle);
    }

    private void UpdateSystemKeyboardCapture()
    {
        bool capture = CaptureSystemKeys;
        if (_captureKeyboardWithHook == capture) return;
        _captureKeyboardWithHook = capture;
        ReleaseSessionKeyboard();
    }

    private void UpdateKeyboardForwarding()
    {
        bool forwarding = _isWindowFocused && !_isClosed && !_remoteSessionEnded && !_linkInterrupted &&
            _clientHandle != IntPtr.Zero && _openFlyoutCount == 0 && !IsWindowMinimizedOrHidden() &&
            _hostStatus.Keyboard?.InputAllowed != false && !IsTextInputFocused();
        if (_keyboardForwarding == forwarding) return;
        _keyboardForwarding = forwarding;
        if (!forwarding) ReleaseSessionKeyboard();
    }

    private bool IsWindowsKeyDown() => _llLeftWinDown || _llRightWinDown ||
                                       GetAsyncKeyState(0x5B) < 0 || GetAsyncKeyState(0x5C) < 0;

    private bool UsesSystemShortcut(ushort vk)
    {
        if (vk is 0x5B or 0x5C || IsWindowsKeyDown()) return true;
        if (vk is not (0x09 or 0x1B or 0x20 or 0x73)) return false;
        bool leftCtrl = _llLCtrlDown || (GetAsyncKeyState(0xA2) & 0x8000) != 0;
        bool rightAlt = _llRAltDown || (GetAsyncKeyState(0xA5) & 0x8000) != 0;
        if (leftCtrl && rightAlt && vk is (0x20 or 0x73)) return false;
        return _llLAltDown || rightAlt || (GetAsyncKeyState(0xA4) & 0x8000) != 0 ||
            (vk == 0x1B && (leftCtrl || _llRCtrlDown || (GetAsyncKeyState(0xA3) & 0x8000) != 0));
    }

    private bool IsLocalSessionShortcut(ushort vk) =>
        (VirtualKey)vk is VirtualKey.M or VirtualKey.Q or VirtualKey.F or VirtualKey.O &&
        AreTripleShortcutModifiersDown() && !IsWindowsKeyDown();

    private void RunKeyboardShortcut(ushort vk)
    {
        if ((VirtualKey)vk != VirtualKey.M) ReleaseSessionKeyboard();
        ExecuteSessionShortcut((VirtualKey)vk);
    }

    private bool RouteUnhookedShortcut(ushort id, ushort vk, bool down)
    {
        if (!down) return _fallbackShortcutKeys.Remove(id);
        if (_fallbackShortcutKeys.Contains(id)) return true;
        if (!IsLocalSessionShortcut(vk)) return false;
        RunKeyboardShortcut(vk);
        _fallbackShortcutKeys.Add(id);
        return true;
    }

    private bool WasHandledInKeyboardHook(ushort id, bool down)
    {
        lock (_keyboardHookStateLock)
        {
            if (_localShortcutKeys.Contains(id) || _hookKeyboardKeys.Contains(id)) return true;
            return _hookKeyboardEdges.TryGetValue((id, down), out uint time) &&
                unchecked((uint)PInvoke.GetMessageTime() - time) <= 2;
        }
    }

    private bool RouteLowLevelKeyboard(uint message, KbdLlHookStruct input)
    {
        bool down = message is WmKeyDown or WmSysKeyDown;
        if (!down && message is not (WmKeyUp or WmSysKeyUp)) return false;
        if ((input.Flags & KeyboardHookInjected) != 0 || input.VkCode is 0 or >= 255)
            return false;

        int generation = Volatile.Read(ref _keyboardInputGeneration);
        bool canForward = _keyboardForwarding && _isWindowFocused && !_isClosed &&
            !_remoteSessionEnded && _openFlyoutCount == 0;
        bool capture = _captureKeyboardWithHook && canForward;
        if (input.ScanCode == AltGrSyntheticControlScan && capture) return true;
        bool extended = (input.Flags & KeyboardHookExtended) != 0;
        ushort code = (ushort)(input.ScanCode & 0xff);
        ushort vk = ResolveExactVk((ushort)input.VkCode, code, extended);
        ushort scan = NormalizeKeyboardScan(vk, (ushort)(code | (extended ? 0xE000 : 0)));
        if (scan is 0xE02A or 0xE036) return false;
        ushort id = GetKeyboardKeyId(scan, vk);

        bool shortcut;
        bool sendPressOnRelease;
        lock (_keyboardHookStateLock)
        {
            if (generation != Volatile.Read(ref _keyboardInputGeneration) ||
                !ReferenceEquals(Volatile.Read(ref _keyboardHookTarget), this)) return false;
            TrackLowLevelModifier(vk, down);
            if (_localShortcutKeys.Contains(id))
            {
                if (!down) _localShortcutKeys.Remove(id);
                _hookKeyboardEdges[(id, down)] = input.Time;
                return true;
            }
            bool owned = _hookKeyboardKeys.Contains(id);
            shortcut = down && !owned && (canForward || _isCursorCaptured) &&
                !_pressedKeyboardKeys.ContainsKey(id) && IsLocalSessionShortcut(vk);
            if (!shortcut && !owned && !(capture && (down || vk == PrintScreenVirtualKey))) return false;
            _hookKeyboardEdges[(id, down)] = input.Time;
            if (shortcut) _localShortcutKeys.Add(id);
            else if (down) _hookKeyboardKeys.Add(id);
            else _hookKeyboardKeys.Remove(id);
            if (!shortcut && down && !capture) return true;
            sendPressOnRelease = !down && !owned;
        }

        if (shortcut && (VirtualKey)vk == VirtualKey.M && _isCursorCaptured) ClipCursor(IntPtr.Zero);
        return DispatcherQueue.TryEnqueue(() =>
        {
            if (generation != _keyboardInputGeneration ||
                !ReferenceEquals(Volatile.Read(ref _keyboardHookTarget), this) || _isClosed) return;
            if (shortcut)
            {
                RunKeyboardShortcut(vk);
                return;
            }
            if ((down || sendPressOnRelease) && IsTextInputFocused()) return;
            if (sendPressOnRelease) ForwardKeyboardEdge(scan, vk, down: true, KeyboardSource.Hook);
            ForwardKeyboardEdge(scan, vk, down, KeyboardSource.Hook);
        });
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct RawKeyboard
    {
        public ushort MakeCode;
        public ushort Flags;
        public ushort Reserved;
        public ushort VirtualKey;
        public uint Message;
        public uint ExtraInformation;
    }

    private void ProcessRawKeyboard(in RawKeyboard keyboard)
    {
        bool down = (keyboard.Flags & 1) == 0;
        ushort prefix = (keyboard.Flags & 4) != 0 ? (ushort)0xE100 : (keyboard.Flags & 2) != 0 ? (ushort)0xE000 : (ushort)0;
        ushort scan = (ushort)(prefix | (keyboard.MakeCode & 0xff));
        ushort vk = ResolveExactVk(keyboard.VirtualKey, (ushort)(scan & 0xff), prefix == 0xE000);
        scan = NormalizeKeyboardScan(vk, scan);
        ushort id = GetKeyboardKeyId(scan, vk);
        if (vk >= 255 || scan is 0xE02A or 0xE036 || WasHandledInKeyboardHook(id, down)) return;
        if (!CanForwardKeyboard || IsTextInputFocused())
        {
            ReleaseSessionKeyboard();
            return;
        }
        if (_captureKeyboardWithHook) return;
        if (!RouteUnhookedShortcut(id, vk, down) && (!down || !UsesSystemShortcut(vk)))
            ForwardKeyboardEdge(scan, vk, down, KeyboardSource.Raw);
    }

    private void RouteWindowKeyboardEvent(KeyRoutedEventArgs e, bool down)
    {
        if (!CanForwardKeyboard || IsTextInputFocused()) return;
        if (_captureKeyboardWithHook) return;
        ushort code = (ushort)e.KeyStatus.ScanCode;
        bool extended = e.KeyStatus.IsExtendedKey;
        ushort vk = ResolveExactVk((ushort)e.Key, code, extended);
        ushort scan = NormalizeKeyboardScan(vk, (ushort)(code | (extended ? 0xE000 : 0)));
        ushort id = GetKeyboardKeyId(scan, vk);
        if (!WasHandledInKeyboardHook(id, down) && !IsRawKeyboardTarget)
        {
            if (RouteUnhookedShortcut(id, vk, down))
            {
                e.Handled = true;
                return;
            }
            if (!down || !UsesSystemShortcut(vk)) ForwardKeyboardEdge(scan, vk, down, KeyboardSource.Window);
        }
        e.Handled = !UsesSystemShortcut(vk);
    }

    private void ApplyKeyboardMenuText()
    {
        FullscreenMenuItem.KeyboardAcceleratorTextOverride = LocalizationService.GetString("Session_FullscreenShortcut");
        MenuSubKeyboard.Text = LocalizationService.GetString("Session_MenuKeyboard");
        KeyboardPhysicalMenuItem.Text = LocalizationService.GetString("Session_KeyboardPhysical");
        KeyboardLayoutMenuItem.Text = LocalizationService.GetString("Session_KeyboardLayout");
        SendKeyboardTextMenuItem.Text = LocalizationService.GetString("Session_KeyboardSendText");
        UpdateKeyboardMenu();
    }

    private void UpdateKeyboardMenu()
    {
        KeyboardPhysicalMenuItem.IsChecked = _keyboardMapping == RemoteKeyboardMapping.Physical;
        KeyboardLayoutMenuItem.IsChecked = _keyboardMapping == RemoteKeyboardMapping.Layout;
        KeyboardPhysicalMenuItem.IsEnabled = KeyboardLayoutMenuItem.IsEnabled = HasPhysicalKeyboardProtocol;
        SendKeyboardTextMenuItem.IsEnabled = _hostStatus.Keyboard?.InputAllowed != false;
        VirtualKeyboardMenuItem.IsChecked = _preferVirtualKeyboard;
        VirtualKeyboardMenuItem.IsEnabled = CanRequestVirtualKeyboard;
        VirtualKeyboardMenuItem.Text = LocalizationService.GetString(_hostStatus.Keyboard?.VirtualStatus switch
        {
            1 => "Session_VirtualKeyboardPreparing",
            2 => "Session_VirtualKeyboardActive",
            3 => "Session_VirtualKeyboardUnavailable",
            _ => "Session_VirtualKeyboard"
        });
    }

    private void UpdateKeyboardStatus()
    {
        UpdateKeyboardMenu();
        if (_clientHandle == IntPtr.Zero || !HasPhysicalKeyboardProtocol) return;
        bool requested = _preferVirtualKeyboard && CanRequestVirtualKeyboard;
        if (_sentVirtualKeyboardPreference == requested) return;
        ReleaseSessionKeyboard();
        _sentVirtualKeyboardPreference = requested;
        NativeMethods.Osmium_ClientPreferVirtualKeyboard(_clientHandle, requested ? 1 : 0);
    }

    private bool CanRequestVirtualKeyboard => HasPhysicalKeyboardProtocol &&
        _keyboardMapping == RemoteKeyboardMapping.Physical && _hostStatus.Keyboard?.VirtualAllowed == true;

    private void KeyboardMappingMenuItem_Click(object sender, RoutedEventArgs e)
    {
        if (sender is not RadioMenuFlyoutItem { Tag: string tag } || !int.TryParse(tag, out int value) ||
            !Enum.IsDefined((RemoteKeyboardMapping)value)) return;
        ReleaseSessionKeyboard();
        _keyboardMapping = (RemoteKeyboardMapping)value;
        SaveSessionProfile();
        UpdateKeyboardStatus();
    }

    private void VirtualKeyboardMenuItem_Click(object sender, RoutedEventArgs e)
    {
        _preferVirtualKeyboard = VirtualKeyboardMenuItem.IsChecked;
        SaveSessionProfile();
        UpdateKeyboardStatus();
    }

    private async void SendKeyboardTextMenuItem_Click(object sender, RoutedEventArgs e)
    {
        if (_clientHandle == IntPtr.Zero || _remoteSessionEnded || _hostStatus.Keyboard?.InputAllowed == false) return;
        var text = new TextBox { AcceptsReturn = true, TextWrapping = TextWrapping.Wrap, MaxLength = 1024, MinHeight = 96 };
        var dialog = new ContentDialog
        {
            XamlRoot = RootSessionGrid.XamlRoot,
            RequestedTheme = RootSessionGrid.ActualTheme,
            Title = LocalizationService.GetString("Session_KeyboardSendText"),
            PrimaryButtonText = LocalizationService.GetString("Session_KeyboardSend"),
            CloseButtonText = LocalizationService.GetString("Dialog_Cancel"),
            DefaultButton = ContentDialogButton.Primary,
            Content = text
        };

        _openFlyoutCount++;
        SyncKeyboardHookAndCursorCapture();
        try
        {
            if (await dialog.ShowAsync() != ContentDialogResult.Primary || _clientHandle == IntPtr.Zero ||
                _remoteSessionEnded || _linkInterrupted || _hostStatus.Keyboard?.InputAllowed == false) return;
            byte[] utf8 = Encoding.UTF8.GetBytes(text.Text);
            if (utf8.Length != 0) NativeMethods.Osmium_ClientSendUnicodeText(_clientHandle, utf8, utf8.Length);
        }
        finally
        {
            _openFlyoutCount--;
            if (!_isClosed && !_remoteSessionEnded)
            {
                VideoInputSurface.Focus(FocusState.Programmatic);
                SyncKeyboardHookAndCursorCapture();
            }
        }
    }
}
