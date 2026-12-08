using System.Buffers.Binary;
using System.Buffers.Text;
using System.Globalization;
using System.IO.Compression;
using System.Runtime.InteropServices;
using System.Text;
using Windows.Graphics.Imaging;
using Windows.Storage.Streams;
using Windows.Win32;
using Windows.Win32.Foundation;
using Windows.Win32.System.Memory;
using Windows.Win32.UI.Shell;
using Windows.Win32.UI.WindowsAndMessaging;

namespace Osmium.Core.Services;

public static class WindowsClipboardHelper
{
    private const uint CfDib = 8;
    private const uint CfUnicodeText = 13;
    private const uint CfHDrop = 15;
    private const uint CfDibV5 = 17;
    private const uint GmemMoveable = 0x0002;
    private const uint GmemZeroInit = 0x0040;
    private const uint DropEffectCopy = 1;
    // 64 MiB of UTF-8 clipboard text can require twice the space as UTF-16.
    private const int MaxClipboardTextBytes = 128 * 1024 * 1024 + sizeof(char);
    private static readonly SemaphoreSlim ClipboardAccess = new(1, 1);

    private static readonly uint CfPreferredDropEffect = RegisterClipboardFormatW("Preferred DropEffect");
    private static readonly uint CfHtml = RegisterClipboardFormatW("HTML Format");
    private static readonly uint CfPng = RegisterClipboardFormatW("PNG");
    private static readonly uint CfOsmiumFileOffer = RegisterClipboardFormatW("Osmium File Clipboard Offer");
    private static readonly uint CfRemoteClipboard = RegisterClipboardFormatW("Osmium Remote Clipboard");

    public static string StagingRootDir
    {
        get;
    } = Path.Combine(Path.GetTempPath(), "OsmiumFileTransfer");

    public static uint GetSequenceNumber() => PInvoke.GetClipboardSequenceNumber();

    internal static bool HasRemoteOrigin() =>
        (CfRemoteClipboard != 0 && IsClipboardFormatAvailable(CfRemoteClipboard)) ||
        (CfOsmiumFileOffer != 0 && IsClipboardFormatAvailable(CfOsmiumFileOffer));

    public static bool HasDropFiles() => IsClipboardFormatAvailable(CfHDrop);

    public static bool HasUnicodeText() => IsClipboardFormatAvailable(CfUnicodeText);

    public static bool HasHtml() => CfHtml != 0 && IsClipboardFormatAvailable(CfHtml);

    public static bool HasDibImage() =>
        IsClipboardFormatAvailable(CfDib) ||
        IsClipboardFormatAvailable(CfDibV5) ||
        (CfPng != 0 && IsClipboardFormatAvailable(CfPng));

