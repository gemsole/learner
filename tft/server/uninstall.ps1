# 一键清除 Windows 主机上的 Mosquitto 配置与数据（需管理员权限）
# 用法：.\uninstall.ps1 [-Purge] [-Force]
#   -Purge  同时卸载 Mosquitto 软件包
#   -Force  跳过确认

[CmdletBinding()]
param(
  [switch]$Purge,
  [switch]$Force
)

$ErrorActionPreference = "Stop"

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

Write-Host "即将清除以下内容：" -ForegroundColor Yellow
Write-Host "  - 停止并禁用 Mosquitto 服务"
if ($installDir) {
  Write-Host "  - $installDir 下的 mosquitto.conf / acl / passwd / certs / data / log"
}
Write-Host "  - 防火墙规则 Mosquitto 1883 / 8083 / 8084"
Write-Host "  - 项目内 config\passwd"
if ($Purge) { Write-Host "  - Mosquitto 软件包" }

if (-not $Force) {
  $answer = Read-Host "确认清除请输入 yes"
  if ($answer -ne "yes") {
    Write-Host "已取消"
    exit 1
  }
}

Write-Host "==> 停止服务" -ForegroundColor Cyan
$svc = Get-Service -Name "mosquitto" -ErrorAction SilentlyContinue
if (-not $svc) {
  $svc = Get-Service -DisplayName "*Mosquitto*" -ErrorAction SilentlyContinue | Select-Object -First 1
}
if ($svc) {
  Stop-Service -Name $svc.Name -Force -ErrorAction SilentlyContinue
  Set-Service -Name $svc.Name -StartupType Disabled -ErrorAction SilentlyContinue
}

if ($installDir) {
  Write-Host "==> 删除配置与数据" -ForegroundColor Cyan
  foreach ($name in @("mosquitto.conf", "acl", "passwd")) {
    $p = Join-Path $installDir $name
    if (Test-Path $p) { Remove-Item $p -Force }
  }
  foreach ($dir in @("certs", "data", "log")) {
    $p = Join-Path $installDir $dir
    if (Test-Path $p) { Remove-Item $p -Recurse -Force }
  }
}

Write-Host "==> 清理防火墙规则" -ForegroundColor Cyan
foreach ($port in 1883, 8083, 8084) {
  Get-NetFirewallRule -DisplayName "Mosquitto $port" -ErrorAction SilentlyContinue |
    Remove-NetFirewallRule -ErrorAction SilentlyContinue
}

Write-Host "==> 清理项目内密码文件" -ForegroundColor Cyan
$localPasswd = Join-Path $PSScriptRoot "config\passwd"
if (Test-Path $localPasswd) { Remove-Item $localPasswd -Force }

if ($Purge) {
  Write-Host "==> 卸载软件包" -ForegroundColor Cyan
  try {
    winget uninstall --name "Mosquitto" --silent --accept-source-agreements | Out-Null
  } catch {
    Write-Host "winget 卸载失败，请在「设置 → 应用」中手动卸载 Mosquitto" -ForegroundColor Yellow
  }
}

$listening = Get-NetTCPConnection -State Listen -LocalPort 1883, 8083, 8084 -ErrorAction SilentlyContinue
if ($listening) {
  Write-Host "注意：以下端口仍被占用，请检查是否有其他进程：" -ForegroundColor Yellow
  $listening | Select-Object LocalAddress, LocalPort
} else {
  Write-Host "清除完成，服务、配置与数据均已删除。" -ForegroundColor Green
}
