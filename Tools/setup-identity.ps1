# 一步修好提交身份（并补上第二条提交）
#
# 背景：手敲 `git config user.email "你的邮箱"` 时，很容易把占位符原样敲进去，
#       第一次提交就发生了这件事，作者变成了 沈奕辰 <你的邮箱>。
#
# 这个脚本会：校验邮箱 → 写配置 → 改写第一条提交的作者 → 提交后续改动 → 打印结果。
#
# 用法：
#   powershell -ExecutionPolicy Bypass -File .\setup-identity.ps1
#   powershell -ExecutionPolicy Bypass -File .\setup-identity.ps1 -Email "a@b.com"
#   powershell -ExecutionPolicy Bypass -File .\setup-identity.ps1 -Email "a@b.com" -DryRun   # 只看不动
#   powershell -ExecutionPolicy Bypass -File .\setup-identity.ps1 -Email "a@b.com" -Yes      # 不问直接做
#   powershell -ExecutionPolicy Bypass -File .\setup-identity.ps1 -RepoPath D:\tmp\copy -Email "a@b.com" -Yes
#
# 教训（写在代码里，免得再犯）：
#   曾经拿"真仓库里的这份脚本"去临时目录测，脚本按自身位置推导根目录，
#   结果改的是真仓库。所以现在有 -RepoPath，测试必须显式指向副本。

param(
    [string]$Email,
    [string]$Name,
    [string]$RepoPath,
    [switch]$DryRun,
    [switch]$Yes
)

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

if ($RepoPath) {
    $root = (Resolve-Path $RepoPath).Path
} else {
    $root = (Resolve-Path (Join-Path $here "..")).Path
}

if (-not (Test-Path (Join-Path $root ".git"))) {
    Write-Host ("  [失败] {0} 不是 git 仓库" -f $root) -ForegroundColor Red
    exit 1
}
Set-Location $root

Write-Host "=== 提交身份修复 ===" -ForegroundColor Cyan
Write-Host ("仓库: {0}" -f $root)

if (-not $Name) {
    $cur = git config user.name 2>$null
    if ($cur) { $Name = $cur } else { $Name = Read-Host "输入你的名字（将显示为提交作者）" }
}

if (-not $Email) {
    $Email = Read-Host "输入你的邮箱（建议用代码托管平台的注册邮箱）"
}

$badWords = '你的邮箱', '你的真实邮箱', 'example', 'xxx@', 'test@', '邮箱'
foreach ($w in $badWords) {
    if ($Email -like "*$w*") {
        Write-Host ("  [拒绝] {0} 看起来是占位符，请填真实邮箱" -f $Email) -ForegroundColor Red
        exit 1
    }
}

if ($Email -notmatch '^[^@\s]+@[^@\s]+\.[A-Za-z]{2,}$') {
    Write-Host ("  [拒绝] {0} 不像邮箱（要形如 name@domain.com）" -f $Email) -ForegroundColor Red
    exit 1
}

Write-Host ("  名字: {0}" -f $Name)
Write-Host ("  邮箱: {0}" -f $Email)

git rev-parse --verify HEAD *> $null
if ($LASTEXITCODE -ne 0) {
    Write-Host "  [失败] 仓库还没有任何提交，先做一次普通 commit 再跑本脚本" -ForegroundColor Red
    exit 1
}

$commitCount = [int](git rev-list --count HEAD)
Write-Host ("`n  现有提交数: {0}" -f $commitCount)

$remotes = @(git remote 2>$null)
if ($remotes.Count -gt 0) {
    Write-Host "  [注意] 已配置远端；若该提交已推送，改写作者会导致历史不一致" -ForegroundColor Yellow
}

Write-Host "`n将执行：" -ForegroundColor Cyan
Write-Host ('  git config --global user.name  "{0}"' -f $Name)
Write-Host ('  git config --global user.email "{0}"' -f $Email)
Write-Host '  git commit --amend --reset-author --no-edit'
Write-Host '  git add -A'
Write-Host '  git commit -m "test: add clone self-containment check and doc link checker"'

if ($DryRun) {
    Write-Host "`n[DryRun] 只预览，没有改动任何东西。" -ForegroundColor Yellow
    exit 0
}

if (-not $Yes) {
    try {
        $ans = Read-Host "`n继续？(y/N)"
    } catch {
        Write-Host "  [中止] 当前环境不支持交互输入，请加 -Yes 重跑。" -ForegroundColor Red
        exit 1
    }
    if ($ans -ne "y" -and $ans -ne "Y") {
        Write-Host "  已取消，未做任何修改。" -ForegroundColor Yellow
        exit 0
    }
}

Write-Host "`n[1/4] 写入 git 配置..." -ForegroundColor Cyan
git config --global user.name  $Name
git config --global user.email $Email

Write-Host "[2/4] 改写第一条提交的作者..." -ForegroundColor Cyan
git commit --amend --reset-author --no-edit *> $null
if ($LASTEXITCODE -ne 0) {
    Write-Host "  [失败] amend 没成功，先手动 git status 看状态" -ForegroundColor Red
    exit 1
}

Write-Host "[3/4] 提交后续改动..." -ForegroundColor Cyan
git add -A
if ((git diff --cached --name-only | Measure-Object -Line).Lines -gt 0) {
    git commit -m "test: add clone self-containment check and doc link checker" *> $null
    if ($LASTEXITCODE -ne 0) {
        Write-Host "  [注意] 第二条提交没成功，不影响身份修复" -ForegroundColor Yellow
    }
} else {
    Write-Host "  （没有待提交的改动，跳过）" -ForegroundColor DarkGray
}

Write-Host "[4/4] 结果：" -ForegroundColor Cyan
git log --pretty=format:"  %h | %an <%ae> | %s" 2>$null
Write-Host ""

$authorEmail = git log -1 --pretty=format:"%ae" 2>$null
if ($authorEmail -eq $Email) {
    Write-Host ("`n  [通过] 作者邮箱已是真实地址：{0}" -f $authorEmail) -ForegroundColor Green
    Write-Host "  下一步：建远端仓库并 push（见 Docs/09 第二节）"
    exit 0
} else {
    Write-Host ("`n  [失败] 作者仍是 {0}，请检查" -f $authorEmail) -ForegroundColor Red
    exit 1
}
