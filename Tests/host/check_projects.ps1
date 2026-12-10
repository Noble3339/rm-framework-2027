# Keil 工程完整性检查
#
# 目的：`.uvprojx` 里记录的是**相对路径**。只要有人移动了文件、或者提交时漏了文件，
#       Keil 打开时就会报 "Cannot read project file" 或编译时报找不到源文件。
#
#       这类问题在"我本机好好的"情况下完全发现不了 —— 直到别人 clone 下来。
#
# 检查内容：
#   1. 每个 Projects/*/MDK-ARM/*.uvprojx 能被解析（XML 合法）
#   2. 文件头没有 UTF-8 BOM（Keil 会拒绝带 BOM 的工程文件）
#   3. 工程里引用的每个 FilePath 在磁盘上真实存在
#   4. 没有把编译产物（*.hex / *.axf / *.map / *.o）提交进来
#
# 用法：powershell -ExecutionPolicy Bypass -File .\check_projects.ps1
# 退出码：0 = 全部正常；非 0 = 有问题

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")

$projDir = Join-Path $root "Projects"
if (-not (Test-Path $projDir)) {
    Write-Host "  [跳过] 没有 Projects 目录" -ForegroundColor Yellow
    exit 0
}

$uvFiles = @(Get-ChildItem $projDir -Recurse -Filter *.uvprojx -File -ErrorAction SilentlyContinue)
if ($uvFiles.Count -eq 0) {
    Write-Host "  [跳过] 没有找到 .uvprojx" -ForegroundColor Yellow
    exit 0
}

$bad = 0
foreach ($uv in $uvFiles) {
    $rel = $uv.FullName.Replace("$root\", "")
    Write-Host ("--- {0}" -f $rel)

    # 1) BOM 检查
    $bytes = [System.IO.File]::ReadAllBytes($uv.FullName)
    if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
        Write-Host "    [失败] 文件头有 UTF-8 BOM（Keil 会拒绝打开）" -ForegroundColor Red
        $bad++
        continue
    }

    # 2) XML 解析
    try {
        [xml]$x = Get-Content $uv.FullName -Raw -Encoding UTF8
    } catch {
        Write-Host "    [失败] XML 解析失败：$($_.Exception.Message)" -ForegroundColor Red
        $bad++
        continue
    }

    # 3) 引用的文件是否存在
    $baseDir = $uv.DirectoryName
    $total = 0
    $missing = @()
    foreach ($g in $x.Project.Targets.Target.Groups.Group) {
        foreach ($f in $g.Files.File) {
            $total++
            $p = ($f.FilePath -replace '/', '\')
            if (-not (Test-Path (Join-Path $baseDir $p))) {
                $missing += ("{0} :: {1}" -f $g.GroupName, $f.FileName)
            }
        }
    }
    if ($missing.Count -gt 0) {
        foreach ($m in $missing) { Write-Host ("    [缺失] {0}" -f $m) -ForegroundColor Red }
        Write-Host ("    [失败] {0}/{1} 个引用文件不存在" -f $missing.Count, $total) -ForegroundColor Red
        $bad++
    } else {
        Write-Host ("    [OK] {0} 个引用文件全部存在" -f $total) -ForegroundColor Green
    }
}

# 4) 有没有把编译产物提交进来
$tracked = @(git -C $root ls-files 2>$null)
$artifacts = @($tracked | Where-Object { $_ -match '\.(hex|axf|map|lst|crf|d)$' -and $_ -match '^Projects/' })
if ($artifacts.Count -gt 0) {
    foreach ($a in $artifacts) { Write-Host ("  [产物] {0}" -f $a) -ForegroundColor Red }
    $bad++
} else {
    Write-Host "  [OK] Projects 下没有提交编译产物" -ForegroundColor Green
}

if ($bad -gt 0) {
    Write-Host ("  [失败] {0} 处问题" -f $bad) -ForegroundColor Red
    exit 1
}

Write-Host "  [通过] 所有 Keil 工程可解析且引用完整" -ForegroundColor Green
exit 0
