using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Sensors;

internal sealed class SensorsMenu : Menu
{
    public enum SensorFrameworkDataType { Float, B16 }
    public enum Bmi160Interface { I2c, Spi }
    public enum I2cAddress { Value68, Value69 }
    public enum Bmi088Interface { I2c, Spi }
    public enum I2cAddress2 { Value68, Value69 }
    public enum Bmi270Interface { I2c, Spi }
    public enum I2cAddressSelection { Primary, Secondary }
    public enum I2cAddress3 { Value76, Value77 }
    public enum Ms56xxInterface { I2c, Spi }
    public enum Adxl345Interface { Spi, I2c }
    public enum MPU60x0Interface { Spi, I2c }
    public enum Mpu9250Interface { Spi, I2c }
    public enum AMG88xxAdSelectValue { Value0, Value1 }
    public enum Fs3000Type { Value1005, Value1015 }
    public Config<bool> Sensors { get; private set; } = null!;
    public Config<bool> Usensor { get; private set; } = null!;
    public Choice<SensorFrameworkDataType> SelectedSensorFrameworkDataType { get; private set; } = null!;
    public Config<bool> SensorsRpmsg { get; private set; } = null!;
    public Config<bool> SensorsGnss { get; private set; } = null!;
    public Config<bool> SensorsMonitor { get; private set; } = null!;
    public Config<int> SensorsMonitorBucket { get; private set; } = null!;
    public Config<string> SensorsMonitorList { get; private set; } = null!;
    public Config<int> SensorsGnssRecvBuffersize { get; private set; } = null!;
    public Config<bool> SensorsWtgahrs2 { get; private set; } = null!;
    public Config<bool> SensorsFakesensor { get; private set; } = null!;
    public Config<bool> SensorsGoldfishGnss { get; private set; } = null!;
    public Config<bool> SensorsGoldfishSensor { get; private set; } = null!;
    public Config<bool> SensorsApds9960 { get; private set; } = null!;
    public Config<int> Apds9960I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsApds9922 { get; private set; } = null!;
    public Config<int> Apds9922I2cFrequency { get; private set; } = null!;
    public Config<int> Apds9922AlsNpollwaiters { get; private set; } = null!;
    public Config<int> Apds9922PsNpollwaiters { get; private set; } = null!;
    public Config<bool> SensorsAk09912 { get; private set; } = null!;
    public Config<bool> SensorsMt6816 { get; private set; } = null!;
    public Config<bool> SensorsAs5048b { get; private set; } = null!;
    public Config<bool> SensorsAs5048a { get; private set; } = null!;
    public Config<bool> SensorsAs726x { get; private set; } = null!;
    public Config<int> As726xI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsBh1749nuc { get; private set; } = null!;
    public Config<int> Bh1749nucI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsBh1749nucUorb { get; private set; } = null!;
    public Config<bool> SensorsBh1749nucPoll { get; private set; } = null!;
    public Config<int> SensorsBh1749nucPollInterval { get; private set; } = null!;
    public Config<int> SensorsBh1749nucThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsBh1750fvi { get; private set; } = null!;
    public Config<int> Bh1750fviI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsNau7802 { get; private set; } = null!;
    public Config<int> SensorsNau7802I2cFrequency { get; private set; } = null!;
    public Config<int> SensorsNau7802ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsBmg160 { get; private set; } = null!;
    public Config<bool> SensorsBmi160 { get; private set; } = null!;
    public Config<bool> SensorsBmi160Uorb { get; private set; } = null!;
    public Choice<Bmi160Interface> SelectedBmi160Interface { get; private set; } = null!;
    public Choice<I2cAddress> SelectedI2cAddress { get; private set; } = null!;
    public Config<bool> SensorsBmi088 { get; private set; } = null!;
    public Config<bool> SensorsBmi088Uorb { get; private set; } = null!;
    public Choice<Bmi088Interface> SelectedBmi088Interface { get; private set; } = null!;
    public Choice<I2cAddress2> SelectedI2cAddress2 { get; private set; } = null!;
    public Config<bool> SensorsBmi270 { get; private set; } = null!;
    public Config<bool> SensorsBmi270Uorb { get; private set; } = null!;
    public Config<bool> SensorsBmi270Poll { get; private set; } = null!;
    public Config<int> SensorsBmi270PollInterval { get; private set; } = null!;
    public Config<int> SensorsBmi270ThreadStacksize { get; private set; } = null!;
    public Choice<Bmi270Interface> SelectedBmi270Interface { get; private set; } = null!;
    public Config<bool> SensorsBmi270LoadFromHeap { get; private set; } = null!;
    public Config<bool> SensorsBmm150 { get; private set; } = null!;
    public Config<int> Bmm150I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsBmm150Poll { get; private set; } = null!;
    public Config<int> SensorsBmm150PollInterval { get; private set; } = null!;
    public Config<int> SensorsBmm150ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsCxd5602pwbimu { get; private set; } = null!;
    public Config<int> SensorsCxd5602pwbimuNrBuffers { get; private set; } = null!;
    public Config<bool> SensorsCxd5602pwbimuOverwrite { get; private set; } = null!;
    public Config<int> SensorsCxd5602pwbimuNpollwaiters { get; private set; } = null!;
    public Config<bool> SensorsCxd5602pwbimuI2cAddrsAuto { get; private set; } = null!;
    public Choice<I2cAddressSelection> SelectedI2cAddressSelection { get; private set; } = null!;
    public Config<bool> SensorsBmp180 { get; private set; } = null!;
    public Config<bool> SensorsBmp180Uorb { get; private set; } = null!;
    public Config<bool> SensorsBmp280 { get; private set; } = null!;
    public Choice<I2cAddress3> SelectedI2cAddress3 { get; private set; } = null!;
    public Config<int> Bmp280I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsBme680 { get; private set; } = null!;
    public Config<int> Bme680I2cFrequency { get; private set; } = null!;
    public Config<bool> Bme680DisableTempMeas { get; private set; } = null!;
    public Config<bool> Bme680DisablePressMeas { get; private set; } = null!;
    public Config<bool> Bme680DisableHumMeas { get; private set; } = null!;
    public Config<bool> Bme680DisableGasMeas { get; private set; } = null!;
    public Config<bool> Bme680EnableIirFilter { get; private set; } = null!;
    public Config<int> SensorsBme680PollInterval { get; private set; } = null!;
    public Config<int> SensorsBme680ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsBme688 { get; private set; } = null!;
    public Config<int> Bme688I2cFrequency { get; private set; } = null!;
    public Config<bool> Bme688DisableTempMeas { get; private set; } = null!;
    public Config<bool> Bme688DisablePressMeas { get; private set; } = null!;
    public Config<bool> Bme688DisableHumMeas { get; private set; } = null!;
    public Config<bool> Bme688DisableGasMeas { get; private set; } = null!;
    public Config<bool> Bme688EnableIirFilter { get; private set; } = null!;
    public Config<int> SensorsBme688PollInterval { get; private set; } = null!;
    public Config<int> SensorsBme688ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsDhtxx { get; private set; } = null!;
    public Config<bool> SensorsDs18b20 { get; private set; } = null!;
    public Config<bool> SensorsDs18b20Poll { get; private set; } = null!;
    public Config<int> SensorsDs18b20PollInterval { get; private set; } = null!;
    public Config<int> SensorsDs18b20ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsFxos8700cq { get; private set; } = null!;
    public Config<bool> SensorsHcsr04 { get; private set; } = null!;
    public Config<bool> Hcsr04Debug { get; private set; } = null!;
    public Config<int> Hcsr04Npollwaiters { get; private set; } = null!;
    public Config<bool> SensorsHyt271 { get; private set; } = null!;
    public Config<bool> SensorsHyt271Poll { get; private set; } = null!;
    public Config<int> SensorsHyt271PollInterval { get; private set; } = null!;
    public Config<int> SensorsHyt271ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsIsl29023 { get; private set; } = null!;
    public Config<int> Isl29023I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsHts221 { get; private set; } = null!;
    public Config<int> Hts221I2cFrequency { get; private set; } = null!;
    public Config<bool> Hts221Debug { get; private set; } = null!;
    public Config<int> Hts221Npollwaiters { get; private set; } = null!;
    public Config<bool> SensorsL3gd20 { get; private set; } = null!;
    public Config<int> SensorsL3gd20BufferSize { get; private set; } = null!;
    public Config<bool> SensorKxtj9 { get; private set; } = null!;
    public Config<int> Kxtj9I2cBusSpeed { get; private set; } = null!;
    public Config<bool> SensorsL86Xxx { get; private set; } = null!;
    public Config<int> SensorsL86XxxThreadStacksize { get; private set; } = null!;
    public Config<int> L86XxxBaud { get; private set; } = null!;
    public Config<bool> SensorsLis2dh { get; private set; } = null!;
    public Config<int> Lis2dhI2cFrequency { get; private set; } = null!;
    public Config<bool> Lis2dhDebug { get; private set; } = null!;
    public Config<int> Lis2dhNpollwaiters { get; private set; } = null!;
    public Config<bool> Lis2dhDriverSelftest { get; private set; } = null!;
    public Config<bool> Lis3dsh { get; private set; } = null!;
    public Config<bool> Lis3dh { get; private set; } = null!;
    public Config<bool> Lis331dl { get; private set; } = null!;
    public Config<int> Lis331dlI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsLsm330spi { get; private set; } = null!;
    public Config<bool> SensorsLsm303agr { get; private set; } = null!;
    public Config<int> Lsm303agrI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsLsm6dsl { get; private set; } = null!;
    public Config<int> Lsm6dslI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsLsm6dso32 { get; private set; } = null!;
    public Config<int> SensorsLsm6dso32I2cFrequency { get; private set; } = null!;
    public Config<int> SensorsLsm6dso32ThreadStacksize { get; private set; } = null!;
    public Config<int> SensorsLsm6dso32AccelOrbBufsize { get; private set; } = null!;
    public Config<int> SensorsLsm6dso32GyroOrbBufsize { get; private set; } = null!;
    public Config<bool> SensorsLsm9ds1 { get; private set; } = null!;
    public Config<bool> SensorsLsm9ds1Uorb { get; private set; } = null!;
    public Config<bool> SensorsLsm9ds1Poll { get; private set; } = null!;
    public Config<int> SensorsLsm9ds1PollInterval { get; private set; } = null!;
    public Config<int> SensorsLsm9ds1ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsMsa301 { get; private set; } = null!;
    public Config<int> Msa301I2cFrequency { get; private set; } = null!;
    public Config<int> Lsm9ds1I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsLps25h { get; private set; } = null!;
    public Config<int> Lps25hI2cFrequency { get; private set; } = null!;
    public Config<bool> DebugLps25h { get; private set; } = null!;
    public Config<bool> SensorsLtc4151 { get; private set; } = null!;
    public Config<int> Ltc4151I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsIna219 { get; private set; } = null!;
    public Config<int> Ina219I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsIna226 { get; private set; } = null!;
    public Config<int> Ina226I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsIna3221 { get; private set; } = null!;
    public Config<int> Ina3221I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsMb7040 { get; private set; } = null!;
    public Config<int> Mb7040I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsMlx90393 { get; private set; } = null!;
    public Config<bool> SensorsMlx90614 { get; private set; } = null!;
    public Config<bool> Mlx90614Crc { get; private set; } = null!;
    public Config<bool> SensorsMcp9600 { get; private set; } = null!;
    public Config<int> Mcp9600I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsMcp9600Poll { get; private set; } = null!;
    public Config<int> Mcp9600ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsMcp9844 { get; private set; } = null!;
    public Config<int> Mcp9844I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsMs56xx { get; private set; } = null!;
    public Choice<Ms56xxInterface> SelectedMs56xxInterface { get; private set; } = null!;
    public Config<bool> Ms56xxSecondOrderCompensate { get; private set; } = null!;
    public Config<int> Ms56xxThreadStacksize { get; private set; } = null!;
    public Config<int> Ms56xxI2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsMs58xx { get; private set; } = null!;
    public Config<int> Ms58xxI2cFrequency { get; private set; } = null!;
    public Config<int> Ms58xxVdd { get; private set; } = null!;
    public Config<bool> SensorsMpl115a { get; private set; } = null!;
    public Config<bool> Mpl115aRegdebug { get; private set; } = null!;
    public Config<bool> SensorsAdxl345 { get; private set; } = null!;
    public Choice<Adxl345Interface> SelectedAdxl345Interface { get; private set; } = null!;
    public Config<bool> Adxl345Activelow { get; private set; } = null!;
    public Config<bool> Adxl345Regdebug { get; private set; } = null!;
    public Config<bool> SensorsAdxl362 { get; private set; } = null!;
    public Config<bool> SensorsAdxl362Poll { get; private set; } = null!;
    public Config<int> SensorsAdxl362PollInterval { get; private set; } = null!;
    public Config<int> SensorsAdxl362ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsAdxl372 { get; private set; } = null!;
    public Config<bool> SensorsAdxl372Uorb { get; private set; } = null!;
    public Config<bool> SensorsAdxl372Poll { get; private set; } = null!;
    public Config<int> SensorsAdxl372PollInterval { get; private set; } = null!;
    public Config<int> SensorsAdxl372ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsMpu60x0 { get; private set; } = null!;
    public Choice<MPU60x0Interface> SelectedMPU60x0Interface { get; private set; } = null!;
    public Config<int> Mpu60x0I2cFreq { get; private set; } = null!;
    public Config<bool> Mpu60x0Exti { get; private set; } = null!;
    public Config<int> Mpu60x0ExtSyncSet { get; private set; } = null!;
    public Config<int> Mpu60x0DlpfCfg { get; private set; } = null!;
    public Config<int> Mpu60x0GyroFsSel { get; private set; } = null!;
    public Config<int> Mpu60x0AccelAfsSel { get; private set; } = null!;
    public Config<bool> SensorsMpu9250 { get; private set; } = null!;
    public Choice<Mpu9250Interface> SelectedMpu9250Interface { get; private set; } = null!;
    public Config<int> Mpu9250I2cFreq { get; private set; } = null!;
    public Config<int> Mpu9250MeasureFreq { get; private set; } = null!;
    public Config<int> Mpu9250ThreadStacksize { get; private set; } = null!;
    public Config<int> Mpu9250ExtSyncSet { get; private set; } = null!;
    public Config<int> Mpu9250DlpfCfg { get; private set; } = null!;
    public Config<int> Mpu9250AccelFchoiceB { get; private set; } = null!;
    public Config<int> Mpu9250ADlpfCfg { get; private set; } = null!;
    public Config<int> Mpu9250GyroFsSel { get; private set; } = null!;
    public Config<int> Mpu9250AccelAfsSel { get; private set; } = null!;
    public Config<bool> SensorsMax44009 { get; private set; } = null!;
    public Config<int> Max44009I2cFrequency { get; private set; } = null!;
    public Config<bool> DebugMax44009 { get; private set; } = null!;
    public Config<int> Max44009Npollwaiters { get; private set; } = null!;
    public Config<bool> SensorsMax31855 { get; private set; } = null!;
    public Config<bool> SensorsMax31865 { get; private set; } = null!;
    public Config<bool> SensorsMax6675 { get; private set; } = null!;
    public Config<bool> SensorsLis2mdl { get; private set; } = null!;
    public Config<int> SensorsLis2mdlI2cFrequency { get; private set; } = null!;
    public Config<int> SensorsLis2mdlThreadStacksize { get; private set; } = null!;
    public Config<int> SensorsLis2mdlOrbBufsize { get; private set; } = null!;
    public Config<bool> SensorsLis2mdlFetch { get; private set; } = null!;
    public Config<bool> SensorsLis3mdl { get; private set; } = null!;
    public Config<bool> Lm75I2c { get; private set; } = null!;
    public Config<bool> SensorsLm75 { get; private set; } = null!;
    public Config<int> Lm75I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsLm92 { get; private set; } = null!;
    public Config<int> Lm92I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsScd30 { get; private set; } = null!;
    public Config<bool> Scd30I2c { get; private set; } = null!;
    public Config<int> Scd30I2cFrequency { get; private set; } = null!;
    public Config<bool> Scd30Debug { get; private set; } = null!;
    public Config<bool> SensorsScd41 { get; private set; } = null!;
    public Config<bool> Scd41I2c { get; private set; } = null!;
    public Config<int> Scd41I2cFrequency { get; private set; } = null!;
    public Config<bool> Scd41Debug { get; private set; } = null!;
    public Config<bool> SensorsSgp30 { get; private set; } = null!;
    public Config<int> Sgp30I2cFrequency { get; private set; } = null!;
    public Config<bool> Sgp30Debug { get; private set; } = null!;
    public Config<bool> SensorsAht10 { get; private set; } = null!;
    public Config<int> Aht10I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsSht21 { get; private set; } = null!;
    public Config<int> Sht21I2cFrequency { get; private set; } = null!;
    public Config<bool> Sht21Debug { get; private set; } = null!;
    public Config<bool> SensorsSht3x { get; private set; } = null!;
    public Config<int> Sht3xI2cFrequency { get; private set; } = null!;
    public Config<Hex> Sht3xI2cAddr { get; private set; } = null!;
    public Config<bool> Sht3xDebug { get; private set; } = null!;
    public Config<bool> SensorsSht4x { get; private set; } = null!;
    public Config<int> Sht4xI2cFrequency { get; private set; } = null!;
    public Config<int> Sht4xThreadStacksize { get; private set; } = null!;
    public Config<Hex> Sht4xI2cAddr { get; private set; } = null!;
    public Config<bool> Sht4xLimitHumidity { get; private set; } = null!;
    public Config<bool> Sht4xCrcLookup { get; private set; } = null!;
    public Config<bool> SensorsSht4xPoll { get; private set; } = null!;
    public Config<bool> SensorsSps30 { get; private set; } = null!;
    public Config<bool> Sps30I2c { get; private set; } = null!;
    public Config<int> Sps30I2cFrequency { get; private set; } = null!;
    public Config<bool> Sps30Debug { get; private set; } = null!;
    public Config<bool> SensorsT67xx { get; private set; } = null!;
    public Config<bool> SensorsQencoder { get; private set; } = null!;
    public Config<bool> SensorsHall3phase { get; private set; } = null!;
    public Config<bool> SensorsVeml6070 { get; private set; } = null!;
    public Config<int> Veml6070I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsVl53l1x { get; private set; } = null!;
    public Config<bool> SensorsXen1210 { get; private set; } = null!;
    public Config<bool> Xen1210Regdebug { get; private set; } = null!;
    public Config<bool> SensorsZerocross { get; private set; } = null!;
    public Config<bool> SensorsAdt7320 { get; private set; } = null!;
    public Config<int> Adt7320SpiFrequency { get; private set; } = null!;
    public Config<bool> SensorsHdc1008 { get; private set; } = null!;
    public Config<Hex> Hdc1008I2cAddress { get; private set; } = null!;
    public Config<int> Hdc1008I2cFrequency { get; private set; } = null!;
    public Config<bool> Hdc1008Debug { get; private set; } = null!;
    public Config<bool> SensorsLtr308 { get; private set; } = null!;
    public Config<int> SensorsLtr308I2cFrequency { get; private set; } = null!;
    public Config<int> SensorsLtr308PollInterval { get; private set; } = null!;
    public Config<int> SensorsLtr308ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsAmg88xx { get; private set; } = null!;
    public Choice<AMG88xxAdSelectValue> SelectedAMG88xxAdSelectValue { get; private set; } = null!;
    public Config<Hex> SensorAmg88xxAddr { get; private set; } = null!;
    public Config<bool> SensorsFs3000 { get; private set; } = null!;
    public Choice<Fs3000Type> SelectedFs3000Type { get; private set; } = null!;
    public Config<int> SensorsFs3000I2cFrequency { get; private set; } = null!;
    public Config<int> SensorsFs3000PollInterval { get; private set; } = null!;
    public Config<int> SensorsFs3000ThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsTmp112 { get; private set; } = null!;
    public Config<int> Tmp112I2cFrequency { get; private set; } = null!;
    public Config<bool> SensorsQmi8658 { get; private set; } = null!;
    public Config<bool> SensorsQmi8658Poll { get; private set; } = null!;
    public Config<int> SensorsQmi8658PollInterval { get; private set; } = null!;
    public Config<int> Qmi8658I2cFrequency { get; private set; } = null!;

