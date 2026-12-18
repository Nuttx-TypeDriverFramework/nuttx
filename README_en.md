<p align="center">
  <img src="https://raw.githubusercontent.com/apache/nuttx/master/Documentation/_static/NuttX320.png" width="140" alt="NuttX Logo">
</p>

<h1 align="center">Typed NuttX</h1>

<p align="center">
  <strong>Write hardware like modern code. Ship one firmware for all your boards. Run 100% pure C11 on your MCU.</strong>
</p>

<p align="center">
  <a href="README.md">简体中文</a> |
  <a href="README_en.md"><strong>English</strong></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Core-Apache%20NuttX%20POSIX-blue?style=flat" alt="Apache NuttX">
  <img src="https://img.shields.io/badge/MCU%20Runtime-100%25%20Pure%20C11-brightgreen?style=flat" alt="Pure C11">
  <img src="https://img.shields.io/badge/Host%20DeviceTree-Executable%20C%23%20%E2%86%92%20DTB-purple?style=flat" alt="Executable C# DeviceTree">
  <img src="https://img.shields.io/badge/License-Apache%202.0-orange?style=flat" alt="Apache 2.0">
</p>

> **No, C# does NOT run on your MCU.**
> Your microcontroller runs **100% pure, deterministic, zero-heap C11** on top of an untouched Apache NuttX POSIX kernel. C# is used *strictly on your PC at build time* as a strongly-typed replacement for fragile text `.dts` files and Kconfig macros—giving you real IDE autocomplete and compile-time hardware verification before you ever flash a chip.

---

## Why Switch? (Before vs. After)

If you have ever maintained an embedded RTOS product across multiple hardware revisions, you know these headaches:

| Real-World Scenario | Traditional RTOS | Typed NuttX |
|---|---|---|
| **5 board revisions on the same MCU** | 5 separate firmware builds, 5 QA cycles, `#ifdef BOARD_V2` everywhere. | **1 firmware binary + 5 tiny `.dtb` files.** Flash a different DTB for each board. Even drivers unused on Board A (e.g., SPI + NOR Flash) can be pre-reserved for future boards. |
| **Wiring a UART with DMA on Cortex-M7** | Hack linker scripts for Non-Cacheable SRAM, debug silent `SCB_CleanDCache` corruption, copy-paste 150 lines of `board_init.c`. | **6 lines in `board.cs`, zero board `.c` glue.** Keep all SRAM cacheable—the kernel framework automatically handles DMA reachability, 32-byte cache alignment, and bounce buffering. |
| **Pin, clock, or DMA conflict** | Compiles fine; fails silently on the bench at 2 AM with a logic analyzer. | **Fails in 1 second on your PC** with exact file, line, and conflict reason. |
| **Calling peripheral drivers in C** | `ioctl(fd, CMD_FOO, (void *)&arg)` — no compiler type checking, messy timeouts and cancellation. | **Zero-`void*` C11 APIs** opened by board-independent alias, with deadline timeouts and cross-task abort. |
| **Upgrading the upstream RTOS** | Impossible—your SoC and board hacks are welded into the kernel tree. | **Out-of-tree vendor packages.** SoCs, external chips, and boards live in separate repos; upstream NuttX stays clean. |

---

## Why Rewrite These Parts of NuttX?

Apache NuttX has one of the best small-footprint **POSIX RTOS cores** in the industry (`sched/`, `fs/`, `mm/`, `net/`, `libs/`). **We keep that core completely intact.**

What we intentionally replaced is the **hardware abstraction, board/SoC tree, and hardware configuration layer**—because four structural limitations in upstream NuttX cannot be fixed with small patches:

1. **Compile-time `board.h` macros lock you into "one board, one firmware."**
   In upstream NuttX, pin muxes, PLL dividers, DMA channels, and peripheral instances are baked into `#define`s inside `boards/.../include/board.h` and `Kconfig`. Changing a pin or adding a flash chip forces a full firmware rebuild and a separate release image. Replacing that layer with an **executable C# DeviceTree → standard FDT (`.dtb`)** decouples hardware topology from the firmware binary.
2. **Forcing MCU peripherals through `ioctl(fd, cmd, arg)` sacrifices type safety and DMA/Cache discipline.**
   POSIX `open/read/write` is ideal for files, pipes, and sockets, but squeezing structured hardware (UART circular DMA, multi-slave SPI transactions, SDMMC, USB composite) through untyped `ioctl` calls discards compiler type checking, lacks unified deadline/cancellation semantics, and pushes tricky Cortex-M7 D-Cache/DMA rules onto every individual driver. Rewriting the peripheral layer as a **zero-`void*` strongly-typed C11 framework** solves all of these once, in the framework itself.
