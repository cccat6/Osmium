using System.Buffers.Binary;
using System.Runtime.InteropServices;
using Osmium.Core.Models;
using Osmium.Core.Network;
using Windows.Win32;
using Windows.Win32.Foundation;
using Windows.Win32.UI.Input.KeyboardAndMouse;
using Windows.Win32.UI.WindowsAndMessaging;

namespace Osmium.Core.Services;

internal sealed class WindowsFileClipboard : IDisposable
{
    internal const int MessageSize = 9;
    internal const int ExtendedMessageSize = MessageSize + ClipboardVersion.WireSize;
    private const int RequestStartTimeoutMs = 12000;
    private const int VkControl = 0x11;
    private const int VkV = 0x56;
    private const uint WmQuit = 0x12;
    private const int ReplayMarker = 0x4F534D50;

    private enum MessageKind : byte { Offer = 1, Withdraw, Request, Unavailable }

    private sealed record Selection(uint Revision, uint Sequence, List<string> Paths, ClipboardFileExchange? Exchange = null);
    private sealed record Paste(uint RequestId, uint Sequence, IntPtr Window, IntPtr Focus, long StartedAt,
        bool UsesExchange);

    private readonly AuxTransferChannel _channel;
    private readonly Func<long> _outgoingLimit;
    private readonly Action<uint> _clipboardWritten;
    private readonly Func<IntPtr, bool>? _isRemoteSessionWindow;
    private readonly HookProc _hookProc;
    private readonly LoggingService? _log;
    private readonly Func<OsmiumSettings>? _settings;
    private readonly Timer _offerWatch;
    private readonly object _gate = new();
    private Selection? _selection;
    private bool _selectionSent;
    private uint _revision;
    private uint _remoteRevision;
    private uint? _offerSequence;
    private bool _offerHasNativeFiles;
    private Paste? _paste;
    private uint _nextRequest;
    private uint _lastServedRequest;
    private ClipboardFileExchange? _remoteExchange;
    private readonly Dictionary<uint, ClipboardFileExchange> _exchangeRequests = [];
    internal Action<uint, ClipboardVersion?, ClipboardFileExchange?>? FileOfferWritten { get; set; }
    internal Func<ClipboardVersion?, bool>? CanWriteFileOffer { get; set; }
    private bool _swallowV;
    private volatile bool _disposed;
    private Thread? _hookThread;
    private uint _hookThreadId;
    private bool _hookStopping;

    internal WindowsFileClipboard(AuxTransferChannel channel, Func<long> outgoingLimit, Action<uint> clipboardWritten,
        Func<IntPtr, bool>? isRemoteSessionWindow, Func<OsmiumSettings>? settings, LoggingService? log)
    {
        _channel = channel;
        _outgoingLimit = outgoingLimit;
        _clipboardWritten = clipboardWritten;
        _isRemoteSessionWindow = isRemoteSessionWindow;
        _hookProc = OnKeyboard;
        _log = log;
        _settings = settings;
        _offerWatch = new Timer(CheckOffer);
    }

    internal async Task<bool> PublishSelectionAsync(Func<bool> keepSending, ClipboardVersion version)
    {
        Selection selection;
        long limit;
        lock (_gate)
        {
            if (_disposed || !keepSending()) return true;
            limit = _outgoingLimit();
            if (limit <= 0)
            {
                WithdrawSelection();
                return true;
            }

            uint sequence = WindowsClipboardHelper.GetSequenceNumber();
            if (_selectionSent && _selection?.Sequence == sequence) return true;
            if (!WindowsClipboardHelper.TryReadDropFiles(out var paths, out uint readSequence, localOnly: true))
                return false;
            if (!keepSending()) return true;

            // Reading a delayed CF_HDROP can advance the Windows clipboard sequence.
            _selection = selection = new Selection(++_revision, readSequence, paths);
            _selectionSent = false;
        }

        bool SelectionIsCurrent() => keepSending() && _outgoingLimit() >= limit &&
            ReferenceEquals(Volatile.Read(ref _selection), selection) &&
            WindowsClipboardHelper.GetSequenceNumber() == selection.Sequence;
        var batch = Prepare(selection, limit);
        if (batch == null)
        {
            WithdrawSelection(SelectionIsCurrent);
            return true;
        }

        bool sent;
        if (_channel.PeerUsesEagerFileClipboard && SelectionIsCurrent())
        {
            sent = await _channel.SendFileClipboardBatchAsync(batch, 0,
                () => !_disposed && _outgoingLimit() > 0, version).ConfigureAwait(false);
        }
        else
        {
            batch.Source.Dispose();
            sent = !_channel.PeerUsesEagerFileClipboard && await _channel.SendFileClipboardOfferAsync(
                Encode(MessageKind.Offer, selection.Revision, version: version), SelectionIsCurrent).ConfigureAwait(false);
        }
        lock (_gate)
        {
            if (ReferenceEquals(_selection, selection))
            {
                if (sent) _selectionSent = true;
                else _selection = null;
            }
        }

        return sent;
    }

