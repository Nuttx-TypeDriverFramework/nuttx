using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32HaveMenu : Menu
{
    public Config<bool> Stm32HaveAdcTimtrigTrgo2 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdcTimtrigTrgo { get; private set; } = null!;
    public Config<bool> Stm32HaveTimAdcChannel { get; private set; } = null!;
    public Config<bool> Stm32HaveAdcL4 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdcH5 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdc2 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdc3 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdc4 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdc5 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdcOversample { get; private set; } = null!;
    public Config<bool> Stm32HaveSdadc1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSdadc2 { get; private set; } = null!;
    public Config<bool> Stm32HaveSdadc3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSdadcM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAdcM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAdcM3m4V1Basic { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAdcM3m4V2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAdcM3m4V2Basic { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAdcM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdc1 { get; private set; } = null!;
    public Config<bool> Stm32HaveBle { get; private set; } = null!;
    public Config<bool> Stm32HaveDcache1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIcache { get; private set; } = null!;
    public Config<bool> Stm32HaveCan1 { get; private set; } = null!;
    public Config<bool> Stm32HaveCan2 { get; private set; } = null!;
    public Config<bool> Stm32HaveCan3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCanBxcanM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCanBxcanM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveCec { get; private set; } = null!;
    public Config<bool> Stm32HaveCsi { get; private set; } = null!;
    public Config<bool> Stm32HaveCrs { get; private set; } = null!;
    public Config<bool> Stm32HaveHsi48 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpHsi48M0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp1 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp2 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp3 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp4 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp5 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp6 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp7 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCompM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCompM3m4V2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCompM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveComp { get; private set; } = null!;
    public Config<bool> Stm32HaveCordic { get; private set; } = null!;
    public Config<bool> Stm32HaveFmac { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCordicM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDacLlOps { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDacM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDacM3m4V2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDacM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDac1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDac2 { get; private set; } = null!;
    public Config<bool> Stm32HaveDac3 { get; private set; } = null!;
    public Config<bool> Stm32HaveDac4 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDbgmcuM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDbgmcuM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDbgmcuM3m4V2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDbgmcuM3m4V3 { get; private set; } = null!;
    public Config<bool> Stm32HaveDcmiPssi { get; private set; } = null!;
    public Config<bool> Stm32HaveDcmi { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDcmiV1 { get; private set; } = null!;
    public Config<bool> Stm32HaveMdf1 { get; private set; } = null!;
    public Config<bool> Stm32HaveAdf1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDfsdm1 { get; private set; } = null!;
    public Config<bool> Stm32HaveMdma { get; private set; } = null!;
    public Config<bool> Stm32HaveBdma { get; private set; } = null!;
    public Config<bool> Stm32HaveGpadma1 { get; private set; } = null!;
    public Config<bool> Stm32HaveLpdma1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDma1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDma2 { get; private set; } = null!;
    public Config<bool> Stm32HaveDma2d { get; private set; } = null!;
    public Config<bool> Stm32HaveDmamux { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV17ch { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV17chDmamux { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV18ch { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV18chDmamux { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDmaV2Stream { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDma2dM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDts { get; private set; } = null!;
    public Config<bool> Stm32HaveEthmac { get; private set; } = null!;
    public Config<bool> Stm32HaveIpEthmacM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveEthrnet { get; private set; } = null!;
    public Config<bool> Stm32HaveEthernet { get; private set; } = null!;
    public Config<bool> Stm32HaveFdcanH7 { get; private set; } = null!;
    public Config<bool> Stm32HaveFdcan1 { get; private set; } = null!;
    public Config<bool> Stm32HaveFdcan2 { get; private set; } = null!;
    public Config<bool> Stm32HaveFdcan3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFdcanMcanM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFdcanMcanM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveFlashArtAccelerator { get; private set; } = null!;
    public Config<bool> Stm32HaveFlash { get; private set; } = null!;
    public Config<bool> Stm32HaveOtaPartition { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM0G0c0 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM3m4L1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM3m4F1f3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM3m4F2f4 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFlashM3m4G4 { get; private set; } = null!;
    public Config<bool> Stm32HaveOtfdec1 { get; private set; } = null!;
    public Config<bool> Stm32HaveOtfdec2 { get; private set; } = null!;
    public Config<bool> Stm32HaveFlashIcache { get; private set; } = null!;
    public Config<bool> Stm32HaveFlashDcache { get; private set; } = null!;
    public Config<bool> Stm32HaveCommonFoc { get; private set; } = null!;
    public Config<bool> Stm32HaveLpgpio1 { get; private set; } = null!;
    public Config<bool> Stm32HaveGpiof { get; private set; } = null!;
    public Config<bool> Stm32HaveGpiog { get; private set; } = null!;
    public Config<bool> Stm32HaveHrtim1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpHrtimM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2cH5 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2c5 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2c6 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpI2cM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpI2cM3m4V2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpI2cM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2c1 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2c2 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2c3 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2c4 { get; private set; } = null!;
    public Config<bool> Stm32HaveHsem { get; private set; } = null!;
    public Config<bool> Stm32HaveCm4 { get; private set; } = null!;
    public Config<bool> Stm32HaveMbox { get; private set; } = null!;
    public Config<bool> Stm32HaveIpcc { get; private set; } = null!;
    public Config<bool> Stm32HaveJpeg { get; private set; } = null!;
    public Config<bool> Stm32HaveLpuart1 { get; private set; } = null!;
    public Config<bool> Stm32HaveLpuart2 { get; private set; } = null!;
    public Config<bool> Stm32HaveLpuart { get; private set; } = null!;
    public Config<bool> Stm32HaveLtdc { get; private set; } = null!;
    public Config<bool> Stm32HaveIpLtdcM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveDsihost { get; private set; } = null!;
    public Config<bool> Stm32HaveLcd { get; private set; } = null!;
    public Config<bool> Stm32HaveRamcfg { get; private set; } = null!;
    public Config<bool> Stm32HaveSram1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSram2 { get; private set; } = null!;
    public Config<bool> Stm32HaveSram3 { get; private set; } = null!;
    public Config<bool> Stm32HaveSram5 { get; private set; } = null!;
    public Config<bool> Stm32HaveCcm { get; private set; } = null!;
    public Config<bool> Stm32HaveFmc { get; private set; } = null!;
    public Config<bool> Stm32HaveFsmc { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCcmM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFmcM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFsmcM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpBbsramM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpBkpM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveBkpsram { get; private set; } = null!;
    public Config<bool> Stm32HaveBkp { get; private set; } = null!;
    public Config<bool> Stm32HaveCommonWaste { get; private set; } = null!;
    public Config<bool> Stm32HaveIpDfumodeM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSram2a { get; private set; } = null!;
    public Config<bool> Stm32HaveSram2b { get; private set; } = null!;
    public Config<bool> Stm32HaveOpamp1 { get; private set; } = null!;
    public Config<bool> Stm32HaveOpamp2 { get; private set; } = null!;
    public Config<bool> Stm32HaveOpamp3 { get; private set; } = null!;
    public Config<bool> Stm32HaveOpamp4 { get; private set; } = null!;
    public Config<bool> Stm32HaveOpamp5 { get; private set; } = null!;
    public Config<bool> Stm32HaveOpamp6 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpOpampM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HavePwr { get; private set; } = null!;
    public Config<bool> Stm32HaveOverdrive { get; private set; } = null!;
    public Config<bool> Stm32HaveVref { get; private set; } = null!;
    public Config<bool> Stm32HaveVrefint { get; private set; } = null!;
    public Config<bool> Stm32HavePwrDirectSmpsSupply { get; private set; } = null!;
    public Config<bool> Stm32HaveIpPwrM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpPwrG0 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpPwrM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSmps { get; private set; } = null!;
    public Config<bool> Stm32HaveQspi1 { get; private set; } = null!;
    public Config<bool> Stm32HaveOctospim { get; private set; } = null!;
    public Config<bool> Stm32HaveOctospi1 { get; private set; } = null!;
    public Config<bool> Stm32HaveOctospi2 { get; private set; } = null!;
    public Config<bool> Stm32HaveQspi { get; private set; } = null!;
    public Config<bool> Stm32HaveCrc { get; private set; } = null!;
    public Config<bool> Stm32HaveRng { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRngM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRngM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveRtc { get; private set; } = null!;
    public Config<bool> Stm32HaveRtcMagic { get; private set; } = null!;
    public Config<bool> Stm32HaveRtcapb { get; private set; } = null!;
    public Config<bool> Stm32HaveRtcCounter { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRtcCounterM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRtccM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRtccM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRtccM3m4L1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRtccM3m4F4 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpRtcM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveRtcSubseconds { get; private set; } = null!;
    public Config<bool> Stm32HaveSaipll { get; private set; } = null!;
    public Config<bool> Stm32HaveSai { get; private set; } = null!;
    public Config<bool> Stm32HaveI2s3 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2s2 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi2s2 { get; private set; } = null!;
    public Config<bool> Stm32HaveI2spll { get; private set; } = null!;
    public Config<bool> Stm32HaveIpI2sM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSai1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSai2 { get; private set; } = null!;
    public Config<bool> Stm32HaveSdio { get; private set; } = null!;
    public Config<bool> Stm32HaveSdmmc1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSdmmc2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSdioM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveFirewall { get; private set; } = null!;
    public Config<bool> Stm32HaveGtzc1 { get; private set; } = null!;
    public Config<bool> Stm32HaveGtzc2 { get; private set; } = null!;
    public Config<bool> Stm32HavePka { get; private set; } = null!;
    public Config<bool> Stm32HaveSaes { get; private set; } = null!;
    public Config<bool> Stm32HaveAes { get; private set; } = null!;
    public Config<bool> Stm32HaveCryp { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAesM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpAesM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCryptoM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpCryptoH7 { get; private set; } = null!;
    public Config<bool> Stm32HaveHash { get; private set; } = null!;
    public Config<bool> Stm32HaveSpiCoreDma { get; private set; } = null!;
    public Config<bool> Stm32HaveSpiDmaFamilyWl5 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpiDmaFamily { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSpiV1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSpiV2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSpiV3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSpiV4 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi2 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi3 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi4 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi5 { get; private set; } = null!;
    public Config<bool> Stm32HaveSpi6 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpExtiV1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpExtiV2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpGpioM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpGpioM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveSyscfg { get; private set; } = null!;
    public Config<bool> Stm32HaveIpSyscfgM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIocompensation { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwm { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmNoF0 { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmAdvanced { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmSinglechan { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmInternal { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmStm32pwm { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmChmodeExtended { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmChmodeLegacy { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmChmodeLimited { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmChmodeTim1617Extended { get; private set; } = null!;
    public Config<bool> Stm32HaveTimPwmNoutRequiresOut { get; private set; } = null!;
    public Config<bool> Stm32HavePwmMultichan { get; private set; } = null!;
    public Config<bool> Stm32HaveQencoderMain { get; private set; } = null!;
    public Config<bool> Stm32HaveQencoder16bit { get; private set; } = null!;
    public Config<bool> Stm32Energylite { get; private set; } = null!;
    public Config<bool> Stm32HaveLptimChannel { get; private set; } = null!;
    public Config<bool> Stm32HaveIpTimers { get; private set; } = null!;
    public Config<bool> Stm32HaveIpTimersM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpTimersM3m4V2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpTimersM3m4V3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpTimersM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveTimAdcTrigger { get; private set; } = null!;
    public Config<bool> Stm32HaveTimDacTrigger { get; private set; } = null!;
    public Config<bool> Stm32HaveTim1 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim2 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim3 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim4 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim5 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim6 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim7 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim8 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim9 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim10 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim11 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim12 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim13 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim14 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim15 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim16 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim17 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim18 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim19 { get; private set; } = null!;
    public Config<bool> Stm32HaveTim20 { get; private set; } = null!;
    public Config<bool> Stm32HaveLptim1 { get; private set; } = null!;
    public Config<bool> Stm32HaveLptim2 { get; private set; } = null!;
    public Config<bool> Stm32HaveLptim3 { get; private set; } = null!;
    public Config<bool> Stm32HaveLptim4 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpOneshotM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpFreerunM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveTsc { get; private set; } = null!;
    public Config<bool> Stm32HaveSwpmi { get; private set; } = null!;
    public Config<bool> Stm32HaveUsartH5 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsartRxfifoThreshold { get; private set; } = null!;
    public Config<bool> Stm32HaveUsartUnconfigOnClose { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart2 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart3 { get; private set; } = null!;
    public Config<bool> Stm32HaveUart4 { get; private set; } = null!;
    public Config<bool> Stm32HaveUart5 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart6 { get; private set; } = null!;
    public Config<bool> Stm32HaveUart7 { get; private set; } = null!;
    public Config<bool> Stm32HaveUart8 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsart { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsartV1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsartV2 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsartV3 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsartV4 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart4 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart5 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart7 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart8 { get; private set; } = null!;
    public Config<bool> Stm32HaveUart9 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart10 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart11 { get; private set; } = null!;
    public Config<bool> Stm32HaveUart12 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsart1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUidM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUidM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsbfsMode { get; private set; } = null!;
    public Config<bool> Stm32HaveUsbdrdHost { get; private set; } = null!;
    public Config<bool> Stm32HaveOtgH7 { get; private set; } = null!;
    public Config<bool> Stm32HaveInternalUlpi { get; private set; } = null!;
    public Config<bool> Stm32HaveExternalUlpi { get; private set; } = null!;
    public Config<bool> Stm32HaveUcpd { get; private set; } = null!;
    public Config<bool> Stm32HaveUcpd1 { get; private set; } = null!;
    public Config<bool> Stm32HaveUcpd2 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsbdev { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsbdevM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsbdevM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveUsbfs { get; private set; } = null!;
    public Config<bool> Stm32HaveIpUsbfsM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveOtgfs { get; private set; } = null!;
    public Config<bool> Stm32HaveOtghs { get; private set; } = null!;
    public Config<bool> Stm32HaveIpOtgfsM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpOtghsM3m4V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveCommonUsbhostDebug { get; private set; } = null!;
    public Config<bool> Stm32HaveUsb { get; private set; } = null!;
    public Config<bool> Stm32HaveIpWdgM0V1 { get; private set; } = null!;
    public Config<bool> Stm32HaveIpWdgM3m4V1 { get; private set; } = null!;

    internal Stm32HaveMenu()
    {
        Stm32HaveAdcTimtrigTrgo2 = this.Config<bool>("STM32_HAVE_ADC_TIMTRIG_TRGO2")
            .Default(true, when: static () => Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32h5.Value);

        Stm32HaveAdcTimtrigTrgo = this.Config<bool>("STM32_HAVE_ADC_TIMTRIG_TRGO")
            .Default(true, when: static () => Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL5U5.Raw);

        Stm32HaveTimAdcChannel = this.Config<bool>("STM32_HAVE_TIM_ADC_CHANNEL");

        Stm32HaveAdcL4 = this.Config<bool>("STM32_HAVE_ADC_L4");

        Stm32HaveAdcH5 = this.Config<bool>("STM32_HAVE_ADC_H5");

        Stm32HaveAdc2 = this.Config<bool>("STM32_HAVE_ADC2");

        Stm32HaveAdc3 = this.Config<bool>("STM32_HAVE_ADC3");

        Stm32HaveAdc4 = this.Config<bool>("STM32_HAVE_ADC4");

        Stm32HaveAdc5 = this.Config<bool>("STM32_HAVE_ADC5");

        Stm32HaveAdcOversample = this.Config<bool>("STM32_HAVE_ADC_OVERSAMPLE")
            .Default(static () => Symbols.Stm32Stm32l0.Value || Symbols.Stm32Stm32g0.Value || Symbols.Stm32Stm32c0.Value);

        Stm32HaveSdadc1 = this.Config<bool>("STM32_HAVE_SDADC1");

        Stm32HaveSdadc2 = this.Config<bool>("STM32_HAVE_SDADC2");

        Stm32HaveSdadc3 = this.Config<bool>("STM32_HAVE_SDADC3");

        Stm32HaveIpSdadcM3m4V1 = this.Config<bool>("STM32_HAVE_IP_SDADC_M3M4_V1");

        Stm32HaveIpAdcM3m4V1 = this.Config<bool>("STM32_HAVE_IP_ADC_M3M4_V1");
        if (Symbols.Stm32HaveIpAdcM3m4V1.Value)
        {
            Symbols.Stm32HaveAdc1.Value = true;
        }

        Stm32HaveIpAdcM3m4V1Basic = this.Config<bool>("STM32_HAVE_IP_ADC_M3M4_V1_BASIC");
        if (Symbols.Stm32HaveIpAdcM3m4V1Basic.Value)
        {
            Symbols.Stm32HaveIpAdcM3m4V1.Value = true;
        }

        Stm32HaveIpAdcM3m4V2 = this.Config<bool>("STM32_HAVE_IP_ADC_M3M4_V2");
        if (Symbols.Stm32HaveIpAdcM3m4V2.Value)
        {
            Symbols.Stm32HaveAdc1.Value = true;
        }

        Stm32HaveIpAdcM3m4V2Basic = this.Config<bool>("STM32_HAVE_IP_ADC_M3M4_V2_BASIC");
        if (Symbols.Stm32HaveIpAdcM3m4V2Basic.Value)
        {
            Symbols.Stm32HaveIpAdcM3m4V2.Value = true;
        }

        Stm32HaveIpAdcM0V1 = this.Config<bool>("STM32_HAVE_IP_ADC_M0_V1");

        Stm32HaveAdc1 = this.Config<bool>("STM32_HAVE_ADC1");

        Stm32HaveBle = this.Config<bool>("STM32_HAVE_BLE");

        Stm32HaveDcache1 = this.Config<bool>("STM32_HAVE_DCACHE1");

        Stm32HaveIcache = this.Config<bool>("STM32_HAVE_ICACHE");

        Stm32HaveCan1 = this.Config<bool>("STM32_HAVE_CAN1");

        Stm32HaveCan2 = this.Config<bool>("STM32_HAVE_CAN2");

        Stm32HaveCan3 = this.Config<bool>("STM32_HAVE_CAN3");

        Stm32HaveIpCanBxcanM0V1 = this.Config<bool>("STM32_HAVE_IP_CAN_BXCAN_M0_V1");

        Stm32HaveIpCanBxcanM3m4V1 = this.Config<bool>("STM32_HAVE_IP_CAN_BXCAN_M3M4_V1");

        Stm32HaveCec = this.Config<bool>("STM32_HAVE_CEC");

        Stm32HaveCsi = this.Config<bool>("STM32_HAVE_CSI");

        Stm32HaveCrs = this.Config<bool>("STM32_HAVE_CRS");

        Stm32HaveHsi48 = this.Config<bool>("STM32_HAVE_HSI48");

        Stm32HaveIpHsi48M0V1 = this.Config<bool>("STM32_HAVE_IP_HSI48_M0_V1");

        Stm32HaveComp1 = this.Config<bool>("STM32_HAVE_COMP1");
        if (Symbols.Stm32HaveComp1.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveComp2 = this.Config<bool>("STM32_HAVE_COMP2");
        if (Symbols.Stm32HaveComp2.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveComp3 = this.Config<bool>("STM32_HAVE_COMP3");
        if (Symbols.Stm32HaveComp3.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveComp4 = this.Config<bool>("STM32_HAVE_COMP4");
        if (Symbols.Stm32HaveComp4.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveComp5 = this.Config<bool>("STM32_HAVE_COMP5");
        if (Symbols.Stm32HaveComp5.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveComp6 = this.Config<bool>("STM32_HAVE_COMP6");
        if (Symbols.Stm32HaveComp6.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveComp7 = this.Config<bool>("STM32_HAVE_COMP7");
        if (Symbols.Stm32HaveComp7.Value)
        {
            Symbols.Stm32HaveComp.Value = true;
        }

        Stm32HaveIpCompM3m4V1 = this.Config<bool>("STM32_HAVE_IP_COMP_M3M4_V1");

        Stm32HaveIpCompM3m4V2 = this.Config<bool>("STM32_HAVE_IP_COMP_M3M4_V2");

        Stm32HaveIpCompM0V1 = this.Config<bool>("STM32_HAVE_IP_COMP_M0_V1");

        Stm32HaveComp = this.Config<bool>("STM32_HAVE_COMP");
        if (Symbols.Stm32HaveComp.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveCordic = this.Config<bool>("STM32_HAVE_CORDIC");

        Stm32HaveFmac = this.Config<bool>("STM32_HAVE_FMAC");

        Stm32HaveIpCordicM3m4V1 = this.Config<bool>("STM32_HAVE_IP_CORDIC_M3M4_V1");

        Stm32HaveDacLlOps = this.Config<bool>("STM32_HAVE_DAC_LL_OPS");

        Stm32HaveIpDacM3m4V1 = this.Config<bool>("STM32_HAVE_IP_DAC_M3M4_V1");

        Stm32HaveIpDacM3m4V2 = this.Config<bool>("STM32_HAVE_IP_DAC_M3M4_V2");

        Stm32HaveIpDacM0V1 = this.Config<bool>("STM32_HAVE_IP_DAC_M0_V1");

        Stm32HaveDac1 = this.Config<bool>("STM32_HAVE_DAC1");

        Stm32HaveDac2 = this.Config<bool>("STM32_HAVE_DAC2");

        Stm32HaveDac3 = this.Config<bool>("STM32_HAVE_DAC3");

        Stm32HaveDac4 = this.Config<bool>("STM32_HAVE_DAC4");

        Stm32HaveIpDbgmcuM0V1 = this.Config<bool>("STM32_HAVE_IP_DBGMCU_M0_V1");

        Stm32HaveIpDbgmcuM3m4V1 = this.Config<bool>("STM32_HAVE_IP_DBGMCU_M3M4_V1");
        if (Symbols.Stm32HaveIpDbgmcuM3m4V1.Value)
        {
            Symbols.Stm32DbgmcuHaveTimFzInCr.Value = true;
        }

        Stm32HaveIpDbgmcuM3m4V2 = this.Config<bool>("STM32_HAVE_IP_DBGMCU_M3M4_V2");
        if (Symbols.Stm32HaveIpDbgmcuM3m4V2.Value)
        {
            Symbols.Stm32DbgmcuHaveTimFzInApb2Fz.Value = true;
        }

        Stm32HaveIpDbgmcuM3m4V3 = this.Config<bool>("STM32_HAVE_IP_DBGMCU_M3M4_V3");
        if (Symbols.Stm32HaveIpDbgmcuM3m4V3.Value)
        {
            Symbols.Stm32DbgmcuHaveTimFzInApb2Fz.Value = true;
        }

        Stm32HaveDcmiPssi = this.Config<bool>("STM32_HAVE_DCMI_PSSI");

        Stm32HaveDcmi = this.Config<bool>("STM32_HAVE_DCMI");

        Stm32HaveIpDcmiV1 = this.Config<bool>("STM32_HAVE_IP_DCMI_V1");

        Stm32HaveMdf1 = this.Config<bool>("STM32_HAVE_MDF1");

        Stm32HaveAdf1 = this.Config<bool>("STM32_HAVE_ADF1");

        Stm32HaveDfsdm1 = this.Config<bool>("STM32_HAVE_DFSDM1");

        Stm32HaveMdma = this.Config<bool>("STM32_HAVE_MDMA");

        Stm32HaveBdma = this.Config<bool>("STM32_HAVE_BDMA");

        Stm32HaveGpadma1 = this.Config<bool>("STM32_HAVE_GPADMA1");

        Stm32HaveLpdma1 = this.Config<bool>("STM32_HAVE_LPDMA1");

        Stm32HaveDma1 = this.Config<bool>("STM32_HAVE_DMA1");

        Stm32HaveDma2 = this.Config<bool>("STM32_HAVE_DMA2");

        Stm32HaveDma2d = this.Config<bool>("STM32_HAVE_DMA2D");

        Stm32HaveDmamux = this.Config<bool>("STM32_HAVE_DMAMUX");

        Stm32HaveIpDmaV1 = this.Config<bool>("STM32_HAVE_IP_DMA_V1");

        Stm32HaveIpDmaV2 = this.Config<bool>("STM32_HAVE_IP_DMA_V2");

        Stm32HaveIpDmaV17ch = this.Config<bool>("STM32_HAVE_IP_DMA_V1_7CH");

        Stm32HaveIpDmaV17chDmamux = this.Config<bool>("STM32_HAVE_IP_DMA_V1_7CH_DMAMUX");

        Stm32HaveIpDmaV18ch = this.Config<bool>("STM32_HAVE_IP_DMA_V1_8CH");

        Stm32HaveIpDmaV18chDmamux = this.Config<bool>("STM32_HAVE_IP_DMA_V1_8CH_DMAMUX");

        Stm32HaveIpDmaV2Stream = this.Config<bool>("STM32_HAVE_IP_DMA_V2_STREAM");

        Stm32HaveIpDma2dM3m4V1 = this.Config<bool>("STM32_HAVE_IP_DMA2D_M3M4_V1");

        Stm32HaveDts = this.Config<bool>("STM32_HAVE_DTS");

        Stm32HaveEthmac = this.Config<bool>("STM32_HAVE_ETHMAC");

        Stm32HaveIpEthmacM3m4V1 = this.Config<bool>("STM32_HAVE_IP_ETHMAC_M3M4_V1");

        Stm32HaveEthrnet = this.Config<bool>("STM32_HAVE_ETHRNET");

        Stm32HaveEthernet = this.Config<bool>("STM32_HAVE_ETHERNET");

        Stm32HaveFdcanH7 = this.Config<bool>("STM32_HAVE_FDCAN_H7");

        Stm32HaveFdcan1 = this.Config<bool>("STM32_HAVE_FDCAN1");

        Stm32HaveFdcan2 = this.Config<bool>("STM32_HAVE_FDCAN2");

        Stm32HaveFdcan3 = this.Config<bool>("STM32_HAVE_FDCAN3");

        Stm32HaveIpFdcanMcanM0V1 = this.Config<bool>("STM32_HAVE_IP_FDCAN_MCAN_M0_V1");

        Stm32HaveIpFdcanMcanM3m4V1 = this.Config<bool>("STM32_HAVE_IP_FDCAN_MCAN_M3M4_V1");

        Stm32HaveFlashArtAccelerator = this.Config<bool>("STM32_HAVE_FLASH_ART_ACCELERATOR");

        Stm32HaveFlash = this.Config<bool>("STM32_HAVE_FLASH");

        Stm32HaveOtaPartition = this.Config<bool>("STM32_HAVE_OTA_PARTITION");

        Stm32HaveIpFlashM0V1 = this.Config<bool>("STM32_HAVE_IP_FLASH_M0_V1");

        Stm32HaveIpFlashM3m4V1 = this.Config<bool>("STM32_HAVE_IP_FLASH_M3M4_V1");

        Stm32HaveIpFlashM0G0c0 = this.Config<bool>("STM32_HAVE_IP_FLASH_M0_G0C0");

        Stm32HaveIpFlashM3m4L1 = this.Config<bool>("STM32_HAVE_IP_FLASH_M3M4_L1");

        Stm32HaveIpFlashM3m4F1f3 = this.Config<bool>("STM32_HAVE_IP_FLASH_M3M4_F1F3");

        Stm32HaveIpFlashM3m4F2f4 = this.Config<bool>("STM32_HAVE_IP_FLASH_M3M4_F2F4");

        Stm32HaveIpFlashM3m4G4 = this.Config<bool>("STM32_HAVE_IP_FLASH_M3M4_G4");

        Stm32HaveOtfdec1 = this.Config<bool>("STM32_HAVE_OTFDEC1");

        Stm32HaveOtfdec2 = this.Config<bool>("STM32_HAVE_OTFDEC2");

        Stm32HaveFlashIcache = this.Config<bool>("STM32_HAVE_FLASH_ICACHE");

        Stm32HaveFlashDcache = this.Config<bool>("STM32_HAVE_FLASH_DCACHE");

        Stm32HaveCommonFoc = this.Config<bool>("STM32_HAVE_COMMON_FOC");

        Stm32HaveLpgpio1 = this.Config<bool>("STM32_HAVE_LPGPIO1");

        Stm32HaveGpiof = this.Config<bool>("STM32_HAVE_GPIOF");

        Stm32HaveGpiog = this.Config<bool>("STM32_HAVE_GPIOG");

        Stm32HaveHrtim1 = this.Config<bool>("STM32_HAVE_HRTIM1");

        Stm32HaveIpHrtimM3m4V1 = this.Config<bool>("STM32_HAVE_IP_HRTIM_M3M4_V1");

        Stm32HaveI2cH5 = this.Config<bool>("STM32_HAVE_I2C_H5");

        Stm32HaveI2c5 = this.Config<bool>("STM32_HAVE_I2C5");

        Stm32HaveI2c6 = this.Config<bool>("STM32_HAVE_I2C6");

        Stm32HaveIpI2cM3m4V1 = this.Config<bool>("STM32_HAVE_IP_I2C_M3M4_V1");

        Stm32HaveIpI2cM3m4V2 = this.Config<bool>("STM32_HAVE_IP_I2C_M3M4_V2");

        Stm32HaveIpI2cM0V1 = this.Config<bool>("STM32_HAVE_IP_I2C_M0_V1");

        Stm32HaveI2c1 = this.Config<bool>("STM32_HAVE_I2C1");

        Stm32HaveI2c2 = this.Config<bool>("STM32_HAVE_I2C2");

        Stm32HaveI2c3 = this.Config<bool>("STM32_HAVE_I2C3");

        Stm32HaveI2c4 = this.Config<bool>("STM32_HAVE_I2C4");

        Stm32HaveHsem = this.Config<bool>("STM32_HAVE_HSEM");

        Stm32HaveCm4 = this.Config<bool>("STM32_HAVE_CM4");

        Stm32HaveMbox = this.Config<bool>("STM32_HAVE_MBOX");

        Stm32HaveIpcc = this.Config<bool>("STM32_HAVE_IPCC");

        Stm32HaveJpeg = this.Config<bool>("STM32_HAVE_JPEG");

        Stm32HaveLpuart1 = this.Config<bool>("STM32_HAVE_LPUART1");

        Stm32HaveLpuart2 = this.Config<bool>("STM32_HAVE_LPUART2");

        Stm32HaveLpuart = this.Config<bool>("STM32_HAVE_LPUART");

        Stm32HaveLtdc = this.Config<bool>("STM32_HAVE_LTDC");

        Stm32HaveIpLtdcM3m4V1 = this.Config<bool>("STM32_HAVE_IP_LTDC_M3M4_V1");

        Stm32HaveDsihost = this.Config<bool>("STM32_HAVE_DSIHOST");

        Stm32HaveLcd = this.Config<bool>("STM32_HAVE_LCD");

        Stm32HaveRamcfg = this.Config<bool>("STM32_HAVE_RAMCFG");

        Stm32HaveSram1 = this.Config<bool>("STM32_HAVE_SRAM1");

        Stm32HaveSram2 = this.Config<bool>("STM32_HAVE_SRAM2");

        Stm32HaveSram3 = this.Config<bool>("STM32_HAVE_SRAM3");

        Stm32HaveSram5 = this.Config<bool>("STM32_HAVE_SRAM5");

        Stm32HaveCcm = this.Config<bool>("STM32_HAVE_CCM");

        Stm32HaveFmc = this.Config<bool>("STM32_HAVE_FMC");

        Stm32HaveFsmc = this.Config<bool>("STM32_HAVE_FSMC");

        Stm32HaveIpCcmM3m4V1 = this.Config<bool>("STM32_HAVE_IP_CCM_M3M4_V1");

        Stm32HaveIpFmcM3m4V1 = this.Config<bool>("STM32_HAVE_IP_FMC_M3M4_V1");

        Stm32HaveIpFsmcM3m4V1 = this.Config<bool>("STM32_HAVE_IP_FSMC_M3M4_V1");

        Stm32HaveIpBbsramM3m4V1 = this.Config<bool>("STM32_HAVE_IP_BBSRAM_M3M4_V1");

        Stm32HaveIpBkpM3m4V1 = this.Config<bool>("STM32_HAVE_IP_BKP_M3M4_V1");

        Stm32HaveBkpsram = this.Config<bool>("STM32_HAVE_BKPSRAM");

        Stm32HaveBkp = this.Config<bool>("STM32_HAVE_BKP");

        Stm32HaveCommonWaste = this.Config<bool>("STM32_HAVE_COMMON_WASTE")
            .Default(true, when: static () => Symbols.Stm32CommonLegacy.Value);

        Stm32HaveIpDfumodeM3m4V1 = this.Config<bool>("STM32_HAVE_IP_DFUMODE_M3M4_V1");

        Stm32HaveSram2a = this.Config<bool>("STM32_HAVE_SRAM2A");

        Stm32HaveSram2b = this.Config<bool>("STM32_HAVE_SRAM2B");

        Stm32HaveOpamp1 = this.Config<bool>("STM32_HAVE_OPAMP1");
        if (Symbols.Stm32HaveOpamp1.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveOpamp2 = this.Config<bool>("STM32_HAVE_OPAMP2");
        if (Symbols.Stm32HaveOpamp2.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveOpamp3 = this.Config<bool>("STM32_HAVE_OPAMP3");
        if (Symbols.Stm32HaveOpamp3.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveOpamp4 = this.Config<bool>("STM32_HAVE_OPAMP4");
        if (Symbols.Stm32HaveOpamp4.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveOpamp5 = this.Config<bool>("STM32_HAVE_OPAMP5");
        if (Symbols.Stm32HaveOpamp5.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveOpamp6 = this.Config<bool>("STM32_HAVE_OPAMP6");
        if (Symbols.Stm32HaveOpamp6.Value)
        {
            Symbols.Stm32HaveSyscfg.Value = true;
        }

        Stm32HaveIpOpampM3m4V1 = this.Config<bool>("STM32_HAVE_IP_OPAMP_M3M4_V1");

        Stm32HavePwr = this.Config<bool>("STM32_HAVE_PWR");

        Stm32HaveOverdrive = this.Config<bool>("STM32_HAVE_OVERDRIVE");

        Stm32HaveVref = this.Config<bool>("STM32_HAVE_VREF");

        Stm32HaveVrefint = this.Config<bool>("STM32_HAVE_VREFINT");

        Stm32HavePwrDirectSmpsSupply = this.Config<bool>("STM32_HAVE_PWR_DIRECT_SMPS_SUPPLY");

        Stm32HaveIpPwrM0V1 = this.Config<bool>("STM32_HAVE_IP_PWR_M0_V1");

        Stm32HaveIpPwrG0 = this.Config<bool>("STM32_HAVE_IP_PWR_G0");

        Stm32HaveIpPwrM3m4V1 = this.Config<bool>("STM32_HAVE_IP_PWR_M3M4_V1");

        Stm32HaveSmps = this.Config<bool>("STM32_HAVE_SMPS");

        Stm32HaveQspi1 = this.Config<bool>("STM32_HAVE_QSPI1");

        Stm32HaveOctospim = this.Config<bool>("STM32_HAVE_OCTOSPIM");

        Stm32HaveOctospi1 = this.Config<bool>("STM32_HAVE_OCTOSPI1");

        Stm32HaveOctospi2 = this.Config<bool>("STM32_HAVE_OCTOSPI2");

        Stm32HaveQspi = this.Config<bool>("STM32_HAVE_QSPI");

        Stm32HaveCrc = this.Config<bool>("STM32_HAVE_CRC");

        Stm32HaveRng = this.Config<bool>("STM32_HAVE_RNG");

        Stm32HaveIpRngM0V1 = this.Config<bool>("STM32_HAVE_IP_RNG_M0_V1");

        Stm32HaveIpRngM3m4V1 = this.Config<bool>("STM32_HAVE_IP_RNG_M3M4_V1");

        Stm32HaveRtc = this.Config<bool>("STM32_HAVE_RTC");

        Stm32HaveRtcMagic = this.Config<bool>("STM32_HAVE_RTC_MAGIC");

        Stm32HaveRtcapb = this.Config<bool>("STM32_HAVE_RTCAPB");

        Stm32HaveRtcCounter = this.Config<bool>("STM32_HAVE_RTC_COUNTER");

        Stm32HaveIpRtcCounterM3m4V1 = this.Config<bool>("STM32_HAVE_IP_RTC_COUNTER_M3M4_V1");

        Stm32HaveIpRtccM0V1 = this.Config<bool>("STM32_HAVE_IP_RTCC_M0_V1");

        Stm32HaveIpRtccM3m4V1 = this.Config<bool>("STM32_HAVE_IP_RTCC_M3M4_V1");

        Stm32HaveIpRtccM3m4L1 = this.Config<bool>("STM32_HAVE_IP_RTCC_M3M4_L1");

        Stm32HaveIpRtccM3m4F4 = this.Config<bool>("STM32_HAVE_IP_RTCC_M3M4_F4");

        Stm32HaveIpRtcM3m4V1 = this.Config<bool>("STM32_HAVE_IP_RTC_M3M4_V1");

        Stm32HaveRtcSubseconds = this.Config<bool>("STM32_HAVE_RTC_SUBSECONDS");
        if (Symbols.Stm32HaveRtcSubseconds.Value)
        {
            Symbols.ArchHaveRtcSubseconds.Value = true;
        }

        Stm32HaveSaipll = this.Config<bool>("STM32_HAVE_SAIPLL");

        Stm32HaveSai = this.Config<bool>("STM32_HAVE_SAI");

        Stm32HaveI2s3 = this.Config<bool>("STM32_HAVE_I2S3");

        Stm32HaveI2s2 = this.Config<bool>("STM32_HAVE_I2S2");

        Stm32HaveSpi2s2 = this.Config<bool>("STM32_HAVE_SPI2S2");

        Stm32HaveI2spll = this.Config<bool>("STM32_HAVE_I2SPLL");

        Stm32HaveIpI2sM3m4V1 = this.Config<bool>("STM32_HAVE_IP_I2S_M3M4_V1");

        Stm32HaveSai1 = this.Config<bool>("STM32_HAVE_SAI1");

        Stm32HaveSai2 = this.Config<bool>("STM32_HAVE_SAI2");

        Stm32HaveSdio = this.Config<bool>("STM32_HAVE_SDIO");

        Stm32HaveSdmmc1 = this.Config<bool>("STM32_HAVE_SDMMC1");

        Stm32HaveSdmmc2 = this.Config<bool>("STM32_HAVE_SDMMC2");

        Stm32HaveIpSdioM3m4V1 = this.Config<bool>("STM32_HAVE_IP_SDIO_M3M4_V1");

        Stm32HaveFirewall = this.Config<bool>("STM32_HAVE_FIREWALL");

        Stm32HaveGtzc1 = this.Config<bool>("STM32_HAVE_GTZC1");

        Stm32HaveGtzc2 = this.Config<bool>("STM32_HAVE_GTZC2");

        Stm32HavePka = this.Config<bool>("STM32_HAVE_PKA");

        Stm32HaveSaes = this.Config<bool>("STM32_HAVE_SAES");

        Stm32HaveAes = this.Config<bool>("STM32_HAVE_AES");

        Stm32HaveCryp = this.Config<bool>("STM32_HAVE_CRYP");

        Stm32HaveIpAesM0V1 = this.Config<bool>("STM32_HAVE_IP_AES_M0_V1");

        Stm32HaveIpAesM3m4V1 = this.Config<bool>("STM32_HAVE_IP_AES_M3M4_V1");

        Stm32HaveIpCryptoM3m4V1 = this.Config<bool>("STM32_HAVE_IP_CRYPTO_M3M4_V1");

        Stm32HaveIpCryptoH7 = this.Config<bool>("STM32_HAVE_IP_CRYPTO_H7");

        Stm32HaveHash = this.Config<bool>("STM32_HAVE_HASH");

        Stm32HaveSpiCoreDma = this.Config<bool>("STM32_HAVE_SPI_CORE_DMA")
            .Default(true, when: static () => Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF0L0G0C0.Value)
            .Default(true, when: static () => Symbols.Stm32CommonF7H7H5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32wl5.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Spi.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32wb.Value && (Symbols.Stm32Spi1.Value || Symbols.Stm32Spi2.Value) && Symbols.Stm32Dma.Value);

        Stm32HaveSpiDmaFamilyWl5 = this.Config<bool>("STM32_HAVE_SPI_DMA_FAMILY_WL5")
            .Default(true, when: static () => Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32f7.Value)
            .Default(true, when: static () => Symbols.Stm32CommonH7H5.Value || Symbols.ArchChipStm32wl5.Value);

        Stm32HaveSpiDmaFamily = this.Config<bool>("STM32_HAVE_SPI_DMA_FAMILY")
            .Default(true, when: static () => Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32f7.Value)
            .Default(true, when: static () => Symbols.Stm32CommonH7H5.Value);

        Stm32HaveIpSpiV1 = this.Config<bool>("STM32_HAVE_IP_SPI_V1");

        Stm32HaveIpSpiV2 = this.Config<bool>("STM32_HAVE_IP_SPI_V2");

        Stm32HaveIpSpiV3 = this.Config<bool>("STM32_HAVE_IP_SPI_V3");

        Stm32HaveIpSpiV4 = this.Config<bool>("STM32_HAVE_IP_SPI_V4");

        Stm32HaveSpi1 = this.Config<bool>("STM32_HAVE_SPI1");

        Stm32HaveSpi2 = this.Config<bool>("STM32_HAVE_SPI2");

        Stm32HaveSpi3 = this.Config<bool>("STM32_HAVE_SPI3");

        Stm32HaveSpi4 = this.Config<bool>("STM32_HAVE_SPI4");

        Stm32HaveSpi5 = this.Config<bool>("STM32_HAVE_SPI5");

        Stm32HaveSpi6 = this.Config<bool>("STM32_HAVE_SPI6");

        Stm32HaveIpExtiV1 = this.Config<bool>("STM32_HAVE_IP_EXTI_V1");

        Stm32HaveIpExtiV2 = this.Config<bool>("STM32_HAVE_IP_EXTI_V2");

        Stm32HaveIpGpioM0V1 = this.Config<bool>("STM32_HAVE_IP_GPIO_M0_V1");

        Stm32HaveIpGpioM3m4V1 = this.Config<bool>("STM32_HAVE_IP_GPIO_M3M4_V1");

        Stm32HaveSyscfg = this.Config<bool>("STM32_HAVE_SYSCFG");

        Stm32HaveIpSyscfgM3m4V1 = this.Config<bool>("STM32_HAVE_IP_SYSCFG_M3M4_V1");

        Stm32HaveIocompensation = this.Config<bool>("STM32_HAVE_IOCOMPENSATION");

        Stm32HaveTimPwm = this.Config<bool>("STM32_HAVE_TIM_PWM")
            .Default(true, when: static () => Symbols.Stm32CommonFullFeatured.Value);

        Stm32HaveTimPwmNoF0 = this.Config<bool>("STM32_HAVE_TIM_PWM_NO_F0")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL4H5L5U5.Value);

        Stm32HaveTimPwmAdvanced = this.Config<bool>("STM32_HAVE_TIM_PWM_ADVANCED")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value);

        Stm32HaveTimPwmSinglechan = this.Config<bool>("STM32_HAVE_TIM_PWM_SINGLECHAN")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value);

        Stm32HaveTimPwmInternal = this.Config<bool>("STM32_HAVE_TIM_PWM_INTERNAL")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7H5.Value);

        Stm32HaveTimPwmStm32pwm = this.Config<bool>("STM32_HAVE_TIM_PWM_STM32PWM")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value || Symbols.ArchChipStm32u5.Value);

        Stm32HaveTimPwmChmodeExtended = this.Config<bool>("STM32_HAVE_TIM_PWM_CHMODE_EXTENDED")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value);

        Stm32HaveTimPwmChmodeLegacy = this.Config<bool>("STM32_HAVE_TIM_PWM_CHMODE_LEGACY")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value && !Symbols.Stm32HaveIpTimersM3m4V2.Value);

        Stm32HaveTimPwmChmodeLimited = this.Config<bool>("STM32_HAVE_TIM_PWM_CHMODE_LIMITED")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimersM0V1.Value || Symbols.Stm32CommonL5U5.Value);

        Stm32HaveTimPwmChmodeTim1617Extended = this.Config<bool>("STM32_HAVE_TIM_PWM_CHMODE_TIM16_17_EXTENDED")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Raw | Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw);

        Stm32HaveTimPwmNoutRequiresOut = this.Config<bool>("STM32_HAVE_TIM_PWM_NOUT_REQUIRES_OUT")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonL4L5U5.Value);

        Stm32HavePwmMultichan = this.Config<bool>("STM32_HAVE_PWM_MULTICHAN")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Pwm.Value)
            .Default(true, when: static () => (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value) && Symbols.Stm32Pwm.Value)
            .Default(true, when: static () => (Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value || Symbols.ArchChipStm32u5.Value) && Symbols.Stm32Pwm.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32l5.Value && Symbols.Stm32PwmMultichanL5Timers.Value);

        Stm32HaveQencoderMain = this.Config<bool>("STM32_HAVE_QENCODER_MAIN")
            .Default(true, when: static () => Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL4L5U5.Value);

        Stm32HaveQencoder16bit = this.Config<bool>("STM32_HAVE_QENCODER_16BIT")
            .Default(true, when: static () => Symbols.Stm32QencoderStm32.Value || Symbols.Stm32QencoderF0.Value);

        Stm32Energylite = this.Config<bool>("STM32_ENERGYLITE");
        if (Symbols.Stm32Energylite.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value)
            {
                Symbols.Stm32HaveTim6.Value = true;
            }
            if (Symbols.Stm32HaveIpTimers.Value)
            {
                Symbols.Stm32HaveTim7.Value = true;
            }
        }

        Stm32HaveLptimChannel = this.Config<bool>("STM32_HAVE_LPTIM_CHANNEL");

        Stm32HaveIpTimers = this.Config<bool>("STM32_HAVE_IP_TIMERS");

        Stm32HaveIpTimersM3m4V1 = this.Config<bool>("STM32_HAVE_IP_TIMERS_M3M4_V1");
        if (Symbols.Stm32HaveIpTimersM3m4V1.Value)
        {
            Symbols.Stm32HaveIpTimers.Value = true;
        }

        Stm32HaveIpTimersM3m4V2 = this.Config<bool>("STM32_HAVE_IP_TIMERS_M3M4_V2");
        if (Symbols.Stm32HaveIpTimersM3m4V2.Value)
        {
            Symbols.Stm32HaveIpTimers.Value = true;
        }

        Stm32HaveIpTimersM3m4V3 = this.Config<bool>("STM32_HAVE_IP_TIMERS_M3M4_V3");
        if (Symbols.Stm32HaveIpTimersM3m4V3.Value)
        {
            Symbols.Stm32HaveIpTimers.Value = true;
        }

        Stm32HaveIpTimersM0V1 = this.Config<bool>("STM32_HAVE_IP_TIMERS_M0_V1");
        if (Symbols.Stm32HaveIpTimersM0V1.Value)
        {
            Symbols.Stm32HaveIpTimers.Value = true;
        }

        Stm32HaveTimAdcTrigger = this.Config<bool>("STM32_HAVE_TIM_ADC_TRIGGER")
            .Default(true, when: () => Stm32HaveIpAdcM3m4V1.Value)
            .Default(true, when: () => Stm32HaveIpAdcM3m4V2.Value)
            .Default(true, when: () => Stm32HaveIpAdcM0V1.Value)
            .Default(true, when: static () => Symbols.Stm32CommonF7H7.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL4H5L5U5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32f7.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h7.Raw);

        Stm32HaveTimDacTrigger = this.Config<bool>("STM32_HAVE_TIM_DAC_TRIGGER")
            .Default(true, when: static () => Symbols.Stm32CommonLegacy.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32f7.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL4L5U5.Value);

        Stm32HaveTim1 = this.Config<bool>("STM32_HAVE_TIM1");

        Stm32HaveTim2 = this.Config<bool>("STM32_HAVE_TIM2");

        Stm32HaveTim3 = this.Config<bool>("STM32_HAVE_TIM3");

        Stm32HaveTim4 = this.Config<bool>("STM32_HAVE_TIM4");

        Stm32HaveTim5 = this.Config<bool>("STM32_HAVE_TIM5");

        Stm32HaveTim6 = this.Config<bool>("STM32_HAVE_TIM6");

        Stm32HaveTim7 = this.Config<bool>("STM32_HAVE_TIM7");

        Stm32HaveTim8 = this.Config<bool>("STM32_HAVE_TIM8");

        Stm32HaveTim9 = this.Config<bool>("STM32_HAVE_TIM9");

        Stm32HaveTim10 = this.Config<bool>("STM32_HAVE_TIM10");

        Stm32HaveTim11 = this.Config<bool>("STM32_HAVE_TIM11");

        Stm32HaveTim12 = this.Config<bool>("STM32_HAVE_TIM12");

        Stm32HaveTim13 = this.Config<bool>("STM32_HAVE_TIM13");

        Stm32HaveTim14 = this.Config<bool>("STM32_HAVE_TIM14");

        Stm32HaveTim15 = this.Config<bool>("STM32_HAVE_TIM15");

        Stm32HaveTim16 = this.Config<bool>("STM32_HAVE_TIM16");

        Stm32HaveTim17 = this.Config<bool>("STM32_HAVE_TIM17");

        Stm32HaveTim18 = this.Config<bool>("STM32_HAVE_TIM18");

        Stm32HaveTim19 = this.Config<bool>("STM32_HAVE_TIM19");

        Stm32HaveTim20 = this.Config<bool>("STM32_HAVE_TIM20");

        Stm32HaveLptim1 = this.Config<bool>("STM32_HAVE_LPTIM1");

        Stm32HaveLptim2 = this.Config<bool>("STM32_HAVE_LPTIM2");

        Stm32HaveLptim3 = this.Config<bool>("STM32_HAVE_LPTIM3");

        Stm32HaveLptim4 = this.Config<bool>("STM32_HAVE_LPTIM4");

        Stm32HaveIpOneshotM3m4V1 = this.Config<bool>("STM32_HAVE_IP_ONESHOT_M3M4_V1");

        Stm32HaveIpFreerunM3m4V1 = this.Config<bool>("STM32_HAVE_IP_FREERUN_M3M4_V1");

        Stm32HaveTsc = this.Config<bool>("STM32_HAVE_TSC");

        Stm32HaveSwpmi = this.Config<bool>("STM32_HAVE_SWPMI");

        Stm32HaveUsartH5 = this.Config<bool>("STM32_HAVE_USART_H5");

        Stm32HaveUsartRxfifoThreshold = this.Config<bool>("STM32_HAVE_USART_RXFIFO_THRESHOLD");

        Stm32HaveUsartUnconfigOnClose = this.Config<bool>("STM32_HAVE_USART_UNCONFIG_ON_CLOSE")
            .Default(true, when: static () => Symbols.ArchChipStm32h5.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32n6.Value);

        Stm32HaveUsart2 = this.Config<bool>("STM32_HAVE_USART2");

        Stm32HaveUsart3 = this.Config<bool>("STM32_HAVE_USART3");

        Stm32HaveUart4 = this.Config<bool>("STM32_HAVE_UART4");

        Stm32HaveUart5 = this.Config<bool>("STM32_HAVE_UART5");

        Stm32HaveUsart6 = this.Config<bool>("STM32_HAVE_USART6");

        Stm32HaveUart7 = this.Config<bool>("STM32_HAVE_UART7");

        Stm32HaveUart8 = this.Config<bool>("STM32_HAVE_UART8");

        Stm32HaveIpUsart = this.Config<bool>("STM32_HAVE_IP_USART");

        Stm32HaveIpUsartV1 = this.Config<bool>("STM32_HAVE_IP_USART_V1");
        if (Symbols.Stm32HaveIpUsartV1.Value)
        {
            Symbols.Stm32HaveIpUsart.Value = true;
        }

        Stm32HaveIpUsartV2 = this.Config<bool>("STM32_HAVE_IP_USART_V2");
        if (Symbols.Stm32HaveIpUsartV2.Value)
        {
            Symbols.Stm32HaveIpUsart.Value = true;
        }

        Stm32HaveIpUsartV3 = this.Config<bool>("STM32_HAVE_IP_USART_V3");
        if (Symbols.Stm32HaveIpUsartV3.Value)
        {
            Symbols.Stm32HaveIpUsart.Value = true;
        }

        Stm32HaveIpUsartV4 = this.Config<bool>("STM32_HAVE_IP_USART_V4");
        if (Symbols.Stm32HaveIpUsartV4.Value)
        {
            Symbols.Stm32HaveIpUsart.Value = true;
            Symbols.Stm32HaveUsartRxfifoThreshold.Value = true;
        }

        Stm32HaveUsart4 = this.Config<bool>("STM32_HAVE_USART4");

        Stm32HaveUsart5 = this.Config<bool>("STM32_HAVE_USART5");

        Stm32HaveUsart7 = this.Config<bool>("STM32_HAVE_USART7");

        Stm32HaveUsart8 = this.Config<bool>("STM32_HAVE_USART8");

        Stm32HaveUart9 = this.Config<bool>("STM32_HAVE_UART9");

        Stm32HaveUsart10 = this.Config<bool>("STM32_HAVE_USART10");

        Stm32HaveUsart11 = this.Config<bool>("STM32_HAVE_USART11");

        Stm32HaveUart12 = this.Config<bool>("STM32_HAVE_UART12");

        Stm32HaveUsart1 = this.Config<bool>("STM32_HAVE_USART1");

        Stm32HaveIpUidM0V1 = this.Config<bool>("STM32_HAVE_IP_UID_M0_V1");

        Stm32HaveIpUidM3m4V1 = this.Config<bool>("STM32_HAVE_IP_UID_M3M4_V1");

        Stm32HaveUsbfsMode = this.Config<bool>("STM32_HAVE_USBFS_MODE");

        Stm32HaveUsbdrdHost = this.Config<bool>("STM32_HAVE_USBDRD_HOST");

        Stm32HaveOtgH7 = this.Config<bool>("STM32_HAVE_OTG_H7");

        Stm32HaveInternalUlpi = this.Config<bool>("STM32_HAVE_INTERNAL_ULPI");

        Stm32HaveExternalUlpi = this.Config<bool>("STM32_HAVE_EXTERNAL_ULPI");

        Stm32HaveUcpd = this.Config<bool>("STM32_HAVE_UCPD");

        Stm32HaveUcpd1 = this.Config<bool>("STM32_HAVE_UCPD1");

        Stm32HaveUcpd2 = this.Config<bool>("STM32_HAVE_UCPD2");

        Stm32HaveUsbdev = this.Config<bool>("STM32_HAVE_USBDEV");

        Stm32HaveIpUsbdevM0V1 = this.Config<bool>("STM32_HAVE_IP_USBDEV_M0_V1");

        Stm32HaveIpUsbdevM3m4V1 = this.Config<bool>("STM32_HAVE_IP_USBDEV_M3M4_V1");

        Stm32HaveUsbfs = this.Config<bool>("STM32_HAVE_USBFS");

        Stm32HaveIpUsbfsM3m4V1 = this.Config<bool>("STM32_HAVE_IP_USBFS_M3M4_V1");

        Stm32HaveOtgfs = this.Config<bool>("STM32_HAVE_OTGFS");

        Stm32HaveOtghs = this.Config<bool>("STM32_HAVE_OTGHS");

        Stm32HaveIpOtgfsM3m4V1 = this.Config<bool>("STM32_HAVE_IP_OTGFS_M3M4_V1");

        Stm32HaveIpOtghsM3m4V1 = this.Config<bool>("STM32_HAVE_IP_OTGHS_M3M4_V1");

        Stm32HaveCommonUsbhostDebug = this.Config<bool>("STM32_HAVE_COMMON_USBHOST_DEBUG")
            .Default(true, when: static () => Symbols.Stm32CommonLegacy.Value);

        Stm32HaveUsb = this.Config<bool>("STM32_HAVE_USB");

        Stm32HaveIpWdgM0V1 = this.Config<bool>("STM32_HAVE_IP_WDG_M0_V1");

        Stm32HaveIpWdgM3m4V1 = this.Config<bool>("STM32_HAVE_IP_WDG_M3M4_V1");
    }
}
