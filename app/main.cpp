#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <winhttp.h>
#include <tlhelp32.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <mutex>
#include <atomic>
#include <regex>
#include <set>
#include <map>
#include <chrono>
#include <algorithm>
#include <cmath>
#include "vendor/json.hpp"
using json = nlohmann::json;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

struct Handle {
    HANDLE h = nullptr;
    Handle() = default;
    explicit Handle(HANDLE value) : h(value) {}
    ~Handle() { reset(); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    void reset(HANDLE value = nullptr) { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); h = value; }
    operator HANDLE() const { return h; }
};
struct Internet {
    HINTERNET h = nullptr;
    explicit Internet(HINTERNET value) : h(value) {}
    ~Internet() { if(h) WinHttpCloseHandle(h); }
    operator HINTERNET() const { return h; }
};
std::string utf8(const std::wstring& value) {
    if(value.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8,0,value.data(),(int)value.size(),nullptr,0,nullptr,nullptr);
    std::string out(n,0); WideCharToMultiByte(CP_UTF8,0,value.data(),(int)value.size(),out.data(),n,nullptr,nullptr); return out;
}
std::wstring wide(const std::string& value) {
    if(value.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),(int)value.size(),nullptr,0);
    if(!n) throw std::runtime_error("Invalid UTF-8 text");
    std::wstring out(n,0); MultiByteToWideChar(CP_UTF8,0,value.data(),(int)value.size(),out.data(),n); return out;
}
std::wstring quote(const std::wstring& value) {
    std::wstring out=L"\""; size_t slashes=0;
    for(wchar_t c:value) {
        if(c==L'\\') { ++slashes; continue; }
        out.append(slashes*(c==L'"'?2:1),L'\\'); slashes=0;
        if(c==L'"') out+=L'\\'; out+=c;
    }
    out.append(slashes*2,L'\\'); return out+L'"';
}
std::string readText(const fs::path& path) {
    std::ifstream f(path,std::ios::binary);
    if(!f) throw std::runtime_error("Cannot read "+path.string());
    std::string s((std::istreambuf_iterator<char>(f)),{});
    if(s.compare(0,3,"\xef\xbb\xbf")==0) s.erase(0,3);
    return s;
}
void writeText(const fs::path& path,const std::string& text) {
    std::ofstream f(path,std::ios::binary|std::ios::trunc);
    if(!f || !(f<<text)) throw std::runtime_error("Cannot write "+path.string());
}
fs::path exePath() { wchar_t p[32768]; DWORD n=GetModuleFileNameW(nullptr,p,32768); return std::wstring(p,n); }
std::wstring lower(std::wstring s) { std::transform(s.begin(),s.end(),s.begin(),::towlower); return s; }
std::wstring rootKey(const fs::path& root) {
    uint64_t h=14695981039346656037ull; for(wchar_t c:lower(root.wstring())) { h^=c; h*=1099511628211ull; }
    std::wostringstream out; out<<std::hex<<h; return out.str();
}

struct GpuSmi {
    std::string id;

    std::string run(const std::wstring& arguments) const {
        wchar_t system[MAX_PATH];
        if (!GetSystemDirectoryW(system, MAX_PATH)) return {};
        auto executable = (fs::path(system) / L"nvidia-smi.exe").wstring();
        auto command = quote(executable) + (id.empty() ? std::wstring() : L" -i " + quote(wide(id))) + L" " + arguments;
        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        HANDLE reader, writer;
        if (!CreatePipe(&reader, &writer, &inherit, 0)) return {};
        Handle read(reader), write(writer);
        if (!SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0)) return {};
        Handle input(CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&inherit,OPEN_EXISTING,0,nullptr));
        if (input.h == INVALID_HANDLE_VALUE) return {};
        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = input;
        startup.hStdOutput = startup.hStdError = write;
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                            CREATE_NO_WINDOW, nullptr, system, &startup, &process)) return {};
        Handle child(process.hProcess), thread(process.hThread);
        write.reset();
        if (WaitForSingleObject(child, 2000) != WAIT_OBJECT_0) {
            TerminateProcess(child, 1);
            return {};
        }
        DWORD code = 1;
        if (!GetExitCodeProcess(child, &code) || code != 0) return {};
        char buffer[4096];
        DWORD size = 0;
        if (!ReadFile(read, buffer, sizeof(buffer), &size, nullptr)) return {};
        return std::string(buffer, size);
    }

    // Selects the first GPU whose full nvidia-smi name matches, ignoring case.
    // Comparing the full name keeps a Ti or laptop variant from matching the base model.
    bool init(const std::string& name, bool exact = false) {
        id.clear();
        std::istringstream gpus(name.empty() ? std::string() : run(L"--query-gpu=uuid,name --format=csv,noheader"));
        for (std::string line; std::getline(gpus, line);) {
            line.erase(line.find_last_not_of(" \r\t") + 1);
            auto comma = line.find(", ");
            if (comma == std::string::npos) continue;
            auto uuid = line.substr(0, comma);
            if (!std::regex_match(uuid, std::regex("GPU-[A-Fa-f0-9-]+"))) continue;
            if (lower(wide(line.substr(comma + 2))) == lower(wide(name))) { id = uuid; return true; }
        }
        if (exact) return false;
        id = "0";
        return true;
    }

    unsigned limit(unsigned* minimum = nullptr, unsigned* maximum = nullptr) const {
        auto fields = minimum ? L"power.limit,power.min_limit,power.max_limit" : L"power.limit";
        auto output = run(std::wstring(L"--query-gpu=") + fields + L" --format=csv,noheader,nounits");
        std::replace(output.begin(), output.end(), ',', ' ');
        std::istringstream values(output);
        auto readWatts = [&]() -> unsigned {
            double watts = 0;
            if (!(values >> watts) || watts <= 0 || watts > 10000) return 0;
            return (unsigned)std::lround(watts * 1000);
        };
        unsigned current = readWatts();
        if (minimum) {
            *minimum = readWatts();
            *maximum = readWatts();
            if (!*minimum || !*maximum) return 0;
        }
        return current;
    }

    bool change(unsigned milliwatts) const {
        auto watts = std::to_wstring(milliwatts / 1000) + L"." + std::to_wstring(1000 + milliwatts % 1000).substr(1);
        return !run(L"-pl " + watts).empty() && std::abs((int)limit() - (int)milliwatts) <= 1000;
    }
};

