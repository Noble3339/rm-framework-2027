# 文档完整性检查
#
# 目的：接口文档最容易"代码加了函数、文档忘了写"。
#       这个脚本把 BSP/Interface/*.h 里的函数名全抽出来，
#       逐个检查是否出现在 Docs/03-interfaces.md 里。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_docs.ps1
# 退出码：0 = 齐全，非 0 = 有漏

$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")

$ifaceDir = Join-Path $root "BSP\Interface"
$docPath  = Join-Path $root "Docs\03-interfaces.md"

if (-not (Test-Path $docPath)) {
    Write-Host "  [失败] 找不到 Docs/03-interfaces.md" -ForegroundColor Red
    exit 1
}

# 1. 头文件里所有"后面紧跟左括号"的 bsp_ 名字 —— 去注释后再找，避免误判
$hdrText = ""
Get-ChildItem -Path $ifaceDir -File | Where-Object { $_.Extension -eq ".h" } | ForEach-Object {
    $raw = Get-Content $_.FullName -Raw -Encoding UTF8
    $stripped = [regex]::Replace($raw, '(?s)/\*.*?\*/', ' ')
    $hdrText += $stripped + "`n"
}

$hdrFns = [regex]::Matches($hdrText, '\b(bsp_[a-z0-9_]+)\s*\(') |
          ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique

$docText = Get-Content $docPath -Raw -Encoding UTF8
$docFns  = [regex]::Matches($docText, '\b(bsp_[a-z0-9_]+)') |
           ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique

$missing = @($hdrFns | Where-Object { $docFns -notcontains $_ })

Write-Host ("  头文件导出函数: {0} 个" -f $hdrFns.Count)
if ($missing.Count -gt 0) {
    foreach ($m in $missing) {
        Write-Host ("  [漏写] {0}" -f $m) -ForegroundColor Red
    }
    Write-Host ("  [失败] {0} 个函数未出现在 Docs/03-interfaces.md" -f $missing.Count) -ForegroundColor Red
    exit 1
}

Write-Host ("  [通过] 全部 {0} 个函数都已在文档中" -f $hdrFns.Count) -ForegroundColor Green
exit 0
