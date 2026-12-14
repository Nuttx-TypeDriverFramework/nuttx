using CSConfig.Runtime;

namespace CSConfig.Hardware;

public static class FileLockPolicy
{
    public static bool IsLockContention(IOException ex) => CSConfigCache.IsLockContention(ex);
}
