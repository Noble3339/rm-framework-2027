# Tests · 测试与自动检查

这里放**能在 PC 上跑**的东西。理由很直接：

> 错误码、日志、协议解析这些最底层的公用件，**正确性不该等到板子到手才验证。**
> 用宿主编译器几秒钟就能测完，还能进 CI。

---

## 一、目录

```
Tests/
└── host/
    ├── 单元测试（7 个，纯逻辑）
    │   ├── test_bsp_err.c           错误码
    │   ├── test_bsp_log.c           日志格式 / 级别 / 截断
    │   ├── test_bsp_tick.c          时基 + 32 位回绕
    │   ├── test_bsp_ringbuf.c       环形缓冲（满/空、回绕、不覆盖）
    │   ├── test_bsp_can_timing.c    CAN 位时序（3 时钟 × 4 波特率）
    │   ├── test_mod_motor_proto.c   大疆电调协议（大端、限幅、13 位角度）
    │   └── test_mod_led.c           指示灯状态机（用假 GPIO）
    │
    ├── 自动检查（8 个脚本）
    │   ├── build.ps1                编译 + 运行全部单元测试
    │   ├── check_scripts.ps1        脚本自检：所有 .ps1 必须能被解析
    │   ├── check_drivers.ps1        驱动/任务层语法体检（HAL + FreeRTOS 桩）
    │   ├── check_layering.ps1       架构红线：Interface 层不许碰硬件
    │   ├── check_docs.ps1           文档完整性：头文件函数都在文档里
    │   ├── check_links.ps1          文档相对链接无死链
    │   ├── check_api_impl.ps1       接口声明 ↔ 实现（防 undefined symbol）
    │   ├── check_clone.ps1          仓库自包含（clone 后还能跑）
    │   └── check_submission.ps1     提交包自检（汇总以上 + 提交数/远端/视频）
    │
    ├── stubs/                       测试桩（不是真库！）
    │   ├── main.h                   HAL 最小桩
    │   ├── FreeRTOS.h / task.h / queue.h / semphr.h
    │
    └── *.exe                        编译产物（已被 .gitignore 忽略）
```

---

## 二、怎么跑

```powershell
cd Tests\host

# 全部单元测试
powershell -ExecutionPolicy Bypass -File .\build.ps1

# 七道检查（各自独立，互不依赖）
powershell -ExecutionPolicy Bypass -File .\check_drivers.ps1
powershell -ExecutionPolicy Bypass -File .\check_layering.ps1
powershell -ExecutionPolicy Bypass -File .\check_docs.ps1
powershell -ExecutionPolicy Bypass -File .\check_links.ps1
powershell -ExecutionPolicy Bypass -File .\check_api_impl.ps1
powershell -ExecutionPolicy Bypass -File .\check_clone.ps1

# 一条命令看还差什么
powershell -ExecutionPolicy Bypass -File .\check_submission.ps1
```

**退出码 0 = 通过，非 0 = 有失败项。** 接 CI 就用退出码。

> ⚠️ 脚本存的是 **UTF-8 with BOM**。用编辑器另存时别去掉 BOM，
> 否则 Windows PowerShell 5.1 会按 ANSI 读，中文乱码后直接解析失败。

---

## 三、每道检查能证明什么

| 检查 | 能证明 | 不能证明 |
|---|---|---|
| `build.ps1` | 纯逻辑正确（错误码、日志、时基、缓冲、时序、协议、灯） | 硬件行为 |
| `check_drivers.ps1` | 驱动层**编译级**正确（类型、签名、漏 include） | HAL 真实行为、链接 |
| `check_layering.ps1` | 分层真的没塌（Interface 零硬件依赖） | 上层是否乱调 |
| `check_docs.ps1` | 文档没漏函数 | 文档写得对不对 |
| `check_links.ps1` | 文档互相引用可达 | 内容质量 |
| `check_api_impl.ps1` | 声明的函数都有实现 | 实现是否**正确** |
| `check_clone.ps1` | 仓库自包含（评审 clone 下来能跑） | 硬件 |

> **这些检查一条都不替代真机验证。** 它们的价值是把"低级错误的发现成本"从分钟级压到秒级。

---

## 四、为什么这些东西能在 PC 上跑

这是**分层设计带来的副产物**：

- `BSP/Interface/*.c` 不许 include HAL → 自然能用 gcc 编译
- `bsp_log` 的输出目标是一个**函数指针 sink** → PC 上换成"写内存"就能断言输出
- `mod_led` 只依赖 `bsp_gpio` 的接口 → 测试里自己实现假 GPIO 就能验状态机

**如果哪天某个 Interface 文件编不过 gcc，说明它偷偷耦合了硬件** —— 这本身就是一次架构检查。

---

## 五、桩的边界（必须说清楚）

`stubs/` 下的 `main.h` 和 `FreeRTOS.h` **只够编过语法**，不是真库：

- 不验证 HAL 的外设行为
- 不验证 FreeRTOS 的调度、优先级、栈溢出
- 不验证链接（Keil 全量链接才能发现的问题，靠 `check_api_impl.ps1` 部分覆盖）

**真机编译（Keil + STM32F1 HAL）不能省。** 两者互补，不是替代关系。

---

## 六、已发现的问题

见 [../Docs/06-test-report.md](../Docs/06-test-report.md)，共 7 条记录、十几处缺陷。

几个由这些工具抓出来的典型：

- `test_bsp_log` → 日志超长时丢 CRLF（串口两行粘连）
- `test_bsp_ringbuf` → 环形缓冲满/空不可区分（写满后数据消失）
- `test_bsp_can_timing` → 波特率误差 0、采样点却跑到 92.8%
- `check_drivers` → `BSP_UART_1u` 拼写错误、漏 include
- `check_api_impl` → 早期版本的正则误报（声明与定义判定），后来改成括号配对
