# 文档链接检查
#
# 目的：提交给评审的文档里，指向别的文档的相对链接必须都能打开。
#       死链属于"看着不专业"的细节，改起来却只要一分钟。
#
# 检查范围：仓库内所有 .md（跳过 fenced code block 与 http(s) 链接）
# 用法：powershell -ExecutionPolicy Bypass -File .\check_links.ps1
# 退出码：0 = 全部可达；非 0 = 有死链

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path (Join-Path $here "..\..")

$mdFiles = Get-ChildItem -Path $root -Recurse -Filter *.md -File |
           Where-Object { $_.FullName -notmatch '\\\.git\\' }

$total = 0
$broken = @()

foreach ($f in $mdFiles) {
    $text = Get-Content $f.FullName -Raw -Encoding UTF8

    # 去掉 ``` 围起来的代码块，避免把示例里的 [x](y) 当链接
    $text = [regex]::Replace($text, '(?s)```.*?```', ' ')

    $matches = [regex]::Matches($text, '\[[^\]]*\]\(([^)]+)\)')
    foreach ($m in $matches) {
        $target = $m.Groups[1].Value.Trim()

        # 跳过外链、锚点、空
        if ($target -match '^(https?:|mailto:|#)') { continue }
        if ($target -eq '') { continue }

        # 去掉可能的锚点尾巴与标题
        $target = ($target -split '#')[0]
        if ($target -eq '') { continue }

        $total++
        $full = Join-Path $f.DirectoryName $target
        if (-not (Test-Path $full)) {
            $rel = $f.FullName.Replace("$root\", "")
            $broken += [pscustomobject]@{ File = $rel; Target = $target }
        }
    }
}

Write-Host ("  扫描 {0} 个 Markdown，检查 {1} 条相对链接" -f $mdFiles.Count, $total)

if ($broken.Count -gt 0) {
    foreach ($b in $broken) {
        Write-Host ("  [死链] {0}  ->  {1}" -f $b.File, $b.Target) -ForegroundColor Red
    }
    Write-Host ("  [失败] {0} 条死链" -f $broken.Count) -ForegroundColor Red
    exit 1
}

Write-Host "  [通过] 所有相对链接可达" -ForegroundColor Green
exit 0
