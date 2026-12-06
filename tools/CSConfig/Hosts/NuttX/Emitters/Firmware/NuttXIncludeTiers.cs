namespace CSConfig.NuttX;

internal static class NuttXIncludeTiers
{
    private static readonly HashSet<string> CStdlibHeaders = new(StringComparer.Ordinal)
    {
        "<assert.h>",
        "<ctype.h>",
        "<errno.h>",
        "<float.h>",
        "<inttypes.h>",
        "<limits.h>",
        "<math.h>",
        "<stdalign.h>",
        "<stdarg.h>",
        "<stdbool.h>",
        "<stddef.h>",
        "<stdint.h>",
        "<stdio.h>",
        "<stdlib.h>",
        "<string.h>",
        "<time.h>"
    };

    public static int Classify(string header)
    {
        if (string.IsNullOrEmpty(header) || header[0] != '<')
            return 5;

        if (CStdlibHeaders.Contains(header))
            return 0;

        if (header.StartsWith("<generated/", StringComparison.Ordinal))
            return 1;

        if (header.StartsWith("<nuttx/typed/backend/", StringComparison.Ordinal))
            return 3;

        if (header.StartsWith("<nuttx/typed/", StringComparison.Ordinal))
            return 2;

        if (header.Contains('/'))
            return 4;

        return 5;
    }
}