struct Config {
    fs::path root,profile,logs,router,yaml,pid;
    std::string gpuName,name,displayName;
    bool power=false,manual=false;
    unsigned watts=0;
    std::set<std::wstring> engines;

    Config(fs::path base,const std::string& requested) :
        root(fs::absolute(base).lexically_normal()),name(requested),manual(!requested.empty()) {
        const auto catalog=json::parse(readText(root/L"profiles/profiles.json"));
        const auto& profiles=catalog.at("profiles");
        if(!profiles.is_object()) throw std::runtime_error("Expected a profiles object in profiles/profiles.json");
        if(!manual) {
            // The supplied backends target device 0, not an arbitrary matching secondary GPU.
            auto gpu=GpuSmi{"0"}.run(L"--query-gpu=name --format=csv,noheader");
            gpu.erase(gpu.find_last_not_of(" \r\n\t")+1);
            if(gpu.empty()) throw std::runtime_error("Cannot detect NVIDIA GPU 0. Check nvidia-smi or start with --profile <id>.");
            for(const auto& [id,item]:profiles.items()) {
                if(lower(wide(item.value("gpu_name","")))!=lower(wide(gpu))) continue;
                if(!name.empty()) throw std::runtime_error("Multiple profiles match "+gpu+". Start with --profile <id>.");
                name=id;
            }
            if(name.empty()) throw std::runtime_error("No profile found for "+gpu+". Add one to profiles/profiles.json.");
        }
        if(!profiles.contains(name)||!std::regex_match(name,std::regex("[A-Za-z0-9_-]+")))
            throw std::runtime_error("Unknown or invalid profile in profiles/profiles.json: "+name);
        const auto& entry=profiles.at(name);
        displayName=entry.value("display_name",name);
        if(displayName.find_first_not_of(" \t\r\n")==std::string::npos) displayName=name;
        gpuName=entry.at("gpu_name").get<std::string>();
        const fs::path config=wide(entry.at("config").get<std::string>());
        if(gpuName.empty()||config.parent_path()!=fs::path(wide(name))||config.has_root_path()||
           (config.extension()!=L".yaml" && config.extension()!=L".yml"))
            throw std::runtime_error("Expected gpu_name and config path "+name+"/<file>.yaml in profiles/profiles.json");
        profile=root/L"profiles"/wide(name); logs=profile/L"logs";
        router=root/L"runtimes/llama-swap-286-windows-amd64/llama-swap.exe";
        yaml=root/L"profiles"/config; pid=logs/L"router.pid";
        if(!fs::is_regular_file(router)||!fs::is_regular_file(yaml)) throw std::runtime_error("Selected router or configuration is missing");
        std::string source=readText(yaml);
        std::regex pattern(R"rx((?:^|\n)[ \t]+(?:cmd:[ \t]*)?["']?([^\s"']+\.exe)(?=["'\s]|$))rx",std::regex::icase);
        for(auto i=std::sregex_iterator(source.begin(),source.end(),pattern);i!=std::sregex_iterator();++i) {
            std::wstring path=wide((*i)[1]); std::replace(path.begin(),path.end(),L'/',L'\\');
            engines.insert(lower(fs::path(path).filename().wstring()));
        }
        if(entry.contains("power_limit_watts")) {
            double w=entry.at("power_limit_watts").get<double>();
            if(w<=0 || w>10000 || engines.empty())
                throw std::runtime_error("Invalid power_limit_watts or missing backend for "+name);
            power=true;
            watts=(unsigned)std::lround(w*1000);
        }
        fs::create_directories(logs);
    }
};

