# 提交包自检（可执行版的 Docs/09）
#
# 目的：把"提交前必查"从一张手写清单变成一条命令。
#       截止日前跑一次，红的就是还欠的东西。
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_submission.ps1
# 退出码：0 = 可以提交；非 0 = 还有 N 项没完成

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")
Set-Location $root

$script:fail = 0
$script:warn = 0

function Ok([string]$msg) {
    Write-Host ("  [OK]   {0}" -f $msg) -ForegroundColor Green
}
function Bad([string]$msg) {
    Write-Host ("  [欠]   {0}" -f $msg) -ForegroundColor Red
    $script:fail++
}
function Warn([string]$msg) {
    Write-Host ("  [注意] {0}" -f $msg) -ForegroundColor Yellow
    $script:warn++
}

Write-Host "=== 提交包自检 ===" -ForegroundColor Cyan

# ---------- 1. Git 仓库 ----------
Write-Host "`n[1] Git 仓库" -ForegroundColor Cyan
if (-not (Test-Path (Join-Path $root ".git"))) {
    Bad "不是 git 仓库（缺 .git）"
} else {
    Ok "git 仓库存在"

    $commitCount = 0
    $logOut = @(git log --oneline 2>$null)
    if ($LASTEXITCODE -eq 0) { $commitCount = $logOut.Count }

    if ($commitCount -ge 20) {
        Ok ("提交数 {0} 条（要求 >= 20）" -f $commitCount)
    } else {
        Bad ("提交数 {0} 条，要求 >= 20 —— 评审要看过程，不是只看最终版" -f $commitCount)
    }

    $dirty = @(git status --porcelain 2>$null)
    if ($dirty.Count -eq 0) {
        Ok "工作区干净（无未提交改动）"
    } else {
        Bad ("工作区有 {0} 处未提交改动" -f $dirty.Count)
    }

    $remote = @(git remote 2>$null)
    if ($remote.Count -gt 0) {
        Ok "已配置远端（记得再确认仓库可公开访问）"
    } else {
        Bad "没有配置远端仓库（评审拿不到链接）"
    }
}

# ---------- 2. 有没有误提交编译产物 ----------
Write-Host "`n[2] 仓库洁净度" -ForegroundColor Cyan
$tracked = @(git ls-files 2>$null)
$artifacts = @($tracked | Where-Object { $_ -match '\.(hex|axf|o|map|bin|exe|dll)$' })
if ($artifacts.Count -gt 0) {
    Bad ("已提交编译产物 {0} 个，例：{1}" -f $artifacts.Count, $artifacts[0])
} else {
    Ok "没有误提交的编译产物（*.hex / *.axf / *.o / *.map / *.exe）"
}

$big = @($tracked | Where-Object { $_ -match '\.(mp4|avi|zip|rar|7z)$' })
if ($big.Count -gt 0) { Warn ("仓库内有 {0} 个大文件，注意别超平台限制" -f $big.Count) }

# ---------- 3. 文档 ----------
Write-Host "`n[3] 开发文档" -ForegroundColor Cyan
$docs = @(Get-ChildItem (Join-Path $root "Docs") -Filter *.md -File -ErrorAction SilentlyContinue)
if ($docs.Count -ge 10) { Ok ("Docs/*.md 共 {0} 份" -f $docs.Count) }
else { Bad ("Docs/*.md 只有 {0} 份，期望 >= 10" -f $docs.Count) }

$mustHave = @("01-architecture.md", "02-directory.md", "03-interfaces.md", "04-porting.md", "05-task-design.md")
foreach ($m in $mustHave) {
    if (Test-Path (Join-Path $root "Docs\$m")) { Ok ("有 $m") }
    else { Bad ("缺 Docs/$m") }
}

# ---------- 4. AI Session 记录 ----------
Write-Host "`n[4] AI Session 记录" -ForegroundColor Cyan
$sessions = @(Get-ChildItem (Join-Path $root "Docs\ai-sessions") -Filter "*.md" -File -ErrorAction SilentlyContinue |
              Where-Object { $_.Name -ne "README.md" })
if ($sessions.Count -ge 2) { Ok ("{0} 份 Session 记录" -f $sessions.Count) }
else { Bad ("只有 {0} 份，期望 >= 2" -f $sessions.Count) }

# ---------- 5. 演示视频 ----------
Write-Host "`n[5] 演示视频" -ForegroundColor Cyan
$videoDir = Join-Path $root "Docs\video"
$videos = @()
if (Test-Path $videoDir) {
    $videos = @(Get-ChildItem $videoDir -File -ErrorAction SilentlyContinue |
                Where-Object { $_.Extension -match '^\.(mp4|mov|mkv)$' })
}
if ($videos.Count -eq 0) {
    Bad "Docs/video/ 下没有演示视频（题目要求提交视频）"
} else {
    $v = $videos[0]
    $mb = [math]::Round($v.Length / 1MB, 1)
    Ok ("找到视频 {0}（{1} MB）" -f $v.Name, $mb)
    if ($mb -gt 200) { Warn "视频超过 200MB，考虑压缩" }
}

# ---------- 6. 自动化检查 ----------
Write-Host "`n[6] 自动化检查" -ForegroundColor Cyan
$checks = @(
    @{ name = "脚本自检";   script = "check_scripts.ps1" },
    @{ name = "单元测试";   script = "build.ps1" },
    @{ name = "语法体检";   script = "check_drivers.ps1" },
    @{ name = "分层红线";   script = "check_layering.ps1" },
    @{ name = "文档完整性"; script = "check_docs.ps1" },
    @{ name = "文档链接";   script = "check_links.ps1" },
    @{ name = "接口实现";   script = "check_api_impl.ps1" },
    @{ name = "工程完整性"; script = "check_projects.ps1" },
    @{ name = "克隆自包含"; script = "check_clone.ps1" }
)

foreach ($c in $checks) {
    $sp = Join-Path $here $c.script
    if (-not (Test-Path $sp)) {
        Bad ("缺检查脚本 {0}" -f $c.script)
        continue
    }
    if ($c.script -eq "build.ps1") { $env:PATH = "D:\w64devkit\bin;" + $env:PATH }
    & $sp *> $null
    if ($LASTEXITCODE -eq 0) { Ok ("{0} 通过" -f $c.name) }
    else { Bad ("{0} 未通过（单独跑一次看详情）" -f $c.name) }
}

# ---------- 汇总 ----------
Write-Host "`n=== 汇总 ===" -ForegroundColor Cyan
if ($script:fail -eq 0) {
    Write-Host ("  可以提交。注意提示 {0} 条。" -f $script:warn) -ForegroundColor Green
    exit 0
} else {
    Write-Host ("  还欠 {0} 项，注意 {1} 条。" -f $script:fail, $script:warn) -ForegroundColor Red
    exit 1
}