    internal async Task<bool> PublishExchangeAsync(ClipboardFileExchange exchange, Func<bool> keepSending)
    {
        Selection selection;
        lock (_gate)
        {
            if (_disposed || !keepSending() || _outgoingLimit() <= 0) return false;
            if (_channel.PeerUsesEagerFileClipboard || exchange.IsRetired) return true;
            uint sequence = WindowsClipboardHelper.GetSequenceNumber();
            if (_selectionSent && _selection?.Exchange == exchange) return true;
            _selection = selection = new Selection(++_revision, sequence, [], exchange);
            _selectionSent = false;
        }

        bool StillSelected() => keepSending() && !_disposed &&
            ReferenceEquals(Volatile.Read(ref _selection), selection);
        bool sent = await _channel.SendFileClipboardOfferAsync(
            Encode(MessageKind.Offer, selection.Revision, version: exchange.Version with { RequestId = 0 }),
            StillSelected).ConfigureAwait(false);
        lock (_gate)
            if (ReferenceEquals(_selection, selection)) _selectionSent = sent;
        return sent;
    }

    private AuxTransferChannel.ClipboardFileBatch? Prepare(Selection selection, long limit)
    {
        var settings = _settings?.Invoke();
        long capacity = settings?.ClipboardCacheBytes ?? (long)OsmiumSettings.DefaultClipboardCacheMb * 1024 * 1024;
        var idle = TimeSpan.FromSeconds(Math.Clamp(settings?.ClipboardCacheIdleSeconds ??
            OsmiumSettings.DefaultClipboardCacheIdleSeconds, 1, 3600));
        return _channel.PrepareClipboardFiles(selection.Paths, selection.Sequence, limit, capacity, idle);
    }

    internal void WithdrawSelection(Func<bool>? isCurrent = null)
    {
        lock (_gate)
        {
            if (_disposed || _selection == null || isCurrent?.Invoke() == false) return;
            _selection = null;
            ++_revision;
            if (!_channel.PeerUsesEagerFileClipboard) Send(MessageKind.Withdraw, _revision);
        }
    }

    internal void HandleMessage(byte[] message)
    {
        if (message.Length is not (MessageSize or ExtendedMessageSize)) return;
        var kind = (MessageKind)message[0];
        uint revision = BinaryPrimitives.ReadUInt32LittleEndian(message.AsSpan(1));
        uint request = BinaryPrimitives.ReadUInt32LittleEndian(message.AsSpan(5));

        if (kind == MessageKind.Request && request != 0)
        {
            _ = ServeRequestAsync(revision, request);
            return;
        }

        lock (_gate)
        {
            if (_disposed) return;
            if (kind == MessageKind.Unavailable)
            {
                if (_paste?.RequestId == request) _paste = null;
                if (_exchangeRequests.Remove(request, out var rejected)) rejected.Fail();
                return;
            }
            if (kind is not (MessageKind.Offer or MessageKind.Withdraw) ||
                unchecked((int)(revision - _remoteRevision)) <= 0) return;

            ClipboardVersion? version = kind == MessageKind.Offer && message.Length == ExtendedMessageSize
                ? _channel.ValidateClipboardVersion(ClipboardVersion.Read(message.AsSpan(MessageSize))) : null;
            if (kind == MessageKind.Offer && CanWriteFileOffer?.Invoke(version) == false) return;

            _remoteRevision = revision;
            _paste = null;
            _remoteExchange?.Retire();
            _remoteExchange = null;
            if (kind == MessageKind.Offer && CanReceiveFiles())
            {
                uint? offer = WindowsClipboardHelper.SetFileOffer(sequence =>
                {
                    _offerSequence = sequence;
                    _offerHasNativeFiles = false;
                    _remoteExchange = version is { RequestId: > 0 } exchange
                        ? new ClipboardFileExchange(this, revision, exchange, sequence) : null;
                    if (FileOfferWritten != null) FileOfferWritten(sequence, version, _remoteExchange);
                    else _clipboardWritten(sequence);
                }, () => CanWriteFileOffer?.Invoke(version) != false);
                if (!offer.HasValue) ClearOffer();
            }
            else
            {
                ClearOffer();
            }

            SyncPasteHook();
        }
    }

