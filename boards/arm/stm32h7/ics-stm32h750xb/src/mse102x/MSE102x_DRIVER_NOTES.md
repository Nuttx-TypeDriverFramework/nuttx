# MSE102x NuttX 驱动实现说明

## 概述

本文档说明 MSE102x SPI 以太网芯片的 NuttX 驱动实现，该实现基于 Linux 内核驱动的协议规范。

## 关键协议细节

### SPI 帧格式

MSE102x 使用特殊的 SPI 协议进行通信，所有交互都包含特定的帧格式：

#### 命令帧结构
- **DET_CMD (4字节)**：命令头 `0x0001` (网络字节序)
- **命令 (2字节)**：命令字，格式如下
  - 高 4 位：命令类型
    - `0x1`: CMD_RTS (Ready to Send，设备准备发送数据给主机)
    - `0x2`: CMD_CTR (Clear to Receive，设备可以接收数据)
  - 低 12 位：数据长度或负载长度

#### 数据帧结构
- **DET_SOF (2字节)**：帧起始标志 `0x0002` (网络字节序)
- **以太网帧**：标准的以太网数据包
- **DET_DFT (2字节)**：帧结束标志 `0x55AA` (网络字节序)

### 通信流程

#### 发送数据流程

1. **主机发送 CMD_RTS**
   ```
   Host -> Device: [DET_CMD(0x0001)] [CMD_RTS | frame_length]
   ```

2. **设备响应 CMD_CTR**
   ```
   Device -> Host: [DET_CMD(0x0001)] [CMD_CTR]
   ```

3. **主机发送以太网帧**
   ```
   Host -> Device: [DET_SOF(0x0002)] [Ethernet Frame] [padding] [DET_DFT(0x55AA)]
   ```

#### 接收数据流程

1. **主机发送 CMD_CTR**
   ```
   Host -> Device: [DET_CMD(0x0001)] [CMD_CTR]
   ```

2. **设备响应 CMD_RTS + 数据长度**
   ```
   Device -> Host: [DET_CMD(0x0001)] [CMD_RTS | frame_length]
   ```

3. **主机接收以太网帧**
   ```
   Device -> Host: [DET_SOF(0x0002)] [Ethernet Frame] [DET_DFT(0x55AA)]
   ```

## 驱动实现

### 核心函数

#### SPI 低级操作
- `mse102x_tx_cmd_spi()` - 发送命令到设备
- `mse102x_rx_cmd_spi()` - 接收命令响应
- `mse102x_tx_frame_spi()` - 发送以太网帧
- `mse102x_rx_frame_spi()` - 接收以太网帧

#### 网络操作
- `mse102x_transmit()` - 传输数据包，使用重试机制等待设备就绪
- `mse102x_receive()` - 接收数据包
- `mse102x_interrupt_work()` - 中断处理（轮询接收）

### 特殊设计考虑

1. **同步传输**
   - MSE102x 使用同步的请求-响应协议
   - 发送时需要等待设备响应 CMD_CTR
   - 接收时需要定期发送 CMD_CTR 查询

2. **重试机制**
   - 发送时如果设备未准备好，会进行多达 50 次重试
   - 重试时使用指数退避（first retry: 50µs, 后续: 20ms）

3. **帧检验**
   - SOF 和 DFT 标志用于帧同步和错误检测
   - 长度检验：检查接收的帧长度是否有效

4. **缓冲处理**
   - 接收时动态分配缓冲区用于完整的帧（SOF + 数据 + DFT）
   - 发送时在需要时进行填充以满足最小以太网帧长度 (60 字节)

## 主要结构体

### `struct mse102x_driver_s`
```c
struct mse102x_driver_s {
  bool m_bifup;              // 接口状态
  struct wdog_s m_txtimeout; // TX 超时定时器
  struct work_s m_irqwork;   // 中断工作队列
  struct work_s m_pollwork;  // 轮询工作队列
  
  uint8_t txd[8];            // SPI TX 缓冲
  uint8_t rxd[8];            // SPI RX 缓冲
  
  struct net_driver_s m_dev; // NuttX 网络设备
  struct spi_dev_s *spi_dev; // SPI 设备
  struct mse102x_lower_s *lower; // 低级驱动
};
```

## 待完成项目 (TODO)

1. **设备初始化验证** - 在 `mse102x_unfence()` 中添加芯片存在性检查
2. **错误恢复** - 添加更完整的错误处理和恢复机制
3. **性能优化** - 优化重试时序，可能添加中断使用（如果设备支持）
4. **统计信息** - 添加详细的错误统计和调试计数器
5. **多接口支持** - 测试和优化多个 MSE102x 设备的支持

## SPI 时序要求

- **最小频率**：6 MHz
- **最大频率**：7.14 MHz
- **SPI 模式**：Mode 3 (CPOL=1, CPHA=1)
- **数据位宽**：8 位

## 参考

原始 Linux 驱动源码：`drivers/net/ethernet/microchip/mse102x.c`
