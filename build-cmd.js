const fs = require('fs');
const SRC_CATALOG = 'C:\\Users\\dinht\\.codex\\model-catalog.local.json';
const OUT = 'C:\\Users\\dinht\\Desktop\\Install-Codex-AgentRouter.cmd';
const catalog = fs.readFileSync(SRC_CATALOG, 'utf8').replace(/\r\n/g, '\n').trim();
if (catalog.split('\n').some(l => l.trim() === "'@")) throw new Error('catalog conflicts with PS here-string');

const header = [
'@echo off',
'REM Author: HUYTKING',
'REM Copyright (c) 2026 HUYTKING. All rights reserved.',
'setlocal',
'set "SELF=%~f0"',
'powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$t=Get-Content -Raw $env:SELF; $m=\'#===PS===\'; $ps=$t.Substring($t.LastIndexOf($m)+$m.Length); $f=Join-Path $env:TEMP \'codex-ar-install.ps1\'; [IO.File]::WriteAllText($f,$ps); & $f %*"',
'set "EC=%ERRORLEVEL%"',
'if "%EC%"=="0" (',
'  echo %* | findstr /C:"--no-self-delete" >nul || start "" /min cmd /c ping 127.0.0.1 -n 3 ^> nul ^& del /f /q "%~f0"',
')',
'exit /b %EC%',
'#===PS==='
].join('\r\n');