    private async Task ServeRequestAsync(uint revision, uint request)
    {
        Selection selection;
        long limit;
        lock (_gate)
        {
            if (_disposed || unchecked((int)(request - _lastServedRequest)) <= 0) return;
            _lastServedRequest = request;
            limit = _outgoingLimit();
            if (_selection is not { } current || current.Revision != revision || limit <= 0 ||
                !SelectionMatchesClipboard(current))
            {
                Send(MessageKind.Unavailable, revision, request);
                return;
            }
            selection = current;
        }

        bool CanTransfer() => !_disposed && _outgoingLimit() > 0 &&
            (selection.Exchange?.Owner._disposed != true);
        bool IsCurrentSelection() => CanTransfer() &&
            ReferenceEquals(Volatile.Read(ref _selection), selection) && SelectionMatchesClipboard(selection);
        if (!IsCurrentSelection())
        {
            Send(MessageKind.Unavailable, revision, request);
            return;
        }

        AuxTransferChannel.ClipboardFileBatch? batch = selection.Exchange is { } exchange
            ? await exchange.OpenAsync().ConfigureAwait(false) : Prepare(selection, limit);
        if (batch == null)
        {
            Send(MessageKind.Unavailable, revision, request);
            return;
        }
        if (batch.Bytes > limit)
        {
            batch.Source.Dispose();
            Send(MessageKind.Unavailable, revision, request);
            return;
        }
        if (!await _channel.SendFileClipboardBatchAsync(batch, request, CanTransfer).ConfigureAwait(false))
            Send(MessageKind.Unavailable, revision, request);
    }

    private static bool SelectionMatchesClipboard(Selection selection) =>
        selection.Exchange?.IsCurrent ?? (selection.Sequence == WindowsClipboardHelper.GetSequenceNumber());

    internal void RequestExchange(ClipboardFileExchange exchange)
    {
        uint request;
        lock (_gate)
        {
            if (_disposed || _remoteExchange != exchange || !HasValidOffer())
            {
                exchange.Fail();
                return;
            }
            request = ++_nextRequest;
            _exchangeRequests.Add(request, exchange);
        }
        Send(MessageKind.Request, exchange.Revision, request);
        _ = ExpireExchangeRequestAsync(request);
    }

    private async Task ExpireExchangeRequestAsync(uint request)
    {
        await Task.Delay(RequestStartTimeoutMs).ConfigureAwait(false);
        lock (_gate)
            if (_exchangeRequests.Remove(request, out var expired)) expired.Fail();
    }

    internal bool IsExchangeRequest(uint request)
    {
        lock (_gate) return !_disposed && _exchangeRequests.ContainsKey(request);
    }

    internal void PublishExchangeBatch(uint request, ClipboardTransferBuffer buffer, long bytes, int items, string summary)
    {
        lock (_gate)
            if (_exchangeRequests.Remove(request, out var exchange))
                exchange.Publish(new ClipboardFileExchange.Batch(buffer, bytes, items, summary));
    }

    internal bool IsExpectedRequest(uint request)
    {
        lock (_gate)
        {
            return !_disposed && (_exchangeRequests.ContainsKey(request) ||
                _paste is { } paste && paste.RequestId == request &&
                paste.Sequence == WindowsClipboardHelper.GetSequenceNumber());
        }
    }

