// JSON INI Example — VISE native startup/read-only HUD example.
// No Leonida MCM event adapter. MCM edits settings.ini independently.
#ifndef _WIN32
#error This VISE package targets Windows x64; use the portable tests for Linux.
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <string>
#include "hud.hpp"
#include "heartbeat.hpp"

namespace {
namespace fs=std::filesystem;
using namespace json_example;
const vise_host_api_v1* session=nullptr;
vise_handle_t hud{},tick{};
Config startup{};
DemoHeartbeat heartbeat;
void VISE_CALL sample_tick(void*,double) noexcept {heartbeat.mark();}
void VISE_CALL draw_active(void* user,const vise_draw_api_v1* draw) noexcept {if(heartbeat.fresh())draw_hud(user,draw); }

bool safe_dir(fs::path p) {
    for (;!p.empty();) {
        auto attr=GetFileAttributesW(p.c_str());
        if (attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||
            (attr&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        auto parent=p.parent_path();
        if (parent==p) break;
        p=std::move(parent);
    }
    return true;
}
std::optional<Config> read_own_settings() {
    // Resolve the package from the actual loaded module; do not use cwd or
    // external paths and never search other mods. Copy/rename both this ID
    // and manifest together when adapting the example for your own package.
    HMODULE self=nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
                            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&read_own_settings),&self))
        return {};
    wchar_t image[32768];
    auto length=GetModuleFileNameW(self,image,DWORD(std::size(image)));
    if (!length||length>=std::size(image)) return {};
    fs::path binary(image);
    const auto plugins=binary.parent_path(), package=plugins.parent_path();
    if (!binary.is_absolute()||plugins.filename()!=L"plugins"||
        package.filename()!=L"leonida_mcm_json_example"||
        package.parent_path().filename()!=L"packages"||!safe_dir(plugins))
        return {};
    const auto ini=package/L"settings.ini";
    // A fixed, existing INI inside our package. Reject links and open writers.
    HANDLE file=CreateFileW(ini.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
        OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if (file==INVALID_HANDLE_VALUE) return {};
    struct Guard { HANDLE h; ~Guard(){CloseHandle(h);} } guard{file};
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(file,&info)||
        (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||
        info.nNumberOfLinks!=1||info.nFileSizeHigh||info.nFileSizeLow>max_ini_bytes||
        !info.nFileSizeLow)
        return {};
    std::string bytes(info.nFileSizeLow+1,'\0');
    DWORD got=0;
    if (!ReadFile(file,bytes.data(),DWORD(bytes.size()),&got,nullptr)||
        got!=info.nFileSizeLow) return {};
    return parse_config(std::string_view(bytes.data(),got));
}
void log(const vise_host_api_v1* host,vise_log_level_t level,std::string_view s) noexcept {
    if (host&&host->log) host->log(host->ctx,level,view(s));
}
} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    try {
        if (!host||!info) return VISE_ERR_INVALID_ARG;
        if (!vise_host_compatible(host)) return VISE_ERR_ABI_MISMATCH;
        if (session) return VISE_ERR_ALREADY_REGISTERED;
        *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,
               view("JSON INI Example"),view("0.1.1"),view("SM Studio")};

        auto config=read_own_settings();
        if (!config) {
            log(host,VISE_LOG_WARN,"[JSON INI Example] Missing or invalid settings.ini; HUD disabled.");
            session=host;
            return VISE_OK; // never guess/write defaults; mod remains harmless
        }
        startup=*config;
        char line[128];
        std::snprintf(line,sizeof(line),"[JSON INI Example] Startup: enabled=%s count=%d level=%.1f",
            startup.enabled?"true":"false",startup.count,startup.level);
        log(host,VISE_LOG_INFO,line);
        if (!startup.enabled) {
            session=host;
            return VISE_OK;
        }
        int32_t available=0;
        if (!host->register_hud||!host->unregister_hud||!host->register_tick||!host->unregister_tick||!host->query_capability||
            host->query_capability(host->ctx,view("overlay_draw"),&available)!=VISE_OK||!available) {
            log(host,VISE_LOG_WARN,"[JSON INI Example] Overlay unavailable; no HUD.");
            session=host;
            return VISE_OK; // configuration/logging still work
        }
        heartbeat.reset();
        if(host->register_tick(host->ctx,sample_tick,nullptr,&tick)!=VISE_OK||!vise_handle_valid(tick)){
            if(vise_handle_valid(tick))host->unregister_tick(host->ctx,tick);
            tick={};log(host,VISE_LOG_WARN,"[JSON INI Example] Tick unavailable; HUD disabled.");session=host;return VISE_OK;
        }
        if (host->register_hud(host->ctx,draw_active,&startup,&hud)!=VISE_OK||
            !vise_handle_valid(hud)) {
            if(vise_handle_valid(hud))host->unregister_hud(host->ctx,hud);
            host->unregister_tick(host->ctx,tick);tick={};hud={};
            log(host,VISE_LOG_WARN,"[JSON INI Example] HUD registration unavailable.");
        }
        session=host;
        return VISE_OK;
    } catch(...) {
        return VISE_ERR_INTERNAL;
    }
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (session!=host||!session) return;
    if (vise_handle_valid(hud)&&host->unregister_hud)
        host->unregister_hud(host->ctx,hud);
    if(vise_handle_valid(tick)&&host->unregister_tick)host->unregister_tick(host->ctx,tick);
    tick={};hud={};heartbeat.reset();
    session=nullptr;
    // Do not write settings during shutdown. The next init reads disk.
}
