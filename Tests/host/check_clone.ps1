# 仓库自包含性检查（"评审 clone 下来能不能跑"）
#
# 目的：本机能跑不等于仓库能跑。
#       比如某个文件忘了提交、或者测试依赖仓库外的路径，
#       自己机器上一切正常，别人 clone 下来就崩。
#
# 做法：把仓库 clone 到临时目录，在那里跑单元测试 / 分层 / 文档 / 链接四道检查。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_clone.ps1
# 退出码：0 = clone 后可独立运行；非 0 = 有依赖漏在仓库外

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")
$tmp  = Join-Path $env:TEMP ("rm-clone-check-" + [guid]::NewGuid().ToString("N").Substring(0,8))

Write-Host "=== 仓库自包含性检查 ===" -ForegroundColor Cyan

# 未提交的仓库 clone 不出东西，先提醒
$hasCommit = $true
git -C $root rev-parse --verify HEAD *> $null
if ($LASTEXITCODE -ne 0) { $hasCommit = $false }

if (-not $hasCommit) {
    Write-Host "  [跳过] 仓库还没有任何 commit，无法 clone 验证" -ForegroundColor Yellow
    exit 1
}

git clone --quiet $root $tmp 2>&1 | Out-Null
if (-not (Test-Path $tmp)) {
    Write-Host "  [失败] clone 失败" -ForegroundColor Red
    exit 1
}

try {
    $files = Get-ChildItem $tmp -Recurse -File | Where-Object { $_.FullName -notmatch '\\\.git\\' }
    $exes  = @($files | Where-Object { $_.Extension -eq '.exe' })
    Write-Host ("  clone 出 {0} 个文件" -f $files.Count)
    if ($exes.Count -gt 0) {
        Write-Host ("  [失败] clone 里有 {0} 个 .exe 被提交了" -f $exes.Count) -ForegroundColor Red
        exit 1
    }

    $checks = @(
        @{ name = "单元测试"; script = "build.ps1" },
        @{ name = "分层红线"; script = "check_layering.ps1" },
        @{ name = "文档完整性"; script = "check_docs.ps1" },
        @{ name = "文档链接"; script = "check_links.ps1" }
    )

    $fail = 0
    foreach ($c in $checks) {
        $sp = Join-Path $tmp ("Tests\host\" + $c.script)
        if (-not (Test-Path $sp)) {
            Write-Host ("  [失败] clone 里缺 {0}" -f $c.script) -ForegroundColor Red
            $fail++
            continue
        }
        Push-Location (Join-Path $tmp "Tests\host")
        & $sp *> $null
        $code = $LASTEXITCODE
        Pop-Location
        if ($code -eq 0) { Write-Host ("  [OK] {0}" -f $c.name) -ForegroundColor Green }
        else { Write-Host ("  [失败] {0} 在 clone 里跑不通（退出码 {1}）" -f $c.name, $code) -ForegroundColor Red; $fail++ }
    }

    if ($fail -eq 0) { Write-Host "  [通过] 任何人 clone 下来都能直接跑" -ForegroundColor Green; exit 0 }
    else { Write-Host ("  [失败] {0} 项不通过" -f $fail) -ForegroundColor Red; exit 1 }
}
finally {
    Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
