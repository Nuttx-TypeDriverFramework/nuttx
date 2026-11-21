namespace CSConfig.Runtime;

public static partial class SidecarIndex
{
    public static void RegisterMenus(System.Action<string, string> add)
    {
        add("apps", "");
        add("apps/audioutils", "Audio Utility libraries");
        add("apps/benchmarks", "Benchmark Applications");
        add("apps/boot", "Bootloader Utilities");
        add("apps/canutils", "CAN Utilities");
        add("apps/crypto", "Cryptography Library Support");
        add("apps/examples", "Examples");
        add("apps/examples/elf", "Elf");
        add("apps/examples/mcuboot", "MCUboot Examples");
        add("apps/examples/module", "Module");
        add("apps/examples/rust", "Rust Examples");
        add("apps/examples/sotest", "Sotest");
        add("apps/fsutils", "File System Utilities");
        add("apps/games", "Games");
        add("apps/graphics", "Graphics Support");
        add("apps/industry", "Industrial Applications");
        add("apps/industry/modbus", "Modbus");
        add("apps/interpreters", "Interpreters");
        add("apps/interpreters/luamodules", "LUA Modules");
        add("apps/logging", "Logging Utilities");
        add("apps/lte", "LTE Libraries and NSH Add-Ons");
        add("apps/math", "Math Library Support");
        add("apps/mlearning", "Machine Learning Support");
        add("apps/netutils", "Network Utilities");
        add("apps/sdr", "Software Define Radio Libraries");
        add("apps/system", "System Libraries and NSH Add-Ons");
        add("apps/tee", "TEE Libraries Support");
        add("apps/testing", "Testing");
        add("apps/testing/arch", "arch");
        add("apps/testing/cxx", "cxx");
        add("apps/testing/drivers", "drivers");
        add("apps/testing/fs", "fs");
        add("apps/testing/libc", "libc");
        add("apps/testing/mm", "mm");
        add("apps/testing/sched", "sched");
        add("apps/videoutils", "Video Utility libraries");
        add("apps/wireless", "Wireless Libraries and NSH Add-Ons");
        add("apps/wireless/bluetooth", "Bluetooth applications");
        add("apps/wireless/ieee802154", "IEEE 802.15.4 applications");
    }
}
