// Install-Codex-AgentRouter.exe - one-touch self-destruct installer (C++17 Win32)
// Author: HUYTKING
// Copyright (c) 2026 HUYTKING. All rights reserved.
// Embedded catalog placeholder (replaced by build.js inside the R"RAW(...)RAW" string only)
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <fstream>
#include <sstream>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

static const char* kAuthor = "HUYTKING";
static const char* kCopyright = "Copyright (c) 2026 HUYTKING. All rights reserved.";
// Keep references so strings stay in binary even if unused in some builds.
static const char* kAuthorBanner[] = { kAuthor, kCopyright };

static const char* EMBEDDED_CATALOG = R"RAW({
  "models": [
    {
      "slug": "gpt-6.2-sol",
      "display_name": "GPT-6.2 Sol",
      "description": "Model OpenAI mạnh mẽ, ổn định với wire_api responses.",
      "default_reasoning_level": "medium",
      "supported_reasoning_levels": [
        { "effort": "low", "description": "Phản hồi nhanh, ít suy luận." },
        { "effort": "medium", "description": "Cân bằng tốc độ và độ sâu." },
        { "effort": "high", "description": "Suy luận sâu hơn cho vấn đề phức tạp." },
        { "effort": "xhigh", "description": "Suy luận tối đa." }
      ],
      "shell_type": "shell_command",
      "visibility": "list",
      "supported_in_api": true,
      "priority": 7,
      "base_instructions": "You are a helpful AI coding assistant.",
      "supports_reasoning_summaries": true,
      "default_reasoning_summary": "none",
      "support_verbosity": true,
      "default_verbosity": "low",
      "apply_patch_tool_type": "freeform",
      "web_search_tool_type": "text_and_image",
      "truncation_policy": { "mode": "tokens", "limit": 10000 },
      "supports_parallel_tool_calls": true,
      "supports_image_detail_original": true,
      "context_window": 1000000,
      "max_context_window": 1000000,
      "input_modalities": ["text", "image"],
      "supports_search_tool": true,
      "use_responses_lite": false,
      "experimental_supported_tools": []
    },
    {
      "slug": "deepseek-v4.1-flash",
      "display_name": "DeepSeek V4.1 Flash",
      "description": "Model DeepSeek tốc độ cao, context 1M.",
      "default_reasoning_level": "medium",
      "supported_reasoning_levels": [
        { "effort": "low", "description": "Phản hồi nhanh, ít suy luận." },
        { "effort": "medium", "description": "Cân bằng tốc độ và độ sâu." },
        { "effort": "high", "description": "Suy luận sâu hơn cho vấn đề phức tạp." }
      ],
      "context_window": 1000000,
      "effective_context_window_percent": 95,
      "supports_parallel_tool_calls": false,
      "supports_image_detail_original": true,
      "input_modalities": ["text", "image"],
      "shell_type": "default",
      "visibility": "list",
      "supported_in_api": true,
      "priority": 10,
      "base_instructions": "",
      "support_verbosity": false,
      "supports_reasoning_summaries": false,
      "experimental_supported_tools": [],
      "truncation_policy": { "mode": "bytes", "limit": 10000 }
    }
  ]
})RAW"; // embedded

