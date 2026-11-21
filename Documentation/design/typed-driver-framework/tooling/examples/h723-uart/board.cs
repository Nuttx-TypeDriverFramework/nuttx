// 设计示例。ICS 时钟及 USART1 接线；USART2 是示意 PCB 的目标接线。
using ICS.H723.Host;
using ST.STM32.STM32H7.STM32H723;

var chip = ST.STM32.STM32H7.STM32H723.STM32H723ZGT6.Chip;

return BoardDeviceTree.Define(args, chip, board =>
{
    board.Pll.HseCrystalHz = 8_000_000;
    board.Pll.Pll1Source = Pll1ClockSource.HseCrystal;
    board.Pll.Pll1M = 4;
    board.Pll.Pll1N = 275;
    board.Pll.Pll1P = 1;
    board.Pll.SystemSource = SystemClockSource.Pll1P;
    board.Pll.CpuDivider = 1;
    board.Pll.AhbDivider = 2;
    board.Pll.Apb1Divider = 2;
    board.Pll.Apb2Divider = 2;
    board.Pll.Apb3Divider = 2;
    board.Pll.Apb4Divider = 2;

    var consoleUart = board.Uart.Use(chip.USART1);
    consoleUart.Path = "/dev/uart0";
    consoleUart.Tx = chip.PA9;
    consoleUart.Rx = chip.PA10;
    consoleUart.PinPull = UartPinPull.Up;
    consoleUart.PinDrive = UartPinDrive.PushPull;
    consoleUart.PinSpeed = UartPinSpeed.VeryHigh;
    consoleUart.KernelSource = Usart1ClockSource.Pclk2;
    consoleUart.ExpectedKernelHz = 137_500_000;
    consoleUart.BaudRate = 921600;
    consoleUart.RxTransport = UartTransport.Irq;
    consoleUart.TxTransport = UartTransport.Irq;
    consoleUart.RxProfile = UartRxProfile.DelimitedLf;
    consoleUart.Dma.Rx = chip.DMA1.Stream0;
    consoleUart.Dma.Tx = chip.DMA1.Stream1;
    consoleUart.Nvic.Uart = 8;
    consoleUart.Nvic.RxDma = 8;
    consoleUart.Nvic.TxDma = 8;
    board.Console.Use(consoleUart, input: ConsoleInput.Stdio);

    var deviceUart = board.Uart.Use(chip.USART2);
    deviceUart.Path = "/dev/uart1";
    deviceUart.Tx = chip.PA2;
    deviceUart.Rx = chip.PA3;
    deviceUart.PinPull = UartPinPull.Up;
    deviceUart.PinDrive = UartPinDrive.PushPull;
    deviceUart.PinSpeed = UartPinSpeed.VeryHigh;
    deviceUart.KernelSource = Usart2ClockSource.Pclk1;
    deviceUart.ExpectedKernelHz = 137_500_000;
    deviceUart.BaudRate = 115200;
    deviceUart.RxTransport = UartTransport.Irq;
    deviceUart.TxTransport = UartTransport.Irq;
    deviceUart.RxProfile = UartRxProfile.RawChunk;
    deviceUart.Nvic.Uart = 8;
    deviceUart.Attach(new DemoUartChip(), path: "/dev/demo0");
});
