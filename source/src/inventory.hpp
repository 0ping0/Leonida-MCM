#pragma once
// Read-only bounded catalog; never opens scripts or executable payloads.
namespace mcm {
namespace fs=std::filesystem;
struct Installed {std::string id,name,version,source; bool disabled=false,package=false,resources=false;};
struct InstalledList {std::vector<Installed> entries;bool available=false,partial=false;};
inline std::string path_text(const fs::path& p){auto x=p.u8string();return {reinterpret_cast<const char*>(x.data()),x.size()};}
inline std::string ascii_lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline bool package_id(const std::string& id){
    if(!id_ok(id)||id.front()=='.'||id.front()=='_'||id.front()=='-'||id.back()=='.'||id.find("..")!=std::string::npos)return false;
    auto s=ascii_lower(id);auto stem=s.substr(0,s.find('.'));
    return s!="lib"&&s!="examples"&&stem!="con"&&stem!="prn"&&stem!="aux"&&stem!="nul"&&!(stem.size()==4&&(stem.starts_with("com")||stem.starts_with("lpt"))&&stem.back()>='1'&&stem.back()<='9');
}
inline std::optional<std::string> manifest_text(const fs::path& p){
    if(!ordinary(p,false,false))return {};
    constexpr size_t cap=16384;
    std::string data(cap+1,'\0');
#if defined(_WIN32)
    HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return {};
    BY_HANDLE_FILE_INFORMATION info{};DWORD got=0;
    bool ok=GetFileInformationByHandle(f,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&info.nFileSizeHigh==0&&info.nFileSizeLow<=cap&&ReadFile(f,data.data(),DWORD(data.size()),&got,nullptr)&&got==info.nFileSizeLow;
    CloseHandle(f);if(!ok)return {};data.resize(got);
#else
    std::ifstream f(p,std::ios::binary);if(!f)return {};f.read(data.data(),static_cast<std::streamsize>(data.size()));auto n=f.gcount();if(n<0||size_t(n)>cap||!f.eof())return {};data.resize(size_t(n));
#endif
    return data;
}
inline bool ordinary_chain(fs::path p){for(;!p.empty();){if(!ordinary(p,true,false))return false;auto next=p.parent_path();if(next==p)break;p=std::move(next);}return true;}
inline InstalledList inventory(const fs::path& packages,const fs::path& runner){
    InstalledList out;try{
        if(packages.empty()||runner.empty()||!packages.is_absolute()||!runner.is_absolute()||packages.filename()!="packages"||!ordinary_chain(packages)||!ordinary_chain(runner))return out;
        out.available=true;size_t examined=0;
        auto walk=[&](const fs::path& dir,auto visitor){
            std::error_code ec;if(!fs::exists(dir,ec)){if(ec)out.partial=true;return;}if(!ordinary_chain(dir)){out.partial=true;return;}
            fs::directory_iterator it(dir,ec),end;for(;!ec&&it!=end;it.increment(ec)){
                if(++examined>512||out.entries.size()>=128){out.partial=true;break;}visitor(it->path());
            }if(ec)out.partial=true;
        };
        auto pkg=[&](const fs::path& p,bool disabled){
            auto id=path_text(p.filename());if(!package_id(id)||id=="mcm"||!ordinary(p,true,false))return;
            auto raw=manifest_text(p/"vise.mod.json");if(!raw)return;
            auto j=parse(view(*raw));if(!j||str(*j,"schema")!="vise.mod.v1"||str(*j,"id")!=id)return;
            auto n=str(*j,"name",id.c_str());if(!text_ok(n,96))n=id;auto v=str(*j,"version");if(!text_ok(v,64,true))v.clear();
            out.entries.push_back({id,n,v,disabled?"packages/.disabled/"+id:"packages/"+id,disabled,true,false});
        };
        walk(packages,[&](auto p){pkg(p,false);});
        walk(packages/".disabled",[&](auto p){pkg(p,true);});
        auto flat=[&](const fs::path& p,std::string ext,std::string source){
            if(ascii_lower(path_text(p.extension()))!=ext||!ordinary(p,false,false))return;
            auto name=path_text(p.filename());if(!text_ok(name,96))return;
            auto id=ascii_lower(path_text(p.stem()));
            if(id=="vise-menu"||id=="vise-luau"||id=="vise-vfs"||id=="vise-mnk"||id=="vise-textures")return;
            out.entries.push_back({"",name,"",source+"/"+name,false,false,false});
        };
        walk(runner/"plugins",[&](auto p){flat(p,".asi","plugins");});
        walk(packages.parent_path()/"scripts",[&](auto p){flat(p,".luau","scripts");});
        walk(runner/"mods",[&](auto p){
            // VISE's secondary native loader recognizes flat mods/*.asi; DLL/Luau names may be dependencies or other-loader files.
            auto ext=ascii_lower(path_text(p.extension()));
            if(ext==".asi"||ext==".dll"||ext==".luau"){flat(p,ext,"mods");return;}
            if(!ordinary(p,true,false))return;
            auto id=path_text(p.filename());auto key=ascii_lower(id);
            if(key=="stream"||key=="textures"||key=="patches"||key=="overrides"||key=="common"||key=="platform"||key=="g"){return;}
            // An explicit VISE-style manifest in a non-package directory is evidence of a named folder, not VISE package loading.
            if(!package_id(id))return;
            auto raw=manifest_text(p/"vise.mod.json");if(!raw)return;
            auto j=parse(view(*raw));if(!j||str(*j,"schema")!="vise.mod.v1"||str(*j,"id")!=id)return;
            auto n=str(*j,"name",id.c_str());if(!text_ok(n,96))n=id;auto v=str(*j,"version");if(!text_ok(v,64,true))v.clear();
            out.entries.push_back({"",n,v,"mods/"+id,false,false,false});
        });

    }catch(...){out.partial=true;}
    return out;
}
inline std::pair<fs::path,fs::path> module_roots(){
#if defined(_WIN32)
    wchar_t m[32768]{},c[32768]{};HMODULE self=nullptr;
    // The executing image location, not the current directory or any user-configured path.
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&module_roots),&self))return {};
    auto core=GetModuleHandleW(L"vise_core.dll");if(!core)return {};
    auto n=GetModuleFileNameW(self,m,DWORD(std::size(m))),k=GetModuleFileNameW(core,c,DWORD(std::size(c)));
    if(!n||!k||n>=std::size(m)||k>=std::size(c))return {};
    fs::path bin(m),runner=fs::path(c).parent_path();auto plugins=bin.parent_path(),own=plugins.parent_path(),packages=own.parent_path();
    if(ascii_lower(path_text(bin.filename()))!="mcm.asi"||plugins.filename()!=L"plugins"||own.filename()!=L"mcm"||packages.filename()!=L"packages"||!ordinary_chain(plugins)||!ordinary_chain(runner)||!ordinary(bin,false,false))return {};
    // Only the documented default runner root; avoid following custom paths or reading INI.
    std::error_code ec;if(!fs::equivalent(packages.parent_path(),runner,ec)||ec)return {};
    return {packages,runner};
#else
    return {};
#endif
}
}
