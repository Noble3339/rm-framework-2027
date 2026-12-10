# 03 · 接口说明

> 对应考核要求 3（每外设 ≥2 种方式 + 适用场景）与要求 4（统一错误码与日志，不允许静默失败）。

---

## 一、总原则

1. **所有可能失败的操作都返回 `bsp_err_e`**。没有返回值的函数只允许两类：纯计算、以及明确文档化的"尽力而为"。
2. **初始化失败必须让上层知道**：`init()` 返回错误码，`app_main` 检查并打日志。
3. **超时必须给参数**，不许在底层写死 `100`。
4. **一次调用只做一件事**，不做"发送并等待回复"这种复合语义。

---

## 二、统一错误码 `BSP/Interface/bsp_err.h`

```c
#ifndef BSP_ERR_H
#define BSP_ERR_H

typedef enum {
    BSP_OK          =  0,   /* 成功 */
    BSP_ERR_PARAM   = -1,   /* 参数非法：空指针、长度越界、通道号不存在 */
    BSP_ERR_STATE   = -2,   /* 状态错误：未 init 就调用、重复 init */
    BSP_ERR_TIMEOUT = -3,   /* 超时：等不到总线/设备响应 */
    BSP_ERR_BUSY    = -4,   /* 忙：上一次传输还没结束（IT/DMA 场景） */
    BSP_ERR_IO      = -5,   /* 底层失败：HAL 返回 != HAL_OK */
    BSP_ERR_CRC     = -6,   /* 校验失败：收到的数据不可信 */
    BSP_ERR_NOMEM   = -7,   /* 缓冲区不足 */
    BSP_ERR_NODEV   = -8    /* 设备无应答：地址没人回 ACK */
} bsp_err_e;

const char *bsp_err_str(bsp_err_e e);   /* 日志用，永不返回 NULL */

#endif
```

**使用示例**

```c
bsp_err_e ret = bsp_uart_init(&cfg);
if (ret != BSP_OK) {
    log_err("uart init failed: %s", bsp_err_str(ret));
    return ret;                 /* 不许吞掉错误 */
}
```

---

## 三、日志接口 `BSP/Interface/bsp_log.h`

```c
typedef enum { LOG_LVL_ERR, LOG_LVL_WARN, LOG_LVL_INFO, LOG_LVL_DBG } log_lvl_e;

/* 每个 .c 顶部定义 TAG，日志会带出来 */
#define LOG_TAG "UART"

#define log_err(fmt, ...)  bsp_log_output(LOG_LVL_ERR,  LOG_TAG, fmt, ##__VA_ARGS__)
#define log_warn(fmt, ...) bsp_log_output(LOG_LVL_WARN, LOG_TAG, fmt, ##__VA_ARGS__)
#define log_info(fmt, ...) bsp_log_output(LOG_LVL_INFO, LOG_TAG, fmt, ##__VA_ARGS__)
#define log_dbg(fmt, ...)  bsp_log_output(LOG_LVL_DBG,  LOG_TAG, fmt, ##__VA_ARGS__)

void bsp_log_set_level(log_lvl_e lvl);
void bsp_log_output(log_lvl_e lvl, const char *tag, const char *fmt, ...);
```

**输出格式约定**

```
[E][UART] init failed: timeout      ← [级别][模块] 内容
[I][CAN ] id=0x201 angle=1024
```

- 级别：`E` `W` `I` `D` 单字母，省串口带宽
- 模块名固定 4 字符宽，方便看
- **不要在中断里调用 `log_*`**（阻塞发送 + 重入风险）

---

## 四、外设接口命名规则（三态）

| 后缀 | 含义 | 阻塞？ | 适用场景 |
|---|---|---|---|
| 无后缀 | **阻塞**（polling / blocking） | 是 | 初始化、低频调试、上电自检 |
| `_it` | **中断**（interrupt） | 否，回调通知 | 中等速率、想让 CPU 干别的 |
| `_dma` | **DMA** | 否，回调通知 | 高速率、大数据块、实时性要求高 |

**同一能力的三个函数必须签名一致**，只是后缀不同：

