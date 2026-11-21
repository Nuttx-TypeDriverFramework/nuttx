using System.Numerics;

namespace Nuttx.PlatformConfig.Compiler;

// These are resolved views of selected typed memory rows, never a second
// product input. Only PoolClassInput and poolBytesLimit come from Pools[].
internal sealed record PoolClassInput(uint BlockBytes, uint BlockCount,
    uint BackingId, IReadOnlyList<uint> PermittedPathIds, int SourceIndex,
    IReadOnlyList<int> PathSourceIndices);
internal sealed record BackingWindow(uint BackingId, ulong Length);
internal sealed record BackingReservation(uint BackingId, ulong Offset,
    ulong Length, bool IsDmaPool);
internal sealed record TranslatedView(uint BackingId, ulong BackingOffset,
    ulong AddressBase, ulong Length, uint CacheLineBytes);
internal sealed record PathConstraint(uint PathId, uint BackingId,
    uint AddressAlignment, uint LengthGranule, uint MaximumBytes,
    uint BoundaryBytes, IReadOnlyList<TranslatedView> DmaViews,
    IReadOnlyList<TranslatedView> CpuViews);
internal sealed record PoolBlock(uint BackingId, ulong BackingOffset,
    uint BlockBytes, uint ClassIndex);
internal sealed record PoolLayout(IReadOnlyList<PoolBlock> Blocks,
    ulong BackingExtentBytes);

