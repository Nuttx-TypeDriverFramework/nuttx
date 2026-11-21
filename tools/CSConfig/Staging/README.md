# 设备树与 CSConfig 联动样板

`Fixtures/board.cs` 使用 ICS H723 的 C# 板级作者库，保留原板的芯片、时钟、DMA 路由、UART 引脚和 NVIC 配置。两次运行仅切换 UART TX 的传输策略，RX 始终使用 IRQ。请在客户工程根目录下运行以下命令。

```powershell
$fixtures = 'nuttx/tools/CSConfig/Staging/Fixtures'
$root = 'Temp/csconfig-staging'
dotnet run --artifacts-path "$root/author-artifacts" --file "$fixtures/board.cs" -- irq --output "$root/irq"
dotnet run --artifacts-path "$root/author-artifacts" --file "$fixtures/board.cs" -- dma --output "$root/dma"
dotnet run --artifacts-path "$root/check-artifacts" --file "$fixtures/CheckProfiles.cs" -- "$root/irq" "$root/dma"
```

CLI 和 WPF 均可通过 `StagingProfile.Load(directory)` 打开其中一个作者输出目录。现有板级作者将 DMA 控制器列在 `hardware-facts.json` 的 `peripherals` 数组，实际选择的 RX/TX 策略位于同目录的 `generated/typed/ics_h723_uart_selected.h`。适配器读取这一对文件并产生只读 `TypedFacts`。OS 描述只接收该类型。

| 作者选择 | 有 DMA 硬件 | UART 要求 DMA | 样板符号 CONFIG_OS_DMA |
| --- | --- | --- | --- |
| RX IRQ、TX IRQ | 是 | 否 | 默认关闭，用户可开启 |
| RX IRQ、TX DMA | 是 | 是 | 必须开启，显式关闭会返回包含传输策略的错误 |

`CONFIG_OS_UART` 和 `CONFIG_OS_DMA` 用于本样板的独立配置头验证。生产固件继续使用现有配置。