// The helper is a second invocation of this executable, elevated only for power writes.
// Shared state contains no command strings or file paths to execute.
// state: 1 ready, 2 limit applied, 3 stopped, 4 failed, 5 skipped (no matching GPU), 6 skipped (limit out of range).
struct SharedPower { volatile LONG state,loaded,stop,current; unsigned original; };
int powerHelper(DWORD ownerId,const std::wstring& token,const std::string& gpuName,unsigned watts) {
    Handle owner(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,ownerId));
    if(!owner.h) return 2;
    wchar_t ownerPath[32768]; DWORD length=32768;
    if(!QueryFullProcessImageNameW(owner,0,ownerPath,&length)||lower(std::wstring(ownerPath,length))!=lower(exePath().wstring())) return 2;
    Handle mapping(OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,(L"Local\\LLMPower-"+token).c_str()));
    if(!mapping.h) return 2;
    auto shared=(SharedPower*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(SharedPower));
    if(!shared) return 2;
    GpuSmi nv; bool changed=false,failed=false; unsigned original=0;
    if(!nv.init(gpuName,true)) { InterlockedExchange(&shared->state,5); UnmapViewOfFile(shared); return 0; }
    unsigned minimum=0,maximum=0;
    if(!nv.limit(&minimum,&maximum)) { InterlockedExchange(&shared->state,4); UnmapViewOfFile(shared); return 2; }
    if(watts<minimum || watts>maximum) { InterlockedExchange(&shared->state,6); UnmapViewOfFile(shared); return 0; }
    InterlockedExchange(&shared->current,(LONG)nv.limit());
    InterlockedExchange(&shared->state,1);
    unsigned ticks=0;
    while(!shared->stop && WaitForSingleObject(owner,250)==WAIT_TIMEOUT) {
        if(shared->loaded && !changed) {
            original=nv.limit(); shared->original=original;
            if(!original) { failed=true; break; }
            changed=true; // restore even if the write succeeds but verification fails
            if(!nv.change(watts)) { failed=true; break; }
            InterlockedExchange(&shared->state,2);
            InterlockedExchange(&shared->current,(LONG)nv.limit());
        } else if(!shared->loaded && changed) {
            if(!nv.change(original)) { failed=true; break; }
            changed=false; InterlockedExchange(&shared->state,1);
            InterlockedExchange(&shared->current,(LONG)nv.limit());
        }
        ++ticks;
        if(changed&&ticks%12==0) InterlockedExchange(&shared->current,(LONG)nv.limit());
        if(!changed&&ticks%40==0) {
            InterlockedExchange(&shared->current,(LONG)nv.limit());
        }
    }
    bool restored=!changed;
    for(int attempt=0;changed && attempt<3;++attempt) {
        if(nv.change(original)) { restored=true; break; } Sleep(250);
    }
    InterlockedExchange(&shared->state,failed||!restored?4:3);
    UnmapViewOfFile(shared); return failed||!restored?2:0;
}

struct PowerSession {
    Handle mapping,helper; SharedPower* shared=nullptr; std::string skipped;
    bool start(const Config& cfg) {
        if(!cfg.power) return false;
        // A different GPU model, or a limit this card does not support, skips tuning; the server still starts.
        // The elevated helper validates the model and bounds; keep its driver out of the UI process.
        GUID guid; CoCreateGuid(&guid); wchar_t text[40]; StringFromGUID2(guid,text,40);
        std::wstring token=std::to_wstring(GetCurrentProcessId())+L"-"+text;
        mapping.reset(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(SharedPower),(L"Local\\LLMPower-"+token).c_str()));
        if(!mapping.h) throw std::runtime_error("Cannot create power helper state");
        shared=(SharedPower*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(SharedPower));
        if(!shared) throw std::runtime_error("Cannot map power helper state");
        ZeroMemory(shared,sizeof(SharedPower));
        std::wstring args=L"--power-helper "+std::to_wstring(GetCurrentProcessId())+L" "+quote(token)+L" "+quote(wide(cfg.gpuName))+L" "+std::to_wstring(cfg.watts);
        SHELLEXECUTEINFOW info{sizeof(info)}; info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
        info.lpVerb=L"runas"; auto executable=exePath().wstring(); info.lpFile=executable.c_str(); info.lpParameters=args.c_str(); info.nShow=SW_HIDE;
        if(!ShellExecuteExW(&info)) throw std::runtime_error("GPU power permission was declined or the helper could not start");
        helper.reset(info.hProcess);
        for(int n=0;n<150;++n) {
            // Wait before reading the state: a skipping helper reports its reason and exits at once.
            bool exited=WaitForSingleObject(helper,100)==WAIT_OBJECT_0;
            LONG state=shared->state;
            if(state==1) return true;
            if(state==5||state==6) {
                skipped="GPU power limit skipped: "+(state==5?"no GPU named "+cfg.gpuName:std::to_string(cfg.watts/1000)+" W is outside this GPU's supported range");
                WaitForSingleObject(helper,1000);
                UnmapViewOfFile(shared); shared=nullptr; helper.reset(); mapping.reset(); return false;
            }
            if(exited||state==4) break;
        }
        throw std::runtime_error("GPU power helper failed to become ready");
    }
    bool stop() {
        if(!shared) return true;
        InterlockedExchange(&shared->stop,1);
        if(helper.h && WaitForSingleObject(helper,10000)!=WAIT_OBJECT_0) return false;
        return !helper.h || shared->state==3;
    }
    ~PowerSession() { if(shared) { stop(); UnmapViewOfFile(shared); } }
};

