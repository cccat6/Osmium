using System.Text;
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
            if (!IsCurrent() || WindowsClipboardHelper.GetSequenceNumber() != sequence) return;
            if (channel.PublishWindowsFileClipboard() || hasFiles) return;
            if (!CanSendContent()) return;

            bool hasText = WindowsClipboardHelper.HasUnicodeText();
            if (!hasText && (!imagesEnabled() || !WindowsClipboardHelper.HasDibImage())) return;
            var type = hasText ? AuxTransferType.ClipboardText : AuxTransferType.ClipboardImage;
            byte[]? payload = null;
            for (int attempt = 1; attempt <= MaxAttempts && CanSendSnapshot(); attempt++)
            {
                if (hasText && WindowsClipboardHelper.TryReadText(out string text))
                {
                    if (text.Length == 0) return;
                    payload = Encoding.UTF8.GetBytes(text);
                    break;
                }
                if (!hasText && WindowsClipboardHelper.TryReadDib(MaxRawImageBytes, out byte[] dib))
                {
                    payload = WindowsClipboardHelper.CompressDib(dib);
                    break;
                }
                if (attempt < MaxAttempts) await Task.Delay(60 * attempt).ConfigureAwait(false);
            }

            if (!CanSendContent()) return;
            if (WindowsClipboardHelper.GetSequenceNumber() != sequence)
            {
                Check();
                return;
            }
            if (payload == null)
            {
                channel.LogClipboardFailure("could not read the selected format");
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
