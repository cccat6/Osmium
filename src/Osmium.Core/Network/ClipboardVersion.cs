using System.Buffers.Binary;

namespace Osmium.Core.Network;

public readonly record struct ClipboardVersion(long CopiedAtUnixMs, uint Revision, uint RequestId = 0, bool FromController = false)
{
    internal const int WireSize = 17;

    public static ClipboardVersion Now(uint revision) => new(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds(), revision);

    public bool WinsOver(ClipboardVersion current) =>
        CopiedAtUnixMs > current.CopiedAtUnixMs ||
        (CopiedAtUnixMs == current.CopiedAtUnixMs && FromController && !current.FromController);

    internal void Write(Span<byte> bytes)
    {
        BinaryPrimitives.WriteInt64LittleEndian(bytes, CopiedAtUnixMs);
        BinaryPrimitives.WriteUInt32LittleEndian(bytes[8..], Revision);
        BinaryPrimitives.WriteUInt32LittleEndian(bytes[12..], RequestId);
        bytes[16] = FromController ? (byte)1 : (byte)0;
    }

    internal static ClipboardVersion Read(ReadOnlySpan<byte> bytes) => new(
        BinaryPrimitives.ReadInt64LittleEndian(bytes),
        BinaryPrimitives.ReadUInt32LittleEndian(bytes[8..]),
        BinaryPrimitives.ReadUInt32LittleEndian(bytes[12..]), bytes[16] != 0);
}
