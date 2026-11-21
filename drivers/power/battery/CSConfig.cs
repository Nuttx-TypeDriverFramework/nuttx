using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Battery;

internal sealed class BatteryMenu : Menu
{
    public BatteryManagementSupportMenu ManagementSupport { get; private set; } = null!;

    internal BatteryMenu()
    {
        ManagementSupport = this.Add(new BatteryManagementSupportMenu());
    }
}

internal sealed class BatteryManagementSupportMenu : Menu
{
    public Config<bool> BatteryCharger { get; private set; } = null!;
    public Config<bool> Bq2425x { get; private set; } = null!;
    public Config<bool> I2cBq2425x { get; private set; } = null!;
    public Config<bool> Bq2429x { get; private set; } = null!;
    public Config<bool> I2cBq2429x { get; private set; } = null!;
    public Config<bool> DebugBq2429x { get; private set; } = null!;
    public Config<bool> Axp202 { get; private set; } = null!;
    public Config<bool> I2cAxp202 { get; private set; } = null!;
    public Config<int> Axp202Dc2Voltage { get; private set; } = null!;
    public Config<int> Axp202Dc3Voltage { get; private set; } = null!;
    public Config<int> Axp202Ldo2Voltage { get; private set; } = null!;
    public Config<int> Axp202Ldo3Voltage { get; private set; } = null!;
    public Config<int> Axp202Ldo4Voltage { get; private set; } = null!;
    public Config<bool> Mcp73871 { get; private set; } = null!;
    public Config<bool> BatteryGauge { get; private set; } = null!;
    public Config<bool> Max1704x { get; private set; } = null!;
    public Config<bool> I2cMax1704x { get; private set; } = null!;
    public Config<bool> Bq27426 { get; private set; } = null!;
    public Config<bool> BatteryMonitor { get; private set; } = null!;
    public Config<bool> Bq769x0 { get; private set; } = null!;
    public Config<bool> I2cBq769x0 { get; private set; } = null!;
    public Config<bool> Bq769x0UseInternalTs { get; private set; } = null!;
    public Config<bool> GoldfishBattery { get; private set; } = null!;
    public Config<bool> BatteryFakeGauge { get; private set; } = null!;