```c
bsp_err_e bsp_uart_send    (uint8_t port, const uint8_t *buf, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_uart_send_it (uint8_t port, const uint8_t *buf, uint16_t len);
bsp_err_e bsp_uart_send_dma(uint8_t port, const uint8_t *buf, uint16_t len);
```

> `_it` / `_dma` 版本**没有超时参数**——超时由"发送完成回调"或上层状态机判断。

---

## 五、本次考核要落地的"两种方式"清单

| 外设 | 方式 A | 方式 B | 附加（加分） | 状态 |
|---|---|---|---|---|
| **UART** | 阻塞发送/接收 | **中断接收（环形缓冲）** | DMA 发送 | ✅ 三种全做 |
| **I2C** | 阻塞读写 | **DMA 读** | 总线扫描 | ✅ 两种 |
| **CAN** | 阻塞发送 | **中断收帧（过滤器 + 回调）** | 环回模式 | ✅ 两种 |

### 各方式的适用场景（写进文档，考核给分点）

| 场景 | 选哪种 | 为什么 |
|---|---|---|
| 初始化自检、读 WHO_AM_I | **阻塞** | 只做几微秒，代码简单、可读性最好 |
| 日志打印 | **DMA 优先，忙时回退阻塞** | 不占 CPU；回退是为了不丢"出错"那条 |
| 命令接收 | **中断 + 环形缓冲** | 字节随时到达，任务侧必须非阻塞 |
| 电机反馈 | **中断收帧** | 硬件 FIFO 只有 3 槽，堵住就丢帧 |
| IMU 周期采样 | **DMA 读** | 不能占住 2ms 控制周期 |

---

## 六、回调注册方式（避免全局函数名冲突）

```c
typedef void (*bsp_uart_rx_cb_t)(uint8_t port, const uint8_t *data, uint16_t len);

bsp_err_e bsp_uart_register_rx_cb(uint8_t port, bsp_uart_rx_cb_t cb);
```

**为什么不用 `HAL_UART_RxCpltCallback` 一个全局函数？**
因为那只有一个入口，所有串口挤在一起，将来加第二个串口就要写 `if (huart == ...)`。**注册回调 = 解耦**。

---

## 七、自查表（每写一个模块对一遍）

- [ ] 所有 API 返回 `bsp_err_e`？
- [ ] 空指针 / 越界参数检查了？
- [ ] 失败路径有 `log_err` 且带错误码字符串？
- [ ] 阻塞函数都有 `to_ms` 参数？
- [ ] `it` / `dma` 版本在忙时返回 `BSP_ERR_BUSY`？
- [ ] 头文件不 include 任何 `stm32f1xx_hal.h`？（**Interface 层硬规矩**）

---

## 八、代码索引（头文件 ↔ 实现 ↔ 测试）

| 接口 | 实现 | 单元测试 |
|---|---|---|
| `bsp_err.h` | `bsp_err.c`（纯逻辑） | `test_bsp_err` |
| `bsp_log.h` | `bsp_log.c`（纯逻辑）+ `bsp_log_uart.c`（绑串口） | `test_bsp_log` |
| `bsp_tick.h` | `bsp_tick.c`（纯逻辑）+ `bsp_tick_f1.c`（定时器） | `test_bsp_tick` |
| `bsp_ringbuf.h` | `bsp_ringbuf.c`（纯逻辑） | `test_bsp_ringbuf` |
| `bsp_can_timing.h` | `bsp_can_timing.c`（纯逻辑） | `test_bsp_can_timing` |
| `bsp_uart.h` | `bsp_uart_f1.c` | —（需硬件） |
| `bsp_i2c.h` | `bsp_i2c_f1.c` | —（需硬件） |
| `bsp_can.h` | `bsp_can_f1.c` | —（需硬件） |
| `mod_motor_proto.h` | `mod_motor_proto.c`（纯逻辑） | ✅ `test_mod_motor_proto` |
| `mod_motor.h` | `mod_motor.c`（走 bsp_can） | —（依赖总线） |
| `mod_mpu6050.h` | `mod_mpu6050.c`（走 bsp_i2c） | —（依赖硬件） |

