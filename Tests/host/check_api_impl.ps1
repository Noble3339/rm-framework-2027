# 接口声明 ↔ 实现 一致性检查
#
# 目的：头文件里声明了、但没有任何 .c 实现它 —— 这种问题在本机不会暴露
#       （PC 单元测试只链接它用到的那几个函数），
#       一到 Keil 里全量链接就报 "undefined symbol"。
#
# 判定方法（比正则逐行更可靠）：
#   找到 `函数名(` → 用括号配对找到对应的 `)` → 跳过空白 →
#   如果下一个字符是 `{`，这就是**定义**；如果是 `;` 或别的，就是声明/调用。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_api_impl.ps1
# 退出码：0 = 全部有实现；非 0 = 有声明但没实现

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")

function Get-Stripped([string]$path) {
    $t = Get-Content $path -Raw -Encoding UTF8
    $t = [regex]::Replace($t, '(?s)/\*.*?\*/', ' ')
    $t = [regex]::Replace($t, '//[^\r\n]*', ' ')
    return $t
}

function Test-HasDefinition([string]$text, [string]$name) {
    foreach ($m in [regex]::Matches($text, '\b' + [regex]::Escape($name) + '\s*\(')) {
        $i = $m.Index + $m.Length
        $depth = 1
        $n = $text.Length
        while ($i -lt $n -and $depth -gt 0) {
            $ch = $text[$i]
            if ($ch -eq '(') { $depth++ }
            elseif ($ch -eq ')') { $depth-- }
            $i++
        }
        if ($depth -ne 0) { continue }
        while ($i -lt $n -and [char]::IsWhiteSpace($text[$i])) { $i++ }
        if ($i -lt $n -and $text[$i] -eq '{') { return $true }
    }
    return $false
}

$declared = @()
Get-ChildItem -Path (Join-Path $root "BSP\Interface") -File | Where-Object { $_.Extension -eq ".h" } | ForEach-Object {
    $txt = Get-Stripped $_.FullName
    $ms = [regex]::Matches($txt, '(?m)^\s*(?:bsp_err_e|int|void|uint\d+_t|const\s+char\s*\*)\s*\*?\s*([a-zA-Z_]\w*)\s*\(')
    foreach ($m in $ms) { $declared += $m.Groups[1].Value }
}
$declared = $declared | Sort-Object -Unique

$srcFiles = @()
$srcFiles += Get-ChildItem -Path (Join-Path $root "BSP\Interface") -File | Where-Object { $_.Extension -eq ".c" }
$srcFiles += Get-ChildItem -Path (Join-Path $root "BSP\Driver") -Recurse -File | Where-Object { $_.Extension -eq ".c" }
$srcFiles += Get-ChildItem -Path (Join-Path $root "Modules") -File | Where-Object { $_.Extension -eq ".c" }

$allSrc = ($srcFiles | ForEach-Object { Get-Stripped $_.FullName }) -join "`n"

$missing = @()
foreach ($fn in $declared) {
    if (-not (Test-HasDefinition $allSrc $fn)) { $missing += $fn }
}

Write-Host ("  接口声明函数: {0} 个" -f $declared.Count)
Write-Host ("  扫描源文件  : {0} 个" -f $srcFiles.Count)

if ($missing.Count -gt 0) {
    foreach ($m in $missing) { Write-Host ("  [缺实现] {0}" -f $m) -ForegroundColor Red }
    Write-Host ("  [失败] {0} 个函数只有声明没有实现（Keil 全量链接会报 undefined symbol）" -f $missing.Count) -ForegroundColor Red
    exit 1
}

Write-Host "  [通过] 所有声明的函数都有实现" -ForegroundColor Green
exit 0