    internal bool ReceiveFiles(IReadOnlyList<string> roots, uint request, ClipboardVersion? version = null,
        uint? sequenceAtStart = null)
    {
        lock (_gate)
        {
            if (_disposed || !CanReceiveFiles()) return false;
            if (request == 0)
            {
                // Explicit file sends and older peers still deliver a normal file clipboard.
                if (WindowsClipboardHelper.TrySetDropFiles(roots, sequence =>
                    {
                        if (FileOfferWritten != null) FileOfferWritten(sequence, version, null);
                        else _clipboardWritten(sequence);
                    }, expectedSequence: version == null ? sequenceAtStart : null,
                    shouldWrite: () => CanWriteFileOffer?.Invoke(version) != false))
                {
                    ClearOffer();
                    SyncPasteHook();
                }
                return false;
            }

            if (_paste is not { } paste || paste.RequestId != request) return false;
            _paste = null;
            uint stagedSequence = 0;
            if (!WindowsClipboardHelper.TrySetDropFiles(roots, sequence =>
                {
                    stagedSequence = sequence;
                    _offerHasNativeFiles = true;
                    _offerSequence = sequence;
                    if (_remoteExchange is { } exchange)
                    {
                        exchange.UpdateSequence(sequence);
                        FileOfferWritten?.Invoke(sequence, exchange.Version, exchange);
                    }
                    else
                        _clipboardWritten(sequence);
                }, paste.Sequence)) return false;

            if (_remoteExchange == null) _offerSequence = null;
            SyncPasteHook();
            return GetForegroundWindow() == paste.Window && GetFocusedWindow(paste.Window) == paste.Focus &&
                   WindowsClipboardHelper.GetSequenceNumber() == stagedSequence && !HasOtherModifiers() &&
                   ReplayPaste();
        }
    }

    private bool CanReceiveFiles() =>
        _channel.ValidateIncomingTransfer?.Invoke(AuxTransferType.FileBatch, 0) == AuxTransferRejectReason.None;

    private bool TryBeginPaste()
    {
        IntPtr window = GetForegroundWindow();
        if (window == IntPtr.Zero || _isRemoteSessionWindow?.Invoke(window) == true ||
            !Monitor.TryEnter(_gate)) return false;
        try
        {
            if (_disposed || _offerHasNativeFiles || _offerSequence is not uint sequence ||
                sequence != WindowsClipboardHelper.GetSequenceNumber() || !CanReceiveFiles()) return false;
            long now = Environment.TickCount64;
            if (_paste is { } pending && PasteIsPending(pending, now)) return true;

            _paste = new Paste(++_nextRequest, sequence, window, GetFocusedWindow(window), now, _remoteExchange != null);
            Paste paste = _paste;
            if (_remoteExchange is { } exchange)
            {
                _ = Task.Run(() => PasteExchangeAsync(exchange, paste));
                return true;
            }
            uint revision = _remoteRevision;
            _ = Task.Run(() =>
            {
                lock (_gate)
                {
                    if (!_disposed && ReferenceEquals(_paste, paste) && HasValidOffer())
                        Send(MessageKind.Request, revision, paste.RequestId);
                }
            });
            return true;
        }
        finally
        {
            Monitor.Exit(_gate);
        }
    }

    private async Task PasteExchangeAsync(ClipboardFileExchange exchange, Paste paste)
    {
        var paths = await exchange.MaterializeAsync(_channel, () => !_disposed && CanReceiveFiles()).ConfigureAwait(false);
        if (paths != null) ReceiveFiles(paths, paste.RequestId);

        lock (_gate)
            if (ReferenceEquals(_paste, paste)) _paste = null;
    }

    private void Send(MessageKind kind, uint revision, uint request = 0) =>
        _channel.SendFileClipboardMessage(Encode(kind, revision, request));

    private byte[] Encode(MessageKind kind, uint revision, uint request = 0, ClipboardVersion? version = null)
    {
        var message = new byte[version != null && _channel.PeerSupportsClipboardVersion
            ? ExtendedMessageSize : MessageSize];
        message[0] = (byte)kind;
        BinaryPrimitives.WriteUInt32LittleEndian(message.AsSpan(1), revision);
        BinaryPrimitives.WriteUInt32LittleEndian(message.AsSpan(5), request);
        if (message.Length == ExtendedMessageSize) version!.Value.Write(message.AsSpan(MessageSize));
        return message;
    }

    private void ClearOffer()
    {
        _paste = null;
        _remoteExchange?.Retire();
        _remoteExchange = null;
        if (_offerSequence is uint sequence)
        {
            _offerSequence = null;
            if (!_offerHasNativeFiles) WindowsClipboardHelper.ClearFileOffer(sequence, _clipboardWritten);
            _offerHasNativeFiles = false;
        }
    }

    // Hook registration and the Windows file-offer lifetime are serialized by _gate.
    private bool HasValidOffer() => !_disposed && _offerSequence is uint sequence &&
        sequence == WindowsClipboardHelper.GetSequenceNumber() && CanReceiveFiles();

    private bool PasteIsPending(Paste paste, long now) => paste.UsesExchange ||
        now - paste.StartedAt < RequestStartTimeoutMs || _channel.HasIncomingFileRequest(paste.RequestId);

