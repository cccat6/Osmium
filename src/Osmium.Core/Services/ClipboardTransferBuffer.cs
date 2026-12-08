namespace Osmium.Core.Services;

internal interface IProgressiveClipboardStream
{
    bool Failed { get; }
    bool IsReady(int bytes);
}

// The receiver publishes a contiguous prefix. Every forwarding session has
// its own cursor, but all of them read the same reserved memory.
public sealed class ClipboardTransferBuffer
{
    private readonly IDisposable _reservation;
    private byte[]? _bytes;
    private readonly int _length;
    private int _references = 1;
    private int _available;
    private volatile bool _failed;

    internal ClipboardTransferBuffer(int length, IDisposable reservation)
    {
        _reservation = reservation;
        _length = length;
        _bytes = new byte[length];
    }

    internal byte[] Bytes => _bytes ?? throw new ObjectDisposedException(nameof(ClipboardTransferBuffer));
    internal bool Failed => _failed;

    internal void Append(ReadOnlySpan<byte> bytes)
    {
        int offset = _available;
        bytes.CopyTo(Bytes.AsSpan(offset));
        Volatile.Write(ref _available, offset + bytes.Length);
    }

    internal void Fail() => _failed = true;

    internal void Release()
    {
        if (Interlocked.Decrement(ref _references) != 0) return;
        _bytes = null;
        _reservation.Dispose();
    }

    internal Stream? Open()
    {
        int count;
        do
        {
            count = Volatile.Read(ref _references);
            if (count == 0 || _failed) return null;
        }
        while (Interlocked.CompareExchange(ref _references, count + 1, count) != count);
        return new Reader(this);
    }

    private sealed class Reader(ClipboardTransferBuffer source) : Stream, IProgressiveClipboardStream
    {
        private ClipboardTransferBuffer? _source = source;
        private int _position;

        private ClipboardTransferBuffer Source => _source ?? throw new ObjectDisposedException(nameof(Reader));
        public bool Failed => Source.Failed;
        public bool IsReady(int bytes) =>
            _position + Math.Min(Length - _position, bytes) <= Volatile.Read(ref Source._available);
        public override long Length => Source._length;
        public override long Position { get => _position; set => throw new NotSupportedException(); }
        public override bool CanRead => _source != null;
        public override bool CanSeek => false;
        public override bool CanWrite => false;

        public override int Read(byte[] buffer, int offset, int count)
        {
            var current = Source;
            int length = Math.Min(count, Volatile.Read(ref current._available) - _position);
            current.Bytes.AsSpan(_position, length).CopyTo(buffer.AsSpan(offset, length));
            _position += length;
            return length;
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) Interlocked.Exchange(ref _source, null)?.Release();
            base.Dispose(disposing);
        }

        public override void Flush() => throw new NotSupportedException();
        public override long Seek(long offset, SeekOrigin origin) => throw new NotSupportedException();
        public override void SetLength(long value) => throw new NotSupportedException();
        public override void Write(byte[] buffer, int offset, int count) => throw new NotSupportedException();
    }
}
