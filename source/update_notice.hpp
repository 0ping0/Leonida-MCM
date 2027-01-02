#pragma once
#include <leonida/core.hpp>
#include <array>
#include <atomic>
#include <memory>
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#endif

namespace mcm {
// Three numeric stable SemVer components only. No remote text is rendered.
inline constexpr std::string_view McmVersion="0.1.3";
using ReleaseVersion=std::array<unsigned,3>;
inline std::optional<ReleaseVersion> release_version(std::string_view tag){
    if(!tag.empty()&&tag.front()=='v')tag.remove_prefix(1);
    ReleaseVersion result{};
    for(size_t i=0;i<result.size();++i){
        auto end=tag.find('.');auto part=tag.substr(0,end);
        if(part.empty()||part.size()>6||(part.size()>1&&part.front()=='0'))return {};
        for(char c:part){if(c<'0'||c>'9')return {};result[i]=10*result[i]+unsigned(c-'0');}
        if(i==2){if(end!=std::string_view::npos)return {};}
        else{if(end==std::string_view::npos)return {};tag.remove_prefix(end+1);}
    }return result;
}
inline std::optional<ReleaseVersion> published_release(std::string_view body){
    if(body.empty()||body.size()>256*1024)return {};
    auto j=J::parse(body,nullptr,false);if(j.is_discarded()||!j.is_object())return {};
    auto d=j.find("draft"),p=j.find("prerelease"),t=j.find("tag_name");
    if(d==j.end()||p==j.end()||t==j.end()||!d->is_boolean()||!p->is_boolean()||!t->is_string()||d->get<bool>()||p->get<bool>())return {};
    return release_version(t->get_ref<const std::string&>());
}
inline uint64_t pack_release(ReleaseVersion v){return (uint64_t(v[0])<<40)|(uint64_t(v[1])<<20)|v[2];}
inline ReleaseVersion unpack_release(uint64_t v){return {unsigned(v>>40),unsigned((v>>20)&0xfffff),unsigned(v&0xfffff)};}
inline std::string release_text(uint64_t v){auto parts=unpack_release(v);return std::to_string(parts[0])+"."+std::to_string(parts[1])+"."+std::to_string(parts[2]);}
inline constexpr uint64_t ReleaseCheckFailed=UINT64_MAX;
enum class ReleaseState { Unknown, Current, UpdateAvailable, Experimental };
inline ReleaseState release_state(uint64_t encoded,std::string_view current=McmVersion){
    const auto installed=release_version(current);if(!encoded||encoded==ReleaseCheckFailed||!installed)return ReleaseState::Unknown;
    auto published=unpack_release(encoded-1);
    if(published>*installed)return ReleaseState::UpdateAvailable;
    if(published<*installed)return ReleaseState::Experimental;
    return ReleaseState::Current;
}
struct UpdateNotice {
    std::shared_ptr<std::atomic<uint64_t>> result;
    bool started=false,shown=false;Time last{},since{},visible_since{},gameplay_at{};
    std::string title,body;
    bool ready(Time now){
        if(last==Time{}||now-last>std::chrono::seconds(1))since=now;
        last=now;return now-since>=std::chrono::seconds(8);
    }
    void reset(){result.reset();started=shown=false;last=since=visible_since=gameplay_at={};title.clear();body.clear();}
    static constexpr auto duration=std::chrono::seconds(12);
    unsigned seconds_left(Time now)const{
        if(visible_since==Time{}||now-visible_since>=duration)return 0;
        if(now<visible_since)return unsigned(duration.count());
        return unsigned(std::chrono::ceil<std::chrono::seconds>(duration-(now-visible_since)).count());
    }
    bool visible(Time now,bool active){
        if(active||title.empty()||gameplay_at==Time{}||now-gameplay_at>std::chrono::seconds(1))return false;
        if(visible_since==Time{})visible_since=now;
        if(now-visible_since>=duration){title.clear();body.clear();return false;}
        return true;
    }
    uint64_t pending()const{return !shown&&result?result->load(std::memory_order_acquire):0;}
#ifdef _WIN32
    struct Internet {HINTERNET value=nullptr;~Internet(){if(value)WinHttpCloseHandle(value);}};
    static uint64_t fetch() {
        // Fixed public GitHub endpoint; OS TLS verification; no auth, cookies,
        // redirect, URLs from response, file downloads, or game information.
        Internet session{WinHttpOpen(L"Leonida-MCM/0.1.3",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
        if(!session.value||!WinHttpSetTimeouts(session.value,3000,3000,3000,3000))return 0;
        Internet connection{WinHttpConnect(session.value,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0)};if(!connection.value)return 0;
        Internet request{WinHttpOpenRequest(connection.value,L"GET",L"/repos/0ping0/Leonida-MCM/releases/latest",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};
        if(!request.value)return 0;
        DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
        if(!WinHttpSetOption(request.value,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled))return 0;
        constexpr wchar_t accept[]=L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
        if(!WinHttpSendRequest(request.value,accept,DWORD(std::size(accept)-1),WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(request.value,nullptr))return 0;
        DWORD status=0,size=sizeof status;if(!WinHttpQueryHeaders(request.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)||status!=200)return 0;
        std::string body;char buffer[4096];auto deadline=Clock::now()+std::chrono::seconds(8);
        for(;;){DWORD count=0;if(Clock::now()>=deadline||!WinHttpReadData(request.value,buffer,sizeof buffer,&count))return 0;
            if(!count)break;if(body.size()+count>256*1024)return 0;body.append(buffer,count);}
        auto v=published_release(body);return v?pack_release(*v)+1:0;
    }
    struct Work {std::shared_ptr<std::atomic<uint64_t>> result;HMODULE module=nullptr;};
    static DWORD WINAPI run(void* data){
        // No Adapter/game access from this worker. Independent result lifetime
        // and a module reference keep code valid even if VISE unloads MCM.
        HMODULE module=nullptr;
        {std::unique_ptr<Work> work(static_cast<Work*>(data));module=work->module;
            try{auto v=fetch();work->result->store(v?v:ReleaseCheckFailed,std::memory_order_release);}catch(...){work->result->store(ReleaseCheckFailed,std::memory_order_release);} }
        FreeLibraryAndExitThread(module,0);return 0;
    }
#endif
    void start_once() noexcept {
        if(started)return;started=true;
#if defined(_WIN32) && !defined(MCM_PAUSE_TEST)
        try{
            auto value=std::make_shared<std::atomic<uint64_t>>(0);auto work=std::make_unique<Work>();work->result=value;
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&run),&work->module))return;
            HMODULE module=work->module;auto ptr=work.release();
            HANDLE thread=CreateThread(nullptr,0,run,ptr,0,nullptr);
            if(!thread){delete ptr;FreeLibrary(module);return;}CloseHandle(thread);result=std::move(value);
        }catch(...){}
#endif
    }
};
}
