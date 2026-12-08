namespace Osmium.Core.Services;

internal static class ClipboardMemoryBudget
{
    private static long _reserved;

    public static IDisposable? Reserve(long bytes, long limit)
    {
        long current;
        do
        {
            current = Volatile.Read(ref _reserved);
            if (bytes < 0 || bytes > limit - current) return null;
        }
        while (Interlocked.CompareExchange(ref _reserved, current + bytes, current) != current);

        return new Reservation(bytes);
    }

    private sealed class Reservation(long bytes) : IDisposable
    {
        private long _size = bytes;

        public void Dispose() => Interlocked.Add(ref _reserved, -Interlocked.Exchange(ref _size, 0));
    }
}