static std::string Trim(const std::string& s) {
    size_t a = 0; while (a < s.size() && std::isspace((unsigned char)s[a])) ++a;
    size_t b = s.size(); while (b > a && std::isspace((unsigned char)s[b-1])) --b;
    return s.substr(a, b-a);
}
static std::string ToLower(const std::string& s){ std::string r=s; std::transform(r.begin(),r.end(),r.begin(),[](unsigned char c){return (char)std::tolower(c);}); return r; }
static bool ContainsCI(const std::string& h, const std::string& n){ return ToLower(h).find(ToLower(n))!=std::string::npos; }
static std::string GetEnv(const char* name){ char buf[32768]={0}; DWORD n=GetEnvironmentVariableA(name,buf,sizeof(buf)); if(n==0||n>=sizeof(buf)) return ""; return buf; }
static void Log(const std::string& m){ printf("%s\n", m.c_str()); fflush(stdout); }
static std::string GetProfile(){
    std::string p=GetEnv("USERPROFILE"); if(!p.empty()) return p;
    char buf[MAX_PATH]={0}; if(SUCCEEDED(SHGetFolderPathA(NULL,CSIDL_PROFILE,NULL,0,buf))) return buf; return "";
}
static std::string GetDesktop(){
    char buf[MAX_PATH]={0}; if(SUCCEEDED(SHGetFolderPathA(NULL,CSIDL_DESKTOPDIRECTORY,NULL,0,buf))) return buf; return GetProfile()+"\\Desktop";
}
static std::string GetTempDir(){ std::string t=GetEnv("TEMP"); if(!t.empty()) return t; char buf[MAX_PATH]={0}; GetTempPathA(MAX_PATH,buf); return Trim(buf); }
static std::string SlashPath(std::string p){ std::replace(p.begin(),p.end(),'\\','/'); return p; }
static bool FileExists(const std::string& p){ return GetFileAttributesA(p.c_str())!=INVALID_FILE_ATTRIBUTES; }
static bool DirExists(const std::string& p){ DWORD a=GetFileAttributesA(p.c_str()); return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY); }
static bool MakeDirs(const std::string& p){
    if(p.empty()) return false; if(DirExists(p)) return true;
    std::string cur; for(size_t i=0;i<p.size();++i){ cur+=p[i]; if(p[i]=='\\'||p[i]=='/'){ if(cur.size()>3) CreateDirectoryA(cur.c_str(),NULL); } }
    return CreateDirectoryA(p.c_str(),NULL)||DirExists(p);
}
static bool WriteTextFile(const std::string& path, const std::string& content){
    std::ofstream f(path, std::ios::binary); if(!f) return false; f<<content; f.flush(); return (bool)f;
}
static std::string ReadRegString(HKEY root, const char* sub, const char* name){
    HKEY h=NULL; if(RegOpenKeyExA(root,sub,0,KEY_READ,&h)!=ERROR_SUCCESS) return "";
    char buf[32768]={0}; DWORD sz=sizeof(buf)-1; DWORD type=0;
    LONG r=RegQueryValueExA(h,name,NULL,&type,(LPBYTE)buf,&sz); RegCloseKey(h);
    if(r!=ERROR_SUCCESS) return ""; return std::string(buf, strnlen(buf,sizeof(buf)));
}
static std::string GetRegistryEnv(const char* name){
    std::string v=ReadRegString(HKEY_CURRENT_USER,"Environment",name); if(!v.empty()) return v;
    v=ReadRegString(HKEY_LOCAL_MACHINE,"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment",name); return v;
}
static void BroadcastEnvChange(){
    DWORD_PTR res=0; SendMessageTimeoutA(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)"Environment", SMTO_ABORTIFHUNG, 5000, &res);
}
static bool SetUserEnv(const char* name, const std::string& val){
    HKEY h=NULL; if(RegCreateKeyExA(HKEY_CURRENT_USER,"Environment",0,NULL,REG_OPTION_NON_VOLATILE,KEY_SET_VALUE,NULL,&h,NULL)!=ERROR_SUCCESS) return false;
    LONG r=RegSetValueExA(h,name,0,REG_EXPAND_SZ,(const BYTE*)val.c_str(),(DWORD)val.size()+1); RegCloseKey(h);
    SetEnvironmentVariableA(name,val.c_str()); BroadcastEnvChange(); return r==ERROR_SUCCESS;
}
static void RefreshProcessPath(const std::string& profile){
    std::string machine=ReadRegString(HKEY_LOCAL_MACHINE,"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment","Path");
    std::string user=ReadRegString(HKEY_CURRENT_USER,"Environment","Path");
    std::string cur=GetEnv("PATH");
    std::string combined;
    auto add=[&](const std::string& p){ for(auto part: std::vector<std::string>{p}){ if(part.empty()) continue; std::stringstream ss(part); std::string item; while(std::getline(ss,item,';')){ item=Trim(item); if(item.empty()) continue; if(!ContainsCI(combined,item)) { if(!combined.empty()) combined+=";"; combined+=item; } } } };
    add(machine); add(user); add(cur);
    add("C:\\Program Files\\nodejs"); add("C:\\Program Files\\Git\\cmd"); add("C:\\Program Files\\Git\\bin");
    if(!profile.empty()){ add(profile+"\\AppData\\Roaming\\npm"); add(profile+"\\.codex-agentrouter\\bin"); add(profile+"\\.codex-agentrouter\\runtime\\node"); }
    SetEnvironmentVariableA("PATH", combined.c_str());
}
static int RunCapture(const std::string& cmd, std::string& out){
    out=""; FILE* f=_popen((cmd+" 2>&1").c_str(),"r"); if(!f) return -1;
    char buf[1024]; while(fgets(buf,sizeof(buf),f)) out+=buf; int rc=_pclose(f); return rc;
}
static bool CommandWorks(const std::string& cmd){
    std::string out; int rc=RunCapture(cmd,out); out=Trim(out); return rc==0 && !out.empty();
}
static bool WhereExists(const std::string& exe){ std::string o; return RunCapture("where "+exe+" 2>nul",o)==0 && !Trim(o).empty(); }
static int RunConsole(const std::string& cmd){ Log("[CMD] "+cmd); int rc=system(cmd.c_str()); Log("[CMD EXIT] "+std::to_string(rc)+" :: "+cmd); return rc; }
static int RunPowerShellFile(const std::string& fileName, const std::string& content){
    std::string path=GetTempDir()+"\\"+fileName; if(path.size()>=3 && path[1]==':'){}
    // normalize trailing slash
    if(!WriteTextFile(path, content)) return -1;
    std::string cmd="powershell.exe -NoProfile -ExecutionPolicy Bypass -File \""+path+"\"";
    return RunConsole(cmd);
}
static bool HasWinget(){ return WhereExists("winget"); }
static bool TryWinget(const std::string& id){
    if(!HasWinget()){ Log("[WINGET] winget khong co, bo qua."); return false; }
    std::string cmd="winget install -e --id "+id+" --silent --accept-package-agreements --accept-source-agreements";
    RunConsole(cmd); return true;
}
static const char* NODE_PS1 = R"PS1($ErrorActionPreference='Stop'
$base = 'https://nodejs.org/dist/latest-v22.x/'
$shas = (Invoke-WebRequest -UseBasicParsing ($base + 'SHASUMS256.txt')).Content
$m = [regex]::Match($shas, 'node-v[0-9]+\.[0-9]+\.[0-9]+-win-x64\.zip')
if (-not $m.Success) { throw 'node zip not found in SHASUMS256.txt' }
$f = $m.Value
$zip = Join-Path $env:TEMP $f
Invoke-WebRequest -UseBasicParsing ($base + $f) -OutFile $zip
Write-Host "Downloaded $f to $zip"
$dest = $env:CODEX_AR_NODE_DIR
if (-not $dest) { throw 'CODEX_AR_NODE_DIR empty' }
$tmp = Join-Path $env:TEMP 'node-extract-codex-ar'
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
Expand-Archive -Path $zip -DestinationPath $tmp -Force
$top = Get-ChildItem -Path $tmp -Directory | Select-Object -First 1
if (-not $top) { throw 'node archive top folder not found' }
$parent = Split-Path $dest -Parent
New-Item -ItemType Directory -Force -Path $parent | Out-Null
if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
Move-Item $top.FullName $dest
Write-Host "Installed Node zip to $dest"
)PS1";


