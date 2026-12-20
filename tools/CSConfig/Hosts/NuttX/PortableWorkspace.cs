namespace CSConfig.NuttX;

public sealed partial class ConfigWorkspace
{
    public static ConfigWorkspace OpenForUserFile(string path)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(path);
        throw new NotSupportedException(
            $"Standalone restoration from '{path}' is no longer supported. " +
            "Register required packages with 'nuttx-sdk register' and open a CMake/MSBuild configured workspace.");
    }
}
