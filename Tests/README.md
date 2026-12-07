# Tests · 测试

这里放**能在 PC 上跑**的测试。目的很直接：

> 错误码、日志、协议解析这些最底层的公用件，**正确性不该等到板子到手才验证**。
> 用宿主编译器几秒钟就能测完，还能进 CI。

---

## 目录

```
Tests/
└── host/
    ├── build.ps1              编译 + 运行全部单元测试
    ├── check_layering.ps1     架构红线检查（Interface 层不许碰 HAL）
    ├── check_drivers.ps1      驱动语法体检（用最小 HAL 桩做 -fsyntax-only）
    ├── stubs/main.h           测试用 HAL 桩（不是真 HAL！只够编过语法）
    ├── test_bsp_err.c         bsp_err 测试
    ├── test_bsp_log.c         bsp_log 测试
    ├── test_bsp_tick.c        bsp_tick 测试（含 32 位回绕）
    ├── test_bsp_ringbuf.c     环形缓冲测试（满/空、回绕、不覆盖）
    └── *.exe                  编译产物（已被 .gitignore 忽略）
```

---

## 怎么跑

```powershell
cd Tests\host
powershell -ExecutionPolicy Bypass -File .\build.ps1         # 单元测试
powershell -ExecutionPolicy Bypass -File .\check_layering.ps1 # 分层检查
```

**退出码 0 = 通过**，非 0 = 有失败项。将来接 CI 就用退出码判断。

> ⚠️ `check_layering.ps1` 存的是 **UTF-8 with BOM**。
> 用记事本/编辑器另存时别去掉 BOM，否则 Windows PowerShell 5.1 会按 ANSI 读，中文乱码后脚本直接解析失败。

---

## 为什么要能在 PC 上编译

这是**分层设计带来的副产物**：

- `BSP/Interface/*.c` 不许 include HAL → 自然就能用 gcc 编译
- `bsp_log` 的输出目标是一个**函数指针 sink** → PC 上换成"写内存"就能断言输出内容

**如果哪天某个 Interface 文件编不过 gcc，说明它偷偷耦合了硬件** —— 这本身就是一次架构检查。

---

## 测试覆盖了什么

| 测试 | 覆盖点 |
|---|---|
| `test_bsp_err` | 9 个错误码都能转字符串、字符串互不重复、未知值不返回 NULL、`is_ok` 语义 |
| `test_bsp_log` | 格式 `[级别][模块] 内容\r\n`、级别过滤、printf 风格参数、**超长消息截断不越界且仍以换行结尾**、空 sink / 空 tag 不崩 |
| `check_layering` | Interface 层零 HAL / 零引脚号 / 零定时器编号 |

---

## 已发现的问题

见 [../Docs/06-test-report.md](../Docs/06-test-report.md)。
`bsp_log.c` 的截断缺陷就是被 `test_bsp_log` 抓出来的。
