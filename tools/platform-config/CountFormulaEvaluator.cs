namespace Nuttx.PlatformConfig.Compiler;

// The SDK TargetAbi registry owns these finite countFormula strings. This
// evaluator reads that trusted machine catalog; product JSON cannot supply a
// formula or redefine a pool count.
internal sealed class CountFormulaEvaluator(string expression,
    IReadOnlyDictionary<string, ulong> fields)
{
    private int at;

    internal ulong Evaluate()
    {
        var value = Sum();
        if (at != expression.Length)
            throw Bad("trailing target pool formula text");
        return value;
    }

    private ulong Sum()
    {
        var value = Product();
        while (Take('+')) value = checked(value + Product());
        return value;
    }

    private ulong Product()
    {
        var value = Atom();
        while (at < expression.Length && expression[at] is '*' or '/')
        {
            var operation = expression[at++];
            var right = Atom();
            value = operation == '*' ? checked(value * right) :
                right != 0 && value % right == 0 ? value / right :
                throw Bad("nonintegral target pool formula division");
        }
        return value;
    }

    private ulong Atom()
    {
        if (Take('('))
        {
            var value = Sum();
            Need(')');
            return value;
        }
        if (at == expression.Length) throw Bad("truncated target pool formula");
        if (char.IsAsciiDigit(expression[at]))
        {
            var start = at;
            while (at < expression.Length && char.IsAsciiDigit(expression[at])) at++;
            return ulong.Parse(expression[start..at],
                System.Globalization.CultureInfo.InvariantCulture);
        }
        var first = at;
        while (at < expression.Length &&
            (char.IsAsciiLetterOrDigit(expression[at]) ||
             expression[at] is '_' or '.' or '[' or ']')) at++;
        if (at == first) throw Bad("invalid target pool formula token");
        var name = expression[first..at];
        if (name == "max")
        {
            Need('(');
            var left = Sum();
            Need(',');
            var right = Sum();
            Need(')');
            return Math.Max(left, right);
        }
        if (name == "sum")
        {
            Need('(');
            var keyStart = at;
            while (at < expression.Length && expression[at] != ')') at++;
            if (at == expression.Length) throw Bad("unclosed target pool sum");
            var key = expression[keyStart..at++];
            if (key != "Pools[].PoolClasses[].BlockCount")
                throw Bad("unknown target pool aggregate");
            return fields.TryGetValue("Memory.PoolBlocks", out var count) ?
                count : throw Bad("pool blocks are not derived");
        }
        return fields.TryGetValue(name, out var fieldValue) ? fieldValue :
            throw Bad($"unknown target pool count source {name}");
    }

    private bool Take(char value)
    {
        if (at >= expression.Length || expression[at] != value) return false;
        at++;
        return true;
    }

    private void Need(char value)
    {
        if (!Take(value)) throw Bad($"expected {value} in target pool formula");
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: {detail}");
}
