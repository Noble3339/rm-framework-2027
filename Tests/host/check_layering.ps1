# 架构红线自动检查
#
# 规则（见 Docs/01-architecture.md）：
#   BSP/Interface/ 下**不允许**出现任何硬件相关的东西 ——
#   包括 HAL 头文件、HAL 调用、引脚号、外设句柄、定时器编号。
#
# 为什么要自动检查：
#   这条规则靠人眼 review 一定会漏。注释里提到 HAL 是允许的，
#   所以必须先剥掉注释再匹配，否则全是假警报。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_layering.ps1

$ErrorActionPreference = "Stop"
$here   = Split-Path -Parent $MyInvocation.MyCommand.Path
$iface  = Join-Path $here "..\..\BSP\Interface"

# 剥掉注释后再匹配，避免"注释里提到 HAL"被误判
function Strip-Comments([string]$text) {
    $text = [regex]::Replace($text, '(?s)/\*.*?\*/', ' ')   # /* ... */
    $text = [regex]::Replace($text, '//[^\r\n]*', ' ')      # // ...
    return $text
}

$forbidden = @(
    @{ pat = 'stm32f1xx_hal';  why = 'HAL 头文件'          },
    @{ pat = '\bHAL_[A-Za-z_]+'; why = 'HAL 函数/宏'        },
    @{ pat = '\bGPIO_PIN_\d+'; why = '引脚号'               },
    @{ pat = '\bGPIO[A-I]\b';  why = 'GPIO 端口'            },
    @{ pat = '\bTIM\d+\b';     why = '定时器编号'           },
    @{ pat = '\bhuart\d*\b';   why = 'UART 句柄'            },
    @{ pat = '\bhtim\d*\b';    why = '定时器句柄'           }
)

$files = @(Get-ChildItem -Path $iface -File | Where-Object { $_.Extension -eq ".c" -or $_.Extension -eq ".h" })
if ($files.Count -eq 0) {
    Write-Host "Interface 目录为空，跳过。" -ForegroundColor Yellow
    exit 0
}

$violations = 0
foreach ($f in $files) {
    $code = Strip-Comments (Get-Content $f.FullName -Raw)
    foreach ($rule in $forbidden) {
        $m = [regex]::Matches($code, $rule.pat)
        if ($m.Count -gt 0) {
            Write-Host ("  [违反] {0}: 出现 {1}（{2} 处）" -f $f.Name, $rule.why, $m.Count) -ForegroundColor Red
            foreach ($x in $m) {
                Write-Host ("         命中: {0}" -f $x.Value) -ForegroundColor DarkRed
            }
            $violations++
        }
    }
}

Write-Host ""
if ($violations -eq 0) {
    Write-Host ("  [通过] {0} 个文件，Interface 层零硬件依赖。" -f $files.Count) -ForegroundColor Green
    exit 0
} else {
    Write-Host ("  [失败] 共 {0} 处违反分层规则。" -f $violations) -ForegroundColor Red
    exit 1
}
