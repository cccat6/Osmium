using System.Text;
using System.Text.Json;
using Osmium.Core.Network;

namespace Osmium.Core.Services;

public sealed class WindowsClipboardSync(
    AuxTransferChannel channel, Func<bool> isActive, Func<bool> canShare, Func<bool> imagesEnabled, Func<long> maxBytes)
{
    private const int MaxAttempts = 3;
    private const int MaxRawImageBytes = 64 * 1024 * 1024;

    private readonly object _gate = new();
    private uint? _scheduledSequence;
    private bool _scheduledWithSharing;
    private int _generation;
    private bool _stopped;
    private static long _remoteWriteSequence = -1;

    public void RecordRemoteWrite(uint sequence) => Volatile.Write(ref _remoteWriteSequence, sequence);

    public void Check(bool refresh = false, bool refreshFiles = false)
    {
        if (!isActive()) return;
        lock (_gate)
        {
            uint sequence = WindowsClipboardHelper.GetSequenceNumber();
            if (_stopped || sequence == Volatile.Read(ref _remoteWriteSequence) ||
                WindowsClipboardHelper.HasRemoteOrigin()) return;

            bool hasFiles = WindowsClipboardHelper.HasDropFiles();
            bool sharing = canShare();
            if (!refresh && !(refreshFiles && hasFiles) && _scheduledSequence == sequence &&
                _scheduledWithSharing == sharing) return;

            _scheduledSequence = sequence;
            _scheduledWithSharing = sharing;
            int generation = Interlocked.Increment(ref _generation);
            _ = Task.Run(() => SyncAsync(generation, sequence, hasFiles));
        }
    }

    public void Stop()
    {
        lock (_gate)
        {
            _stopped = true;
            Interlocked.Increment(ref _generation);
        }
    }

    private async Task SyncAsync(int generation, uint sequence, bool hasFiles)
    {
        bool IsCurrent() => generation == Volatile.Read(ref _generation) && isActive() &&
            sequence != Volatile.Read(ref _remoteWriteSequence);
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
                    if (await channel.PublishWindowsFileClipboardAsync(IsCurrent).ConfigureAwait(false)) return;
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

                    // The clipboard lane cancels the previous transfer when submitting a new one.
                    // Serialize submissions so an older snapshot cannot replace a newer one.
                    pending = channel.SendClipboardAsync(type, payload, CanSendSnapshot);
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
