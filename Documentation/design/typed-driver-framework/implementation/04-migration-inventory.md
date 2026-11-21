# 按需迁移源码参考索引

Contract version：1.0。本文只是选中模块时的源码入口导航；历史驱动不要求本次批量迁移。当前模块范围与唯一H723目标见[05](05-module-packages.md)，接口和生命周期recipe见[03](03-driver-consumer-migration.md)。

| 选中模块 | 现有源码入口 | 按需迁移责任 |
|---|---|---|
| SPI W25 | `drivers/mtd/w25.c`、`w25n.c` | driver包迁typed SPI，保留实际命令/型号限制 |
| QSPI NOR | `drivers/mtd/w25qxxxjv.c` | 独立QSPI包，不混SPI |
| NOR block | `drivers/mtd/ftl.c`、`drivers/misc/rwbuffer.c` | FtlRmw包按03迁移，不能宣称日志FTL |
| SD/MMC | `drivers/mmcsd/mmcsd_sdio.c`、`mmcsd_spi.c` | 所选host/协议/typed block闭包 |
| FS通用桥 | `fs/mount/fs_mount.c`、`fs_umount2.c`、`fs/inode/fs_inoderelease.c` | 核心必交的03私有adapter与storage manager |
| 所选FS | `fs/fat/`、`fs/littlefs/`、`fs/nxffs/`、`fs/spiffs/`、`fs/mnemofs/`、`fs/smartfs/` | 启用者实现typed_bind/prepare/commit，不保留硬件FD |
| CAN/工具 | `drivers/can/`、`net/can/`、`../apps/canutils/` | 实际选用时迁typed CAN及协议transport |
| 其它驱动 | `drivers/`下对应器件目录及其本地头/调用者 | 按需建立源→构建→运行父依赖闭包 |
| H723 SoC | `arch/arm/src/stm32h7/`及所需`arch/arm/src/common/` | SoC包与公共CPU代码分离，不能整目录当历史board删除 |
| 用户实际板 | `D:/Project/ics_out_of_tree_in_reg_mode/ics_out_of_tree_in_reg_mode/nuttx/boards/ics-stm32h723zg` | 唯一首目标Board包源基线，不使用NUCLEO替代 |

以后新增模块时先用rg枚举该目录及API调用，再沿本地头、初始化、Kconfig/Make/CMake与消费者补齐语义闭包；词法命中仅定位，不是覆盖证明。包选中以后须提供有效配置编译链接证据，未选历史源不计为缺失实现。未下载的第三方源码若被选入模块，取得其实际版本后同样核对，不以接口名称猜适配完成。