    internal BatteryManagementSupportMenu() : base("Battery Management Support")
    {
        BatteryCharger = this.Config<bool>("BATTERY_CHARGER")
            .Prompt("Battery Charger support")
            .Default(false);

        if (BatteryCharger.Value)
        {
            if (Symbols.AllowBsdComponents.Value)
            {
                Bq2425x = this.Config<bool>("BQ2425X")
                    .Prompt("BQ2425X Battery charger support")
                    .Default(false)
                    .Help("The BQ24250/BQ24251 are battery charger for lithium-ion batteries.");
                if (Symbols.Bq2425x.Value)
                {
                    Symbols.I2c.Value = true;
                    Symbols.I2cBq2425x.Value = true;
                }
            }
        }

        I2cBq2425x = this.Config<bool>("I2C_BQ2425X");

        if (BatteryCharger.Value)
        {
            Bq2429x = this.Config<bool>("BQ2429X")
                .Prompt("BQ2429X Battery charger support")
                .Default(false)
                .Help("The BQ24296/BQ24297/BQ24296M are battery charger for lithium-ion batteries.");
            if (Symbols.Bq2429x.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.I2cBq2429x.Value = true;
            }
        }

        I2cBq2429x = this.Config<bool>("I2C_BQ2429X");

        if (Bq2429x.Value)
        {
            DebugBq2429x = this.Config<bool>("DEBUG_BQ2429X")
                .Prompt("BQ2429X Debug Features")
                .Default(false)
                .Help("Enable BQ2429X battery management debug features.");
        }

        if (BatteryCharger.Value)
        {
            Axp202 = this.Config<bool>("AXP202")
                .Prompt("AXP202 Battery charger support")
                .Default(false)
                .Help("axp202 are battery charger for lithium-ion batteries.");
            if (Symbols.Axp202.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.I2cAxp202.Value = true;
            }
        }

        I2cAxp202 = this.Config<bool>("I2C_AXP202");

        if (Axp202.Value)
        {
            Axp202Dc2Voltage = this.Config<int>("AXP202_DC2_VOLTAGE")
                .Prompt("AXP202 DC2 output voltage")
                .Default(0)
                .Help("AXP202 DC2 output voltage. 0 is disable, enable range: [700, 2275] mV.");
        }

        if (Axp202.Value)
        {
            Axp202Dc3Voltage = this.Config<int>("AXP202_DC3_VOLTAGE")
                .Prompt("AXP202 DC3 output voltage")
                .Default(3300)
                .Help("AXP202 DC3 output voltage. 0 is disable, enable range: [700, 3500] mV.");
        }

        if (Axp202.Value)
        {
            Axp202Ldo2Voltage = this.Config<int>("AXP202_LDO2_VOLTAGE")
                .Prompt("AXP202 LDO2 output voltage")
                .Default(0)
                .Help("AXP202 LDO2 output voltage. 0 is disable, enable range: [1800, 3300] mV.");
        }

        if (Axp202.Value)
        {
            Axp202Ldo3Voltage = this.Config<int>("AXP202_LDO3_VOLTAGE")
                .Prompt("AXP202 LDO3 output voltage")
                .Default(0)
                .Help("Enable LDO3 output voltage. 0 is disable, enable range: [700, 2275] mV.");
        }

        if (Axp202.Value)
        {
            Axp202Ldo4Voltage = this.Config<int>("AXP202_LDO4_VOLTAGE")
                .Prompt("AXP202 LDO4 output voltage")
                .Default(0)
                .Help("Enable LDO4 output voltage. 0 is disable, other value:\n        1250 1300 1400 1500 1600 1700 1800 1900\n        2000 2500 2700 2800 3000 3100 3200 3300 mV.");
        }

        if (BatteryCharger.Value)
        {
            Mcp73871 = this.Config<bool>("MCP73871")
                .Prompt("Microchip MCP73871 Battery charger support")
                .Default(false)
                .Help("A simple driver to report MCP73871 status.");
        }

        BatteryGauge = this.Config<bool>("BATTERY_GAUGE")
            .Prompt("Battery Fuel Gauge support")
            .Default(false);

        if (BatteryGauge.Value)
        {
            Max1704x = this.Config<bool>("MAX1704X")
                .Prompt("MAX1704X Battery fuel gauge support")
                .Default(false)
                .Help("The MAX17040/MAX17041 are ultra-compact, low-cost, host-side fuel-gauge\nsystems for lithium-ion (Li+) batteries in handheld and portable equipment.\nThe MAX17040 is configured to operate with a single lithium cell and the\nMAX17041 is configured for a dual-cell 2S pack.");
            if (Symbols.Max1704x.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.I2cMax1704x.Value = true;
            }
        }

        I2cMax1704x = this.Config<bool>("I2C_MAX1704X");

        if (BatteryGauge.Value)
        {
            Bq27426 = this.Config<bool>("BQ27426")
                .Prompt("BQ27426 Battery fuel gauge support")
                .Default(false)
                .Help("The bq27426 battery fuel gauge accurately predicts the battery capacity and other\noperational characteristics of a single, Li-based, rechargeable cell.\nIt can be interrogated by a system processor to provide cell information,\nsuch as state-of-charge (SOC).");
            if (Symbols.Bq27426.Value)
            {
                Symbols.I2c.Value = true;
            }
        }

        BatteryMonitor = this.Config<bool>("BATTERY_MONITOR")
            .Prompt("Battery Monitor/Management support")
            .Default(false);

        if (BatteryMonitor.Value)
        {
            Bq769x0 = this.Config<bool>("BQ769X0")
                .Prompt("BQ769X0 Battery monitor support")
                .Default(false)
                .Help("The BQ76920/BQ76930/BQ76940 provide monitoring, balancing, and\nprotection features for up to 15 cells in series.");
            if (Symbols.Bq769x0.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.I2cBq769x0.Value = true;
            }
        }

        I2cBq769x0 = this.Config<bool>("I2C_BQ769X0");

        if (Bq769x0.Value)
        {
            Bq769x0UseInternalTs = this.Config<bool>("BQ769X0_USE_INTERNAL_TS")
                .Prompt("Use internal temperature sensor on BQ769X0")
                .Default(false);
        }

        if (BatteryGauge.Value)
        {
            GoldfishBattery = this.Config<bool>("GOLDFISH_BATTERY")
                .Prompt("Goldfish Battery charger support")
                .Default(false)
                .Help("The GOLDFISH_BATTERY are battery charger for emulate batteries.");
        }

        if (BatteryGauge.Value)
        {
            BatteryFakeGauge = this.Config<bool>("BATTERY_FAKE_GAUGE")
                .Prompt("Battery fake gauge support")
                .Default(false)
                .Help("The BATTERY FAKE are battery charger for emulate gauge.");
        }
    }
}