bool backendRunning(DWORD router,const std::set<std::wstring>& engines) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    if(snapshot.h==INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot inspect backend processes");
    PROCESSENTRY32W entry{sizeof(entry)}; std::vector<PROCESSENTRY32W> processes;
    if(Process32FirstW(snapshot,&entry)) do { processes.push_back(entry); } while(Process32NextW(snapshot,&entry));
    std::set<DWORD> family{router};
    bool added=true;
    while(added) { added=false; for(const auto& p:processes) if(family.count(p.th32ParentProcessID)&&!family.count(p.th32ProcessID)) {
        if(engines.count(lower(p.szExeFile))) return true;
        family.insert(p.th32ProcessID); added=true;
    } }
    return false;
}

HANDLE launch(const fs::path& executable,const std::wstring& args,const fs::path& root,const fs::path& output,const fs::path& error,HANDLE job=nullptr,DWORD* id=nullptr) {
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    Handle out(CreateFileW(output.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
    Handle err(CreateFileW(error.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
    Handle input(CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr));
    if(out.h==INVALID_HANDLE_VALUE||err.h==INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot open server logs");
    STARTUPINFOW si{sizeof(si)}; si.dwFlags=STARTF_USESTDHANDLES; si.hStdOutput=out; si.hStdError=err; si.hStdInput=input;
    PROCESS_INFORMATION pi{}; auto cmd=quote(executable.wstring())+L" "+args;
    if(!CreateProcessW(executable.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,root.c_str(),&si,&pi))
        throw std::runtime_error("Could not launch server: Windows error "+std::to_string(GetLastError()));
    Handle thread(pi.hThread);
    if(job&&!AssignProcessToJobObject(job,pi.hProcess)) { TerminateProcess(pi.hProcess,1); CloseHandle(pi.hProcess); throw std::runtime_error("Cannot assign server to its Windows job"); }
    if(ResumeThread(thread)==(DWORD)-1) { TerminateProcess(pi.hProcess,1); CloseHandle(pi.hProcess); throw std::runtime_error("Cannot resume server"); }
    if(id) *id=pi.dwProcessId; return pi.hProcess;
}

struct Http {
    Internet session{WinHttpOpen(L"LLM Server/1",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    Internet connection;
    explicit Http(unsigned port):connection(WinHttpConnect(session,L"127.0.0.1",(INTERNET_PORT)port,0)) {
        if(!session.h||!connection.h) throw std::runtime_error("Cannot initialize Windows HTTP client");
        WinHttpSetTimeouts(session,1000,1000,2000,2000);
    }
    std::string request(const wchar_t* method,const wchar_t* path,bool longWait=false) {
        Internet req(WinHttpOpenRequest(connection,method,path,nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0));
        if(!req.h) throw std::runtime_error("Cannot create local API request");
        if(longWait) WinHttpSetTimeouts(req,1000,1000,2000,45000);
        if(!WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(req,nullptr))
            throw std::runtime_error("Server API is unavailable");
        DWORD status=0,n=sizeof(status); WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&n,WINHTTP_NO_HEADER_INDEX);
        if(status!=200) throw std::runtime_error("Server API returned HTTP "+std::to_string(status));
        std::string body; char chunk[8192]; DWORD count=0;
        do {
            if(!WinHttpReadData(req,chunk,sizeof(chunk),&count)) throw std::runtime_error("Server response interrupted");
            body.append(chunk,count); if(body.size()>1024*1024) throw std::runtime_error("Server response exceeded limit");
        } while(count);
        return body;
    }
};
bool portFree(unsigned port) {
    WSADATA data; WSAStartup(MAKEWORD(2,2),&data); SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    BOOL exclusive=TRUE; setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&exclusive,sizeof(exclusive));
    sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(INADDR_ANY); addr.sin_port=htons((u_short)port);
    bool free=s!=INVALID_SOCKET&&bind(s,(sockaddr*)&addr,sizeof(addr))==0;
    if(s!=INVALID_SOCKET) closesocket(s); WSACleanup(); return free;
}

#include "activity-feed.h"
#include "tray-pulse.h"
constexpr UINT TrayMessage=WM_APP+1,UpdateMessage=WM_APP+2,FinishedMessage=WM_APP+3,ErrorMessage=WM_APP+4;
constexpr UINT OpenCommand=10,StartupCommand=11,UnloadCommand=12,ExitCommand=13;
struct View { bool healthy=false,unloading=false,stopping=false; unsigned limit=0; int color=103; std::string model="not loaded",error; };
struct App {
    Config cfg; unsigned port; bool monitor=false;
    HWND window=nullptr; NOTIFYICONDATAW notify{}; HICON icons[4]{};
    TrayPulse pulse;
    ActivityFeed activity;
    std::thread listener;
    bool animationReady=false,animating=false;
    ULONGLONG animationStart=0;
    Handle stopEvent{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
    std::thread worker; std::mutex mutex; View view;
    std::atomic<bool> unload{false};
    fs::path startup; UINT taskbarCreated=0;
    App(fs::path root,unsigned p,bool m,const std::string& requested):cfg(root,requested),port(p),monitor(m) {
        PWSTR folder=nullptr; if(FAILED(SHGetKnownFolderPath(FOLDERID_Startup,0,nullptr,&folder))) throw std::runtime_error("Cannot find Windows Startup folder");
        startup=fs::path(folder)/L"LLM Server.lnk"; CoTaskMemFree(folder);
    }
    bool stopping() { return WaitForSingleObject(stopEvent,0)==WAIT_OBJECT_0; }
    View snapshot() { std::lock_guard<std::mutex> lock(mutex); return view; }
    bool processing(const View& s) const {
        return activity.busy && s.healthy && !s.stopping && !s.unloading && s.color!=104;
    }
    void publish(const View& next) {
        { std::lock_guard<std::mutex> lock(mutex); view=next; }
        PostMessageW(window,UpdateMessage,0,0);
        json report={{"healthy",next.healthy},{"model",next.model},{"power_limit_watts",next.limit/1000.0},{"icon",next.color==101?"ready":next.color==102?"loaded":next.color==103?"transition":"error"},{"error",next.error}};
        report["profile"]=cfg.name;
        report["processing"]=processing(next);
        report["profile_display_name"]=cfg.displayName;
        auto text=report.dump(2); static thread_local std::string previous;
        if(text!=previous) { try { writeText(cfg.logs/L"native-tray-status.json",text); } catch(...) {} previous=text; }
    }
    void log(const std::string& message) { std::ofstream f(cfg.logs/L"native-tray.log",std::ios::app); f<<message<<'\n'; }
    void setStartup(bool enable) {
        if(!enable) { fs::remove(startup); return; }
        IShellLinkW* link=nullptr;
        if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))) throw std::runtime_error("Cannot create startup shortcut");
        auto executable=exePath().wstring(); link->SetPath(executable.c_str()); link->SetWorkingDirectory(cfg.root.c_str()); link->SetDescription(L"LLM Server"); link->SetIconLocation(executable.c_str(),0); link->SetShowCmd(SW_HIDE);
        auto arguments=L"--root "+quote(cfg.root.wstring());
        if(cfg.manual) arguments+=L" --profile "+wide(cfg.name);
        link->SetArguments(arguments.c_str());
        IPersistFile* file=nullptr; HRESULT hr=link->QueryInterface(IID_PPV_ARGS(&file));
        if(SUCCEEDED(hr)) { hr=file->Save(startup.c_str(),TRUE); file->Release(); } link->Release();
        if(FAILED(hr)) throw std::runtime_error("Cannot save startup shortcut");
    }
    void migrateStartup() {
        for(const auto& entry:fs::directory_iterator(startup.parent_path())) {
            if(entry.path().extension()!=L".lnk"||entry.path().filename().wstring().find(L"LLM Server")!=0) continue;
            IShellLinkW* link=nullptr;
            if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))) continue;
            IPersistFile* file=nullptr; wchar_t args[32768]={},target[32768]={};
            if(SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) {
                if(SUCCEEDED(file->Load(entry.path().c_str(),STGM_READ))) { link->GetArguments(args,32768); link->GetPath(target,32768,nullptr,0); }
                file->Release();
            }
            link->Release();
            bool ours=lower(args).find(lower(cfg.root.wstring()))!=std::wstring::npos || lower(target)==lower(exePath().wstring());
            if(ours) { auto old=entry.path(); setStartup(true); if(old!=startup) fs::remove(old); }
        }
    }
    HICON currentFrame() const {
        return pulse.frames[((GetTickCount64()-animationStart)/TrayPulse::intervalMs)%TrayPulse::count];
    }
    void updateIcon(bool add=false) {
        auto s=snapshot(); std::wstring model=wide(s.model);
        bool active=processing(s);
        if(active && animationReady && !animating) {
            animationStart=GetTickCount64();
            animating=SetTimer(window,1,TrayPulse::intervalMs,nullptr)!=0;
        } else if(!active && animating) {
            KillTimer(window,1); animating=false;
        }
        auto power=L"GPU power limit: "+(s.limit?std::to_wstring(s.limit/1000)+L" W":L"unavailable");
        std::wstring title=active?L"LLM Server - Processing":L"LLM Server";
        size_t budget=127-(title.size()+std::wstring(L"\nModel: \n").size()+power.size());
        if(model.size()>budget) model=model.substr(0,budget-3)+L"...";
        auto text=title+L"\nModel: "+model+L"\n"+power;
        if(add&&s.model=="not loaded"&&!s.healthy) text=L"LLM Server";
        notify.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;
        notify.hIcon=animating?currentFrame():icons[s.color-101];
        wcsncpy_s(notify.szTip,text.c_str(),_TRUNCATE);
        Shell_NotifyIconW(add?NIM_ADD:NIM_MODIFY,&notify);
        if(add) { notify.uVersion=NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION,&notify); }
    }
    void menu() {
        auto s=snapshot(); HMENU menu=CreatePopupMenu();
        auto model=L"Model: "+wide(s.model); auto power=L"GPU power limit: "+(s.limit?std::to_wstring(s.limit/1000)+L" W":L"unavailable");
        auto profileLabel=L"Profile: "+wide(cfg.displayName);
        // Win32 treats a single ampersand as a menu accelerator.
        for(size_t i=0;(i=profileLabel.find(L'&',i))!=std::wstring::npos;i+=2) profileLabel.insert(i,1,L'&');
        AppendMenuW(menu,MF_STRING|MF_GRAYED,0,profileLabel.c_str());
        AppendMenuW(menu,MF_STRING|MF_GRAYED,0,model.c_str()); AppendMenuW(menu,MF_STRING|MF_GRAYED,0,power.c_str());
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr); AppendMenuW(menu,MF_STRING,OpenCommand,L"Open web interface");
        AppendMenuW(menu,MF_STRING|(fs::exists(startup)?MF_CHECKED:0),StartupCommand,L"Start with Windows");
        AppendMenuW(menu,MF_STRING|((s.healthy&&s.model!="not loaded"&&!s.unloading&&!s.stopping)?0:MF_GRAYED),UnloadCommand,L"Unload model");
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr); AppendMenuW(menu,MF_STRING,ExitCommand,L"Exit");
        POINT p; GetCursorPos(&p); SetForegroundWindow(window);
        UINT command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);
        DestroyMenu(menu); PostMessageW(window,WM_NULL,0,0); if(command) SendMessageW(window,WM_COMMAND,command,0);
    }
    void command(UINT c) {
        try {
            if(c==OpenCommand) { auto url=L"http://127.0.0.1:"+std::to_wstring(port)+L"/ui/"; ShellExecuteW(window,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL); }
            if(c==StartupCommand) setStartup(!fs::exists(startup));
            if(c==UnloadCommand) { auto s=snapshot(); if(s.healthy&&s.model!="not loaded"&&!s.unloading) unload=true; }
            if(c==ExitCommand) { auto s=snapshot(); s.stopping=true; s.color=103; publish(s); SetEvent(stopEvent); }
        } catch(const std::exception& e) { log(e.what()); MessageBoxW(window,wide(e.what()).c_str(),L"LLM Server",MB_ICONERROR); }
    }
    void runServer() {
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        View state; Handle job,router; PowerSession power; DWORD routerId=0;
        bool ownRouter=false;
        try {
            std::unique_ptr<GpuSmi> nv;
            Http http(port); bool existing=false;
            try { auto r=json::parse(http.request(L"GET",L"/running")); existing=r.contains("running")&&r["running"].is_array(); } catch(...) {}
            if(!existing&&!monitor) {
                if(!portFree(port)) throw std::runtime_error("Port is occupied by another process; it was not stopped");
                job.reset(CreateJobObjectW(nullptr,nullptr)); JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{}; limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                if(!job.h||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))) throw std::runtime_error("Cannot create server process job");
                Handle validation(launch(cfg.router,L"-config "+quote(cfg.yaml.wstring())+L" -validate",cfg.root,cfg.logs/L"native-validation.log",cfg.logs/L"native-validation-error.log",job));
                if(WaitForSingleObject(validation,15000)!=WAIT_OBJECT_0) { TerminateProcess(validation,1); throw std::runtime_error("Configuration validation timed out"); }
                DWORD code=1; GetExitCodeProcess(validation,&code); if(code) throw std::runtime_error("Configuration validation failed; see native-validation-error.log");
                if(!stopping()) {
                    power.start(cfg);
                    if(!power.skipped.empty()) log(power.skipped);
                    if(power.helper.h) writeText(cfg.logs/L"native-power-helper.pid",std::to_string(GetProcessId(power.helper)));
                }
                if(!stopping()) {
                    router.reset(launch(cfg.router,L"-config "+quote(cfg.yaml.wstring())+L" -listen "+quote(L"0.0.0.0:"+std::to_wstring(port)),cfg.root,cfg.logs/L"llama-swap-stdout.log",cfg.logs/L"llama-swap-stderr.log",job,&routerId));
                    ownRouter=true; writeText(cfg.pid,std::to_string(routerId));
                }
            }
            if(!power.shared) { nv=std::make_unique<GpuSmi>(); nv->init(cfg.gpuName); }
            auto started=GetTickCount64(); bool everReady=existing;
            unsigned counter=0;
            while(!stopping()) {
                if(ownRouter&&WaitForSingleObject(router,0)==WAIT_OBJECT_0) throw std::runtime_error("Server exited unexpectedly; see llama-swap-stderr.log");
                if(power.shared) {
                    InterlockedExchange(&power.shared->loaded,backendRunning(routerId,cfg.engines)?1:0);
                    if(power.shared->state==4||WaitForSingleObject(power.helper,0)==WAIT_OBJECT_0) throw std::runtime_error("GPU power helper failed; power restoration was attempted");
                }
                if(counter%2==0) {
                    state.healthy=false; state.model="not loaded";
                    try {
                        auto r=json::parse(http.request(L"GET",L"/running"));
                        if(!r.contains("running")||!r["running"].is_array()) throw std::runtime_error("Invalid running-model response");
                        for(auto& m:r["running"]) if(m.value("state","")=="ready") {
                            std::string name=m.value("name",""); if(name.empty()) name=m.value("model","");
                            if(!name.empty()) { if(state.model=="not loaded") state.model=name; else state.model+=", "+name; }
                        }
                        state.healthy=true; everReady=true;
                    } catch(...) {}
                }
                if(unload.exchange(false)) {
                    state.unloading=true; publish(state);
                    try { http.request(L"POST",L"/api/models/unload",true); } catch(const std::exception& e) { log(e.what()); }
                    state.unloading=false;
                }
                if(counter%20==0) state.limit=power.shared?(unsigned)power.shared->current:(nv?nv->limit():0);
                state.color=state.healthy?(state.model=="not loaded"?101:102):103;
                if(!state.healthy&&!everReady&&GetTickCount64()-started>30000&&!monitor) throw std::runtime_error("Server startup timed out");
                publish(state); ++counter; WaitForSingleObject(stopEvent,500);
            }
        } catch(const std::exception& e) {
            state.error=e.what(); state.healthy=false; state.color=104; publish(state); log(e.what());
            PostMessageW(window,ErrorMessage,0,0);
        }
        bool failed=!state.error.empty();
        if(ownRouter) {
            if(!failed) { state.color=103; state.stopping=true; publish(state); }
            try { Http http(port); http.request(L"POST",L"/api/models/unload",true); } catch(...) {}
            // Closing the job kills router and every remaining model descendant.
            job.reset(); WaitForSingleObject(router,5000);
            try { if(fs::exists(cfg.pid)&&std::stoul(readText(cfg.pid))==routerId) fs::remove(cfg.pid); } catch(...) {}
        }
        if(!power.stop()) { state.error="GPU power restoration failed; check the driver power limit"; state.color=104; publish(state); log(state.error); PostMessageW(window,ErrorMessage,0,0); }
        if(failed&&!stopping()) WaitForSingleObject(stopEvent,INFINITE);
        PostMessageW(window,FinishedMessage,0,0); CoUninitialize();
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=(App*)GetWindowLongPtrW(w,GWLP_USERDATA);
        if(msg==WM_NCCREATE) { self=(App*)((CREATESTRUCTW*)lp)->lpCreateParams; SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)self); self->window=w; }
        if(!self) return DefWindowProcW(w,msg,wp,lp);
        if(msg==self->taskbarCreated&&self->taskbarCreated) { self->updateIcon(true); return 0; }
        switch(msg) {
            case TrayMessage:
                if(LOWORD(lp)==WM_CONTEXTMENU||LOWORD(lp)==WM_RBUTTONUP) self->menu();
                else if(LOWORD(lp)==WM_LBUTTONDBLCLK) self->command(OpenCommand);
                return 0;
            case WM_COMMAND: self->command(LOWORD(wp)); return 0;
            case UpdateMessage: self->updateIcon(); return 0;
            case WM_TIMER:
                if(wp==1 && self->animating) {
                    self->notify.uFlags=NIF_ICON;
                    self->notify.hIcon=self->currentFrame();
                    Shell_NotifyIconW(NIM_MODIFY,&self->notify);
                }
                return 0;
            case ErrorMessage: {
                auto s=self->snapshot(); self->notify.uFlags=NIF_INFO;
                wcsncpy_s(self->notify.szInfoTitle,L"LLM Server",_TRUNCATE); wcsncpy_s(self->notify.szInfo,wide(s.error).c_str(),_TRUNCATE);
                self->notify.dwInfoFlags=NIIF_ERROR; Shell_NotifyIconW(NIM_MODIFY,&self->notify); return 0;
            }
            case WM_CLOSE: self->command(ExitCommand); return 0;
            case WM_QUERYENDSESSION: SetEvent(self->stopEvent); return TRUE;
            case WM_ENDSESSION: if(wp) { SetEvent(self->stopEvent); if(self->worker.joinable()) self->worker.join(); } return 0;
            case FinishedMessage: DestroyWindow(w); return 0;
            case WM_DESTROY: KillTimer(w,1); Shell_NotifyIconW(NIM_DELETE,&self->notify); PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    int run(bool smoke) {
        int size=GetSystemMetrics(SM_CXSMICON);
        for(int i=0;i<4;++i) { icons[i]=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101+i),IMAGE_ICON,size,size,LR_DEFAULTCOLOR); if(!icons[i]) throw std::runtime_error("Embedded tray icon is missing"); }
        animationReady=pulse.build(icons[1],size);
        if(smoke) {
            for(auto icon:icons) DestroyIcon(icon);
            writeText(cfg.logs/L"native-smoke-test.json",json({
                {"ok",true},{"profile",cfg.name},{"profile_display_name",cfg.displayName},
                {"power_limit_watts",cfg.watts/1000.0},{"embedded_icons",4},
                {"backend_names",cfg.engines.size()},{"tooltip_limit",127},
                {"animation_frames",animationReady?TrayPulse::count:0}
            }).dump(2));
            return 0;
        }
        migrateStartup();
        WNDCLASSW wc{}; wc.lpfnWndProc=proc; wc.hInstance=GetModuleHandleW(nullptr); wc.lpszClassName=L"LLMServerNativeTray"; RegisterClassW(&wc);
        window=CreateWindowExW(0,wc.lpszClassName,cfg.root.c_str(),WS_OVERLAPPED,0,0,0,0,nullptr,nullptr,wc.hInstance,this);
        if(!window) throw std::runtime_error("Cannot create tray message window");
        taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
        notify.cbSize=sizeof(notify); notify.hWnd=window; notify.uID=1; notify.uCallbackMessage=TrayMessage;
        updateIcon(true); worker=std::thread([this]{runServer();});
        listener=std::thread([this]{activity.listen(port,stopEvent,window,UpdateMessage);});
        MSG msg; while(GetMessageW(&msg,nullptr,0,0)>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        SetEvent(stopEvent); if(listener.joinable()) listener.join(); if(worker.joinable()) worker.join();
        for(auto icon:icons) DestroyIcon(icon); return 0;
    }
};

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int argc=0; LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc); if(!argv) return 1;
    std::vector<std::wstring> args(argv,argv+argc); LocalFree(argv);
    if(args.size()==6&&args[1]==L"--power-helper") {
        try { return powerHelper(std::stoul(args[2]),args[3],utf8(args[4]),std::stoul(args[5])); } catch(...) { return 2; }
    }
    std::string requested;
    fs::path root=exePath().parent_path(); bool smoke=false,monitor=false; unsigned port=8080; UINT command=0;
    for(size_t n=1;n<args.size();++n) {
        if(args[n]==L"--root"&&n+1<args.size()) root=args[++n];
        else if(args[n]==L"--profile"&&n+1<args.size()) requested=utf8(args[++n]);
        else if(args[n]==L"--port"&&n+1<args.size()) port=std::stoul(args[++n]);
        else if(args[n]==L"--smoke-test") smoke=true;
        else if(args[n]==L"--monitor") monitor=true;
        else if(args[n]==L"--exit") command=ExitCommand;
        else if(args[n]==L"--unload") command=UnloadCommand;
        else return 2;
    }
    root=fs::absolute(root).lexically_normal();
    if(command) { HWND window=FindWindowW(L"LLMServerNativeTray",root.c_str()); if(!window) return 3; return PostMessageW(window,WM_COMMAND,command,0)?0:3; }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    std::wstring mutexName=L"Local\\LLMServerNative-"+rootKey(root)+(smoke?L"-test":L"");
    Handle mutex(CreateMutexW(nullptr,TRUE,mutexName.c_str())); if(GetLastError()==ERROR_ALREADY_EXISTS) { CoUninitialize(); return 0; }
    int code=0;
    try { if(!port||port>65535) throw std::runtime_error("Invalid server port"); App app(root,port,monitor,requested); code=app.run(smoke); }
    catch(const std::exception& e) { if(!smoke) MessageBoxW(nullptr,wide(e.what()).c_str(),L"LLM Server",MB_ICONERROR); code=1; }
    CoUninitialize(); return code;
}
