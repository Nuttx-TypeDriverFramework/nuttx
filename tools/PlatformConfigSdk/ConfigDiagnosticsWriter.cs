using System.Text.Json;

namespace Nuttx.PlatformConfig;

internal static class ConfigDiagnosticsWriter
{
    internal static void Write(string path, int exitCode,
        IEnumerable<ConfigDiagnostic> diagnostics)
    {
        var ordered = diagnostics.OrderBy(item => item.Origin.File,
                StringComparer.Ordinal)
            .ThenBy(item => item.Origin.Line)
            .ThenBy(item => item.Origin.Column)
            .ThenBy(item => item.Origin.FieldPath, StringComparer.Ordinal)
            .ThenBy(item => item.Code, StringComparer.Ordinal).ToArray();
        var destination = Path.GetFullPath(path);
        Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
        using var stream = new FileStream(destination, FileMode.Create,
            FileAccess.Write, FileShare.None);
        using var writer = new Utf8JsonWriter(stream);
        writer.WriteStartObject();
        writer.WriteNumber("formatVersion", 1);
        writer.WriteNumber("exitCode", exitCode);
        writer.WritePropertyName("diagnostics");
        writer.WriteStartArray();
        foreach (var item in ordered)
        {
            writer.WriteStartObject();
            writer.WriteString("code", item.Code);
            writer.WriteString("message", item.Message);
            writer.WritePropertyName("origin");
            writer.WriteStartObject();
            writer.WriteString("file", item.Origin.File);
            writer.WriteNumber("line", item.Origin.Line);
            writer.WriteNumber("column", item.Origin.Column);
            writer.WriteString("fieldPath", item.Origin.FieldPath);
            writer.WriteString("expression", item.Origin.Expression);
            writer.WriteEndObject();
            writer.WriteString("requested", item.Requested);
            writer.WriteString("supported", item.Supported);
            writer.WriteString("severity", item.Severity switch
            {
                DiagnosticSeverity.Info => "info",
                DiagnosticSeverity.Warning => "warning",
                DiagnosticSeverity.Error => "error",
                _ => throw new InvalidDataException("OSCFG_SCHEMA_VERSION: invalid diagnostic severity")
            });
            writer.WriteEndObject();
        }
        writer.WriteEndArray();
        writer.WriteEndObject();
        writer.Flush();
        stream.Flush(true);
    }
}
