# 在 PC 上编译并运行 Interface 层的单元测试
# 用法：powershell -ExecutionPolicy Bypass -File .\build.ps1
#
# 为什么要在 PC 上测：
#   考核要求"不允许静默失败"，而错误码/日志/时基是最底层的公用件。
#   它们的正确性不应该等到板子到手才验证 —— 用宿主编译器几秒钟就能测完。

$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$inc  = Join-Path $here "..\..\BSP\Interface"
$src  = Join-Path $here "..\..\BSP\Interface"

$cc    = "gcc"
$flags = @("-std=gnu99", "-Wall", "-Wextra", "-O1", "-I", $inc)

Write-Host "=== 编译 ===" -ForegroundColor Cyan

# def = 该测试额外的编译宏
$targets = @(
    @{ name = "test_bsp_err";  def = @();                  srcs = @("test_bsp_err.c",  (Join-Path $src "bsp_err.c"))  },
    @{ name = "test_bsp_log";  def = @();                  srcs = @("test_bsp_log.c",  (Join-Path $src "bsp_log.c"))  },
    @{ name = "test_bsp_tick"; def = @("-DBSP_HOST_TEST"); srcs = @("test_bsp_tick.c", (Join-Path $src "bsp_tick.c")) }
    @{ name = "test_bsp_ringbuf"; def = @();                srcs = @("test_bsp_ringbuf.c", (Join-Path $src "bsp_ringbuf.c")) }
    @{ name = "test_bsp_can_timing"; def = @();            srcs = @("test_bsp_can_timing.c", (Join-Path $src "bsp_can_timing.c")) }
    @{ name = "test_mod_motor_proto"; def = @("-I", (Join-Path $here "..\..\Modules")); srcs = @("test_mod_motor_proto.c", (Join-Path $here "..\..\Modules\mod_motor_proto.c")) }
    @{ name = "test_mod_led"; def = @("-I", (Join-Path $here "..\..\Modules")); srcs = @("test_mod_led.c", (Join-Path $here "..\..\Modules\mod_led.c")) }
    @{ name = "test_bsp_gpio"; def = @("-I", (Join-Path $here "stubs"), "-I", (Join-Path $here "..\..\BSP\Driver\port"));
       srcs = @("test_bsp_gpio.c", (Join-Path $here "..\..\BSP\Driver\stm32f1xx\bsp_gpio_f1.c"), (Join-Path $src "bsp_log.c")) }
)

$failed = 0
Push-Location $here
try {
    foreach ($t in $targets) {
        $exe = "$($t.name).exe"
        $cargs = $flags + $t.def + $t.srcs + @("-o", $exe)
        Write-Host ("  $cc {0}" -f ($cargs -join ' '))
        & $cc @cargs
        if ($LASTEXITCODE -ne 0) {
            Write-Host "  编译失败：$($t.name)" -ForegroundColor Red
            $failed++
        }
    }

    if ($failed -eq 0) {
        Write-Host "`n=== 运行 ===" -ForegroundColor Cyan
        foreach ($t in $targets) {
            $exe = Join-Path $here "$($t.name).exe"
            & $exe
            if ($LASTEXITCODE -ne 0) { $failed++ }
            Write-Host ""
        }
    }
}
finally {
    Pop-Location
}

if ($failed -eq 0) {
    Write-Host "=== 全部测试通过 ===" -ForegroundColor Green
    exit 0
} else {
    Write-Host "=== 有 $failed 项失败 ===" -ForegroundColor Red
    exit 1
}