> **能测的都拆到 Interface 层了**：错误码、日志、时基、环形缓冲、CAN 位时序，
> 加上后来拆出的电机协议、指示灯，**共 7 套件**在 PC 上跑。
> （套件数会随开发增长，**以 `Tests/host/build.ps1` 的实际输出为准**。）
> 剩下三个（UART/I2C/CAN 驱动）只能在真机上验，用 HAL 桩做语法体检兜底。

---

## 九、公共 API 一览（2026-12-07 与代码逐条对齐）

> 本节是**接口说明的正本**：函数签名直接从 `BSP/Interface/*.h` 抄下来，不是凭记忆写的。
> 「上下文」列说明能不能在中断里调，「阻塞」列说明会不会占住 CPU。

### 9.1 `bsp_err` —— 错误码

| 函数 | 上下文 | 阻塞 | 说明 |
|---|---|---|---|
| `const char *bsp_err_str(bsp_err_e e)` | 任意 | 否 | 错误码转字符串，**永不返回 NULL** |
| `int bsp_err_is_ok(bsp_err_e e)` | 任意 | 否 | 等价于 `e == BSP_OK` |

### 9.2 `bsp_log` —— 日志

| 函数 / 宏 | 上下文 | 阻塞 | 说明 |
|---|---|---|---|
| `bsp_log_init(sink, lvl)` | 初始化期 | 否 | 注册输出目标与默认级别 |
| `bsp_log_set_sink / set_level / get_level` | 任意 | 否 | 动态调整 |
| `bsp_log_output(lvl, tag, fmt, ...)` | **任务上下文** | 视 sink | 主入口 |
| `bsp_log_voutput(lvl, tag, fmt, va_list)` | 任务 | 视 sink | 给包装函数转发用（C 里 `...` 不能直接转发） |
| `log_err / log_warn / log_info / log_dbg` | 任务 | 视 sink | 宏，自动带上 `LOG_TAG` |

> ⚠️ **禁止在中断里调用**：内部用静态缓冲，不可重入；且 sink 可能是阻塞发送。

### 9.3 `bsp_tick` —— 1ms 时基

| 函数 | 上下文 | 阻塞 | 说明 |
|---|---|---|---|
| `bsp_tick_init()` | 初始化期 | 否 | 启动时基定时器（ZET6: TIM6 / **C8T6: TIM4**） |
| `bsp_tick_ms()` | 任意 | 否 | 当前毫秒数 |
| `bsp_tick_inc()` | **中断** | 否 | 由定时器更新中断调用 |
| `bsp_tick_is_due(deadline)` | 任意 | 否 | 到期判定，**自动处理 32 位回绕** |
| `bsp_tick_delay_ms(ms)` | 初始化期 | **是** | 依赖中断在跑；任务里别用 |

### 9.4 `bsp_ringbuf` —— 环形缓冲

| 函数 | 上下文 | 说明 |
|---|---|---|
| `bsp_ringbuf_init(rb, mem, size)` | 初始化期 | `size` 必须是 2 的幂，否则返回 `BSP_ERR_PARAM` |
| `bsp_ringbuf_count / free` | 任意 | 已存 / 剩余 |
| `bsp_ringbuf_put / get` | 生产者 / 消费者分侧 | 返回**实际**搬运字节数 |
| `bsp_ringbuf_putc / getc` | 同上 | 单字节 |
| `bsp_ringbuf_flush` | 消费者侧 | 丢弃未读 |

> 单生产者单消费者**免锁**；`head`/`tail` 是 32 位单调计数，容量不浪费一格。

### 9.5 `bsp_uart` —— 串口（三种方式）

| 函数 | 阻塞 | 说明 |
|---|---|---|
| `bsp_uart_init / deinit` | 否 | 只绑定 CubeMX 句柄，不重配硬件 |
| `bsp_uart_send(port, buf, len, to_ms)` | **是** | `HAL_BUSY` 映射为 `BSP_ERR_BUSY` |
| `bsp_uart_send_it` / `send_dma` | 否 | 忙时返回 `BSP_ERR_BUSY` |
| `bsp_uart_recv(..., to_ms)` / `recv_it` | 是 / 否 | 固定长度接收 |
| `bsp_uart_rx_start(port)` | 否 | 启动逐字节中断接收 → 环形缓冲 |
| `bsp_uart_rx_avail / rx_read` | 否 | **任务侧非阻塞取用** |
| `bsp_uart_register_rx_cb / tx_cb` | 否 | 注册回调，取代全局 HAL 回调 |
| `bsp_uart_tx_busy` | 否 | 查询发送是否在进行 |

