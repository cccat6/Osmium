using System.Text;
using System.Text.Json;
using Osmium.Core.Network;
using Osmium.Core.Models;

namespace Osmium.Core.Services;

public sealed class WindowsClipboardSync(
    AuxTransferChannel channel, Func<bool> isActive, Func<bool> canShare, Func<bool> imagesEnabled, Func<long> maxBytes,
    string? peerDevice = null, Func<bool>? isDestination = null, Func<TimeSpan>? cacheIdle = null)
{
    private const int MaxAttempts = 3;
    private const int MaxRawImageBytes = 64 * 1024 * 1024;

    private readonly object _gate = new();
    private uint? _scheduledSequence;
    private bool _scheduledWithSharing;
    private int _generation;
    private volatile bool _stopped;
    private (uint Request, uint Before, long Deadline, uint? Copied) _copyIntent;
    private static long _remoteWriteSequence = -1;
    private static readonly object Versions = new();
    private static uint? _versionSequence;
    private static ClipboardVersion? _currentVersion;
    private static ActiveExchange? _activeExchange;
    private static (ClipboardFileExchange Offer, string Source)? _fileExchange;
    private static readonly Timer ExchangeExpiry = new(ExpireExchange);
    private ClipboardVersion? _forwarded;

    private sealed record ActiveExchange(WindowsClipboardSync Owner, string? SourcePeer, AuxTransferType Type, ClipboardVersion Version,
        ClipboardTransferBuffer Buffer, Stream Lease, uint Sequence, TimeSpan Idle, long Deadline);

    private static void ExpireExchange(object? state)
    {
        lock (Versions)
        {
            if (_activeExchange is not { } exchange) return;
            long remaining = exchange.Deadline - Environment.TickCount64;
            if (remaining > 0)
                ExchangeExpiry.Change(TimeSpan.FromMilliseconds(remaining), Timeout.InfiniteTimeSpan);
            else
                ClearExchange();
        }
    }

    private static void ClearExchange()
    {
        _activeExchange?.Lease.Dispose();
        _activeExchange = null;
        ExchangeExpiry.Change(Timeout.Infinite, Timeout.Infinite);
    }

    public void ReceiveExchangeStart(AuxTransferType type, ClipboardVersion version, ClipboardTransferBuffer buffer)
    {
        if (_stopped || !isActive() || !canShare()) return;
        lock (Versions)
        {
            uint sequence = WindowsClipboardHelper.GetSequenceNumber();
            ObserveLocal(sequence);
            if (_currentVersion is { } local && !version.WinsOver(local)) return;
            if (_activeExchange is { } current && !version.WinsOver(current.Version)) return;
            if (buffer.Open() is not { } lease) return;

            _activeExchange?.Lease.Dispose();
            var idle = cacheIdle?.Invoke() ?? TimeSpan.FromSeconds(OsmiumSettings.DefaultClipboardCacheIdleSeconds);
            KeepExchange(new ActiveExchange(this, peerDevice, type, version, buffer, lease, sequence, idle, 0));
        }
    }

    private static void KeepExchange(ActiveExchange exchange)
    {
        _activeExchange = exchange with
        {
            Deadline = Environment.TickCount64 + (long)exchange.Idle.TotalMilliseconds
        };
        ExchangeExpiry.Change(exchange.Idle, Timeout.InfiniteTimeSpan);
    }

    private bool TryForwardExchange(uint sequence, bool selected)
    {
        lock (Versions)
        {
            if (peerDevice == null || (!selected && isDestination?.Invoke() != true) ||
                _activeExchange is not { } exchange || exchange.Sequence != sequence ||
                exchange.Owner._stopped || exchange.SourcePeer == peerDevice ||
                !channel.CanForwardClipboardType(exchange.Type) ||
                !canShare() || exchange.Type == AuxTransferType.ClipboardImage && !imagesEnabled()) return false;

            if (_forwarded == exchange.Version) return true;
            if (exchange.Buffer.Open() is not { } source) return false;
            if (source.Length > maxBytes())
            {
                channel.ReportClipboardTooLarge(exchange.Type, source.Length);
                source.Dispose();
                return true;
            }

            KeepExchange(exchange);
            _forwarded = exchange.Version;
            _ = Task.Run(() => ForwardExchangeAsync(exchange, source));
            return true;
        }
    }

    private async Task ForwardExchangeAsync(ActiveExchange exchange, Stream source)
    {
        bool CanSend() => !_stopped && !exchange.Owner._stopped && isActive() && canShare();
        Stream? pending = source;
        for (int attempt = 1; pending != null && attempt <= MaxAttempts; attempt++)
        {
            if (await channel.SendClipboardAsync(exchange.Type, pending,
                    exchange.Version with { RequestId = 0 }, CanSend).ConfigureAwait(false)) return;
            if (attempt == MaxAttempts || !CanSend()) return;
            await Task.Delay(150 * attempt).ConfigureAwait(false);
            lock (Versions)
                pending = _activeExchange?.Buffer == exchange.Buffer ? exchange.Buffer.Open() : null;
        }
    }

    public void ExpectControllerCopy(uint request)
    {
        lock (_gate)
        {
            if (!_stopped && isActive())
                _copyIntent = (request, WindowsClipboardHelper.GetSequenceNumber(), Environment.TickCount64 + 2000, null);
        }
    }

    public void EnableFileExchange() => channel.SetFileOfferCallbacks(CanPublishVersion, RecordFileOffer);

    private void RecordFileOffer(uint sequence, ClipboardVersion? version, ClipboardFileExchange? exchange)
    {
        RecordRemoteWrite(sequence, version);
        lock (Versions)
            _fileExchange = exchange != null && peerDevice != null ? (exchange, peerDevice) : null;
    }

    private bool CanPublishVersion(ClipboardVersion? version)
    {
        if (_stopped || !isActive()) return false;
        if (version is not { } incoming) return true;
        lock (Versions)
        {
            ObserveLocal(WindowsClipboardHelper.GetSequenceNumber());
            return _currentVersion is not { } current || incoming.WinsOver(current);
        }
    }

    public void RecordRemoteWrite(uint sequence) => RecordRemoteWrite(sequence, null);

    private void RecordRemoteWrite(uint sequence, ClipboardVersion? version)
    {
        Volatile.Write(ref _remoteWriteSequence, sequence);
        AuxTransferChannel.InvalidateClipboardFiles(sequence);
        lock (Versions)
        {
            _versionSequence = sequence;
            _currentVersion = version;
            _fileExchange = null;
            if (_activeExchange is { } exchange)
            {
                if (exchange.Owner == this && exchange.Version == version)
                    _activeExchange = exchange with { Sequence = sequence };
                else
                    ClearExchange();
            }
        }
    }

    public bool WriteRemote(ClipboardVersion? version, Func<Func<bool>, Action<uint>, bool> write)
    {
        if (_stopped || !isActive() || !canShare()) return false;
        bool superseded = false;
        bool IsCurrent()
        {
            if (_stopped || !isActive() || !canShare()) return false;
            superseded = !CanPublishVersion(version);
            return !superseded;
        }
        // A superseded item has been resolved; retrying it cannot change the result.
        return write(IsCurrent, seq => RecordRemoteWrite(seq, version)) || superseded;
    }

    private static void ObserveLocal(uint sequence)
    {
        if (_versionSequence == sequence) return;
        _currentVersion = _versionSequence.HasValue && !WindowsClipboardHelper.HasRemoteOrigin()
            ? ClipboardVersion.Now(sequence) : null;
        _versionSequence = sequence;
        _fileExchange = null;
        if (_activeExchange is { } exchange && exchange.Sequence != sequence)
            ClearExchange();
    }

    private ClipboardVersion? ReadVersion(uint sequence, bool selected)
    {
        lock (Versions)
        {
            ObserveLocal(sequence);
            if (WindowsClipboardHelper.HasRemoteOrigin() || sequence == Volatile.Read(ref _remoteWriteSequence))
            {
                if ((!selected && isDestination?.Invoke() != true) || peerDevice == null ||
                    _fileExchange is not { Offer.IsRetired: false } files || files.Source == peerDevice ||
                    _currentVersion is not { } exchange) return null;
                return exchange with { RequestId = 0 };
            }

            var version = _currentVersion ??= ClipboardVersion.Now(sequence);
            if (_copyIntent is { Request: > 0 } intent && intent.Before != sequence &&
                (intent.Copied == null || intent.Copied == sequence) &&
                Environment.TickCount64 <= intent.Deadline)
            {
                _copyIntent.Copied = sequence;
                return version with { RequestId = intent.Request, FromController = true };
            }
            return version;
        }
    }

    public void Check(bool refresh = false, bool refreshFiles = false, bool selected = false)
    {
        if (!isActive()) return;
        lock (_gate)
        {
            uint sequence = WindowsClipboardHelper.GetSequenceNumber();
            AuxTransferChannel.InvalidateClipboardFiles(sequence);
            if (_stopped || TryForwardExchange(sequence, selected) ||
                ReadVersion(sequence, selected) is not { } version) return;

            ClipboardFileExchange? fileExchange;
            lock (Versions) fileExchange = _versionSequence == sequence ? _fileExchange?.Offer : null;
            bool hasFiles = fileExchange != null || WindowsClipboardHelper.HasDropFiles();
            bool sharing = canShare();
            if (!selected && !hasFiles && isDestination?.Invoke() == false) return;
            if (!refresh && !(refreshFiles && hasFiles) && _scheduledSequence == sequence &&
                _scheduledWithSharing == sharing) return;

            _scheduledSequence = sequence;
            _scheduledWithSharing = sharing;
            int generation = Interlocked.Increment(ref _generation);
            _ = Task.Run(() => SyncAsync(generation, sequence, hasFiles, version, fileExchange));
        }
    }

    public void Stop()
    {
        lock (_gate)
        {
            _stopped = true;
            Interlocked.Increment(ref _generation);
            lock (Versions)
                if (_activeExchange?.Owner == this) ClearExchange();
        }
    }

    private async Task SyncAsync(int generation, uint sequence, bool hasFiles, ClipboardVersion version,
        ClipboardFileExchange? fileExchange)
    {
        bool IsCurrent() => !_stopped && generation == Volatile.Read(ref _generation) && isActive();
        bool CanSendContent() => IsCurrent() && canShare();
        bool CanSendSnapshot() => CanSendContent() && WindowsClipboardHelper.GetSequenceNumber() == sequence;

        try
        {
            // The first clipboard change can arrive before the peer's feature configuration.
            for (int attempt = 1; attempt < MaxAttempts && !channel.ClipboardCapabilitiesKnown; attempt++)
            {
                if (!IsCurrent()) return;
                await Task.Delay(100 * attempt).ConfigureAwait(false);
            }

            if (hasFiles)
            {
                for (int attempt = 1; attempt <= MaxAttempts; attempt++)
                {
                    if (!IsCurrent() || WindowsClipboardHelper.GetSequenceNumber() != sequence) return;
                    bool sent = fileExchange != null
                        ? await channel.PublishClipboardFileExchangeAsync(fileExchange, IsCurrent).ConfigureAwait(false)
                        : await channel.PublishWindowsFileClipboardAsync(IsCurrent, version).ConfigureAwait(false);
                    if (sent) return;
                    if (attempt < MaxAttempts) await Task.Delay(150 * attempt).ConfigureAwait(false);
                }

                if (IsCurrent() && WindowsClipboardHelper.GetSequenceNumber() == sequence)
                    channel.LogClipboardFailure("file selection could not be read or sent");
                return;
            }

            if (!IsCurrent()) return;
            channel.WithdrawWindowsFileClipboard(IsCurrent);
            if (!CanSendContent()) return;

            bool hasText = WindowsClipboardHelper.HasUnicodeText();
            bool hasHtml = channel.PeerSupportsClipboardHtml && WindowsClipboardHelper.HasHtml();
            var type = hasHtml ? AuxTransferType.ClipboardHtml : hasText ? AuxTransferType.ClipboardText
                : AuxTransferType.ClipboardImage;
            if (!hasHtml && !hasText && (!imagesEnabled() || !WindowsClipboardHelper.HasDibImage())) return;

            byte[]? payload = null;
            string? plain = null;
            for (int attempt = 1; attempt <= MaxAttempts; attempt++)
            {
                if (!CanSendContent() || WindowsClipboardHelper.GetSequenceNumber() != sequence)
                {
                    if (CanSendContent()) Check();
                    return;
                }

                if (hasText && WindowsClipboardHelper.TryReadText(out string text))
                    plain = text;

                if (hasHtml && (!hasText || plain != null) &&
                    WindowsClipboardHelper.TryReadHtml((int)maxBytes(), out string html))
                {
                    payload = JsonSerializer.SerializeToUtf8Bytes([plain ?? string.Empty, html],
                        ClipboardWireJsonContext.Default.StringArray);
                    if (payload.Length <= maxBytes()) break;
                    if (plain == null) break;
                }
                else if (!hasHtml && plain != null)
                {
                    break;
                }
                else if (type == AuxTransferType.ClipboardImage &&
                    WindowsClipboardHelper.TryReadDib(MaxRawImageBytes, out byte[] dib))
                {
                    payload = WindowsClipboardHelper.CompressDib(dib);
                    break;
                }

                if (attempt < MaxAttempts) await Task.Delay(60 * attempt).ConfigureAwait(false);
            }

            if ((payload == null || payload.Length > maxBytes()) && plain is { Length: > 0 })
            {
                type = AuxTransferType.ClipboardText;
                payload = Encoding.UTF8.GetBytes(plain);
            }

            if (!CanSendContent()) return;
            if (WindowsClipboardHelper.GetSequenceNumber() != sequence)
            {
                Check();
                return;
            }
            if (payload == null)
            {
                if (plain == null) channel.LogClipboardFailure("could not read the selected format");
                return;
            }
            if (payload.Length > maxBytes())
            {
                channel.ReportClipboardTooLarge(type, payload.Length);
                return;
            }

            for (int attempt = 1; attempt <= MaxAttempts; attempt++)
            {
                Task<bool> pending;
                lock (_gate)
                {
                    if (!CanSendSnapshot()) return;

                    pending = channel.SendClipboardAsync(type, payload, version,
                        () => !_stopped && isActive() && canShare());
                }

                if (await pending.ConfigureAwait(false)) return;
                if (attempt < MaxAttempts) await Task.Delay(150 * attempt).ConfigureAwait(false);
            }
            if (CanSendSnapshot()) channel.LogClipboardFailure("peer did not confirm delivery");
        }
        catch (ObjectDisposedException)
        {
            // The session can close while a clipboard read or transfer is in progress.
        }
    }
}