internal static class PoolLayoutCompiler
{
    internal static PoolLayout Place(IReadOnlyList<PoolClassInput> classes,
        IReadOnlyList<BackingWindow> backings,
        IReadOnlyList<BackingReservation> reservations,
        IReadOnlyList<PathConstraint> paths, ulong poolBytesLimit)
    {
        if (backings.Any(row => row.BackingId == 0 || row.Length == 0) ||
            backings.Select(row => row.BackingId).Distinct().Count() != backings.Count ||
            paths.Any(row => row.PathId == 0 || row.BackingId == 0) ||
            paths.Select(row => row.PathId).Distinct().Count() != paths.Count)
            throw Bad("duplicate or invalid selected memory identity");
        var backingById = backings.ToDictionary(row => row.BackingId);
        var pathById = paths.ToDictionary(row => row.PathId);
        var inclusions = new Dictionary<uint, List<BackingReservation>>();
        var exclusions = new Dictionary<uint, List<BackingReservation>>();
        foreach (var row in reservations)
        {
            if (!backingById.TryGetValue(row.BackingId, out var backing) ||
                row.Length == 0 || row.Offset > backing.Length ||
                row.Length > backing.Length - row.Offset)
                throw Bad("reservation exceeds selected backing");
            var owner = row.IsDmaPool ? inclusions : exclusions;
            if (!owner.TryGetValue(row.BackingId, out var list))
                owner.Add(row.BackingId, list = []);
            list.Add(row);
        }
        foreach (var rows in inclusions.Values)
            rows.Sort((left, right) => left.Offset.CompareTo(right.Offset));
        foreach (var rows in exclusions.Values)
            rows.Sort((left, right) => left.Offset.CompareTo(right.Offset));

        var ordered = classes.OrderBy(row => row.BackingId)
            .ThenBy(row => row.BlockBytes)
            .ThenBy(row => string.Join(",", row.PermittedPathIds.Order()
                .Select(id => id.ToString("D10"))))
            .ToArray();
        if (ordered.Select(row => row.SourceIndex).Distinct().Count() != ordered.Length)
            throw Bad("duplicate pool class source index");
        if (ordered.Any(row => row.BlockBytes == 0 || row.BlockCount == 0 ||
            row.BackingId == 0 || row.PermittedPathIds.Count == 0 ||
            row.SourceIndex < 0 || row.SourceIndex >= classes.Count ||
            row.PathSourceIndices.Count != row.PermittedPathIds.Count ||
            row.PathSourceIndices.Any(index => index < 0 || index >= row.PermittedPathIds.Count) ||
            row.PathSourceIndices.Distinct().Count() != row.PathSourceIndices.Count ||
            row.PermittedPathIds.Any(id => id == 0) ||
            row.PermittedPathIds.Distinct().Count() != row.PermittedPathIds.Count))
            throw Bad("invalid product pool class");
        for (var i = 1; i < ordered.Length; i++)
            if (ordered[i].BackingId == ordered[i - 1].BackingId &&
                ordered[i].BlockBytes == ordered[i - 1].BlockBytes &&
                ordered[i].PermittedPathIds.Order().SequenceEqual(
                    ordered[i - 1].PermittedPathIds.Order()))
                throw Bad($"duplicate Pools[0].PoolClasses[{ordered[i].SourceIndex}]");

        var cursors = new Dictionary<uint, ulong>();
        var firstWindows = new Dictionary<uint, ulong>();
        var blocks = new List<PoolBlock>();
        for (var classIndex = 0; classIndex < ordered.Length; classIndex++)
        {
            var pool = ordered[classIndex];
            var sourcePath = $"Pools[0].PoolClasses[{pool.SourceIndex}]";
            try
            {
                if (!backingById.ContainsKey(pool.BackingId) ||
                    !inclusions.TryGetValue(pool.BackingId, out var windows) ||
                    windows.Count == 0)
                    throw Bad("pool class has no positive DMA_POOL window");
                var selectedPaths = pool.PermittedPathIds.Select((id, index) =>
                    pathById.TryGetValue(id, out var path) &&
                    path.BackingId == pool.BackingId ? path :
                    throw Bad($"PermittedPathIds[{pool.PathSourceIndices[index]}] path/backing mismatch")).ToArray();
                var alignment = Congruence(selectedPaths, pool.BlockBytes);
                var cursor = cursors.GetValueOrDefault(pool.BackingId);
                for (uint n = 0; n < pool.BlockCount; n++)
                {
                    var placed = false;
                    foreach (var window in windows)
                    {
                        var start = Math.Max(cursor, window.Offset);
                        var windowEnd = checked(window.Offset + window.Length);
                        while (start <= windowEnd && pool.BlockBytes <= windowEnd - start)
                        {
                            var candidate = Next(start, alignment);
                            if (candidate > windowEnd || pool.BlockBytes > windowEnd - candidate)
                                break;
                            var end = checked(candidate + pool.BlockBytes);
                            var collision = exclusions.GetValueOrDefault(pool.BackingId, [])
                                .FirstOrDefault(row => candidate < row.Offset + row.Length &&
                                                       row.Offset < end);
                            if (collision is not null)
                            {
                                start = checked(collision.Offset + collision.Length);
                                continue;
                            }
                            if (!TranslatedFits(selectedPaths, candidate,
                                pool.BlockBytes, out var next))
                            {
                                if (next <= candidate)
                                    throw Bad("nonprogressing translated view");
                                start = next;
                                continue;
                            }
                            blocks.Add(new(pool.BackingId, candidate,
                                pool.BlockBytes, checked((uint)classIndex)));
                            firstWindows.TryAdd(pool.BackingId, window.Offset);
                            cursors[pool.BackingId] = cursor = end;
                            placed = true;
                            break;
                        }
                        if (placed) break;
                    }
                    if (!placed) throw Bad("selected DMA_POOL windows cannot hold class blocks");
                }
            }
            catch (InvalidDataException error)
            {
                throw Bad($"{sourcePath}: {error.Message}");
            }
            catch (OverflowException error)
            {
                throw Bad($"{sourcePath}: checked placement overflow ({error.Message})");
            }
        }
        var used = cursors.Aggregate(0UL, (sum, row) => checked(sum +
            checked(row.Value - firstWindows[row.Key])));
        if (used > poolBytesLimit)
            throw Bad($"pool physical extent {used} exceeds {poolBytesLimit}");
        return new(blocks, used);
    }

    private static (BigInteger Remainder, BigInteger Modulus) Congruence(
        IReadOnlyList<PathConstraint> paths, uint blockBytes)
    {
        var result = (Remainder: BigInteger.Zero, Modulus: BigInteger.One);
        foreach (var path in paths)
        {
            if (path.AddressAlignment == 0 || path.LengthGranule == 0 ||
                path.MaximumBytes < path.LengthGranule ||
                blockBytes < path.LengthGranule ||
                path.DmaViews.Count == 0 || path.CpuViews.Count == 0)
                throw Bad("selected path has no admissible request length");
            foreach (var view in path.DmaViews)
            {
                ValidateView(view, path.BackingId);
                result = Combine(result,
                    (BigInteger)view.BackingOffset - view.AddressBase,
                    path.AddressAlignment);
            }
            foreach (var view in path.CpuViews)
            {
                ValidateView(view, path.BackingId);
                if (view.CacheLineBytes != 0)
                {
                    if (blockBytes % view.CacheLineBytes != 0)
                        throw Bad("CPU-owned block splits a cache line");
                    result = Combine(result,
                        (BigInteger)view.BackingOffset - view.AddressBase,
                        view.CacheLineBytes);
                }
            }
        }
        return result;
    }

