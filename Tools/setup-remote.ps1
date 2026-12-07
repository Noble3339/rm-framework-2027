# 配置远端并首次推送
#
# 目的：`git remote add` + `git push -u` 这两步的报错（认证、分支名、权限）
#       对第一次用 Git 的人很不友好。这个脚本把常见错误翻译成人话。
#
# 用法：
#   powershell -ExecutionPolicy Bypass -File .\setup-remote.ps1
#   powershell -ExecutionPolicy Bypass -File .\setup-remote.ps1 -Url "https://gitee.com/名字/rm-framework-2027.git"
#   ... -DryRun        只看将执行什么
#   ... -Force         已存在同名远端时覆盖
#   ... -RepoPath D:\tmp\copy   作用于副本（测试用）

param(
    [string]$Url,
    [string]$RepoPath,
    [string]$RemoteName = "origin",
    [string]$Branch = "master",
    [switch]$Force,
    [switch]$DryRun
)

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path

if ($RepoPath) { $root = (Resolve-Path $RepoPath).Path }
else           { $root = (Resolve-Path (Join-Path $here "..")).Path }

if (-not (Test-Path (Join-Path $root ".git"))) {
    Write-Host ("  [失败] {0} 不是 git 仓库" -f $root) -ForegroundColor Red
    exit 1
}
Set-Location $root

Write-Host "=== 配置远端并推送 ===" -ForegroundColor Cyan
Write-Host ("仓库: {0}" -f $root)

# ---------- 1. 前置检查 ----------
git rev-parse --verify HEAD *> $null
if ($LASTEXITCODE -ne 0) {
    Write-Host "  [失败] 仓库里还没有提交，先 commit 再推" -ForegroundColor Red
    exit 1
}

$commitCount = [int](git rev-list --count HEAD)
Write-Host ("  本地提交数: {0}" -f $commitCount)

$clean = ((git status --porcelain | Measure-Object -Line).Lines -eq 0)
if ($clean) { Write-Host "  工作区: 干净" -ForegroundColor Green }
else        { Write-Host "  工作区: 有未提交改动（可以推，但这些改动不会上去）" -ForegroundColor Yellow }

$existing = @(git remote 2>$null)
if ($existing -contains $RemoteName -and -not $Force) {
    Write-Host ("  [失败] 已存在远端 '{0}'。要改地址请加 -Force" -f $RemoteName) -ForegroundColor Red
    Write-Host ("         当前: {0}" -f (git remote get-url $RemoteName 2>$null))
    exit 1
}

# ---------- 2. 要 URL ----------
if (-not $Url) { $Url = Read-Host "粘贴仓库地址（https://gitee.com/... 或 git@github.com:...）" }
$Url = $Url.Trim()

if ($Url -notmatch '^(https?://|git@|ssh://|file://|[A-Za-z]:[\\/])') {
    Write-Host ("  [拒绝] {0} 不像仓库地址（应以 http(s):// 或 git@ 开头）" -f $Url) -ForegroundColor Red
    Write-Host "         例：https://gitee.com/yourname/rm-framework-2027.git"
    exit 1
}
Write-Host ("  远端地址: {0}" -f $Url)

# ---------- 3. 预览 ----------
Write-Host "`n将执行：" -ForegroundColor Cyan
if ($existing -contains $RemoteName) { Write-Host ('  git remote set-url {0} "{1}"' -f $RemoteName, $Url) }
else                                  { Write-Host ('  git remote add {0} "{1}"' -f $RemoteName, $Url) }
Write-Host ('  git push -u {0} {1}' -f $RemoteName, $Branch)

if ($DryRun) {
    Write-Host "`n[DryRun] 只预览，没有改动。" -ForegroundColor Yellow
    exit 0
}

# ---------- 4. 执行 ----------
if ($existing -contains $RemoteName) {
    git remote set-url $RemoteName $Url
} else {
    git remote add $RemoteName $Url
}
Write-Host "`n[1/2] 远端已配置" -ForegroundColor Cyan

Write-Host "[2/2] 推送中（可能需要输入账号 / 访问令牌）..." -ForegroundColor Cyan
$pushOut = git push -u $RemoteName $Branch 2>&1
$pushCode = $LASTEXITCODE
$pushOut | ForEach-Object { "    " + $_ }

if ($pushCode -ne 0) {
    Write-Host "`n  [失败] 推送没成功。对照下面的表，" -ForegroundColor Red
    Write-Host "         Authentication failed / 403  → 密码不对。GitHub 要用 Personal Access Token 当密码，Gitee 用账号密码或令牌"
    Write-Host "         repository not found / 404      → 仓库地址错，或远端仓库还没创建"
    Write-Host "         src refspec master does not match any → 本地分支名不是 master（用 git branch 看，再用 -Branch 指定）"
    Write-Host "         large files / exceeds limit     → 仓库里有大文件（视频别提交，见 Docs/video/README.md）"
    exit 1
}

# ---------- 5. 验证 ----------
Write-Host "`n=== 验证远端是否真的有这条分支 ===" -ForegroundColor Cyan
$ls = git ls-remote --heads $RemoteName 2>&1
if ($LASTEXITCODE -eq 0 -and ($ls -match $Branch)) {
    Write-Host ("  [通过] 远端已有 {0} 分支" -f $Branch) -ForegroundColor Green
    ($ls | Select-Object -First 3) | ForEach-Object { "    " + $_ }
    Write-Host "`n  别忘了：开一个**无痕窗口**点一次仓库链接，确认别人能打开。" -ForegroundColor Yellow
    exit 0
} else {
    Write-Host "  [注意] 推送命令返回成功，但没在远端看到该分支，请手动确认" -ForegroundColor Yellow
    exit 1
}
