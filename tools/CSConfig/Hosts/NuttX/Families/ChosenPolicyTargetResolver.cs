using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

internal sealed class ChosenPolicyTargetResolver
{
    private static readonly StringComparison PathComparison =
        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;

    private readonly IReadOnlyList<IDeviceNode> devices;
    private readonly PlatformCompileContext compileCtx;
    private readonly SourceRef fallbackSrc;
    private readonly Dictionary<string, int> indexByName = new(StringComparer.Ordinal);
    private readonly HashSet<string> ambiguousNames = new(StringComparer.Ordinal);
    private readonly Dictionary<string, string> aliasToTarget = new(StringComparer.Ordinal);
    private readonly HashSet<string> ambiguousAliases = new(StringComparer.Ordinal);

    public ChosenPolicyTargetResolver(IReadOnlyList<IDeviceNode> devices, PlatformCompileContext compileCtx)
    {
        this.devices = devices ?? throw new ArgumentNullException(nameof(devices));
        this.compileCtx = compileCtx ?? throw new ArgumentNullException(nameof(compileCtx));
        fallbackSrc = new SourceRef(compileCtx.BoardSourceFile, nameof(BoardDefinition.Chosen));

        for (int i = 0; i < devices.Count; i++)
        {
            if (devices[i]?.Name is { Length: > 0 } devName && !indexByName.TryAdd(devName, i))
                ambiguousNames.Add(devName);
        }

        foreach (var e in compileCtx.Aliases)
        {
            if (e is null || string.IsNullOrEmpty(e.Name) || e.Target is null)
                continue;
            if (!aliasToTarget.TryAdd(e.Name, e.Target))
                ambiguousAliases.Add(e.Name);
        }
    }

    public SourceRef ResolveSource(SourceRef? policySource)
    {
        if (policySource is null || string.IsNullOrWhiteSpace(policySource.File))
            return fallbackSrc;

        var normalized = policySource.Normalize(compileCtx.SourceRootDirectory);
        return compileCtx.IsDerived && !string.Equals(normalized.File, compileCtx.BoardSourceFile, PathComparison)
            ? fallbackSrc
            : normalized;
    }

    public bool TryResolveTarget(
        string? rawTarget,
        SourceRef diagSrc,
        string policyLabel,
        ValidationContext ctx,
        out int targetIndex)
    {
        targetIndex = -1;

        if (string.IsNullOrWhiteSpace(rawTarget))
        {
            ctx.Error(diagSrc, "OSCFG_TOPOLOGY",
                $"{policyLabel} target on board '{compileCtx.BoardName}' must not be empty.");
            return false;
        }

        string target = rawTarget;
        if (ambiguousNames.Contains(target))
        {
            ctx.Error(diagSrc, "OSCFG_TOPOLOGY",
                $"{policyLabel} target '{target}' is ambiguous (duplicate device name) on board '{compileCtx.BoardName}'.");
            return false;
        }

        if (ambiguousAliases.Contains(target))
        {
            ctx.Error(diagSrc, "OSCFG_TOPOLOGY",
                $"{policyLabel} target '{target}' is ambiguous (duplicate alias) on board '{compileCtx.BoardName}'.");
            return false;
        }

        bool hasName = indexByName.TryGetValue(target, out int nameIdx);
        bool hasAlias = aliasToTarget.TryGetValue(target, out string? aliasTarget);
        if (hasName && hasAlias && !string.Equals(aliasTarget, devices[nameIdx].Name, StringComparison.Ordinal))
        {
            ctx.Error(diagSrc, "OSCFG_TOPOLOGY",
                $"{policyLabel} target '{target}' is ambiguous on board '{compileCtx.BoardName}': matches both device '{devices[nameIdx].Name}' and alias '{target}' -> '{aliasTarget}'.");
            return false;
        }

        if (hasName)
        {
            targetIndex = nameIdx;
            return true;
        }

        if (hasAlias)
        {
            if (ambiguousNames.Contains(aliasTarget!))
            {
                ctx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"{policyLabel} alias '{target}' resolves to ambiguous device name '{aliasTarget}' on board '{compileCtx.BoardName}'.");
                return false;
            }

            if (indexByName.TryGetValue(aliasTarget!, out targetIndex))
                return true;
        }

        string hint = compileCtx.IsDerived
            ? " If this derived board intentionally removes the device, override Chosen to update Policies."
            : string.Empty;
        ctx.Error(diagSrc, "OSCFG_TOPOLOGY",
            $"{policyLabel} target '{target}' was not found on board '{compileCtx.BoardName}'.{hint}");
        return false;
    }

    public static void CopyDiagnostics(ValidationContext source, ValidationContext target)
    {
        foreach (var d in source.Diagnostics)
        {
            if (d.Severity == DiagnosticSeverity.Error)
                target.Error(d.Source, d.Category, d.Description);
            else
                target.Warning(d.Source, d.Category, d.Description);
        }
    }
}
