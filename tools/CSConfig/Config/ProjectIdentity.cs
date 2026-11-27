namespace CSConfig.Runtime;

public sealed record PackageIdentity(string Id, string Version)
{
    internal bool IsComplete => !string.IsNullOrWhiteSpace(Id) && !string.IsNullOrWhiteSpace(Version);
    public override string ToString() => $"{Id}@{Version}";
}

public sealed record BoardSelection(string Module, string Name, string Config);
public sealed record FeatureSelection(string Module, string Name);

public sealed record ProjectIdentity(PackageIdentity Kernel, PackageIdentity Apps, PackageIdentity[] Modules,
    BoardSelection Board, string? DefinitionId = null, FeatureSelection[]? Features = null)
{
    public void Validate()
    {
        if (string.IsNullOrWhiteSpace(DefinitionId))
            throw new InvalidDataException("Missing configuration definition ID.");
        if (Kernel?.IsComplete != true || Apps?.IsComplete != true || Board == null ||
            new[] { Board.Module, Board.Name, Board.Config }.Any(string.IsNullOrWhiteSpace) ||
            Modules == null || Modules.Any(m => m?.IsComplete != true))
            throw new InvalidDataException("Incomplete package or board identity in the project.");
        var packages = Modules.Append(Kernel).Append(Apps).Select(p => p.Id).ToHashSet(StringComparer.Ordinal);
        if (packages.Count != Modules.Length + 2)
            throw new InvalidDataException("Each selected package ID must have exactly one version.");
        if (Board.Module != Kernel.Id && !Modules.Any(p => p.Id == Board.Module))
            throw new InvalidDataException($"Board '{Board.Name}' requires a selected package '{Board.Module}'.");
        if (Features?.Any(f => f == null || string.IsNullOrWhiteSpace(f.Name) || !packages.Contains(f.Module)) == true)
            throw new InvalidDataException("A selected feature lacks its name or package.");
    }

    public void RequireMatch(ProjectIdentity? actual)
    {
        Validate();
        if (actual == null || Kernel != actual.Kernel || Apps != actual.Apps || Board != actual.Board ||
            !Modules.ToHashSet().SetEquals(actual.Modules) ||
            !(Features ?? []).ToHashSet().SetEquals(actual.Features ?? []))
            throw new InvalidDataException($"Configuration requires kernel {Kernel}, apps {Apps}, board {Board.Module}/{Board.Name}:{Board.Config} and modules [{string.Join(", ", Modules.AsEnumerable())}].");
        if (DefinitionId != actual.DefinitionId)
            throw new InvalidDataException($"The installed configuration definitions differ from the saved project (required {DefinitionId}, found {actual.DefinitionId}). Install the matching definitions and retry.");
    }
}

public sealed partial class ConvertedConfig
{
    public const string NoProjectInSnapshotMessage =
        "This snapshot was saved without a registered project identity and can only be viewed. Create a new file from a configured registered project.";

    public ProjectIdentity? ProjectIdentity { get; set; }

    private void ValidateProjectIdentity(ProjectIdentity? saved)
    {
        if (saved == null && ProjectIdentity != null)
            throw new InvalidDataException(NoProjectInSnapshotMessage);
        saved?.RequireMatch(ProjectIdentity);
    }
}
