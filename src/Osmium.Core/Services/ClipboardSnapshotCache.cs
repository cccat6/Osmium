using System.Diagnostics;

namespace Osmium.Core.Services;

// The active clipboard and each started transfer each hold their own reference.
internal sealed class ClipboardSnapshotCache
{
    private readonly object _gate = new();
    private readonly Timer _expiry;
    private Snapshot? _current;
    private uint? _sequence;
    private long _idleUntil;
    private TimeSpan _idleTime;

    public ClipboardSnapshotCache() => _expiry = new Timer(Expire);

    public Stream? Open(uint sequence, Stream source, long capacity, TimeSpan idleTime,
        int itemCount = 1, string? summary = null)
    {
        lock (_gate)
        {
            if (!ObserveSequence(sequence))
            {
                source.Dispose();
                return null;
            }
            if (_current?.Failed == true) Retire();
            if (_current == null)
            {
                var reservation = ClipboardMemoryBudget.Reserve(source.Length, capacity);
                if (reservation == null)
                {
                    source.Dispose();
                    return null;
                }

                _current = new Snapshot(this, source, reservation, itemCount, summary);
            }
            else
            {
                source.Dispose();
            }

            _idleTime = idleTime;
            Refresh();
            _current.References++;
            return new Reader(_current);
        }
    }

    public void Invalidate(uint sequence)
    {
        lock (_gate) ObserveSequence(sequence);
    }

    private bool ObserveSequence(uint sequence)
    {
        if (_sequence == sequence) return true;
        if (_sequence is uint known && unchecked((int)(sequence - known)) <= 0) return false;
        if (_current != null) Retire();
        _sequence = sequence;
        return true;
    }

    private void Refresh()
    {
        _idleUntil = Environment.TickCount64 + (long)_idleTime.TotalMilliseconds;
        _expiry.Change(_idleTime, Timeout.InfiniteTimeSpan);
    }

    private void Expire(object? state)
    {
        lock (_gate)
        {
            if (_current == null) return;
            long remaining = _idleUntil - Environment.TickCount64;
            if (remaining > 0)
                _expiry.Change(TimeSpan.FromMilliseconds(remaining), Timeout.InfiniteTimeSpan);
            else
                Retire();
        }
    }

    private void Retire()
    {
        var snapshot = _current!;
        _current = null;
        _expiry.Change(Timeout.Infinite, Timeout.Infinite);
        Release(snapshot);
    }

    private void Release(Snapshot snapshot)
    {
        lock (_gate)
        {
            Debug.Assert(snapshot.References > 0);
            if (--snapshot.References != 0) return;
            snapshot.Release();
        }
    }

    internal sealed class Snapshot
    {
        private const int BlockSize = 64 * 1024;
        private readonly object _gate = new();
        private readonly List<byte[]> _blocks = [];
        private int _released;

        public readonly ClipboardSnapshotCache Owner;
        public readonly long Length;
        public readonly int ItemCount;
        public readonly string Summary;
        public int References = 1;
        private long _available;
        private volatile bool _failed;
        private readonly IDisposable _reservation;
        private Stream? _source;
        public bool Failed => _failed;

        public Snapshot(ClipboardSnapshotCache owner, Stream source, IDisposable reservation, int itemCount,
            string? summary)
        {
            Owner = owner;
            _reservation = reservation;
            Length = source.Length;
            ItemCount = itemCount;
            Summary = summary ?? string.Empty;
            _source = source;
        }

        private void StartReading()
        {
            if (_source is not { } source) return;
            _source = null;
            _ = Task.Run(() => Fill(source));
        }

        private async Task Fill(Stream source)
        {
            using (source)
            {
                try
                {
                    long remaining = Length;
                    while (remaining > 0 && Volatile.Read(ref _released) == 0)
                    {
                        byte[] block = new byte[(int)Math.Min(remaining, BlockSize)];
                        await source.ReadExactlyAsync(block).ConfigureAwait(false);
                        lock (_gate)
                        {
                            if (_released != 0) return;
                            _blocks.Add(block);
                            _available += block.Length;
                        }
                        remaining -= block.Length;
                    }
                }
                catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                {
                    _failed = true;
                }
            }
        }

        public bool IsReady(long position, int count)
        {
            lock (_gate)
            {
                StartReading();
                return position + Math.Min(Length - position, count) <= _available;
            }
        }

        public int Read(long position, Span<byte> buffer)
        {
            lock (_gate)
            {
                StartReading();
                int count = (int)Math.Min(buffer.Length, _available - position);
                Debug.Assert(count >= 0);
                int done = 0;
                while (done < count)
                {
                    var block = _blocks[(int)(position / BlockSize)];
                    int offset = (int)(position % BlockSize);
                    int length = Math.Min(count - done, block.Length - offset);
                    block.AsSpan(offset, length).CopyTo(buffer.Slice(done, length));
                    position += length;
                    done += length;
                }
                return count;
            }
        }

        public void Release()
        {
            lock (_gate)
            {
                Volatile.Write(ref _released, 1);
                _blocks.Clear();
                _source?.Dispose();
                _source = null;
                _reservation.Dispose();
            }
        }
    }

    internal sealed class Reader : Stream, IProgressiveClipboardStream
    {
        private Snapshot? _snapshot;
        private long _position;

        private Snapshot Current => _snapshot ?? throw new ObjectDisposedException(nameof(Reader));
        internal Reader(Snapshot snapshot) => _snapshot = snapshot;

        public bool Failed => Current.Failed;
        public int ItemCount => Current.ItemCount;
        public string Summary => Current.Summary;
        public bool IsReady(int bytes) => Current.IsReady(_position, bytes);
        public override long Length => Current.Length;
        public override long Position { get => _position; set => throw new NotSupportedException(); }
        public override bool CanRead => _snapshot != null;
        public override bool CanSeek => false;
        public override bool CanWrite => false;
        public override int Read(byte[] buffer, int offset, int count) => Read(buffer.AsSpan(offset, count));
        public override int Read(Span<byte> buffer)
        {
            int bytes = Current.Read(_position, buffer);
            _position += bytes;
            return bytes;
        }
        protected override void Dispose(bool disposing)
        {
            if (disposing && Interlocked.Exchange(ref _snapshot, null) is { } snapshot)
                snapshot.Owner.Release(snapshot);
            base.Dispose(disposing);
        }
        public override void Flush() => throw new NotSupportedException();
        public override long Seek(long offset, SeekOrigin origin) => throw new NotSupportedException();
        public override void SetLength(long value) => throw new NotSupportedException();
        public override void Write(byte[] buffer, int offset, int count) => throw new NotSupportedException();
    }
}
