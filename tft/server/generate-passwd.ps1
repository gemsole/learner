# 用主机上的 mosquitto_passwd.exe 生成密码文件（不使用 Docker）
# 用法：.\generate-passwd.ps1
# 生成到 server\config\passwd，随后复制到 Mosquitto 安装目录

param(
  [string]$OutDir = (Join-Path $PSScriptRoot "config"),
  [string]$BinDir = ""
)

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$binPath = (Get-Command mosquitto_passwd.exe -ErrorAction SilentlyContinue).Source
if (-not $binPath) {
  $candidates = @()
  if ($BinDir) { $candidates += (Join-Path $BinDir "mosquitto_passwd.exe") }
  $candidates += @(
    "$env:ProgramFiles\mosquitto\mosquitto_passwd.exe",
    "C:\mosquitto\mosquitto_passwd.exe"
  )
  foreach ($c in $candidates) {
    if (Test-Path $c) { $binPath = $c; break }
  }
}
if (-not $binPath) {
  throw "未找到 mosquitto_passwd.exe，请先安装 Mosquitto 或将其目录加入 PATH"
}

function Read-Secret([string]$Prompt) {
  $sec = Read-Host $Prompt -AsSecureString
  $ptr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($sec)
  try {
    return [Runtime.InteropServices.Marshal]::PtrToStringAuto($ptr)
  } finally {
    [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr)
  }
}

$passwdFile = Join-Path $OutDir "passwd"
if (Test-Path $passwdFile) { Remove-Item $passwdFile -Force }

$appPass = Read-Secret "请输入手机端账号 [app] 的密码"
$devPass = Read-Secret "请输入设备端账号 [esp32] 的密码"

& $binPath -c -b $passwdFile app $appPass
if ($LASTEXITCODE -ne 0) { throw "生成 app 账号失败" }

& $binPath -b $passwdFile esp32 $devPass
if ($LASTEXITCODE -ne 0) { throw "生成 esp32 账号失败" }

Write-Host "已生成 $passwdFile（账号：app / esp32）" -ForegroundColor Green
Write-Host "请把 config 下的 mosquitto.conf、acl、passwd 复制到 Mosquitto 安装目录后重启服务。"