### 9.6 `bsp_i2c`

| 函数 | 阻塞 | 说明 |
|---|---|---|
| `bsp_i2c_init / deinit` | 否 | — |
| `bsp_i2c_write_reg / read_reg` | **是** | 带超时；无应答返回 `BSP_ERR_NODEV` |
| `bsp_i2c_read_reg_dma(..., cb)` | 否 | 完成后回调 |
| `bsp_i2c_scan(bus, addrs, max, found, to_ms)` | **是** | 扫 0x08~0x77，**上电自检第一步** |

### 9.7 `bsp_can`

| 函数 | 阻塞 | 说明 |
|---|---|---|
| `bsp_can_init(bus, cfg)` | 否 | 配滤波器 + 启动 + 开接收中断 |
| `bsp_can_send(..., to_ms)` | **是**（等空闲邮箱） | 三态错误映射 |
| `bsp_can_send_it` | 否 | 无空闲邮箱返回 `BSP_ERR_BUSY` |
| `bsp_can_register_rx_cb` | 否 | 中断里调用；**回调内只许入队** |
| `bsp_can_set_loopback(bus, en)` | 否 | 环回模式：**没有收发器也能验软件链路** |

### 9.8 `bsp_can_timing` —— 位时序计算（纯函数）

| 函数 | 说明 |
|---|---|
| `bsp_can_calc_timing(pclk_hz, baud, out)` | 返回预分频 / BS1 / BS2 / 采样点 / 误差；单测覆盖 3 时钟 × 4 波特率 |

### 9.9 `bsp_gpio` —— 用**逻辑引脚名**

| 函数 | 说明 |
|---|---|
| `bsp_gpio_init()` | 校验 port 表映射是否齐全（方向仍由 CubeMX 配） |
| `bsp_gpio_write(pin, level)` | `level=1` 恒表示"有效"（自动处理低电平点亮的 LED） |
| `bsp_gpio_read(pin)` | 返回 1 = 有效（按键按下 / LED 亮） |
| `bsp_gpio_toggle(pin)` | 翻转 |

逻辑引脚：`BSP_PIN_LED0 / LED1 / KEY0 / KEY1`。

> 单元测试：`test_bsp_gpio`（16 项断言，用假 HAL 验证 active_low 反相、
> 越界引脚与未映射引脚的错误返回、read 的有效性语义）。
> **这层最容易出的错就是"低电平点亮"被写反，而写反了灯会常亮或常灭，真机上极难判断。**
**业务代码永远不出现 `GPIOB` / `GPIO_PIN_5`** —— 这是移植只改 port 表的前提。

### 9.10 统计

| 层 | 公共函数 |
|---|---|
| Interface（`bsp_*`） | 约 52 个 |
| Modules（`mod_*`） | 电机 5 + MPU6050 4 + LED 4 |

> 全部遵循：**返回 `bsp_err_e`**（除纯查询与纯算术）、**阻塞必带超时**、**失败必打日志**。

### 9.11 完整函数清单（**由脚本从头文件生成，保证不漏**）

> 上面 9.1–9.9 是分组讲解；这里是机器生成的完整名单，用于自查「有没有漏写文档」。

**bsp_can.h**（6）

```c
bsp_err_e bsp_can_init(uint8_t bus, const bsp_can_cfg_t *cfg);
bsp_err_e bsp_can_deinit(uint8_t bus);
bsp_err_e bsp_can_send (uint8_t bus, const bsp_can_msg_t *msg, uint32_t to_ms);
bsp_err_e bsp_can_send_it(uint8_t bus, const bsp_can_msg_t *msg);
bsp_err_e bsp_can_register_rx_cb(uint8_t bus, bsp_can_rx_cb_t cb);
bsp_err_e bsp_can_set_loopback(uint8_t bus, int enable);
```

**bsp_can_timing.h**（1）

```c
bsp_err_e bsp_can_calc_timing(uint32_t pclk_hz, uint32_t target_baud, bsp_can_timing_t *out);
```