    private void CheckOffer(object? state)
    {
        lock (_gate)
        {
            if (_disposed) return;
            long idleMs = 1000L * Math.Clamp(_settings?.Invoke().ClipboardCacheIdleSeconds ??
                OsmiumSettings.DefaultClipboardCacheIdleSeconds, 1, 3600);
            if (_paste is { } paste && !PasteIsPending(paste, Environment.TickCount64)) _paste = null;
            if (HasValidOffer() && (_paste != null || _remoteExchange?.IsIdle(idleMs) != true)) return;
            ClearOffer();
            SyncPasteHook();
        }
    }

    private void SyncPasteHook()
    {
        bool watch = HasValidOffer();
        _offerWatch.Change(watch ? 250 : Timeout.Infinite, watch ? 250 : Timeout.Infinite);
        if (watch && !_offerHasNativeFiles)
        {
            if (_hookThread != null) return;
            _hookThread = new Thread(RunKeyboardHook) { IsBackground = true, Name = "OsmiumFilePaste" };
            _hookThread.Start();
        }
        else if (_hookThreadId != 0 && !_hookStopping)
        {
            _hookStopping = PostThreadMessageW(_hookThreadId, WmQuit, 0, 0);
        }
    }

    public void Dispose()
    {
        lock (_gate)
        {
            if (_disposed) return;
            _disposed = true;
            foreach (var exchange in _exchangeRequests.Values) exchange.Fail();
            _exchangeRequests.Clear();
            ClearOffer();
            SyncPasteHook();
            _offerWatch.Dispose();
        }
    }

    private void RunKeyboardHook()
    {
        IntPtr hook = IntPtr.Zero;
        bool registrationFailed = false;
        try
        {
            PeekMessageW(out _, IntPtr.Zero, 0, 0, 0);
            lock (_gate)
            {
                if (!HasValidOffer()) return;
                _hookThreadId = PInvoke.GetCurrentThreadId();
                hook = SetWindowsHookExW(13, _hookProc, GetModuleHandleW(null), 0);
                if (hook == IntPtr.Zero)
                {
                    registrationFailed = true;
                    _log?.Warn($"Cannot monitor file clipboard paste: {Marshal.GetLastWin32Error()}");
                    ClearOffer();
                    SyncPasteHook();
                    return;
                }
            }
            while (GetMessageW(out _, IntPtr.Zero, 0, 0) > 0) { }
        }
        finally
        {
            lock (_gate)
            {
                if (hook != IntPtr.Zero && !UnhookWindowsHookEx(hook))
                    _log?.Warn($"Cannot remove file clipboard paste hook: {Marshal.GetLastWin32Error()}");
                bool restart = _hookStopping || (hook == IntPtr.Zero && !registrationFailed);
                _hookThread = null;
                _hookThreadId = 0;
                _hookStopping = false;
                _swallowV = false;
                if (restart && HasValidOffer()) SyncPasteHook();
            }
        }
    }

    private IntPtr OnKeyboard(int code, IntPtr message, IntPtr data)
    {
        if (code == 0 && !_disposed && Marshal.ReadInt32(data) == VkV &&
            Marshal.ReadIntPtr(data, 16) != (IntPtr)ReplayMarker)
        {
            if (message == (IntPtr)0x101 && _swallowV)
            {
                _swallowV = false;
                return (IntPtr)1;
            }
            if (message == (IntPtr)0x100 &&
                (_swallowV || (KeyDown(VkControl) && !HasOtherModifiers() && TryBeginPaste())))
            {
                _swallowV = true;
                return (IntPtr)1;
            }
        }
        return CallNextHookEx(IntPtr.Zero, code, message, data);
    }

    private static bool KeyDown(int vk) => PInvoke.GetAsyncKeyState(vk) < 0;
    private static bool HasOtherModifiers() => KeyDown(0x10) || KeyDown(0x12) || KeyDown(0x5B) || KeyDown(0x5C);

    private static IntPtr GetFocusedWindow(IntPtr window)
    {
        var info = new GuiThreadInfo { Size = (uint)Marshal.SizeOf<GuiThreadInfo>() };
        return GetGUIThreadInfo(GetWindowThreadProcessId(window, IntPtr.Zero), ref info) ? info.Focus : IntPtr.Zero;
    }

