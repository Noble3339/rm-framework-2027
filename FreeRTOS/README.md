# FreeRTOS 内核（裁剪入库）

> 这个目录是**第三方源码**，不是我们写的。入库是为了让评审 `clone` 下来就能编译，
> 不需要另外去官网下载、也不需要装 Keil Pack。

## 来源（可核对）

| 项 | 值 |
|---|---|
| 仓库 | <https://github.com/FreeRTOS/FreeRTOS-Kernel> |
| 版本 | **V10.5.1** |
| commit | `def7d2df2b0506d3d249334974f51e427c17a41c` |
| 许可证 | MIT（见 `LICENSE.md`） |
| 获取方式 | `git clone --depth 1 --branch V10.5.1` |
| 入库日期 | 2026-12-10 |

## 保留了哪些、砍了哪些

```
tasks.c  list.c  queue.c  timers.c          ← 内核核心
include/*.h                                  ← 全部头文件（未删，避免漏宏）
portable/GCC/ARM_CM3/port.c, portmacro.h     ← Cortex-M3 移植层（ARMCLANG 用 GCC 版本）
portable/MemMang/heap_4.c                    ← 带碎片合并的堆
LICENSE.md                                   ← MIT 原文，必须保留
```

**砍掉的**：其他 40 多个处理器的移植层、`stream_buffer.c` / `event_groups.c` /
`croutine.c`（本工程不用，加了只增加编译时间）、`examples/`、`test/`。

> 为什么 Cortex-M3 的移植层用 `GCC/` 而不是 `RVDS/`：
> 本机 Keil 是 **ARMCLANG V6.24（AC6）**。AC6 已经不支持 RVDS 那套 `__asm void` 语法，
> FreeRTOS 官方在 `portable/ARMClang/Use-the-GCC-ports.txt` 里明确写了：
> **AC6 直接用 GCC 移植层**。所以这不算"绕路"，是官方指定路径。

## 改过的文件

**内核文件一个字节都没改。** 所有针对本工程的配置都在
`Projects/freertos/FreeRTOSConfig.h`（那是我们的文件），
这样将来升级内核只需要替换本目录，不会丢配置。
