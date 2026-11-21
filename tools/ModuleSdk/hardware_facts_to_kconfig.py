"""Project the selected C# BoardTree facts into NuttX's module Kconfig slots."""

import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--facts", type=Path, required=True)
    parser.add_argument("--out-dir", type=Path, required=True)
    parser.add_argument("--chip-id", required=True)
    parser.add_argument("--board-id", required=True)
    args = parser.parse_args()

    facts = json.loads(args.facts.read_text(encoding="utf-8"))
    expected = {"formatVersion", "board", "part", "cpu", "flashBytes",
                "peripherals", "errata"}
    if not isinstance(facts, dict) or set(facts) != expected or facts["formatVersion"] != 1:
        raise ValueError("selected BoardTree facts have an unsupported format")
    if (args.chip_id != "stm32h7" or facts["board"] != args.board_id or
            facts["part"] != "STM32H723ZG" or facts["cpu"] != "cortex-m7" or
            type(facts["flashBytes"]) is not int or facts["flashBytes"] != 1048576):
        raise ValueError("selected BoardTree facts do not describe the H723ZG board")
    allowed_peripherals = {"dma1", "dma2", "syscfg", "gpio-f", "gpio-g", "usart1"}
    allowed_errata = {"axi-sram-corruption"}
    for key, allowed in (("peripherals", allowed_peripherals), ("errata", allowed_errata)):
        values = facts[key]
        if (not isinstance(values, list) or len(values) != len(set(values)) or
                any(not isinstance(value, str) or value not in allowed for value in values)):
            raise ValueError(f"selected BoardTree {key} are invalid")

    part = "ARCH_CHIP_" + facts["part"]
    family = "ARCH_CHIP_STM32H7"
    board = "ARCH_BOARD_" + facts["board"].upper().replace("-", "_")
    selections = ["ARCH_CORTEXM7", "ARMV7M_COMMON_STARTUP", "ARCH_HAVE_FPU", "ARCH_HAVE_DPFPU",
                  "ARMV7M_HAVE_ICACHE", "ARMV7M_HAVE_DCACHE",
                  "ARMV7M_HAVE_ITCM", "ARMV7M_HAVE_DTCM",
                  "STM32_STM32H7X3XX", "STM32_STM32H72XXX_OR_STM32H73XXX",
                  "STM32H7_IO_CONFIG_Z", "STM32_FLASH_CONFIG_G"]
    peripheral_symbols = {"syscfg": "STM32_SYSCFG", "gpio-f": "STM32_HAVE_GPIOF",
                          "gpio-g": "STM32_HAVE_GPIOG", "usart1": "STM32_HAVE_USART1"}
    selections += [symbol for item, symbol in peripheral_symbols.items()
                   if item in facts["peripherals"]]

    selection = (f"config {family}\n"
                 "\tbool \"STMicro STM32 H7\"\n"
                 "\tselect ARCH_CHIP_STM32\n"
                 "\tselect ARCH_HAVE_MPU\n"
                 "\tselect ARM_HAVE_MPU_UNIFIED\n"
                 "\tselect ARMV7M_HAVE_STACKCHECK\n"
                 "\tselect ARCH_HAVE_TICKLESS\n"
                 "\tselect ARCH_HAVE_TIMEKEEPING\n")
    aliases = "config ARCH_CHIP_STM32\n\tbool\n\tdefault n\n"
    options = (f"if {family}\n\nconfig {part}\n\tbool\n"
               "\tdefault y\n" +
               "".join(f"\tselect {symbol}\n" for symbol in selections) +
               f"\nconfig ARCH_CHIP_STM32H7_CORTEXM7\n\tbool\n\tdefault y if {part}\n")
    definitions = ["STM32_STM32H7X3XX", "STM32_STM32H72XXX_OR_STM32H73XXX",
                   "STM32H7_IO_CONFIG_Z", "STM32_FLASH_CONFIG_G",
                   "STM32_SYSCFG",
                   "STM32_HAVE_GPIOF", "STM32_HAVE_GPIOG",
                   "STM32_HAVE_USART1"]
    options += "".join(f"\nconfig {symbol}\n\tbool\n"
                       for symbol in definitions)
    options += f"\nendif # {family}\n"
    board_config = f"config {board}\n\tbool\n\tdefault y if {part}\n"

    args.out_dir.mkdir(parents=True, exist_ok=True)
    for name, content in (("selection.Kconfig", selection),
                          ("aliases.Kconfig", aliases),
                          ("options.Kconfig", options),
                          ("board.Kconfig", board_config)):
        (args.out_dir / name).write_text(content, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