**bsp_err.h**（1）

```c
int bsp_err_is_ok(bsp_err_e e);
```

**bsp_gpio.h**（4）

```c
bsp_err_e bsp_gpio_init(void);
bsp_err_e bsp_gpio_write(bsp_pin_e pin, int level);
int bsp_gpio_read(bsp_pin_e pin);
bsp_err_e bsp_gpio_toggle(bsp_pin_e pin);
```

**bsp_i2c.h**（6）

```c
bsp_err_e bsp_i2c_init(uint8_t bus, const bsp_i2c_cfg_t *cfg);
bsp_err_e bsp_i2c_deinit(uint8_t bus);
bsp_err_e bsp_i2c_write_reg(uint8_t bus, uint8_t dev_addr, uint8_t reg, const uint8_t *data, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_i2c_read_reg (uint8_t bus, uint8_t dev_addr, uint8_t reg, uint8_t *buf, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_i2c_read_reg_dma(uint8_t bus, uint8_t dev_addr, uint8_t reg, uint8_t *buf, uint16_t len, bsp_i2c_done_cb_t cb);
bsp_err_e bsp_i2c_scan(uint8_t bus, uint8_t *addrs, uint8_t max, uint8_t *found, uint32_t to_ms);
```

**bsp_log.h**（6）

```c
void bsp_log_init(bsp_log_sink_t sink, log_lvl_e lvl);
void bsp_log_set_sink(bsp_log_sink_t sink);
void bsp_log_set_level(log_lvl_e lvl);
log_lvl_e bsp_log_get_level(void);
void bsp_log_output(log_lvl_e lvl, const char *tag, const char *fmt, ...);
void bsp_log_voutput(log_lvl_e lvl, const char *tag, const char *fmt, va_list ap);
```

**bsp_ringbuf.h**（8）

```c
bsp_err_e bsp_ringbuf_init(bsp_ringbuf_t *rb, uint8_t *mem, uint16_t size);
uint16_t bsp_ringbuf_count(const bsp_ringbuf_t *rb);
uint16_t bsp_ringbuf_free(const bsp_ringbuf_t *rb);
uint16_t bsp_ringbuf_put(bsp_ringbuf_t *rb, const uint8_t *data, uint16_t len);
uint16_t bsp_ringbuf_get(bsp_ringbuf_t *rb, uint8_t *data, uint16_t len);
int bsp_ringbuf_putc(bsp_ringbuf_t *rb, uint8_t c);
int bsp_ringbuf_getc(bsp_ringbuf_t *rb, uint8_t *c);
void bsp_ringbuf_flush(bsp_ringbuf_t *rb);
```

**bsp_tick.h**（5）

```c
bsp_err_e bsp_tick_init(void);
uint32_t bsp_tick_ms(void);
void bsp_tick_inc(void);
int bsp_tick_is_due(uint32_t deadline);
void bsp_tick_delay_ms(uint32_t ms);
```

**bsp_uart.h**（13）

```c
bsp_err_e bsp_uart_init(uint8_t port, const bsp_uart_cfg_t *cfg);
bsp_err_e bsp_uart_deinit(uint8_t port);
bsp_err_e bsp_uart_send (uint8_t port, const uint8_t *buf, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_uart_send_it (uint8_t port, const uint8_t *buf, uint16_t len);
bsp_err_e bsp_uart_send_dma(uint8_t port, const uint8_t *buf, uint16_t len);
bsp_err_e bsp_uart_recv (uint8_t port, uint8_t *buf, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_uart_recv_it (uint8_t port, uint8_t *buf, uint16_t len);
bsp_err_e bsp_uart_rx_start(uint8_t port);
uint16_t bsp_uart_rx_avail(uint8_t port);
uint16_t bsp_uart_rx_read (uint8_t port, uint8_t *buf, uint16_t len);
bsp_err_e bsp_uart_register_rx_cb(uint8_t port, bsp_uart_rx_cb_t cb);
bsp_err_e bsp_uart_register_tx_cb(uint8_t port, bsp_uart_tx_cb_t cb);
int bsp_uart_tx_busy(uint8_t port);
```

