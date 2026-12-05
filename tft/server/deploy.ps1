# 一键部署 Windows 主机上的 Mosquitto（需管理员权限）
# 用法：.\deploy.ps1 [-OpenFirewall]
# 前置：已安装 Mosquitto（安装时勾选 Service），且 config\passwd 已生成或允许交互生成

[CmdletBinding()]
param(
  [switch]$OpenFirewall
)

$ErrorActionPreference = "Stop"
$src = Join-Path $PSScriptRoot "config"

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
  [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
  throw "请以管理员身份运行 PowerShell"
}

$candidates = @(
  "$env:ProgramFiles\mosquitto",
  "C:\mosquitto",
  "${env:ProgramFiles(x86)}\mosquitto"
)
$installDir = $null
foreach ($c in $candidates) {
  if ($c -and (Test-Path (Join-Path $c "mosquitto.exe"))) {
    $installDir = (Resolve-Path $c).Path
    break
  }
}
if (-not $installDir) {
  throw "未找到 Mosquitto 安装目录，请先安装（winget install -e --id EclipseFoundation.Mosquitto）"
}

foreach ($f in @("mosquitto.conf", "acl")) {
  if (-not (Test-Path (Join-Path $src $f))) {
    throw "缺少配置文件：$(Join-Path $src $f)"
  }
}

if (-not (Test-Path (Join-Path $src "passwd"))) {
  Write-Host "==> 生成账号密码" -ForegroundColor Cyan
  & (Join-Path $PSScriptRoot "generate-passwd.ps1") -BinDir $installDir
}

Write-Host "==> 写入配置到 $installDir" -ForegroundColor Cyan
$confPath = Join-Path $src "mosquitto.conf"
$conf = [System.IO.File]::ReadAllText($confPath, [System.Text.Encoding]::UTF8)
$posix = $installDir -replace '\\', '/'
$conf = $conf -replace '/etc/mosquitto', $posix
$conf = $conf -replace '/var/lib/mosquitto', "$posix/data"
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText((Join-Path $installDir "mosquitto.conf"), $conf, $utf8NoBom)

Copy-Item (Join-Path $src "acl") (Join-Path $installDir "acl") -Force
Copy-Item (Join-Path $src "passwd") (Join-Path $installDir "passwd") -Force
New-Item -ItemType Directory -Force -Path (Join-Path $installDir "data") | Out-Null

Write-Host "==> 重启服务" -ForegroundColor Cyan
$svc = Get-Service -Name "mosquitto" -ErrorAction SilentlyContinue
if (-not $svc) {
  $svc = Get-Service -DisplayName "*Mosquitto*" -ErrorAction SilentlyContinue | Select-Object -First 1
}
if (-not $svc) {
  throw "未找到 Mosquitto 服务，请确认安装时勾选了 Service"
}
Restart-Service -Name $svc.Name -Force
Start-Sleep -Seconds 1
if ((Get-Service -Name $svc.Name).Status -ne "Running") {
  throw "服务未启动，请查看 Windows 事件查看器或安装目录下的日志"
}

if ($OpenFirewall) {
  Write-Host "==> 放行防火墙端口" -ForegroundColor Cyan
  foreach ($port in 1883, 8083, 8084) {
    $name = "Mosquitto $port"
    if (-not (Get-NetFirewallRule -DisplayName $name -ErrorAction SilentlyContinue)) {
      New-NetFirewallRule -DisplayName $name -Direction Inbound -Protocol TCP -LocalPort $port -Action Allow | Out-Null
    }
  }
}

Write-Host ""
Write-Host "部署完成" -ForegroundColor Green
Write-Host "  安装目录：$installDir"
Write-Host "  账号：app（手机端） / esp32（设备端）"
Write-Host "  端口：1883 设备 MQTT，8083 WebSocket 调试，8084 WSS（需证书）"
Get-NetTCPConnection -State Listen -LocalPort 1883, 8083, 8084 -ErrorAction SilentlyContinue |
  Select-Object LocalAddress, LocalPort