static std::string BuildConfigToml(const std::string& profile){
    std::string catalog = SlashPath(profile) + "/.codex-agentrouter/model-catalog.local.json";
    std::string s;
    s += "model = \"gpt-6.2-sol\"\n";
    s += "model_provider = \"agent-router\"\n";
    s += "model_catalog_json = \""+catalog+"\"\n";
    s += "model_reasoning_effort = \"medium\"\n";
    s += "approval_policy = \"on-request\"\n";
    s += "sandbox_mode = \"workspace-write\"\n";
    s += "model_context_window = 1000000\n";
    s += "model_auto_compact_token_limit = 850000\n\n";
    s += "[model_providers.agent-router]\n";
    s += "name = \"AgentRouter\"\n";
    s += "base_url = \"https://agentrouter.org/v1\"\n";
    s += "env_key = \"CODEX_GATEWAY_API_KEY\"\n";
    s += "wire_api = \"responses\"\n\n";
    s += "[tui]\n";
    s += "screen_reader_detection_done = true\n\n";
    s += "[tui.model_availability_nux]\n";
    s += "\"gpt-6.2-sol\" = 1\n\n";
    s += "[windows]\n";
    s += "sandbox = \"unelevated\"\n";
    return s;
}
static std::string BuildLauncher(){
    std::string s;
    s += "@echo off\n";
    s += "set \"CODEX_HOME=%USERPROFILE%\\.codex-agentrouter\"\n";
    s += "set \"PATH=%USERPROFILE%\\.codex-agentrouter\\runtime\\node;%USERPROFILE%\\.codex-agentrouter\\bin;%APPDATA%\\npm;%PATH%\"\n";
    s += "for /f \"tokens=2*\" %%A in ('reg query \"HKCU\\Environment\" /v AGENT_ROUTER_KEY 2^>nul') do set \"CODEX_GATEWAY_API_KEY=%%B\"\n";
    s += "if not defined CODEX_GATEWAY_API_KEY set \"CODEX_GATEWAY_API_KEY=%AGENT_ROUTER_KEY%\"\n";
    s += "if not defined CODEX_GATEWAY_API_KEY (\n";
    s += "    echo [Loi] Chua co API Key. Hay chay: setx AGENT_ROUTER_KEY \"your-key\"\n";
    s += "    pause\n";
    s += "    exit /b 1\n";
    s += ")\n";
    s += "codex %*\n";
    return s;
}
static bool AddUserPath(const std::string& dir){
    std::string cur=ReadRegString(HKEY_CURRENT_USER,"Environment","Path");
    if(ContainsCI(cur,dir)){ Log("[PATH] Da co trong PATH nguoi dung: "+dir); return true; }
    std::string nv=cur; if(!nv.empty() && nv.back()!=';') nv+=';'; nv+=dir;
    bool ok=SetUserEnv("Path",nv); if(ok) Log("[PATH] Da them: "+dir); return ok;
}
static bool CreateShortcut(const std::string& target, const std::string& workDir, const std::string& linkPath){
    HRESULT hr=CoInitialize(NULL); bool init=SUCCEEDED(hr);
    IShellLinkA* link=NULL;
    HRESULT cr=CoCreateInstance(CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,IID_IShellLinkA,(void**)&link);
    if(FAILED(cr)||!link){ Log("[SHORTCUT] CoCreateInstance that bai, dung PowerShell fallback."); if(init) CoUninitialize();
        std::string ps="$s=(New-Object -ComObject WScript.Shell).CreateShortcut('"+linkPath+"'); $s.TargetPath='"+target+"'; $s.WorkingDirectory='"+workDir+"'; $s.IconLocation='$env:SystemRoot\\System32\\cmd.exe,0'; $s.Save()";
        // WScript targets .cmd poorly on some systems; try COM above first, this is only fallback
        return system(("powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \""+ps+"\"").c_str())==0 && FileExists(linkPath);
    }
    link->SetPath(target.c_str()); link->SetWorkingDirectory(workDir.c_str());
    std::string icon=GetEnv("SystemRoot")+"\\System32\\cmd.exe"; link->SetIconLocation(icon.c_str(),0);
    link->SetDescription("Codex - AgentRouter by HUYTKING");
    IPersistFile* pf=NULL; HRESULT qr=link->QueryInterface(IID_IPersistFile,(void**)&pf);
    bool ok=false;
    if(SUCCEEDED(qr)&&pf){ std::wstring w(linkPath.begin(),linkPath.end()); HRESULT sr=pf->Save(w.c_str(),TRUE); ok=SUCCEEDED(sr); pf->Release(); }
    link->Release(); if(init) CoUninitialize();
    if(ok) Log("[SHORTCUT] Da tao: "+linkPath); return ok && FileExists(linkPath);
}
static void SelfDelete(){
    char exe[MAX_PATH]={0}; DWORD n=GetModuleFileNameA(NULL,exe,sizeof(exe)); if(n==0) return;
    std::string cmdline="cmd.exe /c ping 127.0.0.1 -n 3 > nul & del /f /q \""+std::string(exe)+"\"";
    std::vector<char> buf(cmdline.begin(),cmdline.end()); buf.push_back('\0');
    STARTUPINFOA si={sizeof(si)}; PROCESS_INFORMATION pi={0};
    if(CreateProcessA(NULL,buf.data(),NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi)){
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess); Log("[SELF-DELETE] Da lenh xoa file cai dat: "+std::string(exe));
    } else Log("[SELF-DELETE] CreateProcess that bai, err="+std::to_string(GetLastError()));
}
int main(int argc,char** argv){
    SetConsoleTitleA("Install Codex AgentRouter - by HUYTKING");
    bool noSelfDelete=false; std::string argKey;
    for(int i=1;i<argc;++i){ std::string a=argv[i];
        if(a=="--no-self-delete") noSelfDelete=true;
        else if(a.rfind("--key=",0)==0) argKey=a.substr(6);
        else if(a=="--key" && i+1<argc) argKey=argv[++i];
        else if(a.rfind("--key",0)==0 && a.size()>5){ std::string v=a.substr(5); if(!v.empty()&&v[0]=='=') v=v.substr(1); if(!v.empty()) argKey=v; }
    }
    std::string profile=GetProfile();
    if(profile.empty()){ Log("[FAIL] Khong lay duoc USERPROFILE."); return 1; }
    std::string home=profile+"\\.codex-agentrouter";
    std::string bin=home+"\\bin";
    Log("=== Install Codex AgentRouter (one-touch) ===");
    Log("Author: HUYTKING");
    Log("Copyright (c) 2026 HUYTKING. All rights reserved.");
    Log("[INFO] USERPROFILE="+profile);
    // --- API KEY ---
    std::string key=Trim(argKey);
    if(key.empty()) key=Trim(GetEnv("AGENT_ROUTER_KEY"));
    if(key.empty()) key=Trim(GetEnv("CODEX_GATEWAY_API_KEY"));
    if(key.empty()) key=Trim(GetEnv("AGENTROUTER_API_KEY"));
    if(key.empty()) key=Trim(GetEnv("AGENT_ROUTER_API_KEY"));
    if(key.empty()) key=Trim(GetRegistryEnv("AGENT_ROUTER_KEY"));
    if(key.empty()) key=Trim(GetRegistryEnv("CODEX_GATEWAY_API_KEY"));
    if(key.empty()) key=Trim(GetRegistryEnv("AGENTROUTER_API_KEY"));
    if(key.empty()) key=Trim(GetRegistryEnv("AGENT_ROUTER_API_KEY"));
    if(key.empty() && GetStdHandle(STD_INPUT_HANDLE)!=INVALID_HANDLE_VALUE){
        DWORD mode=0; bool isPipe=GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE),&mode)==0;
        if(!isPipe){ printf("Nhap AGENT_ROUTER_KEY (sk-...): "); fflush(stdout); std::string line; if(!std::getline(std::cin,line)) line=""; key=Trim(line); }
    }
    if(key.empty()){ Log("[FAIL] Thieu AGENT_ROUTER_KEY. Dung: setx AGENT_ROUTER_KEY \"sk-...\" hoac --key=\"sk-...\""); return 1; }
    if(!SetUserEnv("AGENT_ROUTER_KEY",key)) Log("[WARN] Khong luu duoc key vao HKCU\\Environment");
    SetEnvironmentVariableA("AGENT_ROUTER_KEY",key.c_str());
    SetEnvironmentVariableA("CODEX_GATEWAY_API_KEY",key.c_str());
    Log("[KEY] AGENT_ROUTER_KEY OK (len="+std::to_string(key.size())+")");
    RefreshProcessPath(profile);
    if(!MakeDirs(bin)){ Log("[FAIL] Khong tao duoc thu muc "+bin); return 1; }
    SetEnvironmentVariableA("CODEX_AR_BIN",bin.c_str());
    std::string runtimeNode=home+"\\runtime\\node";
    SetEnvironmentVariableA("CODEX_AR_NODE_DIR", runtimeNode.c_str());
    bool allOk=true;
    // [1/3] Node - official zip (signed by OpenJS Foundation), no MSI
    Log("[1/3] Node.js v22 LTS & npm (zip chinh thuc) ...");
    RefreshProcessPath(profile);
    if(CommandWorks("node -v")) Log("[1/3] Node da co: "+Trim([&]{std::string o;RunCapture("node -v",o);return o;}()));
    else {
        Log("[1/3] Tai Node zip chinh thuc tu nodejs.org (qua SHASUMS256.txt)...");
        RunPowerShellFile("codex-ar-node.ps1",NODE_PS1);
        RefreshProcessPath(profile);
        if(FileExists(runtimeNode+"\\node.exe")){ AddUserPath(runtimeNode); RefreshProcessPath(profile); }
        if(CommandWorks("node -v")) Log("[1/3] Node OK"); else { Log("[1/3][FAIL] Node van chua co."); allOk=false; }
    }
    if(FileExists(runtimeNode+"\\node.exe")) AddUserPath(runtimeNode);
    // [2/3] Git & Ripgrep - info only, NEVER auto-install (avoid Smart App Control popup for unsigned MSYS2 DLLs)
    Log("[2/3] Git & Ripgrep (chi kiem tra, khong cai tu dong) ...");
    RefreshProcessPath(profile);
    if(CommandWorks("git --version")) Log("[INFO] Git da co san"); else Log("[INFO] Bo qua Git (khong bat buoc)");
    if(CommandWorks("rg --version") || FileExists(bin+"\\rg.exe")) Log("[INFO] Ripgrep da co san"); else Log("[INFO] Bo qua Ripgrep (khong bat buoc)");
    // [3/3] Codex CLI via npm.cmd from the extracted zip
    Log("[3/3] OpenAI Codex CLI (@openai/codex) ...");
    RefreshProcessPath(profile);
    if(CommandWorks("codex --version")) Log("[3/3] Codex da co.");
    else {
        std::string npmExe;
        std::vector<std::string> cand = { runtimeNode+"\\npm.cmd", "C:\\Program Files\\nodejs\\npm.cmd" };
        for(auto &c: cand){ if(FileExists(c)){ npmExe=c; break; } }
        std::string npmCmd = npmExe.empty() ? std::string("cmd /c npm install -g @openai/codex@latest") : ("cmd /c \"\""+npmExe+"\" install -g @openai/codex@latest\"");
        RunConsole(npmCmd); RefreshProcessPath(profile);
        if(CommandWorks("codex --version") || FileExists(runtimeNode+"\\codex.cmd")) Log("[3/3] Codex OK"); else { Log("[3/3][FAIL] Codex van chua co."); allOk=false; }
    }
        // Config files
    Log("[CONFIG] Ghi config.toml + model-catalog.local.json ...");
    bool cfgOk=WriteTextFile(home+"\\model-catalog.local.json", EMBEDDED_CATALOG);
    bool cfg2=WriteTextFile(home+"\\config.toml", BuildConfigToml(profile));
    bool launchOk=WriteTextFile(bin+"\\codex-ar.cmd", BuildLauncher());
    if(cfgOk&&cfg2&&launchOk) Log("[CONFIG] OK"); else { Log("[CONFIG][FAIL] Ghi file that bai."); allOk=false; }
    if(!AddUserPath(bin)) Log("[WARN] Khong them duoc bin vao PATH nguoi dung.");
    // Shortcut
    std::string desktop=GetDesktop();
    std::string linkPath=desktop+"\\Codex - AgentRouter.lnk";
    bool scOk=CreateShortcut(bin+"\\codex-ar.cmd", desktop, linkPath);
    if(scOk) Log("[SHORTCUT] OK"); else { Log("[SHORTCUT][FAIL] Khong tao duoc shortcut."); allOk=false; }
    if(!allOk){ Log("[FAIL] Cai dat chua hoan tat 100%, KHONG tu huy file cai dat."); return 1; }
    Log("[SUCCESS] Cai dat hoan tat. Mo terminal moi va go: codex-ar");
    if(!noSelfDelete) SelfDelete();
    else Log("[INFO] Co --no-self-delete, giu lai file cai dat.");
    return 0;
}
