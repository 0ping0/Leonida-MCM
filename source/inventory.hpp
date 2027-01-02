#pragma once
// Read-only bounded catalog; only manifest files and PE resource metadata.
#include "pe_version.hpp"
#include <iterator>
namespace mcm {
namespace fs=std::filesystem;
struct Installed {std::string id,name,version,source; bool disabled=false,package=false,resources=false;std::string description,description_ru,website;};
struct InstalledList {std::vector<Installed> entries;bool available=false,partial=false;};
// Only a manifest-backed, active package may inherit its exact registration's
// author URL. Do not infer identity from a flat plugin filename or title.
inline std::string installed_website(const Installed& item,const Session& session){
    if(website_valid(item.website))return item.website;
    if(!item.package||item.disabled||item.id.empty())return {};
    auto m=session.registered().find(item.id);
    return m!=session.registered().end()?website_url(m->second.website):std::string{};
}
struct WebsiteTarget {std::string source,url;bool operator==(const WebsiteTarget&)const=default;};
inline std::optional<WebsiteTarget> website_target(const Installed& item,const Session& session){
    auto url=installed_website(item,session);
    if(item.source.empty()||url.empty())return {};
    return WebsiteTarget{item.source,std::move(url)};
}
inline bool website_current(const WebsiteTarget& target,const InstalledList& items,const Session& session){
    if(!website_valid(target.url)||target.source.empty())return false;
    auto found=std::find_if(items.entries.begin(),items.entries.end(),[&](const auto& item){return item.source==target.source;});
    return found!=items.entries.end()&&website_target(*found,session)==target&&
        std::none_of(std::next(found),items.entries.end(),[&](const auto& item){return item.source==target.source;});
}
inline std::string path_text(const fs::path& p){auto x=p.u8string();return {reinterpret_cast<const char*>(x.data()),x.size()};}
inline std::string ascii_lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline bool package_id(const std::string& id){
    if(!id_ok(id)||id.front()=='.'||id.front()=='_'||id.front()=='-'||id.back()=='.'||id.find("..")!=std::string::npos)return false;
    auto s=ascii_lower(id);auto stem=s.substr(0,s.find('.'));
    return s!="lib"&&s!="examples"&&stem!="con"&&stem!="prn"&&stem!="aux"&&stem!="nul"&&!(stem.size()==4&&(stem.starts_with("com")||stem.starts_with("lpt"))&&stem.back()>='1'&&stem.back()<='9');
}
inline std::string inventory_plain(std::string v,size_t maximum){
    if(!text_ok(v,maximum)||v.find_first_not_of(' ')==std::string::npos)return {};
    // Reject invisible control/bidi overrides, including decoded C1 controls.
    for(size_t i=0;i<v.size();++i){
        auto c=static_cast<unsigned char>(v[i]);
        if(c==0xc2&&i+1<v.size()&&(static_cast<unsigned char>(v[i+1])>=0x80&&static_cast<unsigned char>(v[i+1])<=0x9f))return {};
        if(c==0xe2&&i+2<v.size()){
            auto b=static_cast<unsigned char>(v[i+1]),d=static_cast<unsigned char>(v[i+2]);
            if((b==0x80&&((d>=0x8b&&d<=0x8f)||(d>=0xaa&&d<=0xae)))||(b==0x81&&d>=0xa0&&d<=0xaf))return {};
        }
    }
    return v;
}
inline std::string inventory_version(std::string v){return inventory_plain(std::move(v),64);}
inline std::string inventory_description(std::string v){
    // Flatten author-provided whitespace and bound the read-only information.
    for(auto& c:v)if(c=='\n'||c=='\r'||c=='\t')c=' ';
    if(inventory_plain(v,4096).empty())return {};
    for(auto& c:v)if(c=='~')c=' '; // do not interpret author data as UI markup
    if(!text_ok(v,4096)||v.find_first_not_of(' ')==std::string::npos)return {};
    if(v.size()>160){size_t n=157;while(n&&(static_cast<unsigned char>(v[n])&0xc0)==0x80)--n;v.resize(n);v+="...";}
    return v;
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
// Only a single explicitly declared, ordinary native plugin can supply a
// missing package version. Never guess from filenames, script comments,
// arbitrary binary strings, or competing plugin versions.
inline std::string package_version(const fs::path& p,const J& manifest){
    auto declared=inventory_version(str(manifest,"version"));
    if(!declared.empty())return declared;
    auto plugins=manifest.find("plugins");
    if(plugins==manifest.end()||!plugins->is_array()||plugins->size()!=1||!(*plugins)[0].is_string())return {};
    auto name=(*plugins)[0].get<std::string>();
    if(!text_ok(name,192)||name.find(':')!=std::string::npos||name.find('\\')!=std::string::npos)return {};
    auto rel=fs::path(std::u8string(reinterpret_cast<const char8_t*>(name.data()),name.size()));
    if(rel.is_absolute()||rel.has_root_path())return {};
    size_t depth=0;for(const auto& part:rel)if(++depth>8||!package_id(path_text(part)))return {};
    const auto ext=ascii_lower(path_text(rel.extension()));
    if(ext!=".asi"&&ext!=".dll")return {};
    auto full=p/rel;
    if(!ordinary_chain(full.parent_path())||!ordinary(full,false,false))return {};
    return inventory_version(pe::version(full));
}
inline InstalledList inventory(const fs::path& packages,const fs::path& runner){
    InstalledList out;try{
        if(packages.empty()||runner.empty()||!packages.is_absolute()||!runner.is_absolute()||packages.filename()!="packages"||!ordinary_chain(packages)||!ordinary_chain(runner))return out;
        out.available=true;size_t examined=0;std::set<std::string> seen_packages,seen_native;
        auto walk=[&](const fs::path& dir,auto visitor){
            std::error_code ec;if(!fs::exists(dir,ec)){if(ec)out.partial=true;return;}if(!ordinary_chain(dir)){out.partial=true;return;}
            fs::directory_iterator it(dir,ec),end;for(;!ec&&it!=end;it.increment(ec)){
                if(++examined>512||out.entries.size()>=128){out.partial=true;break;}visitor(it->path());
            }if(ec)out.partial=true;
        };
        auto pkg=[&](const fs::path& p,bool disabled){
            auto id=path_text(p.filename());auto key=ascii_lower(id);if(!package_id(id)||key=="mcm"||seen_packages.contains(key)||!ordinary(p,true,false))return;
            auto raw=manifest_text(p/"vise.mod.json");if(!raw)return;
            auto j=parse(view(*raw));if(!j||str(*j,"schema")!="vise.mod.v1"||str(*j,"id")!=id)return;
            auto n=str(*j,"name",id.c_str());if(!text_ok(n,96))n=id;auto v=package_version(p,*j);
            // A valid active package's explicitly declared native
            // plugin wins over same basename in the legacy flat locations.
            if(!disabled){
                auto declared=j->find("plugins");
                if(declared!=j->end()&&declared->is_array()&&declared->size()<=64)
                    for(auto& d:*declared){
                        if(!d.is_string())continue;
                        auto name=d.get<std::string>();if(!text_ok(name,192)||name.find(':')!=std::string::npos||name.find('\\')!=std::string::npos)continue;
                        auto rel=fs::path(std::u8string(reinterpret_cast<const char8_t*>(name.data()),name.size()));if(rel.is_absolute()||rel.has_root_path())continue;
                        size_t depth=0;bool bad=false;for(const auto& part:rel)if(++depth>8||!package_id(path_text(part)))bad=true;
                        if(bad||ascii_lower(path_text(rel.extension()))!=".asi")continue;
                        if(seen_native.size()>=256){out.partial=true;break;}
                        seen_native.insert(ascii_lower(path_text(rel.filename())));
                    }
            }
            seen_packages.insert(key);
            out.entries.push_back({id,n,v,disabled?"packages/.disabled/"+id:"packages/"+id,disabled,true,false,inventory_description(str(*j,"description")),inventory_description(str(*j,"description_ru")),website_url(str(*j,"website"))});
        };
        walk(packages,[&](auto p){pkg(p,false);});
        walk(packages/".disabled",[&](auto p){pkg(p,true);});
        auto flat=[&](const fs::path& p,std::string ext,std::string source){
            if(ascii_lower(path_text(p.extension()))!=ext||!ordinary(p,false,false))return;
            auto name=path_text(p.filename());if(!text_ok(name,96))return;
            auto id=ascii_lower(path_text(p.stem()));
            if(id=="vise-menu"||id=="vise-luau"||id=="vise-vfs"||id=="vise-mnk"||id=="vise-textures")return;
            auto v=std::string{};
            if(ext==".asi"||ext==".dll"){
                if(ext==".asi"&&!seen_native.insert(ascii_lower(name)).second)return;
                v=pe::version(p);
            }
            out.entries.push_back({"",name,v,source+"/"+name,false,false,false});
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
            auto n=str(*j,"name",id.c_str());if(!text_ok(n,96))n=id;auto v=package_version(p,*j);
            out.entries.push_back({"",n,v,"mods/"+id,false,false,false,inventory_description(str(*j,"description")),inventory_description(str(*j,"description_ru")),website_url(str(*j,"website"))});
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