    public static bool IsInsideStagingDir(string path)
    {
        if (string.IsNullOrWhiteSpace(path)) return false;
        try
        {
            string fullRoot = Path.GetFullPath(StagingRootDir)
                .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar) + Path.DirectorySeparatorChar;
            string fullPath = Path.GetFullPath(path);
            return fullPath.StartsWith(fullRoot, StringComparison.OrdinalIgnoreCase);
        }
        catch
        {
            return false;
        }
    }

    public static void CleanupOldStagingDirs(TimeSpan maxAge)
    {
        try
        {
            if (!Directory.Exists(StagingRootDir)) return;
            DateTime cutoff = DateTime.UtcNow - maxAge;
            foreach (string roleDir in Directory.EnumerateDirectories(StagingRootDir))
            {
                foreach (string batchDir in Directory.EnumerateDirectories(roleDir))
                {
                    try
                    {
                        var info = new DirectoryInfo(batchDir);
                        if (info.LastWriteTimeUtc < cutoff)
                        {
                            info.Delete(recursive: true);
                        }
                    }
                    catch
                    {
                    }
                }
            }
        }
        catch
        {
        }
    }

    public static long ClearAllStagingCache()
    {
        long freedBytes = 0;
        try
        {
            if (!Directory.Exists(StagingRootDir)) return 0;
            foreach (string file in Directory.EnumerateFiles(StagingRootDir, "*", SearchOption.AllDirectories))
            {
                try
                {
                    freedBytes += new FileInfo(file).Length;
                }
                catch
                {
                }
            }

            foreach (string entry in Directory.EnumerateFileSystemEntries(StagingRootDir))
            {
                try
                {
                    if (Directory.Exists(entry))
                        Directory.Delete(entry, recursive: true);
                    else if (File.Exists(entry))
                        File.Delete(entry);
                }
                catch
                {
                }
            }
        }
        catch
        {
        }

        return freedBytes;
    }

    public static bool TryReadText(out string text)
    {
        text = string.Empty;
        if (!IsClipboardFormatAvailable(CfUnicodeText)) return false;
        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            IntPtr data = GetClipboardData(CfUnicodeText);
            if (data == IntPtr.Zero) return false;

            nuint bytes = GlobalSize(data);
            if (bytes < sizeof(char) || bytes > MaxClipboardTextBytes) return false;
            IntPtr ptr = GlobalLock(data);
            if (ptr == IntPtr.Zero) return false;
            try
            {
                unsafe
                {
                    var chars = new ReadOnlySpan<char>((void*)ptr, (int)bytes / sizeof(char));
                    int terminator = chars.IndexOf('\0');
                    if (terminator < 0) return false;
                    text = new string(chars[..terminator]);
                    return true;
                }
            }
            finally
            {
                GlobalUnlock(data);
            }
        }
        catch
        {
            return false;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    internal static bool TryReadHtml(int maxBytes, out string html)
    {
        html = string.Empty;
        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            if (!TryReadFormatLocked(CfHtml, maxBytes, out byte[] bytes)) return false;
            int start = ReadHtmlOffset(bytes, "StartFragment:"u8);
            int end = ReadHtmlOffset(bytes, "EndFragment:"u8);
            if (start < 0 || end <= start || end > bytes.Length) return false;
            html = Encoding.UTF8.GetString(bytes, start, end - start);
            return true;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    private static int ReadHtmlOffset(ReadOnlySpan<byte> data, ReadOnlySpan<byte> label)
    {
        int field = data[..Math.Min(data.Length, 1024)].IndexOf(label);
        if (field < 0) return -1;
        return Utf8Parser.TryParse(data[(field + label.Length)..], out int offset, out _) ? offset : -1;
    }

    public static bool TrySetHtml(string plain, string html, Action<uint>? onBeforeClose = null)
    {
        if (CfHtml == 0) return TrySetText(plain, onBeforeClose);
        const string prefix = "<html><body><!--StartFragment-->";
        const string suffix = "<!--EndFragment--></body></html>";
        const string header = "Version:1.0\r\nStartHTML:{0:D10}\r\nEndHTML:{1:D10}\r\nStartFragment:{2:D10}\r\nEndFragment:{3:D10}\r\n";
        int startHtml = string.Format(CultureInfo.InvariantCulture, header, 0, 0, 0, 0).Length;
        int startFragment = startHtml + prefix.Length;
        int endFragment = startFragment + Encoding.UTF8.GetByteCount(html);
        string formatted = string.Format(CultureInfo.InvariantCulture, header,
            startHtml, endFragment + suffix.Length, startFragment, endFragment);
        return TrySetTextFormats(plain, Encoding.UTF8.GetBytes(formatted + prefix + html + suffix + "\0"), onBeforeClose);
    }

    public static bool TrySetText(string text, Action<uint>? onBeforeClose = null) =>
        TrySetTextFormats(text, null, onBeforeClose);

    private static bool TrySetTextFormats(string text, byte[]? html, Action<uint>? onBeforeClose)
    {
        byte[] plain = Encoding.Unicode.GetBytes((text ?? string.Empty) + "\0");
        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            if (!BeginRemoteWrite() || !TryWriteFormatLocked(CfUnicodeText, plain)) return false;
            bool ok = html == null || TryWriteFormatLocked(CfHtml, html);
            onBeforeClose?.Invoke(PInvoke.GetClipboardSequenceNumber());
            return ok;
        }
        catch
        {
            return false;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    public static bool TryReadDib(int maxRawBytes, out byte[] dibBytes)
    {
        dibBytes = [];
        int cap = Math.Max(1024, maxRawBytes);
        byte[]? pngBytes = null;

        if (!HasDibImage()) return false;
        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            if (TryReadFormatLocked(CfDib, cap, out byte[] raw) && raw.Length >= 40)
            {
                dibBytes = raw;
                return true;
            }

            if (TryReadFormatLocked(CfDibV5, cap, out raw) && raw.Length >= 40)
            {
                dibBytes = raw;
                return true;
            }

            if (CfPng != 0 && TryReadFormatLocked(CfPng, cap, out raw) && raw.Length >= 8)
            {
                pngBytes = raw;
            }
        }
        catch
        {
            return false;
        }
        finally
        {
            ReleaseClipboard(owner);
        }

        return pngBytes != null && TryConvertPngToDib(pngBytes, cap, out dibBytes);
    }

    public static bool TrySetDib(byte[] dibBytes, Action<uint>? onBeforeClose = null)
    {
        if (dibBytes == null || dibBytes.Length < 40) return false;


        TryConvertDibToPng(dibBytes, out byte[]? pngBytes);
        uint headerSize = BinaryPrimitives.ReadUInt32LittleEndian(dibBytes);
        uint primaryDibFormat = headerSize == 124 ? CfDibV5 : CfDib;

        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            if (!BeginRemoteWrite()) return false;
            if (!TryWriteFormatLocked(primaryDibFormat, dibBytes)) return false;

            if (CfPng != 0 && pngBytes != null && pngBytes.Length >= 8)
            {
                TryWriteFormatLocked(CfPng, pngBytes);
            }

            onBeforeClose?.Invoke(PInvoke.GetClipboardSequenceNumber());
            return true;
        }
        catch
        {
            return false;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    private static bool TryReadFormatLocked(uint format, int maxBytes, out byte[] data)
    {
        data = [];
        if (!IsClipboardFormatAvailable(format)) return false;
        IntPtr hData = GetClipboardData(format);
        if (hData == IntPtr.Zero) return false;

        nuint size = GlobalSize(hData);
        if (size == 0 || size > (nuint)maxBytes) return false;

        IntPtr ptr = GlobalLock(hData);
        if (ptr == IntPtr.Zero) return false;
        try
        {
            data = new byte[(int)size];
            Marshal.Copy(ptr, data, 0, data.Length);
            return true;
        }
        finally
        {
            GlobalUnlock(hData);
        }
    }

    private static bool TryWriteFormatLocked(uint format, byte[] data)
    {
        IntPtr hGlobal = GlobalAlloc(GmemMoveable | GmemZeroInit, (UIntPtr)data.Length);
        if (hGlobal == IntPtr.Zero) return false;

        IntPtr ptr = GlobalLock(hGlobal);
        if (ptr == IntPtr.Zero)
        {
            GlobalFree(hGlobal);
            return false;
        }

        try
        {
            Marshal.Copy(data, 0, ptr, data.Length);
        }
        finally
        {
            GlobalUnlock(hGlobal);
        }

        if (SetClipboardData(format, hGlobal) == IntPtr.Zero)
        {
            GlobalFree(hGlobal);
            return false;
        }

        return true;
    }

    public static byte[]? BuildBmpFromDib(byte[] dibBytes)
    {
        if (dibBytes == null || dibBytes.Length < 40) return null;
        uint header = BinaryPrimitives.ReadUInt32LittleEndian(dibBytes.AsSpan(0, 4));
        if (header is not (40 or 52 or 56 or 108 or 124) || header >= dibBytes.Length) return null;

        int width = BinaryPrimitives.ReadInt32LittleEndian(dibBytes.AsSpan(4, 4));
        int height = Math.Abs(BinaryPrimitives.ReadInt32LittleEndian(dibBytes.AsSpan(8, 4)));
        ushort depth = BinaryPrimitives.ReadUInt16LittleEndian(dibBytes.AsSpan(14, 2));
        uint compression = BinaryPrimitives.ReadUInt32LittleEndian(dibBytes.AsSpan(16, 4));
        if (width <= 0 || height <= 0 || depth is not (1 or 4 or 8 or 16 or 24 or 32) ||
            compression is not (0 or 3 or 6))
        {
            return null;
        }

        uint palette = BinaryPrimitives.ReadUInt32LittleEndian(dibBytes.AsSpan(32, 4));
        if (palette > 256) return null;

        long paletteEntries = palette == 0 && depth <= 8 ? (1L << depth) : palette;
        long maskBytes = header == 40 && compression != 0 ? (compression == 6 ? 16L : 12L) : 0L;
        long pixelOffset = header + paletteEntries * 4L + maskBytes;
        long rowBytes = ((width * (long)depth + 31L) / 32L) * 4L;
        if (pixelOffset + rowBytes * height > dibBytes.Length) return null;

        const int bmpHeaderSize = 14;
        byte[] bmp = new byte[bmpHeaderSize + dibBytes.Length];
        bmp[0] = (byte)'B';
        bmp[1] = (byte)'M';
        BinaryPrimitives.WriteUInt32LittleEndian(bmp.AsSpan(2, 4), (uint)bmp.Length);
        BinaryPrimitives.WriteUInt32LittleEndian(bmp.AsSpan(10, 4), (uint)(bmpHeaderSize + pixelOffset));
        System.Buffer.BlockCopy(dibBytes, 0, bmp, bmpHeaderSize, dibBytes.Length);
        return bmp;
    }

    public static bool TryConvertPngToDib(byte[] pngBytes, int maxRawBytes, out byte[] dibBytes)
    {
        dibBytes = [];
        if (pngBytes == null || pngBytes.Length < 8) return false;
        try
        {
            using var ras = new InMemoryRandomAccessStream();
            using (var writer = new DataWriter(ras.GetOutputStreamAt(0)))
            {
                writer.WriteBytes(pngBytes);
                writer.StoreAsync().AsTask().GetAwaiter().GetResult();
                writer.DetachStream();
            }

            ras.Seek(0);
            var decoder = BitmapDecoder.CreateAsync(ras).AsTask().GetAwaiter().GetResult();
            int w = checked((int)decoder.PixelWidth);
            int h = checked((int)decoder.PixelHeight);
            long pixelBytes = (long)w * h * 4L;
            if (w <= 0 || h <= 0 || pixelBytes + 40 > maxRawBytes) return false;

            var pixelData = decoder.GetPixelDataAsync(
                BitmapPixelFormat.Bgra8,
                BitmapAlphaMode.Straight,
                new BitmapTransform(),
                ExifOrientationMode.RespectExifOrientation,
                ColorManagementMode.DoNotColorManage).AsTask().GetAwaiter().GetResult();
            byte[] src = pixelData.DetachPixelData();
            if (src.Length < pixelBytes) return false;

            byte[] dib = new byte[40 + (int)pixelBytes];
            BinaryPrimitives.WriteUInt32LittleEndian(dib.AsSpan(0, 4), 40);
            BinaryPrimitives.WriteInt32LittleEndian(dib.AsSpan(4, 4), w);
            BinaryPrimitives.WriteInt32LittleEndian(dib.AsSpan(8, 4), h);
            BinaryPrimitives.WriteUInt16LittleEndian(dib.AsSpan(12, 2), 1);
            BinaryPrimitives.WriteUInt16LittleEndian(dib.AsSpan(14, 2), 32);
            BinaryPrimitives.WriteUInt32LittleEndian(dib.AsSpan(16, 4), 0);
            BinaryPrimitives.WriteUInt32LittleEndian(dib.AsSpan(20, 4), (uint)pixelBytes);

            int rowBytes = w * 4;
            for (int y = 0; y < h; y++)
            {
                System.Buffer.BlockCopy(src, (h - 1 - y) * rowBytes, dib, 40 + y * rowBytes, rowBytes);
            }

            dibBytes = dib;
            return true;
        }
        catch
        {
            return false;
        }
    }

    public static bool TryConvertDibToPng(byte[] dibBytes, out byte[]? pngBytes)
    {
        pngBytes = null;
        byte[]? bmp = BuildBmpFromDib(dibBytes);
        if (bmp == null) return false;
        try
        {
            using var inStream = new InMemoryRandomAccessStream();
            using (var writer = new DataWriter(inStream.GetOutputStreamAt(0)))
            {
                writer.WriteBytes(bmp);
                writer.StoreAsync().AsTask().GetAwaiter().GetResult();
                writer.DetachStream();
            }

            inStream.Seek(0);
            var decoder = BitmapDecoder.CreateAsync(inStream).AsTask().GetAwaiter().GetResult();
            var pixelData = decoder.GetPixelDataAsync(
                BitmapPixelFormat.Bgra8,
                BitmapAlphaMode.Straight,
                new BitmapTransform(),
                ExifOrientationMode.IgnoreExifOrientation,
                ColorManagementMode.DoNotColorManage).AsTask().GetAwaiter().GetResult();
            byte[] pixels = pixelData.DetachPixelData();

            using var outStream = new InMemoryRandomAccessStream();
            var encoder = BitmapEncoder.CreateAsync(BitmapEncoder.PngEncoderId, outStream)
                .AsTask().GetAwaiter().GetResult();
            encoder.SetPixelData(
                BitmapPixelFormat.Bgra8,
                BitmapAlphaMode.Straight,
                decoder.PixelWidth,
                decoder.PixelHeight,
                96.0,
                96.0,
                pixels);
            encoder.FlushAsync().AsTask().GetAwaiter().GetResult();

            uint outLen = checked((uint)outStream.Size);
            if (outLen < 8) return false;
            outStream.Seek(0);
            byte[] result = new byte[outLen];
            using (var reader = new DataReader(outStream.GetInputStreamAt(0)))
            {
                reader.LoadAsync(outLen).AsTask().GetAwaiter().GetResult();
                reader.ReadBytes(result);
                reader.DetachStream();
            }

            pngBytes = result;
            return true;
        }
        catch
        {
            return false;
        }
    }

    public static bool TryReadDropFiles(out List<string> paths) => TryReadDropFiles(out paths, out _);

    internal static bool TryReadDropFiles(out List<string> paths, out uint sequence)
    {
        paths = [];
        sequence = 0;
        if (!IsClipboardFormatAvailable(CfHDrop)) return false;
        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            IntPtr hDrop = GetClipboardData(CfHDrop);
            if (hDrop == IntPtr.Zero) return false;

            uint count = DragQueryFileW(hDrop, 0xFFFFFFFF, null, 0);
            if (count == 0 || count > 4096) return false;

            var result = new List<string>((int)count);
            for (uint i = 0; i < count; i++)
            {
                uint charLen = DragQueryFileW(hDrop, i, null, 0);
                if (charLen == 0 || charLen > 32767) continue;
                var sb = new StringBuilder((int)charLen + 2);
                if (DragQueryFileW(hDrop, i, sb, (uint)sb.Capacity) > 0)
                {
                    result.Add(sb.ToString());
                }
            }

            if (result.Count == 0) return false;
            paths = result;
            sequence = PInvoke.GetClipboardSequenceNumber();
        }
        catch
        {
            return false;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
        paths.RemoveAll(path => !File.Exists(path) && !Directory.Exists(path));
        return paths.Count > 0;
    }

    internal static uint? SetFileOffer(Action<uint> onBeforeClose)
    {
        if (CfOsmiumFileOffer == 0 || !TryAcquireClipboard(out IntPtr owner)) return null;
        try
        {
            if (!EmptyClipboard() || !TryWriteFormatLocked(CfOsmiumFileOffer, [1])) return null;
            uint sequence = PInvoke.GetClipboardSequenceNumber();
            onBeforeClose(sequence);
            return sequence;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    internal static void ClearFileOffer(uint sequence, Action<uint> onBeforeClose)
    {
        if (!TryAcquireClipboard(out IntPtr owner)) return;
        try
        {
            if (PInvoke.GetClipboardSequenceNumber() == sequence && EmptyClipboard())
                onBeforeClose(PInvoke.GetClipboardSequenceNumber());
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    public static bool TrySetDropFiles(IReadOnlyList<string> paths, Action<uint>? onBeforeClose = null,
        uint? expectedSequence = null)
    {
        if (paths == null || paths.Count == 0) return false;

        var valid = new List<string>(paths.Count);
        foreach (string p in paths)
        {
            if (!string.IsNullOrWhiteSpace(p) && (File.Exists(p) || Directory.Exists(p)))
            {
                valid.Add(Path.GetFullPath(p));
            }
        }

        if (valid.Count == 0) return false;

        var sb = new StringBuilder();
        foreach (string p in valid)
        {
            sb.Append(p);
            sb.Append('\0');
        }

        sb.Append('\0');

        byte[] pathBytes = Encoding.Unicode.GetBytes(sb.ToString());
        int dropFilesSize = Marshal.SizeOf<DropFilesStruct>();
        int totalBytes = dropFilesSize + pathBytes.Length;

        if (!TryAcquireClipboard(out IntPtr owner)) return false;
        try
        {
            if (expectedSequence.HasValue && PInvoke.GetClipboardSequenceNumber() != expectedSequence.Value) return false;
            if (!BeginRemoteWrite()) return false;

            IntPtr hDrop = GlobalAlloc(GmemMoveable | GmemZeroInit, (UIntPtr)totalBytes);
            if (hDrop == IntPtr.Zero) return false;

            IntPtr dropPtr = GlobalLock(hDrop);
            if (dropPtr == IntPtr.Zero)
            {
                GlobalFree(hDrop);
                return false;
            }

            try
            {
                var df = new DropFilesStruct
                {
                    PFiles = (uint)dropFilesSize,
                    PtX = 0,
                    PtY = 0,
                    FNc = 0,
                    FWide = 1
                };
                Marshal.StructureToPtr(df, dropPtr, fDeleteOld: false);
                Marshal.Copy(pathBytes, 0, IntPtr.Add(dropPtr, dropFilesSize), pathBytes.Length);
            }
            finally
            {
                GlobalUnlock(hDrop);
            }

            if (SetClipboardData(CfHDrop, hDrop) == IntPtr.Zero)
            {
                GlobalFree(hDrop);
                return false;
            }

            if (CfPreferredDropEffect != 0)
            {
                IntPtr hEffect = GlobalAlloc(GmemMoveable | GmemZeroInit, (UIntPtr)4);
                if (hEffect != IntPtr.Zero)
                {
                    IntPtr effPtr = GlobalLock(hEffect);
                    if (effPtr != IntPtr.Zero)
                    {
                        try
                        {
                            Marshal.WriteInt32(effPtr, unchecked((int)DropEffectCopy));
                        }
                        finally
                        {
                            GlobalUnlock(hEffect);
                        }

                        if (SetClipboardData(CfPreferredDropEffect, hEffect) == IntPtr.Zero)
                        {
                            GlobalFree(hEffect);
                        }
                    }
                    else
                    {
                        GlobalFree(hEffect);
                    }
                }
            }

            onBeforeClose?.Invoke(PInvoke.GetClipboardSequenceNumber());
            return true;
        }
        catch
        {
            return false;
        }
        finally
        {
            ReleaseClipboard(owner);
        }
    }

    public static byte[] CompressDib(byte[] dibBytes)
    {
        using var ms = new MemoryStream(Math.Max(1024, dibBytes.Length / 4));
        using (var ds = new DeflateStream(ms, CompressionLevel.Optimal, leaveOpen: true))
        {
            ds.Write(dibBytes, 0, dibBytes.Length);
        }

        return ms.ToArray();
    }

    public static byte[]? DecompressDib(byte[] compressed, int maxOutputBytes)
    {
        if (compressed == null || compressed.Length == 0) return null;
        try
        {
            using var input = new MemoryStream(compressed);
            using var ds = new DeflateStream(input, CompressionMode.Decompress);
            using var output = new MemoryStream();
            byte[] buffer = new byte[16384];
            int total = 0;
            int read;
            while ((read = ds.Read(buffer, 0, buffer.Length)) > 0)
            {
                total += read;
                if (total > maxOutputBytes) return null;
                output.Write(buffer, 0, read);
            }

            return output.ToArray();
        }
        catch
        {
            return null;
        }
    }

    private static bool TryAcquireClipboard(out IntPtr owner)
    {
        owner = IntPtr.Zero;
        // With a null owner, Windows can let two threads in this process open
        // the same clipboard. Use a window and keep one transaction in flight.
        if (!ClipboardAccess.Wait(0)) return false;
        bool opened = false;
        try
        {
            owner = CreateWindowExW(0, "STATIC", null, 0, 0, 0, 0, 0, new IntPtr(-3),
                IntPtr.Zero, IntPtr.Zero, IntPtr.Zero);
            if (owner == IntPtr.Zero) return false;

            for (int attempt = 0; attempt < 10; attempt++)
            {
                opened = OpenClipboard(owner);
                if (opened) return true;
                Thread.Sleep(15);
            }
            return false;
        }
        finally
        {
            if (!opened)
            {
                if (owner != IntPtr.Zero) DestroyWindow(owner);
                ClipboardAccess.Release();
            }
        }
    }

    private static void ReleaseClipboard(IntPtr owner)
    {
        try
        {
            PInvoke.CloseClipboard();
            DestroyWindow(owner);
        }
        finally
        {
            ClipboardAccess.Release();
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct DropFilesStruct
    {
        public uint PFiles;
        public int PtX;
        public int PtY;
        public int FNc;
        public int FWide;
    }

    private static bool OpenClipboard(IntPtr hWndNewOwner) => PInvoke.OpenClipboard((HWND)hWndNewOwner);

    private static unsafe IntPtr CreateWindowExW(uint exStyle, string className, string? name, uint style,
        int x, int y, int width, int height, IntPtr parent, IntPtr menu, IntPtr instance, IntPtr parameter)
    {
        fixed (char* pClassName = className)
        fixed (char* pName = name)
        {
            return (IntPtr)PInvoke.CreateWindowExW(
                (WINDOW_EX_STYLE)exStyle, new PCWSTR(pClassName), new PCWSTR(pName), (WINDOW_STYLE)style, x, y,
                width, height, (HWND)parent, (HMENU)menu, (HINSTANCE)instance, (void*)parameter);
        }
    }

    private static bool DestroyWindow(IntPtr window) => PInvoke.DestroyWindow((HWND)window);

    private static bool BeginRemoteWrite() =>
        CfRemoteClipboard != 0 && EmptyClipboard() && TryWriteFormatLocked(CfRemoteClipboard, [1]);

    private static bool EmptyClipboard() => PInvoke.EmptyClipboard();

    private static IntPtr GetClipboardData(uint uFormat) => (IntPtr)PInvoke.GetClipboardData(uFormat);

    private static IntPtr SetClipboardData(uint uFormat, IntPtr hMem) =>
        (IntPtr)PInvoke.SetClipboardData(uFormat, (HANDLE)hMem);

    private static bool IsClipboardFormatAvailable(uint format) => PInvoke.IsClipboardFormatAvailable(format);

    private static unsafe uint RegisterClipboardFormatW(string lpszFormat)
    {
        fixed (char* pLpszFormat = lpszFormat)
        {
            return PInvoke.RegisterClipboardFormatW(new PCWSTR(pLpszFormat));
        }
    }

    private static unsafe uint DragQueryFileW(IntPtr hDrop, uint iFile, StringBuilder? lpszFile, uint cch)
    {
        char[] buffer = lpszFile is null ? [] : new char[checked((int)cch)];
        fixed (char* pBuffer = buffer)
        {
            uint result = PInvoke.DragQueryFileW((HDROP)hDrop, iFile, new PWSTR(pBuffer), cch);
            if (lpszFile is not null && result > 0)
            {
                lpszFile.Clear();
                lpszFile.Append(buffer, 0, (int)result);
            }
            return result;
        }
    }

    private static IntPtr GlobalAlloc(uint uFlags, UIntPtr dwBytes) =>
        (IntPtr)PInvoke.GlobalAlloc((GLOBAL_ALLOC_FLAGS)uFlags, (nuint)dwBytes);

    private static unsafe IntPtr GlobalLock(IntPtr hMem) => (IntPtr)PInvoke.GlobalLock((HGLOBAL)hMem);

    private static bool GlobalUnlock(IntPtr hMem) => PInvoke.GlobalUnlock((HGLOBAL)hMem);

    private static IntPtr GlobalFree(IntPtr hMem) => (IntPtr)PInvoke.GlobalFree((HGLOBAL)hMem);

    private static nuint GlobalSize(IntPtr hMem) => PInvoke.GlobalSize((HGLOBAL)hMem);
}