    private static bool ReplayPaste()
    {
        Input[] keys = KeyDown(VkControl)
            ? [Input.Key(VkV), Input.Key(VkV, up: true)]
            : [Input.Key(VkControl), Input.Key(VkV), Input.Key(VkV, up: true), Input.Key(VkControl, up: true)];
        return SendInput((uint)keys.Length, keys, Marshal.SizeOf<Input>()) == keys.Length;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct GuiThreadInfo
    {
        public uint Size, Flags;
        public IntPtr Active, Focus, Capture, MenuOwner, MoveSize, Caret;
        public int Left, Top, Right, Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Message
    {
        public IntPtr Window;
        public uint Id;
        public UIntPtr WParam;
        public IntPtr LParam;
        public uint Time;
        public int X, Y;
        public uint Private;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Input
    {
        public uint Type;
        public InputData Data;

        public static Input Key(ushort key, bool up = false) => new()
        {
            Type = 1,
            Data = new InputData { Keyboard = new KeyboardInput
                { Key = key, Flags = up ? 2u : 0u, ExtraInfo = (UIntPtr)ReplayMarker } }
        };
    }

    [StructLayout(LayoutKind.Explicit)]
    private struct InputData
    {
        [FieldOffset(0)] public KeyboardInput Keyboard;
        [FieldOffset(0)] public MouseInput Mouse;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct KeyboardInput
    {
        public ushort Key, Scan;
        public uint Flags, Time;
        public UIntPtr ExtraInfo;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MouseInput
    {
        public int X, Y;
        public uint Data, Flags, Time;
        public UIntPtr ExtraInfo;
    }

    private delegate IntPtr HookProc(int code, IntPtr message, IntPtr data);
    private static unsafe IntPtr SetWindowsHookExW(int id, HookProc proc, IntPtr module, uint threadId)
    {
        IntPtr result = (IntPtr)PInvoke.SetWindowsHookExW(
            (WINDOWS_HOOK_ID)id,
            (delegate* unmanaged[Stdcall]<int, WPARAM, LPARAM, LRESULT>)Marshal.GetFunctionPointerForDelegate(proc),
            (HINSTANCE)module, threadId);
        GC.KeepAlive(proc);
        return result;
    }
    private static bool UnhookWindowsHookEx(IntPtr hook) => PInvoke.UnhookWindowsHookEx((HHOOK)hook);
    private static IntPtr CallNextHookEx(IntPtr hook, int code, IntPtr message, IntPtr data) =>
        (IntPtr)PInvoke.CallNextHookEx((HHOOK)hook, code, (WPARAM)(nuint)message, (LPARAM)data);
    private static unsafe bool PeekMessageW(out Message message, IntPtr window, uint min, uint max, uint remove)
    {
        message = default;
        fixed (Message* pMessage = &message)
        {
            return PInvoke.PeekMessageW((MSG*)pMessage, (HWND)window, min, max, (PEEK_MESSAGE_REMOVE_TYPE)remove);
        }
    }
    private static unsafe int GetMessageW(out Message message, IntPtr window, uint min, uint max)
    {
        message = default;
        fixed (Message* pMessage = &message)
        {
            return PInvoke.GetMessageW((MSG*)pMessage, (HWND)window, min, max).Value;
        }
    }
    private static bool PostThreadMessageW(uint threadId, uint message, nuint wParam, nint lParam) =>
        PInvoke.PostThreadMessageW(threadId, message, (WPARAM)(nuint)wParam, (LPARAM)lParam);

    private static IntPtr GetForegroundWindow() => (IntPtr)PInvoke.GetForegroundWindow();
    private static unsafe uint GetWindowThreadProcessId(IntPtr window, IntPtr processId) =>
        PInvoke.GetWindowThreadProcessId((HWND)window, (uint*)processId);
    private static unsafe bool GetGUIThreadInfo(uint threadId, ref GuiThreadInfo info)
    {
        fixed (GuiThreadInfo* pInfo = &info)
        {
            return PInvoke.GetGUIThreadInfo(threadId, (GUITHREADINFO*)pInfo);
        }
    }
    private static unsafe uint SendInput(uint count, Input[] inputs, int size)
    {
        fixed (Input* pInputs = inputs)
        {
            return PInvoke.SendInput(count, (INPUT*)pInputs, size);
        }
    }

    private static unsafe IntPtr GetModuleHandleW(string? name)
    {
        fixed (char* pName = name)
        {
            return (IntPtr)PInvoke.GetModuleHandleW(new PCWSTR(pName));
        }
    }
}
