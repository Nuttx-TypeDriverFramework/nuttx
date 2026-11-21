using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Cxd56xx.Drivers.Sensors;

internal sealed class SensorsMenu : Menu
{
    public enum SlaveAddress { Value0e, Value0f }
    public enum Bmi160Interface { Spi, I2c }
    public Config<bool> ScuSensors { get; private set; } = null!;
    public Config<bool> SensorsAk09912Scu { get; private set; } = null!;
    public Config<bool> SensorsAk09912ScuDeci { get; private set; } = null!;
    public Config<bool> SensorsApds9930Scu { get; private set; } = null!;
    public Config<bool> SensorsApds9930ProximityInterrupt { get; private set; } = null!;
    public Config<bool> SensorsBh1721fvcScu { get; private set; } = null!;
    public Config<bool> SensorsBh1745nucScu { get; private set; } = null!;
    public Config<bool> SensorsBm1383glvScu { get; private set; } = null!;
    public Config<bool> SensorsBm1422gmvScu { get; private set; } = null!;
    public Choice<SlaveAddress> SelectedSlaveAddress { get; private set; } = null!;
    public Config<bool> SensorsBm1422gmvScuDeci { get; private set; } = null!;
    public Config<bool> SensorsBmi160Scu { get; private set; } = null!;
    public Choice<Bmi160Interface> SelectedBmi160Interface { get; private set; } = null!;
    public Config<bool> SensorsBmi160ScuDeciGyro { get; private set; } = null!;
    public Config<bool> SensorsBmi160ScuDeciAccel { get; private set; } = null!;
    public Config<bool> SensorsBmp280Scu { get; private set; } = null!;
    public Config<bool> SensorsBmp280ScuDeciPress { get; private set; } = null!;
    public Config<bool> SensorsBmp280ScuDeciTemp { get; private set; } = null!;
    public Config<bool> SensorsKx022Scu { get; private set; } = null!;
    public Config<bool> SensorsKx122 { get; private set; } = null!;
    public Config<bool> SensorsKx022ScuDeci { get; private set; } = null!;
    public Config<bool> SensorsLt1pa01Scu { get; private set; } = null!;
    public Config<bool> Lt1pa01ProximityInterrupt { get; private set; } = null!;
    public Config<bool> SensorsRpr0521rsScu { get; private set; } = null!;
    public Config<bool> Rpr0521rsProximityInterrupt { get; private set; } = null!;
    public Config<bool> SensorsCxd5610Gnss { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssSndbufSize { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssRcvbufSize { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssNotifybufSize { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssNpollwaiters { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssNsignalreceivers { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssRxThreadPriority { get; private set; } = null!;
    public Config<int> SensorsCxd5610GnssRxThreadStacksize { get; private set; } = null!;
    public Config<bool> SensorsCxd5610GnssUnalignedAccess { get; private set; } = null!;
    public Config<bool> SensorsCxd5610GnssReadCompat { get; private set; } = null!;

    internal SensorsMenu()
    {
        ScuSensors = this.Config<bool>("SCU_SENSORS", isMenu: true)
            .Prompt("SCU Sensor Drivers");

        if (ScuSensors.Value)
        {
            if (!Symbols.SensorsAk09912.Value && (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value))
            {
                SensorsAk09912Scu = this.Config<bool>("SENSORS_AK09912_SCU")
                    .Prompt("Asahi AK09911/AK09912 Compass Sensor")
                    .Default(false)
                    .Help("Enable driver for AK09911/AK09912 Compass sensor.\nNOTE: This sensor is connected to the SCU unit");
            }

            if (SensorsAk09912Scu.Value)
            {
                SensorsAk09912ScuDeci = this.Config<bool>("SENSORS_AK09912_SCU_DECI")
                    .Prompt("AK09912 Magnetometer to decimator")
                    .Default(false);
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsApds9930Scu = this.Config<bool>("SENSORS_APDS9930_SCU")
                    .Prompt("Avago APDS9930 Proximity and Ambient light Sensor")
                    .Default(false)
                    .Help("Enable driver for APDS9930 proximity and ambient light sensor.");
            }

            if (SensorsApds9930Scu.Value)
            {
                SensorsApds9930ProximityInterrupt = this.Config<bool>("SENSORS_APDS9930_PROXIMITY_INTERRUPT")
                    .Prompt("Use Proximity interrupt")
                    .Default(false)
                    .Help("Use Interrupt when the threshold is exceeded.\nIn this case, SCU sequencer is not used.");
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsBh1721fvcScu = this.Config<bool>("SENSORS_BH1721FVC_SCU")
                    .Prompt("Rohm BH1721FVC Ambient Light Sensor")
                    .Default(false)
                    .Help("Enable driver for the Rohm BH1721FVC light sensor.");
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsBh1745nucScu = this.Config<bool>("SENSORS_BH1745NUC_SCU")
                    .Prompt("Rohm BH1745NUC Color Sensor")
                    .Default(false)
                    .Help("Enable driver for BH1745NUC color sensor.");
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsBm1383glvScu = this.Config<bool>("SENSORS_BM1383GLV_SCU")
                    .Prompt("Rohm BM1383GLV/BM1383AGLV Pressure Sensor")
                    .Default(false)
                    .Help("Enable driver for BM1383GLV/BM1383AGLV pressure sensor.");
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsBm1422gmvScu = this.Config<bool>("SENSORS_BM1422GMV_SCU")
                    .Prompt("Rohm BM1422GMV/BM1422AGMV Magnetic Sensor")
                    .Default(false)
                    .Help("Enable driver for BM1422GMV/BM1422AGMV magnetic sensor.");
            }

            if (SensorsBm1422gmvScu.Value)
            {
                SelectedSlaveAddress = this.Choice<SlaveAddress>(choice =>
                {
                    choice.Prompt("Slave Address");
                    choice.Default(SlaveAddress.Value0f);

                    choice.Option(SlaveAddress.Value0e, "BM1422GMV_SLAVE_ADDRESS_0E", "0x0E");

                    choice.Option(SlaveAddress.Value0f, "BM1422GMV_SLAVE_ADDRESS_0F", "0x0F");
                });

                SensorsBm1422gmvScuDeci = this.Config<bool>("SENSORS_BM1422GMV_SCU_DECI")
                    .Prompt("BM1422GMV Magnetometer to decimator")
                    .Default(false);
            }

            if (!Symbols.SensorsBmi160.Value && (Symbols.Cxd56Spi3Scuseq.Value || Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value))
            {
                SensorsBmi160Scu = this.Config<bool>("SENSORS_BMI160_SCU")
                    .Prompt("Bosch BMI160 Sensor support")
                    .Default(false)
                    .Help("Enable driver support for the Bosch BMI160 sensor.");
            }

            if (SensorsBmi160Scu.Value)
            {
                SelectedBmi160Interface = this.Choice<Bmi160Interface>(choice =>
                {
                    choice.Prompt("BMI160 Interface");
                    choice.Default(Bmi160Interface.Spi);

                    if (Symbols.Cxd56Spi3Scuseq.Value)
                    {
                        choice.Option(Bmi160Interface.Spi, "SENSORS_BMI160_SCU_SPI", "BMI160 SPI Interface")
                            .Help("Enables support for the SPI interface.");
                    }

                    if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
                    {
                        choice.Option(Bmi160Interface.I2c, "SENSORS_BMI160_SCU_I2C", "BMI160 I2C Interface")
                            .Help("Enables support for the I2C interface");
                    }
                });

                SensorsBmi160ScuDeciGyro = this.Config<bool>("SENSORS_BMI160_SCU_DECI_GYRO")
                    .Prompt("BMI160 Gyroscope to decimator")
                    .Default(false);

                SensorsBmi160ScuDeciAccel = this.Config<bool>("SENSORS_BMI160_SCU_DECI_ACCEL")
                    .Prompt("BMI160 Accelerometer to decimator")
                    .Default(false);
            }

            if (!Symbols.SensorsBmp280.Value && (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value))
            {
                SensorsBmp280Scu = this.Config<bool>("SENSORS_BMP280_SCU")
                    .Prompt("Bosch BMP280 Barometric Pressure Sensor")
                    .Default(false)
                    .Help("Enable driver for the Bosch BMP280 barometric pressure sensor.");
            }

            if (SensorsBmp280Scu.Value)
            {
                SensorsBmp280ScuDeciPress = this.Config<bool>("SENSORS_BMP280_SCU_DECI_PRESS")
                    .Prompt("BMP280 Pressure to decimator")
                    .Default(false);

                SensorsBmp280ScuDeciTemp = this.Config<bool>("SENSORS_BMP280_SCU_DECI_TEMP")
                    .Prompt("BMI280 Temperature to decimator")
                    .Default(false);
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsKx022Scu = this.Config<bool>("SENSORS_KX022_SCU")
                    .Prompt("Kionix KX022/KX122 Acceleration Sensor")
                    .Default(false)
                    .Help("Enable driver for the Kionix KX022/KX122 acceleration sensor.");
            }

            if (SensorsKx022Scu.Value)
            {
                SensorsKx122 = this.Config<bool>("SENSORS_KX122")
                    .Prompt("KX122 register compatibility")
                    .Default(false)
                    .Help("Use KX122 which has the register upper compatibility with KX022.");

                SensorsKx022ScuDeci = this.Config<bool>("SENSORS_KX022_SCU_DECI")
                    .Prompt("KX022 Accelerometer to decimator")
                    .Default(false);
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsLt1pa01Scu = this.Config<bool>("SENSORS_LT1PA01_SCU")
                    .Prompt("Murata LT1PA01 Proximity and Ambient light Sensor")
                    .Default(false)
                    .Help("Enable driver for LT1PA01 proximity and ambient light sensor.");
            }

            if (SensorsLt1pa01Scu.Value)
            {
                Lt1pa01ProximityInterrupt = this.Config<bool>("LT1PA01_PROXIMITY_INTERRUPT")
                    .Prompt("Use Proximity interrupt")
                    .Default(false)
                    .Help("Use Interrupt when the threshold is exceeded.\nIn this case, SCU sequencer is not used.");
            }

            if (Symbols.Cxd56I2c0Scuseq.Value || Symbols.Cxd56I2c1Scuseq.Value)
            {
                SensorsRpr0521rsScu = this.Config<bool>("SENSORS_RPR0521RS_SCU")
                    .Prompt("Rohm RPR0521RS Proximity and Ambient light Sensor")
                    .Default(false)
                    .Help("Enable driver for RPR0521RS proximity and ambient light sensor.");
            }

            if (SensorsRpr0521rsScu.Value)
            {
                Rpr0521rsProximityInterrupt = this.Config<bool>("RPR0521RS_PROXIMITY_INTERRUPT")
                    .Prompt("Use Proximity interrupt")
                    .Default(false)
                    .Help("Use Interrupt when the threshold is exceeded.\nIn this case, SCU sequencer is not used.");
            }
        }

        SensorsCxd5610Gnss = this.Config<bool>("SENSORS_CXD5610_GNSS")
            .Prompt("Sony CXD5610 GNSS")
            .Default(false)
            .Help("Enable driver for CXD5610 GNSS device.");

        if (SensorsCxd5610Gnss.Value)
        {
            SensorsCxd5610GnssSndbufSize = this.Config<int>("SENSORS_CXD5610_GNSS_SNDBUF_SIZE")
                .Prompt("CXD5610 GNSS send buffer size")
                .Default(64);

            SensorsCxd5610GnssRcvbufSize = this.Config<int>("SENSORS_CXD5610_GNSS_RCVBUF_SIZE")
                .Prompt("CXD5610 GNSS receive buffer size")
                .Default(64);

            SensorsCxd5610GnssNotifybufSize = this.Config<int>("SENSORS_CXD5610_GNSS_NOTIFYBUF_SIZE")
                .Prompt("CXD5610 GNSS notify buffer size")
                .Default(1536);

            SensorsCxd5610GnssNpollwaiters = this.Config<int>("SENSORS_CXD5610_GNSS_NPOLLWAITERS")
                .Prompt("CXD5610 GNSS max poll waiters")
                .Default(4);

            SensorsCxd5610GnssNsignalreceivers = this.Config<int>("SENSORS_CXD5610_GNSS_NSIGNALRECEIVERS")
                .Prompt("CXD5610 GNSS max signal receivers")
                .Default(4);

            SensorsCxd5610GnssRxThreadPriority = this.Config<int>("SENSORS_CXD5610_GNSS_RX_THREAD_PRIORITY")
                .Prompt("CXD5610 GNSS receive thread priority")
                .Default(120);

            SensorsCxd5610GnssRxThreadStacksize = this.Config<int>("SENSORS_CXD5610_GNSS_RX_THREAD_STACKSIZE")
                .Prompt("CXD5610 GNSS receive thread stack size")
                .Default(1024);

            if (!Symbols.EndianBig.Value)
            {
                SensorsCxd5610GnssUnalignedAccess = this.Config<bool>("SENSORS_CXD5610_GNSS_UNALIGNED_ACCESS")
                    .Prompt("Unaligned access")
                    .Default(true)
                    .Help("Support unaligned word and half-word access on little endian.");
            }

            SensorsCxd5610GnssReadCompat = this.Config<bool>("SENSORS_CXD5610_GNSS_READ_COMPAT")
                .Prompt("Compatible with CXD5602 GNSS")
                .Default(true)
                .Help("Support compatible with CXD5602 GNSS");
        }
    }
}
