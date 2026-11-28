# 用 arduino-cli 编译本项目（不依赖 PlatformIO 的框架下载）
#
# 用法：
#   powershell tools/build.ps1                  # 编正式天气固件 → firmware/weather_epd.bin
#   powershell tools/build.ps1 -PanelTest       # 编面板自检固件 → firmware/panel_test.bin
#   powershell tools/build.ps1 -Upload COM5     # 编完顺手烧录
#
# 前置：安装 arduino-cli，并已装好 esp32:esp32 核心（3.x）+ ArduinoJson 库：
#   arduino-cli lib install "ArduinoJson"

param(
  [switch]$PanelTest,
  [string]$Upload = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# 找 arduino-cli：PATH 里没有就用常见安装位置
$cli = (Get-Command arduino-cli -ErrorAction SilentlyContinue).Source
if (-not $cli) {
  foreach ($p in @("$env:LOCALAPPDATA\bin\arduino-cli.exe",
                   "$env:USERPROFILE\.arduino-cli\arduino-cli.exe",
                   "$env:TEMP\acli\arduino-cli.exe")) {
    if (Test-Path $p) { $cli = $p; break }
  }
}
if (-not $cli) { throw "找不到 arduino-cli，请先安装并把路径加进 PATH" }

# 确保 build_sketch 的 src 联接存在（arduino-cli 只认 sketch 目录里的 .ino + src/）
$sketch = Join-Path $root "build_sketch\weather_epd"
New-Item -ItemType Directory -Force $sketch | Out-Null
$link = Join-Path $sketch "src"
if (-not (Test-Path $link)) {
  New-Item -ItemType Junction -Path $link -Target (Join-Path $root "src") | Out-Null
}
$inoFile = Join-Path $sketch "weather_epd.ino"
if (-not (Test-Path $inoFile)) {
  "// build entry (real code lives in src/)" | Set-Content -Encoding utf8 $inoFile
}

$fqbn = "esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=huge_app"
$outDir = if ($PanelTest) { ".acli_out_pt" } else { ".acli_out" }
$buildDir = if ($PanelTest) { ".acli_build_pt" } else { ".acli_build" }
$name = if ($PanelTest) { "panel_test.bin" } else { "weather_epd.bin" }

$cliArgs = @("compile")
if ($PanelTest) { $cliArgs += @("--build-property", "compiler.cpp.extra_flags=-DPANEL_TEST=1") }
$cliArgs += @("--fqbn", $fqbn, "--build-path", $buildDir, "--output-dir", $outDir, $sketch)

Write-Host "==> arduino-cli compile ($(if ($PanelTest) {'panel_test'} else {'weather'}))" -ForegroundColor Cyan
& $cli @cliArgs
if ($LASTEXITCODE -ne 0) { throw "编译失败" }

New-Item -ItemType Directory -Force "firmware" | Out-Null
Copy-Item "$outDir\weather_epd.ino.merged.bin" "firmware\$name" -Force
Write-Host "==> 固件已生成：firmware\$name" -ForegroundColor Green

if ($Upload) {
  Write-Host "==> 烧录到 $Upload" -ForegroundColor Cyan
  & $cli upload -p $Upload --fqbn $fqbn --input-dir $outDir
}
