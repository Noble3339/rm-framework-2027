# 脚本自检：所有 .ps1 必须能被 PowerShell 解析
#
# 为什么需要这道检查（真实教训）：
#   改 check_submission.ps1 时用字符串替换插了一行，把换行写成了字面量 `r`n
#   → 整个脚本语法错误、无法运行。
#   而"其他检查"都正常，所以没人发现，还被我提交进了仓库。
#
#   结论：**检查器本身也必须被检查。**
#
# 做法：用 PowerShell 自己的 Parser 解析每个脚本（不执行），有错就报。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_scripts.ps1
# 退出码：0 = 全部可解析；非 0 = 有脚本语法错误

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")

$scripts = @()
$scripts += Get-ChildItem -Path $here -Filter *.ps1 -File -ErrorAction SilentlyContinue
$scripts += Get-ChildItem -Path (Join-Path $root "Tools") -Filter *.ps1 -File -ErrorAction SilentlyContinue

$bad = 0
foreach ($s in $scripts) {
    $errs = $null
    [System.Management.Automation.Language.Parser]::ParseFile($s.FullName, [ref]$null, [ref]$errs) | Out-Null
    if ($errs -and $errs.Count -gt 0) {
        Write-Host ("  [语法错误] {0}" -f $s.Name) -ForegroundColor Red
        $errs | Select-Object -First 3 | ForEach-Object {
            Write-Host ("      行 {0}: {1}" -f $_.Extent.StartLineNumber, $_.Message) -ForegroundColor DarkRed
        }
        $bad++
    }
}

Write-Host ("  检查脚本数: {0}" -f $scripts.Count)

if ($bad -gt 0) {
    Write-Host ("  [失败] {0} 个脚本无法解析" -f $bad) -ForegroundColor Red
    exit 1
}

Write-Host "  [通过] 所有脚本语法正确" -ForegroundColor Green
exit 0
