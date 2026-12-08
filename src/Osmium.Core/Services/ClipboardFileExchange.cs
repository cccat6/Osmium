using Osmium.Core.Network;

namespace Osmium.Core.Services;

// A controller can publish an authorized file offer before downloading it.
// The first consumer requests it; all consumers open readers on that response.
internal sealed class ClipboardFileExchange(
    WindowsFileClipboard owner, uint revision, ClipboardVersion version, uint sequence)
{
    private readonly object _gate = new();
    private readonly TaskCompletionSource<Batch?> _ready = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private Stream? _clipboardLease;
    private Task<IReadOnlyList<string>?>? _localFiles;
    private uint _sequence = sequence;
    private int _waiters;
    private bool _started;
    private bool _retired;
    private long _lastAccess = Environment.TickCount64;

    internal uint Revision => revision;
    internal ClipboardVersion Version => version;
    internal WindowsFileClipboard Owner => owner;
    internal bool IsCurrent => !IsRetired &&
        Volatile.Read(ref _sequence) == WindowsClipboardHelper.GetSequenceNumber();
    internal void UpdateSequence(uint value) => Volatile.Write(ref _sequence, value);
    internal bool IsIdle(long timeoutMs) =>
        Environment.TickCount64 - Volatile.Read(ref _lastAccess) >= timeoutMs;
    internal bool IsRetired
    {
        get { lock (_gate) return _retired; }
    }

    internal sealed record Batch(ClipboardTransferBuffer Buffer, long Bytes, int Items, string Summary);

    internal async Task<AuxTransferChannel.ClipboardFileBatch?> OpenAsync()
    {
        bool start;
        lock (_gate)
        {
            if (_retired) return null;
            Volatile.Write(ref _lastAccess, Environment.TickCount64);
            start = !_started;
            _started = true;
            _waiters++;
        }

        try
        {
            if (start) owner.RequestExchange(this);
            var batch = await _ready.Task.ConfigureAwait(false);
            return batch?.Buffer.Open() is { } reader
                ? new AuxTransferChannel.ClipboardFileBatch(0, batch.Items, batch.Bytes, batch.Summary, reader)
                : null;
        }
        finally
        {
            lock (_gate)
            {
                _waiters--;
                ReleaseIfRetired();
            }
        }
    }

    internal Task<IReadOnlyList<string>?> MaterializeAsync(AuxTransferChannel channel, Func<bool> keepReading)
    {
        lock (_gate)
        {
            if (_localFiles is { IsCompleted: false } ||
                _localFiles is { IsCompletedSuccessfully: true, Result: not null }) return _localFiles;

            return _localFiles = Task.Run(async () =>
                await OpenAsync().ConfigureAwait(false) is { } batch
                    ? await channel.MaterializeClipboardBatchAsync(batch, keepReading).ConfigureAwait(false)
                    : null);
        }
    }

    internal void Publish(Batch batch)
    {
        lock (_gate)
        {
            if (_ready.Task.IsCompleted) return;
            _clipboardLease = batch.Buffer.Open();
            _ready.TrySetResult(_clipboardLease != null ? batch : null);
            ReleaseIfRetired();
        }
    }

    internal void Fail() => _ready.TrySetResult(null);

    internal void Retire()
    {
        lock (_gate)
        {
            _retired = true;
            ReleaseIfRetired();
        }
    }

    private void ReleaseIfRetired()
    {
        if (!_retired || _waiters != 0) return;
        _clipboardLease?.Dispose();
        _clipboardLease = null;
    }
}
