#:project ../../../../../../../modules/ICS/boards/ics-stm32h723zg/devicetree/IcsH723UartHost.csproj
#:property PublishAot=false
using ICS.H723.Host;
using static ICS.H723.Host.ProductUartDefaults;
using ST.STM32.STM32H7.STM32H723;

var useDma = BoardDeviceTree.SelectedConfig(args) == "typed-dma";
var chip = STM32H723ZGT6.Chip;
var transport = useDma ? UartTransport.Dma : UartTransport.Irq;

var primary = new BoardUart(transport)
{
    Instance = chip.USART1, Tx = chip.PA9, Rx = chip.PA10,
    Path = "/dev/uart0", Line = Line(921600),
    RxIdleAfterOneFrame = true,
    Dma = new(Rx: chip.DMA1.Stream0, Tx: chip.DMA1.Stream1)
};

// Demonstration routing on the H723ZG package; PCB connectivity is unverified.
var auxiliary = new BoardUart(transport)
{
    Instance = chip.USART6, Tx = chip.PC6, Rx = chip.PC7,
    Path = "/dev/uart1", Line = Line(460800),
    RxIdleAfterOneFrame = true,
    RxAllowBounce = useDma, TxAllowBounce = useDma,
    Dma = new(Rx: chip.DMA1.Stream2, Tx: chip.DMA1.Stream3)
};

return BoardDeviceTree.Run(args, new BoardDeviceTree
{
    BoardName = "ics-stm32h723zg",
    BouncePool = useDma ? new(BlockBytes: 128, BlockCount: 2) : null,
    Chip = chip,
    Pll = new H723ClockPlan
    {
        HseCrystalHz = 8_000_000,
        Pll1Source = Pll1ClockSource.HseCrystal,
        Pll1M = 4,
        Pll1N = 275,
        Pll1P = 1,
        SystemSource = SystemClockSource.Pll1P,
        CpuDivider = 1,
        AhbDivider = 2,
        Apb1Divider = 2,
        Apb2Divider = 2,
        Apb3Divider = 2,
        Apb4Divider = 2
    },
    CpuStartup = new(Mpu: H723MpuMode.PrivilegedDefault, Fpu: H723FpuMode.DoubleHardFloat,
        EnableICache: true, EnableDCache: true),
    Console = chip.USART1,
    Uarts = [primary, auxiliary]
});