    internal SensorsMenu()
    {
        Sensors = this.Config<bool>("SENSORS", isMenu: true)
            .Prompt("Sensor Device Support")
            .Default(false)
            .Help("Drivers for various sensors");

        if (Sensors.Value)
        {
            Usensor = this.Config<bool>("USENSOR")
                .Prompt("Usensor Device Support")
                .Default(false)
                .Help("Allow application to register user sensor by /dev/usensor.");

            SelectedSensorFrameworkDataType = this.Choice<SensorFrameworkDataType>(choice =>
            {
                choice.Prompt("Sensor framework data type");
                choice.Default(SensorFrameworkDataType.Float);

                choice.Option(SensorFrameworkDataType.Float, "SENSORS_USE_FLOAT", "Use float as data type for sensors")
                    .Help("Use float as data type for sensors.\nThis option is recommended for targets with FPU support.");

                choice.Option(SensorFrameworkDataType.B16, "SENSORS_USE_B16", "Use b16_t as data type for sensors")
                    .Help("Use b16_t (fixed-point type) as data type for sensors.\nThis option is recommended for targets without FPU support.");
            });

            if (Symbols.Rpmsg.Value)
            {
                SensorsRpmsg = this.Config<bool>("SENSORS_RPMSG")
                    .Prompt("Sensor RPMSG Support")
                    .Default(false)
                    .Help("Allow application to read or control remote sensor device by RPMSG.");
            }

            if (Symbols.GnssutilsMinmeaLib.Value)
            {
                SensorsGnss = this.Config<bool>("SENSORS_GNSS")
                    .Prompt("GNSS Support")
                    .Default(false)
                    .Help("Allow application to use GNSS by /dev/uorb/gnss or /dev/ttyGNSS");
            }

            if (Symbols.DebugSensorsInfo.Value && Symbols.FsProcfsRegister.Value)
            {
                SensorsMonitor = this.Config<bool>("SENSORS_MONITOR")
                    .Prompt("Sensors Monitor Support")
                    .Default(false)
                    .Help("Allow application to dynamic monitor topic of sensor by /proc/sensor_monitor.");
            }

            if (SensorsMonitor.Value)
            {
                SensorsMonitorBucket = this.Config<int>("SENSORS_MONITOR_BUCKET")
                    .Prompt("The count of sensor monitor hash table bucket.")
                    .Default(16)
                    .Help("The number of sensors that can be monitored.");

                SensorsMonitorList = this.Config<string>("SENSORS_MONITOR_LIST")
                    .Prompt("The list of sensors that starts monitoring at initialization")
                    .Default("")
                    .Help("The topics that needs to be debugged. Multiple topics are separated by \",\".\ne.g.:\"sensor_gps sensor_accel\".");
            }

            if (SensorsGnss.Value)
            {
                SensorsGnssRecvBuffersize = this.Config<int>("SENSORS_GNSS_RECV_BUFFERSIZE")
                    .Prompt("The size of receive buffer for nmea message in GNSS driver")
                    .Default(2048)
                    .Help("The size of receive buffer for nmea message in GNSS driver, if\nthe nmea message happen overwrite when driver push, you can increase\nthe size.");
            }

            SensorsWtgahrs2 = this.Config<bool>("SENSORS_WTGAHRS2")
                .Prompt("Wtgahrs2 Sensor Support")
                .Default(false)
                .Help("We can read sensor data by serial interface. It need the hardware sensor\nwtgashrs2(JY901) as data source. This sensor can generate accelerometer,\ngyroscope, magnetic, barometer and GNSS data.");

            SensorsFakesensor = this.Config<bool>("SENSORS_FAKESENSOR")
                .Prompt("Fake Sensor Support")
                .Default(false)
                .Help("Simulate physical sensor by reading data from csv file.\nThe file structure is as follows:\nFirst row : set interval, unit millisecond\nSecond row: csv file header\nthird row : data\n(Each line should not exceed 50 characters)\nFor example:\ninterval:12\nx,y,z\n2.1234,3.23443,2.23456\n...");

            if (SensorsGnss.Value)
            {
                SensorsGoldfishGnss = this.Config<bool>("SENSORS_GOLDFISH_GNSS")
                    .Prompt("Goldfish GNSS Support")
                    .Default(false);
            }

            SensorsGoldfishSensor = this.Config<bool>("SENSORS_GOLDFISH_SENSOR")
                .Prompt("Goldfish SENSORS Support")
                .Default(false);

            SensorsApds9960 = this.Config<bool>("SENSORS_APDS9960")
                .Prompt("Avago APDS-9960 Gesture Sensor support")
                .Default(false)
                .Help("Enable driver support for the Avago APDS-9960 gesture sensor.");
            if (Symbols.SensorsApds9960.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsApds9960.Value)
            {
                Apds9960I2cFrequency = this.Config<int>("APDS9960_I2C_FREQUENCY")
                    .Prompt("APDS-9960 I2C frequency")
                    .Default(400000);
            }

            SensorsApds9922 = this.Config<bool>("SENSORS_APDS9922")
                .Prompt("Broadcom APDS-9922 Proximity and Ambient Light Sensor")
                .Default(false)
                .Help("Enable driver support for the Broadcom APDS-9922 proximity and ambient light sensor.");
            if (Symbols.SensorsApds9922.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsApds9922.Value)
            {
                Apds9922I2cFrequency = this.Config<int>("APDS9922_I2C_FREQUENCY")
                    .Prompt("APDS-9922 I2C frequency")
                    .Default(400000);

                Apds9922AlsNpollwaiters = this.Config<int>("APDS9922_ALS_NPOLLWAITERS")
                    .Prompt("APDS-9922 - number of ALS poll waiters")
                    .Default(2)
                    .Help("Sets the number of poll waiters for the ambient light sensor");

                Apds9922PsNpollwaiters = this.Config<int>("APDS9922_PS_NPOLLWAITERS")
                    .Prompt("APDS-9922 - number of PS poll waiters")
                    .Default(2)
                    .Help("Sets the number of poll waiters for the proximity sensor");
            }

            SensorsAk09912 = this.Config<bool>("SENSORS_AK09912")
                .Prompt("Asahi AK09911/AK09912 Compass Sensor")
                .Default(false)
                .Help("Enable driver for AK09911/AK09912 Compass sensor.");
            if (Symbols.SensorsAk09912.Value)
            {
                Symbols.I2c.Value = true;
            }

            SensorsMt6816 = this.Config<bool>("SENSORS_MT6816")
                .Prompt("MagTek MT6816 Magnetic Angle Position support")
                .Default(false)
                .Help("Enable driver support for the MagTek MT6816 magnetic angle\nposition (magnetic rotary encoder).");
            if (Symbols.SensorsMt6816.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.SensorsQencoder.Value = true;
            }

            SensorsAs5048b = this.Config<bool>("SENSORS_AS5048B")
                .Prompt("AMS AS5048B Magnetic Rotary Encoder support")
                .Default(false)
                .Help("Enable driver support for the AMS AS5048B magnetic rotary encoder.");
            if (Symbols.SensorsAs5048b.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.SensorsQencoder.Value = true;
            }

            SensorsAs5048a = this.Config<bool>("SENSORS_AS5048A")
                .Prompt("AMS AS5048A Magnetic Rotary Encoder support")
                .Default(false)
                .Help("Enable driver support for the AMS AS5048A magnetic rotary encoder.");
            if (Symbols.SensorsAs5048a.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.SensorsQencoder.Value = true;
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                SensorsAs726x = this.Config<bool>("SENSORS_AS726X")
                    .Prompt("AMS AS726X Spetral sensor support")
                    .Default(false)
                    .Help("Enable driver support for the AS726X Spectral Sensor.");
                if (Symbols.SensorsAs726x.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }

            if (SensorsAs726x.Value)
            {
                As726xI2cFrequency = this.Config<int>("AS726X_I2C_FREQUENCY")
                    .Prompt("AS726X I2C frequency")
                    .Default(100000);
            }

            SensorsBh1749nuc = this.Config<bool>("SENSORS_BH1749NUC")
                .Prompt("Rohm BH1749NUC Color Sensor support")
                .Default(false)
                .Help("Enable driver support for the Rohm BH1749NUC color sensor.");
            if (Symbols.SensorsBh1749nuc.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBh1749nuc.Value)
            {
                Bh1749nucI2cFrequency = this.Config<int>("BH1749NUC_I2C_FREQUENCY")
                    .Prompt("BH1749NUC I2C frequency")
                    .Default(400000);

                SensorsBh1749nucUorb = this.Config<bool>("SENSORS_BH1749NUC_UORB")
                    .Prompt("BH1749NUC UORB Interface")
                    .Default(false);

                if (SensorsBh1749nucUorb.Value)
                {
                    SensorsBh1749nucPoll = this.Config<bool>("SENSORS_BH1749NUC_POLL")
                        .Prompt("Enables polling sensor data")
                        .Default(false)
                        .Help("Enables polling of sensor.");

                    if (SensorsBh1749nucPoll.Value)
                    {
                        SensorsBh1749nucPollInterval = this.Config<int>("SENSORS_BH1749NUC_POLL_INTERVAL")
                            .Prompt("Polling interval in microseconds, default 1 sec")
                            .Default(1000000)
                            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                            .Help("The interval until a new sensor measurement will be triggered.");
                    }

                    if (SensorsBh1749nucPoll.Value)
                    {
                        SensorsBh1749nucThreadStacksize = this.Config<int>("SENSORS_BH1749NUC_THREAD_STACKSIZE")
                            .Prompt("Worker thread stack size")
                            .Default(1024)
                            .Help("The stack size for the worker thread.");
                    }
                }
            }

            SensorsBh1750fvi = this.Config<bool>("SENSORS_BH1750FVI")
                .Prompt("Rohm BH1750FVI Ambient Light Sensor support")
                .Default(false)
                .Help("Enable driver support for the Rohm BH1750FVI light sensor.");
            if (Symbols.SensorsBh1750fvi.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBh1750fvi.Value)
            {
                Bh1750fviI2cFrequency = this.Config<int>("BH1750FVI_I2C_FREQUENCY")
                    .Prompt("BH1750FVI I2C frequency")
                    .Default(400000);
            }

            SensorsNau7802 = this.Config<bool>("SENSORS_NAU7802")
                .Prompt("Adafruit NAU7802 ADC sensor support")
                .Default(false)
                .Help("Enable driver support for the Adafruit NAU7802 sensor.");
            if (Symbols.SensorsNau7802.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsNau7802.Value)
            {
                SensorsNau7802I2cFrequency = this.Config<int>("SENSORS_NAU7802_I2C_FREQUENCY")
                    .Prompt("NAU7802 I2C frequency")
                    .Default(100000);

                SensorsNau7802ThreadStacksize = this.Config<int>("SENSORS_NAU7802_THREAD_STACKSIZE")
                    .Prompt("NAU7802 worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker threads that perform measurements.");
            }

            SensorsBmg160 = this.Config<bool>("SENSORS_BMG160")
                .Prompt("Bosch BMG160 Gyroscope Sensor support")
                .Default(false)
                .Help("Enable driver support for the Bosch BMG160 gyroscope sensor.");
            if (Symbols.SensorsBmg160.Value)
            {
                Symbols.Spi.Value = true;
            }

            SensorsBmi160 = this.Config<bool>("SENSORS_BMI160")
                .Prompt("Bosch BMI160 Inertial Measurement Sensor support")
                .Default(false)
                .Help("Enable driver support for the Bosch BMI160 Inertial\nMeasurement sensor");
            if (Symbols.SensorsBmi160.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBmi160.Value)
            {
                SensorsBmi160Uorb = this.Config<bool>("SENSORS_BMI160_UORB")
                    .Prompt("BMI160 UORB Interface")
                    .Default(false)
                    .Help("Enables Work with the UORB or Character Device interface.\nIf not set, the Character Device is used by default.");

                SelectedBmi160Interface = this.Choice<Bmi160Interface>(choice =>
                {
                    choice.Prompt("BMI160 Interface");
                    choice.Default(Bmi160Interface.Spi);

                    choice.Option(Bmi160Interface.I2c, "SENSORS_BMI160_I2C", "BMI160 I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(Bmi160Interface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }

                    choice.Option(Bmi160Interface.Spi, "SENSORS_BMI160_SPI", "BMI160 SPI Interface")
                        .Help("Enables support for the SPI interface");
                    if (choice.Is(Bmi160Interface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });

                if (SelectedBmi160Interface.Is(Bmi160Interface.I2c))
                {
                    SelectedI2cAddress = this.Choice<I2cAddress>(choice =>
                    {
                        choice.Prompt("I2C Address");
                        choice.Default(I2cAddress.Value68);

                        choice.Option(I2cAddress.Value68, "BMI160_I2C_ADDR_68", "0x68")
                            .Help("Default address.\nIf SDO pin is pulled to GND, use 0x68");

                        choice.Option(I2cAddress.Value69, "BMI160_I2C_ADDR_69", "0x69")
                            .Help("If SDO pin is pulled to VDDIO, use 0x69");
                    });
                }
            }

            SensorsBmi088 = this.Config<bool>("SENSORS_BMI088")
                .Prompt("Bosch BMI088 Gyroscope Sensor support")
                .Default(false)
                .Help("Enable driver support for the Bosch BMG088 gyroscope sensor.");
            if (Symbols.SensorsBmi088.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (SensorsBmi088.Value)
            {
                SensorsBmi088Uorb = this.Config<bool>("SENSORS_BMI088_UORB")
                    .Prompt("BMI088 UORB Interface")
                    .Default(false)
                    .Help("Enables Work with the UORB or Character Device interface.\nIf not set, the Character Device is used by default.");

                SelectedBmi088Interface = this.Choice<Bmi088Interface>(choice =>
                {
                    choice.Prompt("BMI088 Interface");
                    choice.Default(Bmi088Interface.Spi);

                    choice.Option(Bmi088Interface.I2c, "SENSORS_BMI088_I2C", "BMI088 I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(Bmi088Interface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }

                    choice.Option(Bmi088Interface.Spi, "SENSORS_BMI088_SPI", "BMI088 SPI Interface")
                        .Help("Enables support for the SPI interface");
                    if (choice.Is(Bmi088Interface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });

                if (SelectedBmi088Interface.Is(Bmi088Interface.I2c))
                {
                    SelectedI2cAddress2 = this.Choice<I2cAddress2>(choice =>
                    {
                        choice.Prompt("I2C Address");
                        choice.Default(I2cAddress2.Value68);

                        choice.Option(I2cAddress2.Value68, "BMI088_I2C_GYRO_ADDR_68", "0x68")
                            .Help("Default address.\nIf SDO pin is pulled to GND, use 0x68");

                        choice.Option(I2cAddress2.Value69, "BMI088_I2C_GYRO_ADDR_69", "0x69")
                            .Help("If SDO pin is pulled to VDDIO, use 0x69");
                    });
                }
            }

            SensorsBmi270 = this.Config<bool>("SENSORS_BMI270")
                .Prompt("Bosch BMI270 Inertial Measurement Sensor support")
                .Default(false)
                .Help("Enable driver support for the Bosch BMI270 Inertial\nMeasurement sensor");

            if (SensorsBmi270.Value)
            {
                SensorsBmi270Uorb = this.Config<bool>("SENSORS_BMI270_UORB")
                    .Prompt("Bosch BMI270 UORB")
                    .Default(false);

                if (SensorsBmi270Uorb.Value)
                {
                    SensorsBmi270Poll = this.Config<bool>("SENSORS_BMI270_POLL")
                        .Prompt("Enables polling sensor data")
                        .Default(false)
                        .Help("Enables polling of sensor.");

                    if (SensorsBmi270Poll.Value)
                    {
                        SensorsBmi270PollInterval = this.Config<int>("SENSORS_BMI270_POLL_INTERVAL")
                            .Prompt("Polling interval in microseconds, default 1 sec")
                            .Default(1000000)
                            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                            .Help("The interval until a new sensor measurement will be triggered.");
                    }

                    if (SensorsBmi270Poll.Value)
                    {
                        SensorsBmi270ThreadStacksize = this.Config<int>("SENSORS_BMI270_THREAD_STACKSIZE")
                            .Prompt("Worker thread stack size")
                            .Default(1024)
                            .Help("The stack size for the worker thread.");
                    }
                }

                SelectedBmi270Interface = this.Choice<Bmi270Interface>(choice =>
                {
                    choice.Prompt("BMI270 Interface");
                    choice.Default(Bmi270Interface.Spi);

                    choice.Option(Bmi270Interface.I2c, "SENSORS_BMI270_I2C", "BMI270 I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(Bmi270Interface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }

                    choice.Option(Bmi270Interface.Spi, "SENSORS_BMI270_SPI", "BMI270 SPI Interface")
                        .Help("Enables support for the SPI interface");
                    if (choice.Is(Bmi270Interface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });

                SensorsBmi270LoadFromHeap = this.Config<bool>("SENSORS_BMI270_LOAD_FROM_HEAP")
                    .Prompt("BMI270 config loading from heap memory")
                    .Default(static () => Symbols.ArchDmaNoFlashTransfer.Value)
                    .Help("Enable support to load the configuration data from heap memory.\nSome chips can not do DMA transfer from FLASH and therefore\nit is necessary to transfer the configuration file to RAM.");
            }

            SensorsBmm150 = this.Config<bool>("SENSORS_BMM150")
                .Prompt("Bosch BMM150 Magnetometer support (uorb)")
                .Default(false)
                .Help("Enable driver support for the Bosch BMM150 magnetometer sensor.");
            if (Symbols.SensorsBmm150.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBmm150.Value)
            {
                Bmm150I2cFrequency = this.Config<int>("BMM150_I2C_FREQUENCY")
                    .Prompt("BMM150 I2C frequency")
                    .Default(400000);

                SensorsBmm150Poll = this.Config<bool>("SENSORS_BMM150_POLL")
                    .Prompt("Enables polling sensor data")
                    .Default(false)
                    .Help("Enables polling of sensor.");

                if (SensorsBmm150Poll.Value)
                {
                    SensorsBmm150PollInterval = this.Config<int>("SENSORS_BMM150_POLL_INTERVAL")
                        .Prompt("Polling interval in microseconds, default 1 sec")
                        .Default(1000000)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                        .Help("The interval until a new sensor measurement will be triggered.");
                }

                if (SensorsBmm150Poll.Value)
                {
                    SensorsBmm150ThreadStacksize = this.Config<int>("SENSORS_BMM150_THREAD_STACKSIZE")
                        .Prompt("Worker thread stack size")
                        .Default(1024)
                        .Help("The stack size for the worker thread.");
                }
            }

            SensorsCxd5602pwbimu = this.Config<bool>("SENSORS_CXD5602PWBIMU")
                .Prompt("SONY CXD5602PWBIMU Inertial Measurement Sensor support")
                .Default(false)
                .Help("Enable driver support for the SONY CXD5602PWBIMU Inertial\nMeasurement sensor");
            if (Symbols.SensorsCxd5602pwbimu.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.I2c.Value = true;
            }

            if (SensorsCxd5602pwbimu.Value)
            {
                SensorsCxd5602pwbimuNrBuffers = this.Config<int>("SENSORS_CXD5602PWBIMU_NR_BUFFERS")
                    .Prompt("Number of buffers to retrieve sensing data")
                    .Default(16);

                SensorsCxd5602pwbimuOverwrite = this.Config<bool>("SENSORS_CXD5602PWBIMU_OVERWRITE")
                    .Prompt("Overwrite circular buffer")
                    .Default(true);

                SensorsCxd5602pwbimuNpollwaiters = this.Config<int>("SENSORS_CXD5602PWBIMU_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(1)
                    .Help("Number of waiters to poll");

                SensorsCxd5602pwbimuI2cAddrsAuto = this.Config<bool>("SENSORS_CXD5602PWBIMU_I2C_ADDRS_AUTO")
                    .Prompt("I2C address auto detection")
                    .Default(true)
                    .Help("Number of waiters to poll");

                if (!SensorsCxd5602pwbimuI2cAddrsAuto.Value)
                {
                    SelectedI2cAddressSelection = this.Choice<I2cAddressSelection>(choice =>
                    {
                        choice.Prompt("I2C address selection");
                        choice.Default(I2cAddressSelection.Primary);

                        choice.Option(I2cAddressSelection.Primary, "SENSORS_CXD5602PWBIMU_I2C_ADDRS_PRIMARY", "Primary address series")
                            .Help("DipSW[2] -> off\nUsing address: 0x10, 0x11, 0x12, 0x13");

                        choice.Option(I2cAddressSelection.Secondary, "SENSORS_CXD5602PWBIMU_I2C_ADDRS_SECONDARY", "Secondary address series")
                            .Help("DipSW[2] -> on\nUsing address: 0x30, 0x31, 0x32, 0x33");
                    });
                }
            }

            SensorsBmp180 = this.Config<bool>("SENSORS_BMP180")
                .Prompt("Bosch BMP180 Barometer Sensor support")
                .Default(false)
                .Help("Enable driver support for the Bosch BMP180 barometer sensor.");
            if (Symbols.SensorsBmp180.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBmp180.Value)
            {
                SensorsBmp180Uorb = this.Config<bool>("SENSORS_BMP180_UORB")
                    .Prompt("BMP180 UORB Interface")
                    .Help("Enables work with the UORB or Character Device interface.\nIf not set, the Character Device is used by default.");
            }

            SensorsBmp280 = this.Config<bool>("SENSORS_BMP280")
                .Prompt("Bosch BMP280 Barometric Pressure Sensor")
                .Default(false)
                .Help("Enable driver for the Bosch BMP280 barometric pressure sensor.");
            if (Symbols.SensorsBmp280.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBmp280.Value)
            {
                SelectedI2cAddress3 = this.Choice<I2cAddress3>(choice =>
                {
                    choice.Prompt("I2C Address");
                    choice.Default(I2cAddress3.Value76);

                    choice.Option(I2cAddress3.Value76, "BMP280_I2C_ADDR_76", "0x76")
                        .Help("Default address.\nIf SDO pin is pulled to GND, use 0x76");

                    choice.Option(I2cAddress3.Value77, "BMP280_I2C_ADDR_77", "0x77")
                        .Help("If SDO pin is pulled to VDDIO, use 0x77");
                });

                Bmp280I2cFrequency = this.Config<int>("BMP280_I2C_FREQUENCY")
                    .Prompt("BMP280 I2C frequency")
                    .Default(400000);
            }

            SensorsBme680 = this.Config<bool>("SENSORS_BME680")
                .Prompt("Bosch BME680 Temperature, Gas, Humidity and Pressure Sensor")
                .Default(false)
                .Help("Enable driver for the Bosch BME680 sensor.");
            if (Symbols.SensorsBme680.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBme680.Value)
            {
                Bme680I2cFrequency = this.Config<int>("BME680_I2C_FREQUENCY")
                    .Prompt("BME680 I2C frequency")
                    .Default(400000);

                Bme680DisableTempMeas = this.Config<bool>("BME680_DISABLE_TEMP_MEAS")
                    .Prompt("Disable Temperature Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure temperature.");

                Bme680DisablePressMeas = this.Config<bool>("BME680_DISABLE_PRESS_MEAS")
                    .Prompt("Disable Pressure Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure pressure.");

                Bme680DisableHumMeas = this.Config<bool>("BME680_DISABLE_HUM_MEAS")
                    .Prompt("Disable Humidity Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure humidity.");

                Bme680DisableGasMeas = this.Config<bool>("BME680_DISABLE_GAS_MEAS")
                    .Prompt("Disable Gas Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure gas.");

                Bme680EnableIirFilter = this.Config<bool>("BME680_ENABLE_IIR_FILTER")
                    .Prompt("Enable IIR Filter")
                    .Default(false)
                    .Help("Enable IIR filtering for temperature and pressure\nmeasurements.");

                SensorsBme680PollInterval = this.Config<int>("SENSORS_BME680_POLL_INTERVAL")
                    .Prompt("Polling interval in microseconds, default 3 sec")
                    .Default(3000000)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                    .Help("The interval until a new sensor measurement will be triggered.");

                SensorsBme680ThreadStacksize = this.Config<int>("SENSORS_BME680_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread.");
            }

            SensorsBme688 = this.Config<bool>("SENSORS_BME688")
                .Prompt("Bosch BME688 Temperature, Gas, Humidity and Pressure Sensor")
                .Default(false)
                .Help("Enable driver for the Bosch BME688 sensor.");
            if (Symbols.SensorsBme688.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsBme688.Value)
            {
                Bme688I2cFrequency = this.Config<int>("BME688_I2C_FREQUENCY")
                    .Prompt("BME688 I2C frequency")
                    .Default(400000);

                Bme688DisableTempMeas = this.Config<bool>("BME688_DISABLE_TEMP_MEAS")
                    .Prompt("Disable Temperature Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure temperature.");

                Bme688DisablePressMeas = this.Config<bool>("BME688_DISABLE_PRESS_MEAS")
                    .Prompt("Disable Pressure Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure pressure.");

                Bme688DisableHumMeas = this.Config<bool>("BME688_DISABLE_HUM_MEAS")
                    .Prompt("Disable Humidity Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure humidity.");

                Bme688DisableGasMeas = this.Config<bool>("BME688_DISABLE_GAS_MEAS")
                    .Prompt("Disable Gas Measurement")
                    .Default(false)
                    .Help("If enabled, the sensor will not measure gas.");

                Bme688EnableIirFilter = this.Config<bool>("BME688_ENABLE_IIR_FILTER")
                    .Prompt("Enable IIR Filter")
                    .Default(false)
                    .Help("Enable IIR filtering for temperature and pressure\nmeasurements.");

                SensorsBme688PollInterval = this.Config<int>("SENSORS_BME688_POLL_INTERVAL")
                    .Prompt("Polling interval in microseconds, default 3 sec")
                    .Default(3000000)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                    .Help("The interval until a new sensor measurement will be triggered.");

                SensorsBme688ThreadStacksize = this.Config<int>("SENSORS_BME688_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread.");
            }

            SensorsDhtxx = this.Config<bool>("SENSORS_DHTXX")
                .Prompt("DHTxx humidity/temperature Sensor support")
                .Default(false)
                .Help("Enable driver support for the DHTxx humidity/temperature sensor.");

            SensorsDs18b20 = this.Config<bool>("SENSORS_DS18B20")
                .Prompt("Maxim Integrated DS18B20 Temperature Sensor support")
                .Default(false)
                .Help("Enable driver support for the DS18B20 temperature sensor.");
            if (Symbols.SensorsDs18b20.Value)
            {
                Symbols.Value1Wire.Value = true;
            }

            if (SensorsDs18b20.Value)
            {
                SensorsDs18b20Poll = this.Config<bool>("SENSORS_DS18B20_POLL")
                    .Prompt("Enables polling sensor data")
                    .Default(false)
                    .Help("Enables polling of sensor.");
            }

            if (SensorsDs18b20.Value && SensorsDs18b20Poll.Value)
            {
                SensorsDs18b20PollInterval = this.Config<int>("SENSORS_DS18B20_POLL_INTERVAL")
                    .Prompt("Polling interval in microseconds, default 1 sec")
                    .Default(1000000)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                    .Help("The interval until a new sensor measurement will be triggered.");
            }

            if (SensorsDs18b20.Value && SensorsDs18b20Poll.Value)
            {
                SensorsDs18b20ThreadStacksize = this.Config<int>("SENSORS_DS18B20_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread.");
            }

            SensorsFxos8700cq = this.Config<bool>("SENSORS_FXOS8700CQ")
                .Prompt("NXP FXOS8700CQ Motion Sensor support")
                .Default(false)
                .Help("Enable driver support for the NXP FXOS8700CQ Motion sensor");
            if (Symbols.SensorsFxos8700cq.Value)
            {
                Symbols.I2c.Value = true;
            }

            SensorsHcsr04 = this.Config<bool>("SENSORS_HCSR04")
                .Prompt("HC-SR04 Distance Measurement Sensor")
                .Default(false)
                .Help("Enable driver support for the HC-SR04 Distance Sensor.");

            if (SensorsHcsr04.Value)
            {
                Hcsr04Debug = this.Config<bool>("HCSR04_DEBUG")
                    .Prompt("Debug support for the HC-SR04")
                    .Default(false)
                    .Help("Enables debug features for the HC-SR04");

                Hcsr04Npollwaiters = this.Config<int>("HCSR04_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(1)
                    .Help("Number of waiters to poll");
            }

            SensorsHyt271 = this.Config<bool>("SENSORS_HYT271")
                .Prompt("IST HYT271 Humidity and Temperature Sensor support")
                .Default(false)
                .Help("Enable driver support for the HYT271/HYT221/HYT939 humidity/temperature sensor family.");

            if (SensorsHyt271.Value)
            {
                SensorsHyt271Poll = this.Config<bool>("SENSORS_HYT271_POLL")
                    .Prompt("Enables polling sensor data")
                    .Default(false)
                    .Help("Enables polling of sensor.");
            }

            if (SensorsHyt271.Value && SensorsHyt271Poll.Value)
            {
                SensorsHyt271PollInterval = this.Config<int>("SENSORS_HYT271_POLL_INTERVAL")
                    .Prompt("Polling interval in microseconds, default 1 sec")
                    .Default(1000000)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                    .Help("The interval until a new sensor measurement will be triggered.");
            }

            if (SensorsHyt271.Value && SensorsHyt271Poll.Value)
            {
                SensorsHyt271ThreadStacksize = this.Config<int>("SENSORS_HYT271_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread.");
            }

            SensorsIsl29023 = this.Config<bool>("SENSORS_ISL29023")
                .Prompt("Renesas ISL29023 ALS sensor")
                .Default(false)
                .Help("Enable driver support for the Renesas ISL29023 ambient light sensor.");
            if (Symbols.SensorsIsl29023.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsIsl29023.Value)
            {
                Isl29023I2cFrequency = this.Config<int>("ISL29023_I2C_FREQUENCY")
                    .Prompt("ISL29023 I2C frequency")
                    .Default(400000);
            }

            SensorsHts221 = this.Config<bool>("SENSORS_HTS221")
                .Prompt("STMicro HTS221 humidity sensor")
                .Default(false)
                .Help("Enable driver support for the STMicro HTS221 humidity sensor.");
            if (Symbols.SensorsHts221.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsHts221.Value)
            {
                Hts221I2cFrequency = this.Config<int>("HTS221_I2C_FREQUENCY")
                    .Prompt("HTS221 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Hts221Debug = this.Config<bool>("HTS221_DEBUG")
                    .Prompt("Debug support for the HTS221")
                    .Default(false)
                    .Help("Enables debug features for the HTS221");

                Hts221Npollwaiters = this.Config<int>("HTS221_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(1)
                    .Help("Number of waiters to poll");
            }

            SensorsL3gd20 = this.Config<bool>("SENSORS_L3GD20")
                .Prompt("STMicro L3GD20 Gyroscope Sensor support")
                .Default(false)
                .Help("Enable driver support for the STMicro L3GD20 gyroscope sensor.");
            if (Symbols.SensorsL3gd20.Value)
            {
                Symbols.Spi.Value = true;
                if (Symbols.SensorsL3gd20BufferSize.Raw > RuleValue.From("0"))
                {
                    Symbols.SchedHpwork.Value = true;
                }
            }

            if (SensorsL3gd20.Value)
            {
                SensorsL3gd20BufferSize = this.Config<int>("SENSORS_L3GD20_BUFFER_SIZE")
                    .Prompt("size of buffer")
                    .Default(1)
                    .Help("The size of the circular buffer used. If the value equal to zero,\nindicates that the circular buffer is disabled.");
            }

            SensorKxtj9 = this.Config<bool>("SENSOR_KXTJ9")
                .Prompt("Kionix KXTJ9 Accelerometer support")
                .Default(false);
            if (Symbols.SensorKxtj9.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Symbols.SensorsKxtj9.Raw)
            {
                Kxtj9I2cBusSpeed = this.Config<int>("KXTJ9_I2C_BUS_SPEED")
                    .Prompt("Kionix KXTJ9 Bus Speed in Hz")
                    .Default(400000);
            }

            if ((RuleValue)(Symbols.Serial.Value && Symbols.StandardSerial.Value) & Symbols.Uorb.Raw & (RuleValue)(SensorsGnss.Value))
            {
                SensorsL86Xxx = this.Config<bool>("SENSORS_L86_XXX")
                    .Prompt("Quectel L86-XXX GNSS support")
                    .Default(false)
                    .Help("Enable driver support for the L86-XXX series of GNSS modules.");
            }

            if (SensorsL86Xxx.Value)
            {
                SensorsL86XxxThreadStacksize = this.Config<int>("SENSORS_L86_XXX_THREAD_STACKSIZE")
                    .Prompt("Stack size for L86XXX module collection thread")
                    .Default(1024);
            }

            if (SensorsL86Xxx.Value && Symbols.SerialTermios.Value)
            {
                L86XxxBaud = this.Config<int>("L86_XXX_BAUD")
                    .Prompt("Quectel L86-XXX baud rate")
                    .Default(9600)
                    .Range(static () => RuleValue.From("4800"), static () => RuleValue.From("115200"))
                    .Help("Supported values are: 4800, 9600, 14400, 19200, 38400, 57600 and 115200");
            }

            SensorsLis2dh = this.Config<bool>("SENSORS_LIS2DH")
                .Prompt("STMicro LIS2DH device support")
                .Default(false)
                .Help("Enable driver support for the STMicro LIS2DH accelerometer");
            if (Symbols.SensorsLis2dh.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLis2dh.Value)
            {
                Lis2dhI2cFrequency = this.Config<int>("LIS2DH_I2C_FREQUENCY")
                    .Prompt("LIS2DH I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Lis2dhDebug = this.Config<bool>("LIS2DH_DEBUG")
                    .Prompt("Debug support for the LIS2DH")
                    .Default(false)
                    .Help("Enables debug features for the LIS2DH");

                Lis2dhNpollwaiters = this.Config<int>("LIS2DH_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");

                Lis2dhDriverSelftest = this.Config<bool>("LIS2DH_DRIVER_SELFTEST")
                    .Prompt("Enable selftest in LIS2DH driver")
                    .Default(false)
                    .Help("Enable selftest in LIS2DH driver");
            }

            Lis3dsh = this.Config<bool>("LIS3DSH")
                .Prompt("STMicro LIS3DSH 3-Axis accelerometer support")
                .Default(false)
                .Help("Enable driver support for the STMicro LIS3DSH 3-Axis accelerometer.");
            if (Symbols.Lis3dsh.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                Lis3dh = this.Config<bool>("LIS3DH")
                    .Prompt("STMicro LIS3DH 3-Axis accelerometer support")
                    .Default(false)
                    .Help("Enable driver support for the STMicro LIS3DH 3-Axis accelerometer.");
                if (Symbols.Lis3dh.Value)
                {
                    Symbols.Spi.Value = true;
                }
            }

            Lis331dl = this.Config<bool>("LIS331DL")
                .Prompt("STMicro LIS331DL device support")
                .Default(false);
            if (Symbols.Lis331dl.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Lis331dl.Value)
            {
                Lis331dlI2cFrequency = this.Config<int>("LIS331DL_I2C_FREQUENCY")
                    .Prompt("LIS331DL I2C frequency")
                    .Default(100000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100000"));
            }

            SensorsLsm330spi = this.Config<bool>("SENSORS_LSM330SPI")
                .Prompt("STMicro LSM330 SPI support")
                .Default(false)
                .Help("Enable driver support for the STMicro LSM330 on SPI.");
            if (Symbols.SensorsLsm330spi.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                SensorsLsm303agr = this.Config<bool>("SENSORS_LSM303AGR")
                    .Prompt("STMicro LSM303AGR support")
                    .Default(false)
                    .Help("Enable driver support for the STMicro LSM303AGR.");
                if (Symbols.SensorsLsm303agr.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }

            if (SensorsLsm303agr.Value)
            {
                Lsm303agrI2cFrequency = this.Config<int>("LSM303AGR_I2C_FREQUENCY")
                    .Prompt("LSM303AGR I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                SensorsLsm6dsl = this.Config<bool>("SENSORS_LSM6DSL")
                    .Prompt("STMicro LSM6DSL support")
                    .Default(false)
                    .Help("Enable driver support for the STMicro LSM6DSL.");
                if (Symbols.SensorsLsm6dsl.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }

            if (SensorsLsm6dsl.Value)
            {
                Lsm6dslI2cFrequency = this.Config<int>("LSM6DSL_I2C_FREQUENCY")
                    .Prompt("LSM6DSL I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            SensorsLsm6dso32 = this.Config<bool>("SENSORS_LSM6DSO32")
                .Prompt("LSM6DSO32 support")
                .Default(false)
                .Help("Enable driver support for the STMicro LSM6DSO32 IMU.");
            if (Symbols.SensorsLsm6dso32.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLsm6dso32.Value)
            {
                SensorsLsm6dso32I2cFrequency = this.Config<int>("SENSORS_LSM6DSO32_I2C_FREQUENCY")
                    .Prompt("LSM6DSO32 frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"))
                    .Help("The I2C frequency used to communicate with the LSM6DSO32.");

                SensorsLsm6dso32ThreadStacksize = this.Config<int>("SENSORS_LSM6DSO32_THREAD_STACKSIZE")
                    .Prompt("LSM6DSO32 worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker threads that perform measurements.");

                SensorsLsm6dso32AccelOrbBufsize = this.Config<int>("SENSORS_LSM6DSO32_ACCEL_ORB_BUFSIZE")
                    .Prompt("LSM6DSO32 accelerometer uORB buffer size")
                    .Default(10)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("500"))
                    .Help("The circular buffer size for the accelerometer uORB measurements");

                SensorsLsm6dso32GyroOrbBufsize = this.Config<int>("SENSORS_LSM6DSO32_GYRO_ORB_BUFSIZE")
                    .Prompt("LSM6DSO32 gyro uORB buffer size")
                    .Default(10)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("500"))
                    .Help("The circular buffer size for the gyroscope uORB measurements");
            }

            SensorsLsm9ds1 = this.Config<bool>("SENSORS_LSM9DS1")
                .Prompt("STMicro LSM9DS1 support")
                .Default(false)
                .Help("Enable driver support for the STMicro LSM9DS1.");
            if (Symbols.SensorsLsm9ds1.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLsm9ds1.Value)
            {
                SensorsLsm9ds1Uorb = this.Config<bool>("SENSORS_LSM9DS1_UORB")
                    .Prompt("LSM9DS1 UORB Interface")
                    .Default(false);
            }

            if (SensorsLsm9ds1Uorb.Value)
            {
                SensorsLsm9ds1Poll = this.Config<bool>("SENSORS_LSM9DS1_POLL")
                    .Prompt("Enables polling sensor data")
                    .Default(false)
                    .Help("Enables polling of sensor.");

                if (SensorsLsm9ds1Poll.Value)
                {
                    SensorsLsm9ds1PollInterval = this.Config<int>("SENSORS_LSM9DS1_POLL_INTERVAL")
                        .Prompt("Polling interval in microseconds, default 1 sec")
                        .Default(1000000)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                        .Help("The interval until a new sensor measurement will be triggered.");
                }

                if (SensorsLsm9ds1Poll.Value)
                {
                    SensorsLsm9ds1ThreadStacksize = this.Config<int>("SENSORS_LSM9DS1_THREAD_STACKSIZE")
                        .Prompt("Worker thread stack size")
                        .Default(1024)
                        .Help("The stack size for the worker thread.");
                }
            }

            SensorsMsa301 = this.Config<bool>("SENSORS_MSA301")
                .Prompt("MSA301 support")
                .Default(false)
                .Help("Enable driver support for the MSA301.");
            if (Symbols.SensorsMsa301.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMsa301.Value)
            {
                Msa301I2cFrequency = this.Config<int>("MSA301_I2C_FREQUENCY")
                    .Prompt("MSA301 I2C frequency")
                    .Default(400000);
            }

            if (SensorsLsm9ds1.Value || SensorsLsm9ds1Uorb.Value)
            {
                Lsm9ds1I2cFrequency = this.Config<int>("LSM9DS1_I2C_FREQUENCY")
                    .Prompt("LSM9DS1 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            SensorsLps25h = this.Config<bool>("SENSORS_LPS25H")
                .Prompt("STMicro LPS25H pressure sensor")
                .Default(false)
                .Help("Enable driver support for the STMicro LPS25H barometer sensor.");
            if (Symbols.SensorsLps25h.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLps25h.Value)
            {
                Lps25hI2cFrequency = this.Config<int>("LPS25H_I2C_FREQUENCY")
                    .Prompt("LPS25H I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                DebugLps25h = this.Config<bool>("DEBUG_LPS25H")
                    .Prompt("Debug support for the LPS25H")
                    .Default(false)
                    .Help("Enables debug features for the LPS25H");
            }

            SensorsLtc4151 = this.Config<bool>("SENSORS_LTC4151")
                .Prompt("LTC4151 current and voltage monitor")
                .Default(false)
                .Help("Enable driver support for the LinearTechnology LTC4151 current and voltage monitor.");
            if (Symbols.SensorsLtc4151.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLtc4151.Value)
            {
                Ltc4151I2cFrequency = this.Config<int>("LTC4151_I2C_FREQUENCY")
                    .Prompt("LTC4151 I2C frequency")
                    .Default(400000);
            }

            SensorsIna219 = this.Config<bool>("SENSORS_INA219")
                .Prompt("INA219 current and voltage monitor")
                .Default(false)
                .Help("Enable driver support for the Texas Instruments INA219 current and voltage monitor.");
            if (Symbols.SensorsIna219.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsIna219.Value)
            {
                Ina219I2cFrequency = this.Config<int>("INA219_I2C_FREQUENCY")
                    .Prompt("INA219 I2C frequency")
                    .Default(400000);
            }

            SensorsIna226 = this.Config<bool>("SENSORS_INA226")
                .Prompt("INA226/INA230 current and voltage monitor")
                .Default(false)
                .Help("Enable driver support for the Texas Instruments INA226/INA230 power monitor.");
            if (Symbols.SensorsIna226.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsIna226.Value)
            {
                Ina226I2cFrequency = this.Config<int>("INA226_I2C_FREQUENCY")
                    .Prompt("INA226 I2C frequency")
                    .Default(400000);
            }

            SensorsIna3221 = this.Config<bool>("SENSORS_INA3221")
                .Prompt("INA3221 current and voltage monitor")
                .Default(false)
                .Help("Enable driver support for the Texas Instruments INA3221 current and voltage monitor.");
            if (Symbols.SensorsIna3221.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsIna3221.Value)
            {
                Ina3221I2cFrequency = this.Config<int>("INA3221_I2C_FREQUENCY")
                    .Prompt("INA3221 I2C frequency")
                    .Default(400000);
            }

            SensorsMb7040 = this.Config<bool>("SENSORS_MB7040")
                .Prompt("MaxBotix MB7040 Sonar support")
                .Default(false)
                .Help("Enable driver support for the MaxBotix MB7040 sonar.");
            if (Symbols.SensorsMb7040.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMb7040.Value)
            {
                Mb7040I2cFrequency = this.Config<int>("MB7040_I2C_FREQUENCY")
                    .Prompt("MB7040 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            SensorsMlx90393 = this.Config<bool>("SENSORS_MLX90393")
                .Prompt("MLX90393 3-Axis Magnetometer")
                .Default(false)
                .Help("Enable driver support for the Melex MLX90393 3-Axis magnetometer.");
            if (Symbols.SensorsMlx90393.Value)
            {
                Symbols.Spi.Value = true;
            }

            SensorsMlx90614 = this.Config<bool>("SENSORS_MLX90614")
                .Prompt("MLX90614 Infrared Thermometer")
                .Default(false)
                .Help("Enable driver support for the Melexis MLX90614 Infrared Thermometer.");
            if (Symbols.SensorsMlx90614.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMlx90614.Value)
            {
                Mlx90614Crc = this.Config<bool>("MLX90614_CRC")
                    .Prompt("Enable CRC Checking (verify if PEC field is valid)")
                    .Default(false)
                    .Help("Enable checking of CRC-8 (PEC field) checking to guarantee that\nread data is valid.");
            }

            SensorsMcp9600 = this.Config<bool>("SENSORS_MCP9600")
                .Prompt("MCP9600 Thermocouple Amplifier")
                .Default(false)
                .Help("Enable driver support for the MCP9600 thermocouple amplifier");
            if (Symbols.SensorsMcp9600.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMcp9600.Value)
            {
                Mcp9600I2cFrequency = this.Config<int>("MCP9600_I2C_FREQUENCY")
                    .Prompt("MCP9600 I2C frequency")
                    .Default(100000)
                    .Range(static () => RuleValue.From("10000"), static () => RuleValue.From("100000"));

                SensorsMcp9600Poll = this.Config<bool>("SENSORS_MCP9600_POLL")
                    .Prompt("MCP9600 polling")
                    .Default(true)
                    .Help("Enable the worker thread for polling the MCP9600 and collecting\nmeasurements");

                Mcp9600ThreadStacksize = this.Config<int>("MCP9600_THREAD_STACKSIZE")
                    .Prompt("MCP9600 stack size")
                    .Default(1024)
                    .Help("Stack size of the worker thread polling the MCP9600 for measurements");
            }

            SensorsMcp9844 = this.Config<bool>("SENSORS_MCP9844")
                .Prompt("MCP9844 Temperature Sensor")
                .Default(false)
                .Help("Enable driver support for the MCP9844 I2C Temperature sensor.");
            if (Symbols.SensorsMcp9844.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMcp9844.Value)
            {
                Mcp9844I2cFrequency = this.Config<int>("MCP9844_I2C_FREQUENCY")
                    .Prompt("MCP9844 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            SensorsMs56xx = this.Config<bool>("SENSORS_MS56XX")
                .Prompt("MS56XX Barometric Pressure Sensor support")
                .Default(false)
                .Help("Enable driver support for MS5611 Barometric Pressure Sensor.");

            if (SensorsMs56xx.Value)
            {
                SelectedMs56xxInterface = this.Choice<Ms56xxInterface>(choice =>
                {
                    choice.Prompt("MS56XX Interface");
                    choice.Default(Ms56xxInterface.I2c);

                    choice.Option(Ms56xxInterface.I2c, "MS56XX_I2C", "MS56XX I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(Ms56xxInterface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }

                    choice.Option(Ms56xxInterface.Spi, "MS56XX_SPI", "MS56XX SPI Interface")
                        .Help("Enables support for the SPI interface.");
                    if (choice.Is(Ms56xxInterface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });

                Ms56xxSecondOrderCompensate = this.Config<bool>("MS56XX_SECOND_ORDER_COMPENSATE")
                    .Prompt("MS56XX second order compensation support")
                    .Default(false)
                    .Help("Enables second order compensation.\nIn order to obtain best accuracy over temperature range,\nparticularly in low temperature, it is recommended to\ncompensate the non-linearity over the temperature.");

                Ms56xxThreadStacksize = this.Config<int>("MS56XX_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread");

                if (SelectedMs56xxInterface.Is(Ms56xxInterface.I2c))
                {
                    Ms56xxI2cFrequency = this.Config<int>("MS56XX_I2C_FREQUENCY")
                        .Prompt("MS56XX I2C frequency")
                        .Default(400000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
                }
            }

            SensorsMs58xx = this.Config<bool>("SENSORS_MS58XX")
                .Prompt("MEAS MS58XX Altimeter support")
                .Default(false)
                .Help("Enable driver support for MEAS MS58XX altimeters.");
            if (Symbols.SensorsMs58xx.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMs58xx.Value)
            {
                Ms58xxI2cFrequency = this.Config<int>("MS58XX_I2C_FREQUENCY")
                    .Prompt("MS58XX I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Ms58xxVdd = this.Config<int>("MS58XX_VDD")
                    .Prompt("MEAS MS58XX VDD")
                    .Default(30);
            }

            SensorsMpl115a = this.Config<bool>("SENSORS_MPL115A")
                .Prompt("Freescale MPL115A Barometer Sensor support")
                .Default(false)
                .Help("Enable driver support for the Freescale MPL115A barometer sensor.");
            if (Symbols.SensorsMpl115a.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (SensorsMpl115a.Value)
            {
                Mpl115aRegdebug = this.Config<bool>("MPL115A_REGDEBUG")
                    .Prompt("Debug support for the MPL115A")
                    .Default(false)
                    .Help("Enables register level debug features for the MPL115A");
            }

            SensorsAdxl345 = this.Config<bool>("SENSORS_ADXL345")
                .Prompt("Analog Devices ADXL345 Driver")
                .Default(false)
                .Help("Enables support for the ADXL345 driver");

            if (SensorsAdxl345.Value)
            {
                SelectedAdxl345Interface = this.Choice<Adxl345Interface>(choice =>
                {
                    choice.Prompt("ADXL345 Interface");
                    choice.Default(Adxl345Interface.Spi);

                    choice.Option(Adxl345Interface.Spi, "ADXL345_SPI", "ADXL345 SPI Interface")
                        .Help("Enables support for the SPI interface.");
                    if (choice.Is(Adxl345Interface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }

                    choice.Option(Adxl345Interface.I2c, "ADXL345_I2C", "ADXL345 I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(Adxl345Interface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }
                });

                Adxl345Activelow = this.Config<bool>("ADXL345_ACTIVELOW")
                    .Prompt("Active Low Interrupt")
                    .Default(false)
                    .Help("The ADXL345 interrupt will be inverted. Instead starting low and going\nhigh, it will start high and will go low when an interrupt is fired.\nDefault:  Active high/rising edge.");

                if (Symbols.DebugFeatures.Value)
                {
                    Adxl345Regdebug = this.Config<bool>("ADXL345_REGDEBUG")
                        .Prompt("Enable Register-Level ADXL345 Debug")
                        .Default(false)
                        .Help("Enable very low register-level debug output.");
                }
            }

            SensorsAdxl362 = this.Config<bool>("SENSORS_ADXL362")
                .Prompt("Analog Devices ADXL362 Driver")
                .Default(false)
                .Help("Enables support for the ADXL362 driver");

            if (SensorsAdxl362.Value)
            {
                SensorsAdxl362Poll = this.Config<bool>("SENSORS_ADXL362_POLL")
                    .Prompt("Enables polling sensor data")
                    .Default(false)
                    .Help("Enables polling of sensor.");

                if (SensorsAdxl362Poll.Value)
                {
                    SensorsAdxl362PollInterval = this.Config<int>("SENSORS_ADXL362_POLL_INTERVAL")
                        .Prompt("Polling interval in microseconds, default 1 sec")
                        .Default(1000000)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                        .Help("The interval until a new sensor measurement will be triggered.");
                }

                if (SensorsAdxl362Poll.Value)
                {
                    SensorsAdxl362ThreadStacksize = this.Config<int>("SENSORS_ADXL362_THREAD_STACKSIZE")
                        .Prompt("Worker thread stack size")
                        .Default(1024)
                        .Help("The stack size for the worker thread.");
                }
            }

            SensorsAdxl372 = this.Config<bool>("SENSORS_ADXL372")
                .Prompt("Analog Devices ADXL372 Sensor support")
                .Default(false)
                .Help("Enable driver support for the Analog Devices ADXL372 Sensor.");
            if (Symbols.SensorsAdxl372.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (SensorsAdxl372.Value)
            {
                SensorsAdxl372Uorb = this.Config<bool>("SENSORS_ADXL372_UORB")
                    .Prompt("ADXL372 UORB interface")
                    .Default(false);

                if (SensorsAdxl372Uorb.Value)
                {
                    SensorsAdxl372Poll = this.Config<bool>("SENSORS_ADXL372_POLL")
                        .Prompt("Enables polling sensor data")
                        .Default(false)
                        .Help("Enables polling of sensor.");

                    if (SensorsAdxl372Poll.Value)
                    {
                        SensorsAdxl372PollInterval = this.Config<int>("SENSORS_ADXL372_POLL_INTERVAL")
                            .Prompt("Polling interval in microseconds, default 1 sec")
                            .Default(1000000)
                            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                            .Help("The interval until a new sensor measurement will be triggered.");
                    }

                    if (SensorsAdxl372Poll.Value)
                    {
                        SensorsAdxl372ThreadStacksize = this.Config<int>("SENSORS_ADXL372_THREAD_STACKSIZE")
                            .Prompt("Worker thread stack size")
                            .Default(1024)
                            .Help("The stack size for the worker thread.");
                    }
                }
            }

            SensorsMpu60x0 = this.Config<bool>("SENSORS_MPU60X0")
                .Prompt("Invensense MPU60x0 Sensor support")
                .Default(false)
                .Help("Enable driver support for Invensense MPU60x0 MotionTracker(tm) device.");

            if (SensorsMpu60x0.Value)
            {
                SelectedMPU60x0Interface = this.Choice<MPU60x0Interface>(choice =>
                {
                    choice.Prompt("MPU60x0 Interface");
                    choice.Default(MPU60x0Interface.Spi);

                    choice.Option(MPU60x0Interface.Spi, "MPU60X0_SPI", "MPU6000 SPI Interface")
                        .Help("Enables support for the SPI interface (MPU6000 only)");
                    if (choice.Is(MPU60x0Interface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }

                    choice.Option(MPU60x0Interface.I2c, "MPU60X0_I2C", "MPU60x0 I2C Interface")
                        .Help("Enables support for the I2C interface (MPU6000\nor MPU6050, autodetected during driver initialization)");
                    if (choice.Is(MPU60x0Interface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }
                });

                if (SelectedMPU60x0Interface.Is(MPU60x0Interface.I2c))
                {
                    Mpu60x0I2cFreq = this.Config<int>("MPU60X0_I2C_FREQ")
                        .Prompt("MPU60x0 I2C Frequency")
                        .Default(400000);
                }

                Mpu60x0Exti = this.Config<bool>("MPU60X0_EXTI")
                    .Prompt("Enable interrupts")
                    .Default(false)
                    .Help("Select this when the MPU60x0's INT pin is connected to an\ninterrupt line on the host processor, and identify the pin\nduring device registration. The driver will use interrupts to\nmanage FIFO-full and/or sample-ready events, depending on how\nthe device is being used. The interface will block until the\nnext sample is ready, which will naturally synchronize the user\nto the sampling rate chosen during operation.\nDefault:  No interrupts or blocking, i.e. user-driven sampling.");

                Mpu60x0ExtSyncSet = this.Config<int>("MPU60X0_EXT_SYNC_SET")
                    .Prompt("MPU60x0 frame sync bit position")
                    .Default(0)
                    .Help("EXT_SYNC_SET[2..0]\nEXT_SYNC_SET: frame sync bit position\n(see datasheet, it's ... complicated)");

                Mpu60x0DlpfCfg = this.Config<int>("MPU60X0_DLPF_CFG")
                    .Prompt("MPU60x0 digital low-pass filter bandwidth")
                    .Default(1)
                    .Help("DLPF_CFG[2..0]\nDLPF_CFG: digital low-pass filter bandwidth\n(see datasheet, it's ... complicated)");

                Mpu60x0GyroFsSel = this.Config<int>("MPU60X0_GYRO_FS_SEL")
                    .Prompt("MPU60x0 Gyro FS_SEL")
                    .Default(2)
                    .Help("Sets the @fs_sel bit in GYRO_CONFIG to the value provided. Per\nthe datasheet, the meaning of @fs_sel is as follows:\nGYRO_CONFIG(0x1b) :   XG_ST YG_ST ZG_ST FS_SEL1 FS_SEL0 x  x  x\nXG_ST, YG_ST, ZG_ST  :  self-test (unsupported in this driver)\n                1 -> activate self-test on X, Y, and/or Z gyros\nFS_SEL[10] : full-scale range select\n                0 -> \u00b1  250 deg/sec\n                1 -> \u00b1  500 deg/sec\n                2 -> \u00b1 1000 deg/sec\n                3 -> \u00b1 2000 deg/sec");

                Mpu60x0AccelAfsSel = this.Config<int>("MPU60X0_ACCEL_AFS_SEL")
                    .Prompt("MPU60x0 Accelerometer AFS_SEL")
                    .Default(2)
                    .Help("Sets the @afs_sel bit in ACCEL_CONFIG to the value provided. Per\nthe datasheet, the meaning of @afs_sel is as follows:\nACCEL_CONFIG(0x1c) :   XA_ST YA_ST ZA_ST AFS_SEL1 AFS_SEL0 x  x  x\nXA_ST, YA_ST, ZA_ST  :  self-test (unsupported in this driver)\n                1 -> activate self-test on X, Y, and/or Z accelerometers\nAFS_SEL[10] : full-scale range select\n                0 -> \u00b1  2 g\n                1 -> \u00b1  4 g\n                2 -> \u00b1  8 g\n                3 -> \u00b1 16 g");
            }

            SensorsMpu9250 = this.Config<bool>("SENSORS_MPU9250")
                .Prompt("Invensense MPU9250 Sensor support")
                .Default(false)
                .Help("Enable driver support for Invensense MPU9250 MotionTracker device.");

            if (SensorsMpu9250.Value)
            {
                SelectedMpu9250Interface = this.Choice<Mpu9250Interface>(choice =>
                {
                    choice.Prompt("MPU9250 Interface");
                    choice.Default(Mpu9250Interface.Spi);

                    choice.Option(Mpu9250Interface.Spi, "MPU9250_SPI", "MPU9250 SPI Interface")
                        .Help("Enables support for the SPI interface");
                    if (choice.Is(Mpu9250Interface.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }

                    choice.Option(Mpu9250Interface.I2c, "MPU9250_I2C", "MPU9250 I2C Interface")
                        .Help("Enables support for the I2C interface");
                    if (choice.Is(Mpu9250Interface.I2c))
                    {
                        Symbols.I2c.Value = true;
                    }
                });

                if (SelectedMpu9250Interface.Is(Mpu9250Interface.I2c))
                {
                    Mpu9250I2cFreq = this.Config<int>("MPU9250_I2C_FREQ")
                        .Prompt("MPU9250 I2C Frequency")
                        .Default(400000);
                }

                Mpu9250MeasureFreq = this.Config<int>("MPU9250_MEASURE_FREQ")
                    .Prompt("Default data output rate in Hz")
                    .Default(1000)
                    .Help("Default data output rate in Hz");

                Mpu9250ThreadStacksize = this.Config<int>("MPU9250_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread");

                Mpu9250ExtSyncSet = this.Config<int>("MPU9250_EXT_SYNC_SET")
                    .Prompt("MPU9250 frame sync bit position")
                    .Default(0)
                    .Help("EXT_SYNC_SET[2..0]\nEXT_SYNC_SET: frame sync bit position");

                Mpu9250DlpfCfg = this.Config<int>("MPU9250_DLPF_CFG")
                    .Prompt("MPU9250 gyroscope and temperature low-pass filter setting")
                    .Default(1)
                    .Help("DLPF_CFG[2..0]\nDLPF_CFG: digital low-pass filter bandwidth");

                Mpu9250AccelFchoiceB = this.Config<int>("MPU9250_ACCEL_FCHOICE_B")
                    .Prompt("Inverted version of accel_fchoice")
                    .Default(0)
                    .Help("The data output rate of the DLPF filter block can be further\nreduced by a factor of 1/(1+SMPLRT_DIV).\nwhere SMPLRT_DIV is an 8-bit integer");

                Mpu9250ADlpfCfg = this.Config<int>("MPU9250_A_DLPF_CFG")
                    .Prompt("MPU9250 Accelerometer low pass filter setting")
                    .Default(1)
                    .Help("A_DLPF_CFG[2..0]\nA_DLPF_CFG: Accelerometer digital low-pass filter bandwidth");

                Mpu9250GyroFsSel = this.Config<int>("MPU9250_GYRO_FS_SEL")
                    .Prompt("MPU9250 Gyro FS_SEL")
                    .Default(2)
                    .Help("Sets the @fs_sel bit in GYRO_CONFIG to the value provided. Per\nthe datasheet, the meaning of @fs_sel is as follows:\nGYRO_CONFIG(0x1b) :   XG_ST YG_ST ZG_ST FS_SEL1 FS_SEL0 x  x  x\nXG_ST, YG_ST, ZG_ST  :  self-test (unsupported in this driver)\n                1 -> activate self-test on X, Y, and/or Z gyros\nFS_SEL[10] : full-scale range select\n                0 -> \u00b1  250 deg/sec\n                1 -> \u00b1  500 deg/sec\n                2 -> \u00b1 1000 deg/sec\n                3 -> \u00b1 2000 deg/sec");

                Mpu9250AccelAfsSel = this.Config<int>("MPU9250_ACCEL_AFS_SEL")
                    .Prompt("MPU9250 Accelerometer AFS_SEL")
                    .Default(2)
                    .Help("Sets the @afs_sel bit in ACCEL_CONFIG to the value provided. Per\nthe datasheet, the meaning of @afs_sel is as follows:\nACCEL_CONFIG(0x1c) :   XA_ST YA_ST ZA_ST AFS_SEL1 AFS_SEL0 x  x  x\nXA_ST, YA_ST, ZA_ST  :  self-test (unsupported in this driver)\n                1 -> activate self-test on X, Y, and/or Z accelerometers\nAFS_SEL[10] : full-scale range select\n                0 -> \u00b1  2 g\n                1 -> \u00b1  4 g\n                2 -> \u00b1  8 g\n                3 -> \u00b1 16 g");
            }

            SensorsMax44009 = this.Config<bool>("SENSORS_MAX44009")
                .Prompt("Maxim MAX44009 ALS sensor")
                .Default(false)
                .Help("Enables MAX44009 Ambient Light Sensor");
            if (Symbols.SensorsMax44009.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsMax44009.Value)
            {
                Max44009I2cFrequency = this.Config<int>("MAX44009_I2C_FREQUENCY")
                    .Prompt("MAX44009 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                DebugMax44009 = this.Config<bool>("DEBUG_MAX44009")
                    .Prompt("Enable debug support for the MAX44009")
                    .Default(false)
                    .Help("Enables debug support for the MAX44009");

                Max44009Npollwaiters = this.Config<int>("MAX44009_NPOLLWAITERS")
                    .Prompt("Number of waiters to poll")
                    .Default(1)
                    .Help("Number of waiters to poll");
            }

            SensorsMax31855 = this.Config<bool>("SENSORS_MAX31855")
                .Prompt("Maxim MAX31855 Driver")
                .Default(false)
                .Help("Enables support for the MAX31855 driver");
            if (Symbols.SensorsMax31855.Value)
            {
                Symbols.Spi.Value = true;
            }

            SensorsMax31865 = this.Config<bool>("SENSORS_MAX31865")
                .Prompt("Maxim MAX31865 Driver")
                .Default(false)
                .Help("Enables support for the MAX31865 driver");
            if (Symbols.SensorsMax31865.Value)
            {
                Symbols.Spi.Value = true;
            }

            SensorsMax6675 = this.Config<bool>("SENSORS_MAX6675")
                .Prompt("Maxim MAX6675 Driver")
                .Default(false)
                .Help("Enables support for the MAX6675 driver");
            if (Symbols.SensorsMax6675.Value)
            {
                Symbols.Spi.Value = true;
            }

            SensorsLis2mdl = this.Config<bool>("SENSORS_LIS2MDL")
                .Prompt("STMicro LIS2MDL 3-Axis magnetometer support")
                .Default(false)
                .Help("Enable UORB driver support for the STMicro LIS2MDL 3-axis magnetometer.");
            if (Symbols.SensorsLis2mdl.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLis2mdl.Value)
            {
                SensorsLis2mdlI2cFrequency = this.Config<int>("SENSORS_LIS2MDL_I2C_FREQUENCY")
                    .Prompt("LIS2MDL I2C frequency")
                    .Default(1000000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3400000"));

                SensorsLis2mdlThreadStacksize = this.Config<int>("SENSORS_LIS2MDL_THREAD_STACKSIZE")
                    .Prompt("LIS2MDL worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread that performs measurements");

                SensorsLis2mdlOrbBufsize = this.Config<int>("SENSORS_LIS2MDL_ORB_BUFSIZE")
                    .Prompt("LIS2MDL uORB buffer size")
                    .Default(10)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
                    .Help("The size of the uORB circular buffer for storing measurements.");

                SensorsLis2mdlFetch = this.Config<bool>("SENSORS_LIS2MDL_FETCH")
                    .Prompt("Enable LIS2MDL fetch capability")
                    .Default(false)
                    .Help("Enables the `fetch` UORB function for the LIS2MDL");
            }

            SensorsLis3mdl = this.Config<bool>("SENSORS_LIS3MDL")
                .Prompt("STMicro LIS3MDL 3-Axis magnetometer support")
                .Default(false)
                .Help("Enable driver support for the STMicro LIS3MDL 3-axis magnetometer.");
            if (Symbols.SensorsLis3mdl.Value)
            {
                Symbols.Spi.Value = true;
            }

            Lm75I2c = this.Config<bool>("LM75_I2C")
                .Default(static () => Symbols.Lm75.Raw);

            SensorsLm75 = this.Config<bool>("SENSORS_LM75")
                .Prompt("STMicro LM-75 Temperature Sensor support")
                .Default(false)
                .Help("Enable driver support for the STMicro LM-75 temperature sensor.\nThis should also work with compatible temperature sensors such as\nthe TI TMP100/101.");
            if (Symbols.SensorsLm75.Value)
            {
                Symbols.I2c.Value = true;
                Symbols.Lm75I2c.Value = true;
            }

            if (Lm75I2c.Value)
            {
                Lm75I2cFrequency = this.Config<int>("LM75_I2C_FREQUENCY")
                    .Prompt("LM75 I2C frequency")
                    .Default(100000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100000"));
            }

            SensorsLm92 = this.Config<bool>("SENSORS_LM92")
                .Prompt("TI LM92 Temperature Sensor support")
                .Default(false)
                .Help("Enable driver support for the TI LM92 Temperature Sensor.");
            if (Symbols.SensorsLm92.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (Symbols.Lm92.Raw)
            {
                Lm92I2cFrequency = this.Config<int>("LM92_I2C_FREQUENCY")
                    .Prompt("LM92 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            SensorsScd30 = this.Config<bool>("SENSORS_SCD30")
                .Prompt("Sensirion SCD30 CO2, humidity and temperature sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SCD30 CO\u2082, humidity and\ntemperature sensor.");

            if (SensorsScd30.Value)
            {
                Scd30I2c = this.Config<bool>("SCD30_I2C")
                    .Prompt("Sensirion SCD30 I2C mode")
                    .Default(true);
                if (Symbols.Scd30I2c.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (Scd30I2c.Value)
                {
                    Scd30I2cFrequency = this.Config<int>("SCD30_I2C_FREQUENCY")
                        .Prompt("SCD30 I2C frequency")
                        .Default(100000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100000"))
                        .Help("I2C frequency for SCD30. Note, maximum supported frequency for\nthis sensor is 100kHz.");
                }

                Scd30Debug = this.Config<bool>("SCD30_DEBUG")
                    .Prompt("Debug support for the SCD30")
                    .Default(false)
                    .Help("Enables debug features for the SCD30");
            }

            SensorsScd41 = this.Config<bool>("SENSORS_SCD41")
                .Prompt("Sensirion SCD41 CO2, humidity and temperature sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SCD41 CO\u2082, humidity and\ntemperature sensor.");

            if (SensorsScd41.Value)
            {
                Scd41I2c = this.Config<bool>("SCD41_I2C")
                    .Prompt("Sensirion SCD41 I2C mode")
                    .Default(true);
                if (Symbols.Scd41I2c.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (Scd41I2c.Value)
                {
                    Scd41I2cFrequency = this.Config<int>("SCD41_I2C_FREQUENCY")
                        .Prompt("SCD41 I2C frequency")
                        .Default(100000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100000"))
                        .Help("I2C frequency for SCD41. Note, maximum supported frequency for\nthis sensor is 100kHz.");
                }

                Scd41Debug = this.Config<bool>("SCD41_DEBUG")
                    .Prompt("Debug support for the SCD41")
                    .Default(false)
                    .Help("Enables debug features for the SCD41");
            }

            SensorsSgp30 = this.Config<bool>("SENSORS_SGP30")
                .Prompt("Sensirion SGP30 Gas Platform sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SCD30 CO\u2082 and TVOC gas sensor.");
            if (Symbols.SensorsSgp30.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsSgp30.Value)
            {
                Sgp30I2cFrequency = this.Config<int>("SGP30_I2C_FREQUENCY")
                    .Prompt("SGP30 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Sgp30Debug = this.Config<bool>("SGP30_DEBUG")
                    .Prompt("Debug support for the SGP30")
                    .Default(false)
                    .Help("Enables debug features for the SGP30");
            }

            SensorsAht10 = this.Config<bool>("SENSORS_AHT10")
                .Prompt("ASAIR AHT10 temperature and humidity sensor")
                .Default(false)
                .Help("Enable driver support for the ASAIR AHT10 temperature and humidity sensors.");
            if (Symbols.SensorsAht10.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsAht10.Value)
            {
                Aht10I2cFrequency = this.Config<int>("AHT10_I2C_FREQUENCY")
                    .Prompt("AHT10 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            SensorsSht21 = this.Config<bool>("SENSORS_SHT21")
                .Prompt("Sensirion SHT21 temperature and humidity sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SHT20 and SHT21 temperature\nand humidity sensors. SHT20 is a budget model with limited humidity\nprecision.");
            if (Symbols.SensorsSht21.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsSht21.Value)
            {
                Sht21I2cFrequency = this.Config<int>("SHT21_I2C_FREQUENCY")
                    .Prompt("SHT21 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Sht21Debug = this.Config<bool>("SHT21_DEBUG")
                    .Prompt("Debug support for the SHT21")
                    .Default(false)
                    .Help("Enables debug features for the SHT21");
            }

            SensorsSht3x = this.Config<bool>("SENSORS_SHT3X")
                .Prompt("Sensirion SHT3x temperature and humidity sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SHT3x temperature\nand humidity sensors.");
            if (Symbols.SensorsSht3x.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsSht3x.Value)
            {
                Sht3xI2cFrequency = this.Config<int>("SHT3X_I2C_FREQUENCY")
                    .Prompt("SHT3x I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Sht3xI2cAddr = this.Config<Hex>("SHT3X_I2C_ADDR")
                    .Prompt("SHT3x I2C addr")
                    .Default(static () => RuleValue.From("0x44"))
                    .Range(static () => RuleValue.From("0x44"), static () => RuleValue.From("0x45"));

                Sht3xDebug = this.Config<bool>("SHT3X_DEBUG")
                    .Prompt("Debug support for the SHT3x")
                    .Default(false)
                    .Help("Enables debug features for the SHT3x");
            }

            SensorsSht4x = this.Config<bool>("SENSORS_SHT4X")
                .Prompt("Sensirion SHT4x temperature and humidity sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SHT4x temperature\nand humidity sensors.");
            if (Symbols.SensorsSht4x.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsSht4x.Value)
            {
                Sht4xI2cFrequency = this.Config<int>("SHT4X_I2C_FREQUENCY")
                    .Prompt("SHT4X I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Sht4xThreadStacksize = this.Config<int>("SHT4X_THREAD_STACKSIZE")
                    .Prompt("SHT4X worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread that performs measurements");

                Sht4xI2cAddr = this.Config<Hex>("SHT4X_I2C_ADDR")
                    .Prompt("SHT4X I2C address")
                    .Default(static () => RuleValue.From("0x44"))
                    .Range(static () => RuleValue.From("0x44"), static () => RuleValue.From("0x46"))
                    .Help("Enables debug features for the SHT4X");

                Sht4xLimitHumidity = this.Config<bool>("SHT4X_LIMIT_HUMIDITY")
                    .Prompt("SHT4X limit humidity between 0-100%")
                    .Default(true)
                    .Help("Limits humidity calculations to be between 0-100 percent. Uncropped boundaries may be beneficial in some cases, see datasheet section 4.6.");

                Sht4xCrcLookup = this.Config<bool>("SHT4X_CRC_LOOKUP")
                    .Prompt("SHT4X use CRC lookup")
                    .Default(false)
                    .Help("Configures the SHT4X to do CRC checks with a lookup table. Default uses a bitwise CRC calculation.");

                SensorsSht4xPoll = this.Config<bool>("SENSORS_SHT4X_POLL")
                    .Prompt("Use polling")
                    .Default(true)
                    .Help("Configures the SHT4X to be polled at an interval instead of allowing user code to choose when measurements are\ntaken.");
            }

            SensorsSps30 = this.Config<bool>("SENSORS_SPS30")
                .Prompt("Sensirion SPS30 particulate matter sensor")
                .Default(false)
                .Help("Enable driver support for the Sensirion SPS30 particulate matter sensor\nsensor.");

            if (SensorsSps30.Value)
            {
                Sps30I2c = this.Config<bool>("SPS30_I2C")
                    .Prompt("Sensirion SPS30 I2C mode")
                    .Default(true);
                if (Symbols.Sps30I2c.Value)
                {
                    Symbols.I2c.Value = true;
                }

                if (Sps30I2c.Value)
                {
                    Sps30I2cFrequency = this.Config<int>("SPS30_I2C_FREQUENCY")
                        .Prompt("SPS30 I2C frequency")
                        .Default(100000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("100000"))
                        .Help("I2C frequency for SPS30. Note, maximum supported frequency for\nthis sensor is 100kHz.");
                }

                Sps30Debug = this.Config<bool>("SPS30_DEBUG")
                    .Prompt("Debug support for the SPS30")
                    .Default(false)
                    .Help("Enables debug features for the SPS30");
            }

            SensorsT67xx = this.Config<bool>("SENSORS_T67XX")
                .Prompt("Telair T6713 carbon dioxide sensor")
                .Default(false)
                .Help("Enable driver support for the Telair T6713 and T6703 carbon\ndioxide sensors.");
            if (Symbols.SensorsT67xx.Value)
            {
                Symbols.I2c.Value = true;
            }

            SensorsQencoder = this.Config<bool>("SENSORS_QENCODER")
                .Prompt("Qencoder")
                .Default(false);

            SensorsHall3phase = this.Config<bool>("SENSORS_HALL3PHASE")
                .Prompt("3-phase Hall effect sensor")
                .Default(false);

            SensorsVeml6070 = this.Config<bool>("SENSORS_VEML6070")
                .Prompt("Vishay VEML6070 UV-A Light Sensor support")
                .Default(false)
                .Help("Enable driver support for the Vishay VEML6070 UV-A light sensor.");
            if (Symbols.SensorsVeml6070.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsVeml6070.Value)
            {
                Veml6070I2cFrequency = this.Config<int>("VEML6070_I2C_FREQUENCY")
                    .Prompt("VEML6070 I2C frequency")
                    .Default(100000);
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                SensorsVl53l1x = this.Config<bool>("SENSORS_VL53L1X")
                    .Prompt("ST VL53L1X TOF sensor")
                    .Default(false)
                    .Help("Enable driver support for the VL53L1X Time Of Flight sensor.");
                if (Symbols.SensorsVl53l1x.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }

            SensorsXen1210 = this.Config<bool>("SENSORS_XEN1210")
                .Prompt("Sensixs XEN1210 Magnetometer")
                .Default(false)
                .Help("Enable driver support for the Sensixs XEN1210 Magnetometer.");
            if (Symbols.SensorsXen1210.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (SensorsXen1210.Value)
            {
                Xen1210Regdebug = this.Config<bool>("XEN1210_REGDEBUG")
                    .Prompt("Debug support for the XEN1210")
                    .Default(false)
                    .Help("Enables register level debug features for the XEN1210");
            }

            SensorsZerocross = this.Config<bool>("SENSORS_ZEROCROSS")
                .Prompt("Zero Cross Sensor")
                .Default(false);

            SensorsAdt7320 = this.Config<bool>("SENSORS_ADT7320")
                .Prompt("Analog Devices ADT7320 Driver")
                .Default(false)
                .Help("Enables support for the ADT7320 Driver");
            if (Symbols.SensorsAdt7320.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (SensorsAdt7320.Value)
            {
                Adt7320SpiFrequency = this.Config<int>("ADT7320_SPI_FREQUENCY")
                    .Prompt("ADT7320 SPI frequency")
                    .Default(1000000);
            }

            SensorsHdc1008 = this.Config<bool>("SENSORS_HDC1008")
                .Prompt("TI HDC1008 temperature and humidity sensor")
                .Default(false)
                .Help("Enable driver support for the TI HDC1008 temperature and humidity sensor.");
            if (Symbols.SensorsHdc1008.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsHdc1008.Value)
            {
                Hdc1008I2cAddress = this.Config<Hex>("HDC1008_I2C_ADDRESS")
                    .Prompt("HDC1008 I2C address")
                    .Default(static () => RuleValue.From("0x40"))
                    .Range(static () => RuleValue.From("0x40"), static () => RuleValue.From("0x43"))
                    .Help("The I2C address of the HDC1008 sensor. It can be configured via straps to\na value between 0x40 and 0x43.");

                Hdc1008I2cFrequency = this.Config<int>("HDC1008_I2C_FREQUENCY")
                    .Prompt("HDC1008 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                Hdc1008Debug = this.Config<bool>("HDC1008_DEBUG")
                    .Prompt("Debug support for the HDC1008")
                    .Default(false)
                    .Help("Enables debug features for the HDC1008");
            }

            SensorsLtr308 = this.Config<bool>("SENSORS_LTR308")
                .Prompt("LTR308 Lite-On ambient light sensor")
                .Default(false)
                .Help("Enable driver support for the LTR308 Lite-on ambient light sensor.");
            if (Symbols.SensorsLtr308.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsLtr308.Value)
            {
                SensorsLtr308I2cFrequency = this.Config<int>("SENSORS_LTR308_I2C_FREQUENCY")
                    .Prompt("LTR308 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                if (SensorsLtr308.Value)
                {
                    SensorsLtr308PollInterval = this.Config<int>("SENSORS_LTR308_POLL_INTERVAL")
                        .Prompt("Polling interval in microseconds, default 1 sec")
                        .Default(1000000)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                        .Help("The interval until a new sensor measurement will be triggered.");
                }

                if (SensorsLtr308.Value)
                {
                    SensorsLtr308ThreadStacksize = this.Config<int>("SENSORS_LTR308_THREAD_STACKSIZE")
                        .Prompt("Worker thread stack size")
                        .Default(1024)
                        .Help("The stack size for the worker thread.");
                }
            }

            SensorsAmg88xx = this.Config<bool>("SENSORS_AMG88XX")
                .Prompt("AMG88xx infrared array sensor")
                .Default(false)
                .Help("Enable driver support for AMG88xx infrared array sensor.");
            if (Symbols.SensorsAmg88xx.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsAmg88xx.Value)
            {
                SelectedAMG88xxAdSelectValue = this.Choice<AMG88xxAdSelectValue>(choice =>
                {
                    choice.Prompt("AMG88xx AD_SELECT value");
                    choice.Default(AMG88xxAdSelectValue.Value0);
                    choice.Help("AD SELECT sets the amg88xx i2c address\nAD_SELECT tied to GND -> sensor address 0x68\nAD_SELECT tied to VCC -> sensor address 0x69");

                    choice.Option(AMG88xxAdSelectValue.Value0, "SENSOR_AMG88XX_AD_SELECT_0", "AD_SELECT tied to GND");

                    choice.Option(AMG88xxAdSelectValue.Value1, "SENSOR_AMG88XX_AD_SELECT_1", "AD_SELECT tied to VCC");
                });

                SensorAmg88xxAddr = this.Config<Hex>("SENSOR_AMG88XX_ADDR")
                    .Default(static () => RuleValue.From("0x68"), when: () => SelectedAMG88xxAdSelectValue.Is(AMG88xxAdSelectValue.Value0))
                    .Default(static () => RuleValue.From("0x69"), when: () => SelectedAMG88xxAdSelectValue.Is(AMG88xxAdSelectValue.Value1));
            }

            SensorsFs3000 = this.Config<bool>("SENSORS_FS3000")
                .Prompt("FS3000 Air Flow Speed Sensor")
                .Default(false)
                .Help("Enable driver support for the FS3000 Renesas Air Speed sensor.");
            if (Symbols.SensorsFs3000.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsFs3000.Value)
            {
                SelectedFs3000Type = this.Choice<Fs3000Type>(choice =>
                {
                    choice.Prompt("FS3000 Type:");
                    choice.Default(Fs3000Type.Value1005);
                    choice.Help("FS3000-1005: 0 to 7m/sec air speed module\nFS3000-1015: 0 to 15m/sec air speed module");

                    choice.Option(Fs3000Type.Value1005, "SENSOR_FS3000_1005", "FS3000-1005");

                    choice.Option(Fs3000Type.Value1015, "SENSOR_FS3000_1015", "FS3000-1015");
                });

                SensorsFs3000I2cFrequency = this.Config<int>("SENSORS_FS3000_I2C_FREQUENCY")
                    .Prompt("FS3000 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));

                SensorsFs3000PollInterval = this.Config<int>("SENSORS_FS3000_POLL_INTERVAL")
                    .Prompt("Polling interval in microseconds, default 1 sec")
                    .Default(1000000)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                    .Help("The interval until a new sensor measurement will be triggered.");

                SensorsFs3000ThreadStacksize = this.Config<int>("SENSORS_FS3000_THREAD_STACKSIZE")
                    .Prompt("Worker thread stack size")
                    .Default(1024)
                    .Help("The stack size for the worker thread.");
            }

            SensorsTmp112 = this.Config<bool>("SENSORS_TMP112")
                .Prompt("Texas Instruments TMP112x Temperature Sensor support")
                .Default(false)
                .Help("Enable driver support for the Texas Instruments TMP112x temperature sensor.");
            if (Symbols.SensorsTmp112.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (SensorsTmp112.Value)
            {
                Tmp112I2cFrequency = this.Config<int>("TMP112_I2C_FREQUENCY")
                    .Prompt("TMP112 I2C frequency")
                    .Default(400000);
            }

            if (Symbols.I2c.Raw & Symbols.Uorb.Raw)
            {
                SensorsQmi8658 = this.Config<bool>("SENSORS_QMI8658")
                    .Prompt("QST QMI8658 6-Axis IMU Sensor support")
                    .Default(false)
                    .Help("Enable driver support for the QST QMI8658 6-axis IMU sensor.");
            }

            if (SensorsQmi8658.Value)
            {
                SensorsQmi8658Poll = this.Config<bool>("SENSORS_QMI8658_POLL")
                    .Prompt("Enables polling sensor data")
                    .Default(false)
                    .Help("Enables polling of sensor data.");

                if (SensorsQmi8658Poll.Value)
                {
                    SensorsQmi8658PollInterval = this.Config<int>("SENSORS_QMI8658_POLL_INTERVAL")
                        .Prompt("Polling interval in microseconds, default 1s")
                        .Default(1000000)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                        .Help("The interval until a new sensor measurement will be triggered.");
                }

                Qmi8658I2cFrequency = this.Config<int>("QMI8658_I2C_FREQUENCY")
                    .Prompt("QMI8658 I2C frequency")
                    .Default(400000)
                    .Help("I2C frequency used to communicate with QMI8658.");
            }
        }
    }
}
