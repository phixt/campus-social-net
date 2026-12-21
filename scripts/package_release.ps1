<#
.SYNOPSIS
    一键构建并打包校园社交网络系统 Windows x64 独立免安装测试包（Pre-Release / Release）。

.DESCRIPTION
    完成以下流程：
    1. 使用 MSVC + Qt 6 以 Release 模式构建 social_gui / social_cli / social_bench 并运行 CTest；
    2. 组装独立绿色目录：三件套 exe + windeployqt Qt6 依赖 + MSVC CRT DLL + data/ + 测试说明；
    3. 在剥离 Qt 路径的干净环境中执行脱环境自测（GUI 离屏启动 + CLI 校验 + Bench 双规模验证）；
    4. 压缩生成可直接分发给同学测试的 .zip 包并打印 SHA-256。

.EXAMPLE
    .\scripts\package_release.ps1
    .\scripts\package_release.ps1 -Version v0.1.0-pre
#>

[CmdletBinding()]
param(
    [string]$Version = "v0.1.0-pre",
    [string]$QtDir = "C:/Qt/6.8.3/msvc2022_64",
    [string]$BuildDir = "cmake-build-msvc",
    [string]$OutDir = "dist",
    [switch]$SkipBuild,
    [switch]$SkipBenchSmoke
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$BuildPath = Join-Path $RepoRoot $BuildDir
$OutPath = Join-Path $RepoRoot $OutDir
$PkgName = "campus-social-net-$Version-win64"
$StageDir = Join-Path $OutPath $PkgName
$ZipPath = Join-Path $OutPath "$PkgName.zip"

function Find-ToolPath {
    param([string[]]$Candidates, [string]$FallbackCmd)
    foreach ($p in $Candidates) {
        if ($p -and (Test-Path $p)) {
            return (Resolve-Path $p).Path
        }
    }
    $cmd = Get-Command $FallbackCmd -ErrorAction SilentlyContinue
    if ($cmd) {
        return $cmd.Source
    }
    return $null
}

$CMakeExe = Find-ToolPath @(
    "C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe",
    "C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe",
    "C:/Program Files/CMake/bin/cmake.exe"
) "cmake"

$CTestExe = Find-ToolPath @(
    "C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe",
    "C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe",
    "C:/Program Files/CMake/bin/ctest.exe"
) "ctest"

$WinDeployQt = Join-Path $QtDir "bin/windeployqt.exe"
if (-not (Test-Path $WinDeployQt)) {
    throw "未找到 windeployqt.exe：$WinDeployQt（请通过 -QtDir 指定 Qt6 MSVC 目录）"
}

Write-Host "==> [1/5] 构建 Release 目标并运行单元测试" -ForegroundColor Cyan
if (-not $SkipBuild) {
    if (-not $CMakeExe) {
        throw "未找到 cmake.exe，请安装 CMake 或使用 Visual Studio 自带 CMake。"
    }
    if (-not (Test-Path (Join-Path $BuildPath "CMakeCache.txt"))) {
        & $CMakeExe -S $RepoRoot -B $BuildPath "-DCMAKE_PREFIX_PATH=$QtDir" -DSOCIAL_BUILD_GUI=ON
        if ($LASTEXITCODE -ne 0) { throw "CMake 配置失败（exit $LASTEXITCODE）" }
    }
    & $CMakeExe --build $BuildPath --config Release
    if ($LASTEXITCODE -ne 0) { throw "Release 构建失败（exit $LASTEXITCODE）" }

    if ($CTestExe) {
        & $CTestExe --test-dir $BuildPath -C Release --output-on-failure
        if ($LASTEXITCODE -ne 0) { throw "CTest 回归失败（exit $LASTEXITCODE）" }
    }
}

$ReleaseBinDir = Join-Path $BuildPath "Release"
$RequiredExes = @("social_gui.exe", "social_cli.exe", "social_bench.exe")
foreach ($exe in $RequiredExes) {
    if (-not (Test-Path (Join-Path $ReleaseBinDir $exe))) {
        throw "缺少 Release 产物：$(Join-Path $ReleaseBinDir $exe)"
    }
}

Write-Host "==> [2/5] 组装独立发布目录：$StageDir" -ForegroundColor Cyan
if (Test-Path $StageDir) {
    Remove-Item -Recurse -Force $StageDir
}
if (Test-Path $ZipPath) {
    Remove-Item -Force $ZipPath
}
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null

foreach ($exe in $RequiredExes) {
    Copy-Item (Join-Path $ReleaseBinDir $exe) -Destination $StageDir
}

# 复制内置三套测试数据集
$StageDataDir = Join-Path $StageDir "data"
New-Item -ItemType Directory -Force -Path $StageDataDir | Out-Null
Copy-Item (Join-Path $RepoRoot "data/*.csv") -Destination $StageDataDir

# 复制测试指南
if (Test-Path (Join-Path $RepoRoot "docs/TEST_GUIDE.md")) {
    Copy-Item (Join-Path $RepoRoot "docs/TEST_GUIDE.md") -Destination (Join-Path $StageDir "TEST_GUIDE.md")
}

# 生成面向测试同学的极简上手说明（UTF-8 带换行，记事本直接打开不乱码）
$ReadmeLines = @(
    "校园社交网络分析与好友推荐系统（Windows x64 独立测试包 $Version）"
    "================================================================"
    ""
    "本包为免安装绿色版，已内置 Qt 6 运行时、MSVC 运行库与三套标准测试数据（data/），"
    "无需安装 Qt 或 Visual Studio，解压整个文件夹后即可直接运行。"
    ""
    "一、快速开始"
    "1. 图形界面（GUI）：直接双击 social_gui.exe 启动（启动后默认自动载入 tiny 冒烟集）。"
    "   - 顶部可一键切换：Tiny (14人) / 500人标准集 / 5000人规模集 / 导入自定义 CSV。"
    "   - 如遇 Windows Defender SmartScreen 提示，点「更多信息」->「仍要运行」。"
    "2. 性能基准（500 vs 5000）：在当前目录打开 PowerShell 运行："
    "      .\social_bench.exe data"
    "3. 纯命令行（CLI 交互菜单）：在当前目录打开 PowerShell 运行："
    "      .\social_cli.exe --students data\students_tiny.csv --edges data\edges_tiny.csv --interactive"
    ""
    "二、详细测试清单"
    "请参考同目录的 TEST_GUIDE.md（涵盖数据管理、图分析动画、推荐排行与性能对拍验收项）。"
)
[System.IO.File]::WriteAllText(
    (Join-Path $StageDir "README_FIRST.txt"),
    ($ReadmeLines -join "`r`n") + "`r`n",
    [System.Text.UTF8Encoding]::new($true)
)

Write-Host "==> [3/5] 部署 Qt6 运行时与 MSVC CRT DLL" -ForegroundColor Cyan
& $WinDeployQt --release --no-translations --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler (Join-Path $StageDir "social_gui.exe")
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt 执行失败（exit $LASTEXITCODE）"
}