    private static void ValidateView(TranslatedView view, uint backingId)
    {
        if (view.BackingId != backingId || view.Length == 0 ||
            view.BackingOffset > ulong.MaxValue - view.Length ||
            view.AddressBase > ulong.MaxValue - view.Length)
            throw Bad("invalid translated selected view");
    }

    private static bool TranslatedFits(IReadOnlyList<PathConstraint> paths,
        ulong offset, uint blockBytes, out ulong next)
    {
        next = checked(offset + 1);
        foreach (var path in paths)
        {
            var ceiling = Math.Min(blockBytes, path.MaximumBytes);
            if (path.BoundaryBytes != 0)
                ceiling = Math.Min(ceiling, path.BoundaryBytes);
            var maxRequest = ceiling / path.LengthGranule * path.LengthGranule;
            if (maxRequest == 0) throw Bad("no admissible request length");
            foreach (var view in path.CpuViews)
            {
                if (!Covers(view, offset, blockBytes, out var address))
                {
                    next = offset < view.BackingOffset ? view.BackingOffset :
                        ulong.MaxValue;
                    return false;
                }
                if (view.CacheLineBytes != 0 &&
                    (address % view.CacheLineBytes != 0 ||
                     blockBytes % view.CacheLineBytes != 0))
                    throw Bad("translated CPU cache-line ownership failed");
            }
            foreach (var view in path.DmaViews)
            {
                if (!Covers(view, offset, maxRequest, out var address))
                {
                    next = offset < view.BackingOffset ? view.BackingOffset :
                        ulong.MaxValue;
                    return false;
                }
                if (address % path.AddressAlignment != 0)
                    throw Bad("translated DMA start alignment failed");
                if (path.BoundaryBytes != 0 &&
                    address / path.BoundaryBytes !=
                    (checked(address + maxRequest - 1)) / path.BoundaryBytes)
                {
                    var delta = path.BoundaryBytes - address % path.BoundaryBytes;
                    next = delta > ulong.MaxValue - offset ? ulong.MaxValue :
                        offset + delta;
                    return false;
                }
            }
        }
        return true;
    }

    private static bool Covers(TranslatedView view, ulong offset,
        ulong bytes, out ulong address)
    {
        address = 0;
        if (offset < view.BackingOffset ||
            offset - view.BackingOffset > view.Length ||
            bytes > view.Length - (offset - view.BackingOffset))
            return false;
        address = checked(view.AddressBase + (offset - view.BackingOffset));
        return true;
    }

    private static ulong Next(ulong start,
        (BigInteger Remainder, BigInteger Modulus) congruence)
    {
        var value = new BigInteger(start);
        var delta = (congruence.Remainder - value) % congruence.Modulus;
        if (delta < 0) delta += congruence.Modulus;
        value += delta;
        return value > ulong.MaxValue ? ulong.MaxValue : (ulong)value;
    }

    private static (BigInteger Remainder, BigInteger Modulus) Combine(
        (BigInteger Remainder, BigInteger Modulus) current,
        BigInteger residue, BigInteger modulus)
    {
        var gcd = BigInteger.GreatestCommonDivisor(current.Modulus, modulus);
        var difference = residue - current.Remainder;
        if (difference % gcd != 0)
            throw Bad("translated address alignments have no shared start");
        var reduced = modulus / gcd;
        var factor = reduced == 1 ? BigInteger.Zero :
            ((difference / gcd * Inverse(current.Modulus / gcd, reduced)) %
             reduced + reduced) % reduced;
        var combined = current.Modulus * reduced;
        var answer = (current.Remainder + current.Modulus * factor) % combined;
        if (answer < 0) answer += combined;
        return (answer, combined);
    }

    private static BigInteger Inverse(BigInteger value, BigInteger modulus)
    {
        BigInteger previous = 0, current = 1, a = modulus, b = value % modulus;
        while (b != 0)
        {
            var quotient = a / b;
            (a, b) = (b, a - quotient * b);
            (previous, current) = (current, previous - quotient * current);
        }
        if (a != 1) throw Bad("noninvertible address modulus");
        return (previous % modulus + modulus) % modulus;
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: {detail}");
}