3. **In-tree, hand-written register drivers make new silicon bring-up slow and fork-heavy.**
   Upstream NuttX re-implements raw register bit-twiddling for every chip inside `nuttx/arch/`. Maintaining custom chips or boards inside the kernel tree turns every upstream rebase into a merge nightmare. Moving SoCs, external devices, and boards into **out-of-tree vendor packages**—and pairing framework-managed DMA/Cache with **vendor HAL (control plane) + LL (data plane)**—keeps the kernel clean and speeds up chip bring-up dramatically.
4. **Kconfig was built for software flags, not physical hardware constraints.**
   Kconfig works well for choosing `TCP/IP` or `FAT`, not for verifying pin bondouts, alternate-function matrices, PLL VCO ranges, DMA bus-domain reachability, or baud-rate error. Separating **physical hardware modeling** (C# DeviceTree) from **software configuration** (`CSConfig`, which still syncs upstream NuttX `Kconfig` via `convert.py --sync-upstream`) lets each tool do what it is actually good at.

---

## See It in Action

### 1. Your IDE Is the Datasheet — Catch Hardware Bugs on Your PC

Instead of hunting through 3,000-page reference manuals for AF numbers and DMA stream tables, declare your board in `board.cs`. Every peripheral, pin, and DMA stream is strongly typed—non-existent pins won't even compile:

```csharp
public sealed class IcsStm32H723ZgBoard : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        // Type "H723." in your IDE -> autocomplete lists only pins actually bonded on this package
        new Uart("uart0", H723.USART1)
        {
            Tx = H723.PA9, Rx = H723.PA10,
            RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1),
        },

        // 4-bit microSD slot (pure hardware; /dev/sd0 POSIX VFS policy is declared in Chosen)
        new Sdmmc("sd0", H723.SDMMC2)
        {
            Ck = H723.PD6, Cmd = H723.PA0,
            Data = [H723.PB14, H723.PB15, H723.PG11, H723.PG12],
            CardDetect = H723.PD12.ActiveLow(),
            Media = SdmmcMediaPolicy.SdOnly,
        },

        Gpio.Led("led0", H723.PE3.ActiveHigh()),
    ];

    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Required("modbus", "uart1"),
        Alias.Required("sdcard", "sd0"),
        .. Alias.OptionalSelf("led0"),
    ];

    public override Chosen Chosen => new()
    {
        Console = "uart0",
        Policies = [PosixVfs.Block("sd0"), PosixClock.SyncFrom("rtc0")],
    };

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(address: 0x080E0000, size: 64 * 1024),
        // Pre-reserve drivers for future derived boards (dynamic os_dtb_bundle, zero static pool caps)
        AlsoSupport =
        [
            Spi.Support(transport: TransportMode.Dma),
            W25qxx.Support(),
        ],
        OptionalAliases = [("storage", MtdFamily.Ref)],
    };
}
```

Accidentally wire two peripherals to the same pin, pick a DMA controller that can't reach that bus, or misconfigure a PLL? **The build stops immediately on your PC:**

```text
board.cs:Devices OSCFG_CONFLICT: Pin PA9 is already claimed by device 'uart0'.
board.cs:Devices OSCFG_DMA_DOMAIN: Selected DMA stream cannot reach peripheral domain.
board.cs:Clock   OSCFG_CLOCK_CONFLICT: PLL / bus frequency exceeds STM32H723ZGT6 limit.
```

### 2. Add a New Board Variant — Zero Firmware Rebuild

Need **Board B** that swaps `debug`/`modbus` UARTs and adds a Winbond `W25Qxx` NOR Flash on SPI4? Add one 25-line derived board file and flash its `.dtb`. **Zero kernel changes, zero firmware recompilation:**

```csharp
public sealed class IcsStm32H723ZgBoardB : DerivedBoard<IcsStm32H723ZgBoard>
{
    public override string Name => "ics-stm32h723zg-b";

    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        Base.Device("uart1"),
        Base.Device("sd0"),
        new Spi("spi4", H723.SPI4)
        {
            Sck = H723.PE2, Miso = H723.PE5, Mosi = H723.PE6,
            Transfer = Io.Dma(rx: H723.DMA1.Stream4, tx: H723.DMA1.Stream5),
            Devices = [new W25qxx("flash0") { Cs = H723.PE4.ActiveLow() }],
        },
    ];

    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart1"),
        Alias.Bind("modbus", "uart0"),
        Alias.Bind("sdcard", "sd0"),
        Alias.Bind("storage", "flash0"),
    ];

    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };
}
```

### 3. Write Clean, Board-Independent C11 Application Code

Files, pipes, and TCP/IP sockets stay 100% standard **POSIX**. Hardware peripherals use strongly-typed, zero-`void*` C11 APIs opened by alias—pass any stack or DTCM buffer safely without worrying about DMA or D-Cache:

```c
#include <nuttx/typed/uart.h>
#include <generated/typed/devices.h>

os_result modbus_task(void)
{
  os_uart uart;
  uint8_t buf[256];      /* Regular stack buffer — no __attribute__((section(".nocache"))) needed */
  os_uart_rx_info info;

  /* USART2 on Board A, USART1 on Board B — identical binary, zero #ifdef */
  OS_TRY(os_uart_open(OS_ALIAS_MODBUS, &uart));

  for (;;)
    {
      if (os_uart_read(uart, buf, sizeof(buf),
                       OS_DEADLINE_MS(500), &info).code == OS_OK)
        {
          handle_frame(buf, info.bytes_read);
        }
    }
}
```

### 4. Visual `menuconfig` & Live Hardware View (`CSConfig`)

Goodbye, cryptic terminal ncurses menus. `CSConfig` gives you a modern desktop UI that reflects your live `board.cs` hardware topology—showing every device, DMA/transport mode, reserved driver, required/optional alias, and firmware fingerprint at a glance—and links every software config option directly back to its C# declaration:

<p align="center">
  <img src="tools/CSConfig/doc/ui2.jpg" alt="CSConfig Live Hardware View" width="90%">
  <br>
  <em>Live Hardware View: board summary, firmware fingerprint, reserved drivers, device topology, and required/optional aliases auto-derived from <code>board.cs</code>.</em>
</p>

<p align="center">
  <img src="tools/CSConfig/doc/ui1.jpg" alt="CSConfig Configuration View" width="90%">
  <br>
  <em>Configuration Options: out-of-tree module options (e.g., <code>CONFIG_W25QXX_DEBUG</code>) appear automatically when included by <code>board.cs</code>, with inline C# source preview.</em>
</p>

---

## Multi-Repository Ecosystem

Instead of stuffing everything into one giant forked kernel, the platform is split into independent, out-of-tree repositories registered via `csconfig-package.json`:

```text
workspace/
├── CMakeLists.txt           # Top-level product build entry
├── nuttx/                   # [This repo] Untouched Apache NuttX core + Typed Driver Framework + CSConfig toolchain
├── apps/                    # User-space apps & NSH shell
└── modules/                 # Independent out-of-tree module packages (can live anywhere on disk)
    ├── ST/                  # SoC package (vendor tier): chip models (Series → Line → Package) + STM32H7 drivers
    ├── ICS/                 # Board package (vendor tier): board.cs + derived/*.cs + csconfig (zero hand-written .c glue)
    ├── Memory/              # External device package (functional domain): 24Cxx I2C EEPROM & W25Qxx NOR Flash (zero MCU dependency)
    ├── Network/             # External device package (functional domain): YT8512H RMII Ethernet PHY & external network devices
    ├── Panels/              # External device package (functional domain): RGB panel presets & GT9xx / FT5446U touch drivers
    └── DotNet/              # Service package: optional C# NativeAOT Typed Driver SDK (26 peripheral families, DTB & multi-domain memory)
```

```mermaid
flowchart LR
  subgraph PC["Your PC (Build Time — CSConfig)"]
    B["board.cs + derived/*.cs"] --> T["CSConfig<br/>Validate · Solve · Generate"]
    M["Out-of-Tree Packages<br/>SoC · External Devices"] --> T
  end

  T -->|"1 Shared Binary"| FW["firmware.elf / .bin<br/>(100% Pure C11 + Default DTB)"]
  T -->|"1 Standard FDT per Board"| DTB["board-a.dtb<br/>board-b.dtb"]

  FW --> MCU["Target MCU<br/>Untouched NuttX Core + Typed Drivers<br/>(Auto-Fallback if External DTB Missing/Corrupt)"]
  DTB --> MCU
```

---

## What Works Today

| Category | Current Status |
|---|---|
| **Verified Silicon** | **STM32H723ZGT6** (`ICS.stm32h723zg` + derived `board_b` sharing one firmware image) & **STM32H743XIH6** (`ICS.stm32h743xi` with RGB LTDC, DMA2D, JPEG, SDRAM, GT9xx touch) |
| **Typed Peripheral Families (26)** | `GPIO`, `UART`, `SPI`, `I2C`, `CAN/FDCAN`, `PWM`, `ADC`, `ADC_STREAM`, `DAC`, `TIMER`, `RTC`, `WDT`, `CRC`, `RNG`, `MTD`, `BLOCK/SDMMC` (+ automount), `ETH`, `DISPLAY`, `GFX2D`, `JPEG`, `INPUT`, `USB_DEV` 4-in-1 Composite (`USB_SERIAL`/`USB_BULK`/`USB_MSC`/`USB_NET`), plus `os_waitset` multiplexing |
| **DMA & Multi-Domain Memory** | Fully cacheable memory layout, kernel-managed DMA + D-Cache coherency + automatic bounce; named/tiered multi-domain heaps (Post-Link on-chip free RAM derivation + runtime SDRAM heap registration) |
| **DeviceTree & Runtime Overlay** | Pure standard FDT (`0xd00dfeed`) + dynamic `os_dtb_bundle` (zero static device pools), CRC32 + firmware fingerprint verification, automatic default DTB fallback, and one-shot runtime overlay (`os_platform_apply_dtb` + Board-SDK DLL `compile-dtb`) |
| **Host Toolchain (`CSConfig`)** | Single-process config solver, hardware validator, code/DTB emitter, CLI (`decode-dtb` / `compile-dtb`), and WPF `menuconfig` |

---

## Quick Start

### Prerequisites
- **CMake** ≥ 3.20 & **Ninja**
- **.NET 10 SDK** (for `CSConfig` host build tools)
- **Python 3.10+** (for out-of-tree package registration & upstream Kconfig sync)
- **ARM GCC** (`arm-none-eabi-gcc`)

### Option A: Build Inside the Multi-Repo Workspace

Place `nuttx/`, `apps/`, and `modules/` under the workspace root (matching the directory tree above), then run:

```powershell
# 1. Configure (builds CSConfig host tools & validates board.cs automatically)
cmake -S . -B build -G Ninja -DBOARD=ics-stm32h723zg

# 2. (Optional) Open interactive WPF menuconfig
cmake --build build -t menuconfig

# 3. Export pure standard .dtb / .hex for the main board and all derived boards
cmake --build build -t dtb

# 4. Build the single firmware image
cmake --build build

# 5. Inspect any generated binary DTB as readable JSON
build/tools/csconfig/csconfig.cmd decode-dtb build/dtb/ics-stm32h723zg.dtb
build/tools/csconfig/csconfig.cmd decode-dtb build/dtb/ics-stm32h723zg-b.dtb
```

### Option B: Out-of-Tree Package Registration (Standalone Product Repo)

Keep `nuttx`, `apps`, and vendor module repos anywhere on your machine (even on different drives), register them once, and initialize as many customer products as you want:

```powershell
$cli = "<path-to-nuttx>/tools/CSConfig/ProjectInit/project.py"

# 1. Register out-of-tree packages once
python -B $cli register <path-to-nuttx> <path-to-apps> <path-to-modules/ST> <path-to-modules/ICS>
python -B $cli list

# 2. Create a standalone product project pinned to exact package versions
python -B $cli init ./MyProduct --kernel NuttX-ICS@1.0.0 --apps NuttX-Apps@1.0.0 --board ICS@1.0.0/ics-stm32h723zg --config nsh

# 3. Configure & open menuconfig
cmake -S ./MyProduct -B ./MyProduct/build -G Ninja
cmake --build ./MyProduct/build --target menuconfig
```

---

## Extending the Platform

- **Adding a new board variant on the same MCU** → Add one `DerivedBoard<T>` `.cs` file and flash its `.dtb`. No firmware rebuild.
- **Adding a new external chip (Flash, sensor, ADC)** → Create one chip-agnostic package under `modules/<Vendor>/devices/` using `<nuttx/typed/spi.h>` (or other bus family). Zero MCU headers.
- **Adding a new application task** → Include `<nuttx/typed/*.h>` + `<generated/typed/devices.h>` and open peripherals by alias. Zero board `#ifdef`s.
- **Syncing upstream Apache NuttX** → Pull upstream `nuttx` and run `python nuttx/tools/CSConfig/Convert/convert.py --sync-upstream`.

---

## Deep-Dive Documentation

| Document | What You'll Find |
|---|---|
| [Product & Architecture Charter](Documentation/design/typed-driver-framework/PRODUCT-ARCHITECTURE.md) | Full product vision, design principles, upstream seams, and acceptance gates |
| [Architecture Overview (v2)](Documentation/design/typed-driver-framework/ARCHITECTURE-OVERVIEW.md) | End-to-end technical walkthrough and out-of-tree module boundaries |
| [v2 Requirements Specification](Documentation/design/typed-driver-framework/v2-requirements.md) | Normative architecture decisions (`DEC-1`–`DEC-17`) and work packages |
| [Public C API Index](Documentation/design/typed-driver-framework/API-INDEX.md) | Auto-generated reference of all `<nuttx/typed/*.h>` public C symbols |
| [Out-of-Tree Project Init Guide](tools/CSConfig/ProjectInit/README.md) | `register`, `relocate`, `init`, and multi-machine project migration |
| [Development Conventions](AGENTS.md) | Contributor rules, layer boundaries, and review checklist |

---

## License

Built on [Apache NuttX](https://nuttx.apache.org/) and licensed under the **Apache License 2.0**. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