# 自动查找最新的 Visual Studio x64 CRT 目录并随包附带（避免目标机器缺 VC145/VC143 运行库）
$CrtCandidates = @(Get-ChildItem "C:\Program Files\Microsoft Visual Studio" -Directory -Recurse -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match '\\VC\\Redist\\MSVC\\[^\\]+\\x64\\Microsoft\.VC\d+\.CRT$' } |
    Sort-Object FullName -Descending)

if ($CrtCandidates.Count -gt 0) {
    $CrtDir = $CrtCandidates[0].FullName
    Write-Host "    附带 MSVC CRT：$CrtDir"
    Copy-Item (Join-Path $CrtDir "*.dll") -Destination $StageDir -Force
} else {
    Write-Warning "未自动定位到 Microsoft.VC*.CRT 目录；请确保测试机器已安装最新 VC++ x64 运行库。"
}

Write-Host "==> [4/5] 脱 Qt 环境独立运行自测（剥离 PATH 中的 Qt 路径）" -ForegroundColor Cyan
$CleanPath = (($env:PATH -split ';') | Where-Object { $_ -and ($_ -notmatch '(?i)\\Qt\\') }) -join ';'
$SavedPath = $env:PATH
try {
    $env:PATH = $CleanPath

    Push-Location $StageDir
    try {
        # 4.1 CLI 独立校验
        & .\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd components-check
        if ($LASTEXITCODE -ne 0) { throw "脱环境 CLI components-check 失败（exit $LASTEXITCODE）" }

        # 4.2 Bench 独立校验
        if (-not $SkipBenchSmoke) {
            $benchOut = & .\social_bench.exe data
            if ($LASTEXITCODE -ne 0) { throw "脱环境 social_bench 失败（exit $LASTEXITCODE）" }
            $summaryMatch = $benchOut | Select-String "结论标记" | Select-Object -First 1
            if ($summaryMatch) {
                Write-Host "    Bench 校验：$($summaryMatch.Line)"
            }
        }

        # 4.3 GUI 真实窗口插件（platforms/qwindows.dll）脱环境启动存活校验
        $proc = Start-Process -FilePath (Join-Path $StageDir "social_gui.exe") -WorkingDirectory $StageDir -WindowStyle Minimized -PassThru
        Start-Sleep -Seconds 2
        if ($proc.HasExited) {
            throw "脱环境 GUI 启动异常退出（exit $($proc.ExitCode)）"
        }
        Stop-Process -Id $proc.Id -Force
        [void]$proc.WaitForExit(5000)
        Start-Sleep -Milliseconds 300
        Write-Host "    GUI 脱环境启动冒烟（qwindows.dll）：OK"
    } finally {
        Pop-Location
    }
} finally {
    $env:PATH = $SavedPath
}

Write-Host "==> [5/5] 压缩打包为 ZIP" -ForegroundColor Cyan
Compress-Archive -Path $StageDir -DestinationPath $ZipPath -CompressionLevel Optimal
$ZipInfo = Get-Item $ZipPath
$ZipHash = (Get-FileHash -Path $ZipPath -Algorithm SHA256).Hash

Write-Host ""
Write-Host "============================================================" -ForegroundColor Green
Write-Host "Pre-Release 独立测试包生成完成！" -ForegroundColor Green
Write-Host "目录：$StageDir"
Write-Host "压缩包：$ZipPath"
Write-Host ("大小：{0:N2} MB" -f ($ZipInfo.Length / 1MB))
Write-Host "SHA256：$ZipHash"
Write-Host "============================================================" -ForegroundColor Green
