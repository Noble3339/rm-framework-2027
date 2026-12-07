# 10 · 上机调试手册

> 用途：**板子到手、我不在身边时**，照着这份一步步走。
> 每一步都写了「预期看到什么」和「没看到怎么办」。
> 每完成一步，把实际输出记到本节末尾的表格里 —— 那就是 `06-test-report.md` 的原始数据。

---

## 阶段 0 · 烧录（10 分钟）

### 做什么

1. ST-Link 接 **PA13(SWDIO) / PA14(SWCLK) / GND**（板子由 USB 供电，3.3V 可不接）
2. Keil → `Options for Target → Debug → ST-Link Debugger → Settings`
3. Port 选 **SW**，能识别的 IDCODE 会显示出来
4. `Flash Download` 勾 **Reset and Run**
5. **F8**

### 预期

```
Programming Done
Verify OK
Application Running ...
```

### 没成功怎么办

| 现象 | 先查这个 |
|---|---|
| `No target connected` / 看不到 IDCODE | 三根线（PA13/PA14/GND）；SWD 有没有插反 |
| 能连上但烧录报错 | Flash Download 里的器件是不是 `STM32F103ZE` |
| 烧完没反应 | Reset and Run 没勾；或板子还在 BOOT 模式 |
| 偶发连不上 | 杜邦线太长/接触不良（**先换线，别改代码**） |

---

## 阶段 1 · 串口出声 + 时基（15 分钟）

### 做什么

1. 插 **`ISP烧录`** 那个 Type-C（**不是 `USB通信`**）
2. 设备管理器确认出现 `USB-SERIAL CH340 (COMx)`（没装驱动先装）
3. 串口助手：选 COMx，**115200，8N1**，打开
4. 按一下复位键

### 预期输出（顺序很重要）

```
[I][APP ] boot, board=F103ZE, uart=115200      ← 从这条开始才有输出
[I][TICK] tick ready, board=F103ZE
[I][I2C ] i2c1 ready @400000
[I][APP ] init done
[I][APP ] alive 1 s, rx=0
[I][APP ] alive 2 s, rx=0
...
```

> ⚠️ **`[UART] uart1 ready` 这条看不到是正常的**：它发生在日志还没绑到串口之前。
> 关键信息已经由 `boot ... uart=115200` 这条补回来了。

### 判定

| 检查 | 标准 |
|---|---|
| 心跳频率 | **每秒一行** |
| 10 秒计数 | `alive` 从 1 涨到 10（±1） |
| 时间准确度 | 对着手机秒表跑 60 秒，仍是 60 行左右 |

### 没成功怎么办

| 现象 | 病因 |
|---|---|
| **一个字都没有** | COM 口选错 / 插了 `USB通信` 口 / 波特率不是 115200 |
| 全是乱码 | 波特率不匹配（或线太长） |
| 有输出但 `alive` 不动 | 定时器没启动 → 查 `bsp_tick_init` 返回值日志 |
| 10 秒涨到 100 左右 | **主频不是 72MHz** → 回 CubeMX 查时钟树 |
| 10 秒涨到 1000 左右 | 时基周期配错（Period 填成 99 之类） |

---

## 阶段 2 · I2C 扫描（5 分钟）

### 做什么

在 `app_init()` 里 `bsp_i2c_init` 之后临时加一句：

```c
uint8_t addrs[16], found = 0;
if (bsp_i2c_scan((uint8_t)BSP_I2C_1, addrs, 16u, &found, 20u) == BSP_OK) {
    log_info("i2c scan: %u device(s)", (unsigned)found);
}
```

### 预期

```
[I][I2C ] scan: 1 device(s) found     ← 接了 MPU6050 时
[W][I2C ] scan: no device found (check pull-up resistors)   ← 没接时
```

### 没成功怎么办

| 现象 | 病因 |
|---|---|
| 0 个设备 | **PB6/PB7 没接上拉电阻**（I2C 必须有 4.7kΩ 上拉）；或 SDA/SCL 接反 |
| 扫到一堆地址 | 上拉太弱 + 线太长，总线被拉坏 |
| 扫到设备但读 WHO_AM_I 失败 | 地址对但寄存器操作有问题（用 `mod_mpu6050_init` 再验一次） |

---

## 阶段 3 · CAN 环回（15 分钟）

### 做什么

1. CubeMX 里 CAN1 的 `Mode` 选 **Loopback**（或调用 `bsp_can_set_loopback(BSP_CAN_1, 1)`）
2. 波特率设 **1000000**
3. 加一段自测：发一帧、等回调、打印收到的 ID

### 预期

```
[I][CAN ] can1 ready @1000000 (mode=loopback)
[I][CAN ] loopback ok: id=0x123 dlc=8
```

### 没成功怎么办

| 现象 | 病因 |
|---|---|
| `start failed` | CubeMX 里 CAN 没 Enable，或时钟没配（CAN 在 APB1） |
| 能启动但收不到自己发的帧 | 滤波器配错 —— **`filter_mask = 0` 才是全收**，不是 `filter_id = 0` |
| 波特率对但一上真总线就丢帧 | 位时序采样点偏了（用 `bsp_can_calc_timing` 复核，目标 87.5%） |

> 环回阶段**不需要收发器和终端电阻**。真接总线时：CANH/CANL 之间必须有 **120Ω 终端电阻**。

---

## 阶段 4 · 换芯片（C8T6）（30 分钟）

### 做什么

1. CubeMX 新建 `STM32F103C8Tx` 工程，按 `Docs/04` §六 配（**TIM4 做时基**）
2. 工程里加入 `bsp_port_f103c8.c`，移除 `bsp_port_f103ze.c`
3. 编译烧录

### 预期

```
[I][APP ] boot, board=F103C8, uart=115200
[I][TICK] tick ready, board=F103C8
...
[I][APP ] alive 1 s, rx=0
```

### 判定（同时也是要求 5 的证据）

```bash
git diff --stat      # 应当只显示 2 个文件：bsp_port_f103c8.c 与工程配置
```

**把这条命令的输出截图** —— 视频里要用。

---

## 阶段 5 · 记录（每次上机都做）

| 日期 | 阶段 | 结果 | 用时 | 卡在哪 / 怎么解决 |
|---|---|---|---|---|
| | 0 烧录 | | | |
| | 1 串口 | | | |
| | 2 I2C | | | |
| | 3 CAN 环回 | | | |
| | 4 C8T6 | | | |

> 这张表攒满之后，`06-test-report.md` 的「实测记录」一节直接从这里搬。
> **原始数据比漂亮的结论值钱。**

---

## 通用排错顺序（背下来）

1. **线**（占比最高）→ 换线、量通断
2. **供电**（LED 亮不亮、电压够不够）
3. **配置**（CubeMX 里勾没勾、时钟树对不对）
4. **代码**（最后才怀疑这里）

> 你在车那边踩过的坑——PA0 烧了、三根线接错、CN2 和 E3B 抢一个脚——
> **全都是第 1 类**。先查线，能省半宿。
