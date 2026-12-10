# 驱动层"语法体检"
#
# 目的：Driver 层要 include HAL，没法在 PC 上真跑。
#       但可以拿一个**最小 HAL 桩**做 -fsyntax-only，
#       秒级抓出拼写错误、参数类型错、漏 include。
#
# ⚠️ 边界：桩只验证语法与类型，**不验证 HAL 真实行为**。
#         真机编译（Keil + STM32F1 HAL）不能省，两者互补。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_drivers.ps1

$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")

$inc = @(
    "-I", (Join-Path $here "stubs"),
    "-I", (Join-Path $root "BSP\Interface"),
    "-I", (Join-Path $root "BSP\Driver\port"),
    "-I", (Join-Path $root "BSP\Driver\stm32f1xx"),
    "-I", (Join-Path $root "Modules")          # app_tasks.c 要 include mod_led.h
)
$flags = @("-std=gnu99", "-Wall", "-Wextra", "-fsyntax-only") + $inc

$files = @(
    "BSP\Driver\stm32f1xx\bsp_tick_f1.c",
    "BSP\Driver\stm32f1xx\bsp_uart_f1.c",
    "BSP\Driver\stm32f1xx\bsp_i2c_f1.c",
    "BSP\Driver\stm32f1xx\bsp_log_uart.c",
    "BSP\Driver\stm32f1xx\bsp_can_f1.c",
    "BSP\Driver\stm32f1xx\bsp_gpio_f1.c",
    "BSP\Driver\stm32f1xx\bsp_hal_callback.c",
    "BSP\Driver\port\bsp_port_f103ze.c",
    "BSP\Driver\port\bsp_port_f103c8.c",
    "Applications\app_main.c",
    "Modules\mod_motor.c",
    "Modules\mod_mpu6050.c",
    "Modules\mod_led.c",
    "Applications\app_tasks.c"
)

Set-Location $root
$bad = 0
foreach ($f in $files) {
    Write-Host "--- $f" -ForegroundColor DarkGray
    & gcc @($flags + $f)
    if ($LASTEXITCODE -ne 0) {
        Write-Host "    [失败] $f" -ForegroundColor Red
        $bad++
    }
}

Write-Host ""
if ($bad -eq 0) {
    Write-Host ("  [通过] {0} 个驱动文件语法体检通过（HAL 桩）" -f $files.Count) -ForegroundColor Green
    exit 0
} else {
    Write-Host ("  [失败] {0} 个文件有错误" -f $bad) -ForegroundColor Red
    exit 1
}