const ps = `
$ErrorActionPreference = 'Stop'
function Log($m){ Write-Host $m }
function TrimStr($s){ if($null -eq $s){ return '' } return $s.Trim() }
function Refresh-Path {
  $parts = @()
  foreach($t in @('Machine','User')){ $v=[Environment]::GetEnvironmentVariable('Path',$t); if($v){ $parts += $v.Split(';') } }
  $cur=$env:Path; if($cur){ $parts += $cur.Split(';') }
  $parts += @('C:\\Program Files\\nodejs','C:\\Program Files\\Git\\cmd','C:\\Program Files\\Git\\bin', (Join-Path $env:USERPROFILE 'AppData\\Roaming\\npm'), (Join-Path $env:USERPROFILE '.codex-agentrouter\\runtime\\node'), (Join-Path $env:USERPROFILE '.codex-agentrouter\\bin'))
  $seen=@{}; $out=@()
  foreach($p in $parts){ $p=TrimStr $p; if(!$p){ continue }; $k=$p.ToLower(); if(!$seen.ContainsKey($k)){ $seen[$k]=1; $out+=$p } }
  $env:Path = $out -join ';'
}
function CmdOk($cmd){ try{ $o = Invoke-Expression "$cmd 2>&1"; if($LASTEXITCODE -eq 0 -and (TrimStr ($o -join '')) -ne ''){ return $true } }catch{}; return $false }
function Has($exe){ return [bool](Get-Command $exe -ErrorAction SilentlyContinue) }
function TryWinget($id){ if(!(Has winget)){ Log '[WINGET] winget khong co, bo qua.'; return }; Log "[WINGET] winget install $id"; winget install -e --id $id --silent --accept-package-agreements --accept-source-agreements; Refresh-Path }
function EnvFirst($names){ foreach($n in $names){ $v=[Environment]::GetEnvironmentVariable($n,'Process'); if(TrimStr $v){ return TrimStr $v } }; foreach($n in $names){ $v=[Environment]::GetEnvironmentVariable($n,'User'); if(TrimStr $v){ return TrimStr $v } }; foreach($n in $names){ $v=[Environment]::GetEnvironmentVariable($n,'Machine'); if(TrimStr $v){ return TrimStr $v } }; return '' }

$noSelf=$false; $argKey=''
foreach($a in $args){ if($a -eq '--no-self-delete'){ $noSelf=$true } elseif($a -like '--key=*'){ $argKey=$a.Substring(6) } elseif($a -like '--key*' -and $a.Length -gt 5){ $argKey=$a.Substring(5).TrimStart('=') } }
$profile=$env:USERPROFILE; if(!(TrimStr $profile)){ Log '[FAIL] Khong lay duoc USERPROFILE.'; exit 1 }
$homeDir = Join-Path $profile '.codex-agentrouter'
$bin = Join-Path $homeDir 'bin'
New-Item -ItemType Directory -Force -Path $bin | Out-Null
$env:CODEX_AR_BIN=$bin
Log '=== Install Codex AgentRouter (one-touch, CMD version) ==='
Log 'Author: HUYTKING'
Log 'Copyright (c) 2026 HUYTKING. All rights reserved.'
$key = TrimStr $argKey
if(!$key){ $key = EnvFirst @('AGENT_ROUTER_KEY','CODEX_GATEWAY_API_KEY','AGENTROUTER_API_KEY','AGENT_ROUTER_API_KEY') }
if(!$key -and [Environment]::UserInteractive){ $key = TrimStr (Read-Host 'Nhap AGENT_ROUTER_KEY (sk-...)') }
if(!$key){ Log '[FAIL] Thieu AGENT_ROUTER_KEY. Dung: setx AGENT_ROUTER_KEY "sk-..." hoac --key="sk-..."'; exit 1 }
[Environment]::SetEnvironmentVariable('AGENT_ROUTER_KEY',$key,'User')
$env:AGENT_ROUTER_KEY=$key; $env:CODEX_GATEWAY_API_KEY=$key
Log "[KEY] AGENT_ROUTER_KEY OK (len=$($key.Length))"
Refresh-Path
$runtimeNode = Join-Path (Join-Path $homeDir 'runtime') 'node'
$env:CODEX_AR_NODE_DIR = $runtimeNode
$allOk=$true
Log '[1/3] Node.js v22 LTS & npm (zip chinh thuc) ...'
Refresh-Path
if(!(CmdOk 'node -v')){
  Log '[1/3] Tai Node zip chinh thuc tu nodejs.org (qua SHASUMS256.txt)...'
  try{
    $base = 'https://nodejs.org/dist/latest-v22.x/'
    $shas = (Invoke-WebRequest -UseBasicParsing ($base + 'SHASUMS256.txt')).Content
    $m = [regex]::Match($shas, 'node-v[0-9]+\.[0-9]+\.[0-9]+-win-x64\.zip')
    if(!$m.Success){ throw 'node zip not found in SHASUMS256.txt' }
    $zip = Join-Path $env:TEMP $m.Value
    Invoke-WebRequest -UseBasicParsing ($base + $m.Value) -OutFile $zip
    $tmp = Join-Path $env:TEMP 'node-extract-codex-ar'
    if(Test-Path $tmp){ Remove-Item $tmp -Recurse -Force }
    Expand-Archive -Path $zip -DestinationPath $tmp -Force
    $top = Get-ChildItem -Path $tmp -Directory | Select-Object -First 1
    if(!$top){ throw 'node archive top folder not found' }
    New-Item -ItemType Directory -Force -Path (Split-Path $runtimeNode -Parent) | Out-Null
    if(Test-Path $runtimeNode){ Remove-Item $runtimeNode -Recurse -Force }
    Move-Item $top.FullName $runtimeNode
  }catch{ Log "[1/3][WARN] $($_.Exception.Message)" }
  Refresh-Path
}
if((Test-Path (Join-Path $runtimeNode 'node.exe'))){
  $up = [Environment]::GetEnvironmentVariable('Path','User')
  if($up -notmatch [regex]::Escape($runtimeNode)){ $nv=$up; if($nv -and !$nv.EndsWith(';')){ $nv+=';' }; $nv+=$runtimeNode; [Environment]::SetEnvironmentVariable('Path',$nv,'User'); Log "[PATH] Da them: $runtimeNode" }
  Refresh-Path
}
if(CmdOk 'node -v'){ Log '[1/3] Node OK' } else { Log '[1/3][FAIL] Node van chua co.'; $allOk=$false }
Log '[2/3] Git & Ripgrep (chi kiem tra, khong cai tu dong) ...'
Refresh-Path
if(CmdOk 'git --version'){ Log '[INFO] Git da co san' } else { Log '[INFO] Bo qua Git (khong bat buoc)' }
$rgExe0 = Join-Path $bin 'rg.exe'
if((CmdOk 'rg --version') -or (Test-Path $rgExe0)){ Log '[INFO] Ripgrep da co san' } else { Log '[INFO] Bo qua Ripgrep (khong bat buoc)' }
Log '[3/3] OpenAI Codex CLI (@openai/codex) ...'
Refresh-Path
if(!(CmdOk 'codex --version')){
  $npmExe = $null
  $npmRuntime = Join-Path $runtimeNode 'npm.cmd'
  $npmFull = 'C:\\Program Files\\nodejs\\npm.cmd'
  if(Test-Path $npmRuntime){ $npmExe = $npmRuntime }
  elseif((Test-Path $npmFull) -and !(Has npm)){ $npmExe = $npmFull }
  if($npmExe){ Log "[CMD] $npmExe install -g @openai/codex@latest"; & $npmExe install -g @openai/codex@latest } else { Log "[CMD] npm install -g @openai/codex@latest"; npm install -g @openai/codex@latest }
  Refresh-Path
}
if((CmdOk 'codex --version') -or (Test-Path (Join-Path $runtimeNode 'codex.cmd'))){ Log '[3/3] Codex OK' } else { Log '[3/3][FAIL] Codex van chua co.'; $allOk=$false }
Log '[CONFIG] Ghi config.toml + model-catalog.local.json ...'
$catalog = @'
__CATALOG__
'@
$catalogSlash = ($profile -replace '\\\\','/')
$toml = @"
model = "gpt-6.2-sol"
model_provider = "agent-router"
model_catalog_json = "$catalogSlash/.codex-agentrouter/model-catalog.local.json"
model_reasoning_effort = "medium"
approval_policy = "on-request"
sandbox_mode = "workspace-write"
model_context_window = 1000000
model_auto_compact_token_limit = 850000

[model_providers.agent-router]
name = "AgentRouter"
base_url = "https://agentrouter.org/v1"
env_key = "CODEX_GATEWAY_API_KEY"
wire_api = "responses"

[tui]
screen_reader_detection_done = true

[tui.model_availability_nux]
"gpt-6.2-sol" = 1

[windows]
sandbox = "unelevated"
"@
$launcher = @'
@echo off
set "CODEX_HOME=%USERPROFILE%\\.codex-agentrouter"
set "PATH=%USERPROFILE%\\.codex-agentrouter\\runtime\\node;%USERPROFILE%\\.codex-agentrouter\\bin;%APPDATA%\\npm;%PATH%"
for /f "tokens=2*" %%A in ('reg query "HKCU\\Environment" /v AGENT_ROUTER_KEY 2^>nul') do set "CODEX_GATEWAY_API_KEY=%%B"
if not defined CODEX_GATEWAY_API_KEY set "CODEX_GATEWAY_API_KEY=%AGENT_ROUTER_KEY%"
if not defined CODEX_GATEWAY_API_KEY (
    echo [Loi] Chua co API Key. Hay chay: setx AGENT_ROUTER_KEY "your-key"
    pause
    exit /b 1
)
codex %*
'@
[IO.File]::WriteAllText((Join-Path $homeDir 'model-catalog.local.json'), $catalog)
[IO.File]::WriteAllText((Join-Path $homeDir 'config.toml'), $toml)
[IO.File]::WriteAllText((Join-Path $bin 'codex-ar.cmd'), $launcher)
Log '[CONFIG] OK'
$userPath = [Environment]::GetEnvironmentVariable('Path','User')
if($userPath -notmatch [regex]::Escape($bin)){
  $nv = $userPath; if($nv -and !$nv.EndsWith(';')){ $nv += ';' }; $nv += $bin
  [Environment]::SetEnvironmentVariable('Path',$nv,'User'); Log "[PATH] Da them: $bin"
} else { Log "[PATH] Da co trong PATH nguoi dung: $bin" }
$desktop = [Environment]::GetFolderPath('Desktop')
$linkPath = Join-Path $desktop 'Codex - AgentRouter.lnk'
try{
  $ws = New-Object -ComObject WScript.Shell
  $sc = $ws.CreateShortcut($linkPath)
  $sc.TargetPath = Join-Path $bin 'codex-ar.cmd'
  $sc.WorkingDirectory = $desktop
  $sc.IconLocation = "$env:SystemRoot\\System32\\cmd.exe,0"
  $sc.Description = 'Codex - AgentRouter'
  $sc.Save()
  if(Test-Path $linkPath){ Log "[SHORTCUT] OK" } else { Log '[SHORTCUT][FAIL] Khong tao duoc shortcut.'; $allOk=$false }
}catch{ Log "[SHORTCUT][FAIL] $($_.Exception.Message)"; $allOk=$false }
if(!$allOk){ Log '[FAIL] Cai dat chua hoan tat 100%, KHONG tu huy file cai dat.'; exit 1 }
Log '[SUCCESS] Cai dat hoan tat. Mo terminal moi va go: codex-ar'
Start-Sleep -Seconds 1
exit 0
`;

const payload = ps.replace('__CATALOG__', catalog);
fs.writeFileSync(OUT, header + '\r\n' + payload.replace(/\n/g, '\r\n'), 'utf8');
console.log('wrote', OUT, fs.statSync(OUT).size);
