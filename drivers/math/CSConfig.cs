using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Math;

internal sealed class MathMenu : Menu
{
    public MathAccelerationSupportMenu AccelerationSupport { get; private set; } = null!;

    internal MathMenu()
    {
        AccelerationSupport = this.Add(new MathAccelerationSupportMenu());
    }
}

internal sealed class MathAccelerationSupportMenu : Menu
{
    public enum MathCordicNumericType { Q31 }
    public Config<bool> MathCordic { get; private set; } = null!;
    public Choice<MathCordicNumericType> SelectedMathCordicNumericType { get; private set; } = null!;
    public Config<bool> MathFft { get; private set; } = null!;
    public Config<bool> MathMpi { get; private set; } = null!;

    internal MathAccelerationSupportMenu() : base("MATH Acceleration Support")
    {
        MathCordic = this.Config<bool>("MATH_CORDIC")
            .Prompt("MATH CORDIC support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" CORDIC driver.\nSee include/nuttx/math/cordic.h for further CORDIC driver information.");

        if (MathCordic.Value)
        {
            SelectedMathCordicNumericType = this.Choice<MathCordicNumericType>(choice =>
            {
                choice.Prompt("MATH CORDIC numeric type");
                choice.Default(MathCordicNumericType.Q31);

                choice.Option(MathCordicNumericType.Q31, "MATH_CORDIC_USE_Q31", "CORDIC uses Q1.31");
            });
        }

        MathFft = this.Config<bool>("MATH_FFT")
            .Prompt("MATH FFT support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" FFT driver.\nSee include/nuttx/math/fft.h for further FFT driver information.");

        MathMpi = this.Config<bool>("MATH_MPI")
            .Prompt("MATH MPI support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" MPI driver.\nSee include/nuttx/math/mpi.h for further MPI driver information.");
    }
}
