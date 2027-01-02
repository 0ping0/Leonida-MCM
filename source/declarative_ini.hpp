#pragma once
// Included after inventory.hpp. Opt-in package-local scalar INI only.
#include <charconv>
#include <cstring>
#include <limits>
#include <system_error>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#endif
namespace mcm::ini {
struct Field {std::string id,section,key;Setting schema;J row;};
// An automatic package is editable only with an exact owner-side opt-in
// snapshot. It never writes a generated declaration into someone else's mod.
struct AutoConsent {fs::path file;std::string bytes;};
struct Package {fs::path path,file;std::string manifest,declaration,bytes;J registration;std::vector<Field> fields;std::optional<AutoConsent> consent;};
inline std::string_view trim(std::string_view t){while(!t.empty()&&(t.front()==' '||t.front()=='\t'))t.remove_prefix(1);while(!t.empty()&&(t.back()==' '||t.back()=='\t'))t.remove_suffix(1);return t;}
inline bool local_ini(std::string n){return package_id(n)&&ascii_lower(n).ends_with(".ini")&&n.size()>4&&ascii_lower(n)!="vise.ini";}
inline bool unique_file(const fs::path& p){std::error_code e;auto count=fs::hard_link_count(p,e);return !e&&count==1;}
inline std::optional<std::string> read(const fs::path& p){
    if(!ordinary_chain(p.parent_path())||!ordinary(p,false,false)||!unique_file(p))return {};
    return manifest_text(p); // 16 KiB bound, no following Windows reparse points
}
struct Span {size_t start,end;};
inline std::optional<Span> locate(std::string_view bytes,std::string section,std::string key){
    if(bytes.find('\0')!=bytes.npos)return {};
    section=ascii_lower(section);key=ascii_lower(key);
    std::string current;std::set<std::string> sections;
    std::optional<Span> found;
    size_t pos=0;
    if(bytes.starts_with("\xef\xbb\xbf"))pos=3;
    while(pos<bytes.size()){
        size_t e=bytes.find('\n',pos);if(e==bytes.npos)e=bytes.size();
        auto line=bytes.substr(pos,e-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        auto t=trim(line);
        if(t.find('\r')!=t.npos)return {};
        if(!t.empty()&&t.front()!=';'&&t.front()!='#'){
            if(t.front()=='['){
                if(t.size()<3||t.back()!=']')return {};
                current=ascii_lower(std::string(trim(t.substr(1,t.size()-2))));
                if(current.empty()||current.find_first_of("[]")!=current.npos||!sections.insert(current).second)return {};
            }else{
                auto eq=t.find('=');if(eq==t.npos)return {};
                auto k=ascii_lower(std::string(trim(t.substr(0,eq))));
                if(k.empty())return {};
                if(current==section&&k==key){
                    if(found)return {};
                    auto v=t.substr(eq+1);
                    // Preserve existing inline comments, including preceding spaces.
                    auto comment=v.find_first_of(";#");if(comment!=v.npos)v=v.substr(0,comment);
                    v=trim(v);if(v.empty())return {};
                    auto off=size_t(v.data()-bytes.data());found=Span{off,off+v.size()};
                }
            }
        }
        pos=e+1;
    }
    return found;
}
inline std::optional<J> value(const Setting& s,std::string_view t){
    J result;
    if(s.kind==Kind::Bool){auto lower=ascii_lower(std::string(t));if(lower=="true"||lower=="1")result=true;else if(lower=="false"||lower=="0")result=false;else return {};}
    else if(s.kind==Kind::Int){int v{};auto [end,ec]=std::from_chars(t.data(),t.data()+t.size(),v);if(ec!=std::errc{}||end!=t.data()+t.size())return {};result=v;}
    else if(s.kind==Kind::Float){ // locale-independent strict decimal via JSON parser
        auto v=J::parse(t.begin(),t.end(),nullptr,false);if(!v.is_number())return {};result=std::move(v);
    }else return {};
    if(!value_ok(s,result))return {};return canonical(s,result);
}
inline std::optional<Package> load(const fs::path& p){
    try{
        if(!p.is_absolute()||p.parent_path().filename()!="packages"||!ordinary_chain(p))return {};
        auto id=path_text(p.filename());
        if(!package_id(id)||ascii_lower(id)=="mcm")return {};
        auto m=read(p/"vise.mod.json"),d=read(p/"mcm.json");if(!m||!d)return {};
        auto manifest=parse(std::string_view(*m)),decl=parse(std::string_view(*d));if(!manifest||!decl||
            str(*manifest,"schema")!="vise.mod.v1"||str(*manifest,"id")!=id||str(*decl,"schema")!="leonida.ini.v1")return {};
        auto fn=str(*decl,"ini");if(!local_ini(fn))return {};
        auto bytes=read(p/fn);if(!bytes)return {};
        auto rows=decl->find("settings");if(rows==decl->end()||!rows->is_array()||rows->empty()||rows->size()>MaxSettings)return {};
        Package out{p,p/fn,*m,*d,*bytes,J{{"mod_id",id},{"title",str(*manifest,"name",id.c_str())},{"version",package_version(p,*manifest)},{"settings",J::array()}},{}};
        auto website=website_url(str(*manifest,"website"));
        if(website.empty())website=website_url(str(*decl,"website"));
        if(!website.empty())out.registration["website"]=std::move(website);
        if(decl->contains("title_ru"))out.registration["title_ru"]=(*decl)["title_ru"];
        if(decl->contains("series"))out.registration["series"]=(*decl)["series"];
        std::set<std::pair<std::string,std::string>> used;
        for(auto& row:*rows){
            if(!row.is_object()||!row.contains("default"))return {};
            auto key=str(row,"key"),section=str(row,"section"),sid=str(row,"id",key.c_str());
            if(!id_ok(key)||!id_ok(sid)||!text_ok(section,96,true)||section.find_first_of("[];#=")!=section.npos||trim(section)!=section||!used.emplace(ascii_lower(section),ascii_lower(key)).second)return {};
            if(row.contains("section")&&!row["section"].is_string())return {};
            J r{{"id",sid},{"label",str(row,"label",key.c_str())},{"section",section.empty()?"General":section},{"default",row["default"]},{"value",row["default"]},{"requires_restart",true}};
            auto def=row["default"];
            if(def.is_boolean())r["kind"]="bool";
            else if(def.is_number()){
                r["kind"]=def.is_number_integer()?"int":"float";
                for(auto n:{"min","max","step"}){if(!row.contains(n))return {};r[n]=row[n];}
            }else return {};
            for(auto k:{"label_ru","help","help_ru","section_ru","requires_restart"})if(row.contains(k))r[k]=row[k];
            auto single=out.registration;single["settings"].push_back(r);
            auto md=decode_mod(single);if(!md)return {};
            auto schema=md->settings.back();auto span=locate(*bytes,section,key);if(!span)return {};
            auto actual=value(schema,std::string_view(*bytes).substr(span->start,span->end-span->start));if(!actual)return {};
            r["value"]=*actual;
            out.fields.push_back({sid,section,key,schema,r});
            out.registration["settings"].push_back(r);
        }
        if(!decode_mod(out.registration))return {};
        return out;
    }catch(...){return {};}
}
inline bool create_new(const fs::path& p,const std::string& data){
#ifdef _WIN32
    HANDLE f=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;bool ok=WriteFile(f,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size()&&FlushFileBuffers(f);
    CloseHandle(f);if(!ok)DeleteFileW(p.c_str());return ok;
#else
    int f=open(p.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);if(f<0)return false;
    bool ok=write(f,data.data(),data.size())==static_cast<ssize_t>(data.size())&&fsync(f)==0;
    if(close(f)!=0)ok=false;if(!ok)unlink(p.c_str());return ok;
#endif
}
inline bool absent(const fs::path& p){
    std::error_code ec;auto status=fs::symlink_status(p,ec);
    return status.type()==fs::file_type::not_found&&(!ec||ec==std::errc::no_such_file_or_directory);
}
inline bool unchanged(const Package& p){
    if(read(p.path/"vise.mod.json")!=p.manifest||read(p.file)!=p.bytes)return false;
    if(p.consent)return p.consent->file==p.path.parent_path()/"mcm"/"auto-ini.txt"&&absent(p.path/"mcm.json")&&read(p.consent->file)==p.consent->bytes;
    return read(p.path/"mcm.json")==p.declaration;
}
#ifdef _WIN32
// Prevent directory replacement/reparse substitution during the commit. This
// is temporary and never holds any handle past the individual file write.
struct DirGuard{
    std::vector<HANDLE> handles;
    ~DirGuard(){for(auto h:handles)CloseHandle(h);}
    bool acquire(fs::path p){
        while(!p.empty()){
            HANDLE h=CreateFileW(p.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            if(h==INVALID_HANDLE_VALUE)return false;
            handles.push_back(h);BY_HANDLE_FILE_INFORMATION info{};
            if(!GetFileInformationByHandle(h,&info)||!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
            auto next=p.parent_path();if(next==p)break;p=std::move(next);
        }
        return true;
    }
};
// FILE_RENAME_INFO with Flags in place of ReplaceIfExists. Older MinGW
// headers do not expose FileRenameInfoEx/Flags, but this Win32 ABI layout
// and enum value are documented by Microsoft.
struct RenameInfoEx { DWORD flags; HANDLE root; DWORD name_bytes; WCHAR name[1]; };
static_assert(offsetof(RenameInfoEx,name)==offsetof(FILE_RENAME_INFO,FileName));
static_assert(offsetof(RenameInfoEx,root)==offsetof(FILE_RENAME_INFO,RootDirectory));
static_assert(offsetof(RenameInfoEx,name_bytes)==offsetof(FILE_RENAME_INFO,FileNameLength));
inline bool replace_held(HANDLE temporary,const fs::path& destination){
    constexpr DWORD replace_if_exists=1, posix_semantics=2;
    constexpr auto file_rename_info_ex=static_cast<FILE_INFO_BY_HANDLE_CLASS>(22);
    const auto& name=destination.native();
    if(name.empty()||name.size()>32767){SetLastError(ERROR_INVALID_NAME);return false;}
    const size_t bytes=name.size()*sizeof(WCHAR);
    const size_t size=std::max(sizeof(RenameInfoEx),offsetof(RenameInfoEx,name)+bytes);
    // Aligned zeroed storage covers the variable-length trailing name.
    std::vector<uint64_t> storage((size+sizeof(uint64_t)-1)/sizeof(uint64_t),0);
    auto* info=reinterpret_cast<RenameInfoEx*>(storage.data());
    info->flags=replace_if_exists|posix_semantics;info->root=nullptr;info->name_bytes=DWORD(bytes);
    std::memcpy(reinterpret_cast<char*>(info)+offsetof(RenameInfoEx,name),name.data(),bytes);
    return SetFileInformationByHandle(temporary,file_rename_info_ex,info,DWORD(size))!=FALSE;
}
struct ExclusiveHandle{
    HANDLE h=INVALID_HANDLE_VALUE;
    ExclusiveHandle()=default;
    explicit ExclusiveHandle(HANDLE value):h(value){}
    ExclusiveHandle(const ExclusiveHandle&)=delete;
    ExclusiveHandle& operator=(const ExclusiveHandle&)=delete;
    ~ExclusiveHandle(){close();}
    bool valid()const{return h!=INVALID_HANDLE_VALUE;}
    void close(){if(valid()){CloseHandle(h);h=INVALID_HANDLE_VALUE;}}
};
#endif
struct ApplyDiagnostic { const char* stage="none"; unsigned long code=0; };
inline bool apply(Package& p,std::string_view id,const J& v,Time deadline,ApplyDiagnostic* diagnostic=nullptr){
    if(diagnostic)*diagnostic={};
    auto fail=[&](const char* stage,unsigned long code=0){if(diagnostic)*diagnostic={stage,code};return false;};
    try{
        auto f=std::find_if(p.fields.begin(),p.fields.end(),[&](auto& x){return x.id==id;});
        if(f==p.fields.end()||!value_ok(f->schema,v))return fail("invalid-field-or-value");
        if(Clock::now()>=deadline)return fail("expired");
        if(!unchanged(p))return fail("external-change");
#ifdef _WIN32
        DirGuard directories;if(!directories.acquire(p.path))return fail("directory-guard",GetLastError());
        if(!unchanged(p))return fail("external-change");
#endif
        auto sp=locate(p.bytes,f->section,f->key);if(!sp)return fail("missing-or-ambiguous-field");
        auto old=std::string_view(p.bytes).substr(sp->start,sp->end-sp->start);
        auto current=value(f->schema,old);if(!current)return fail("invalid-existing-value");
        auto cv=canonical(f->schema,v);
        if(equal(f->schema,*current,cv))return true;
        std::string replacement=cv.dump();
        if(f->schema.kind==Kind::Bool){
            if(old=="0"||old=="1")replacement=cv.get<bool>()?"1":"0";
            else if(p.consent&&(old=="TRUE"||old=="FALSE"))replacement=cv.get<bool>()?"TRUE":"FALSE";
            else if(p.consent&&(old=="True"||old=="False"))replacement=cv.get<bool>()?"True":"False";
        }
        auto next=p.bytes;next.replace(sp->start,sp->end-sp->start,replacement);
        if(next.size()>16384)return fail("size-limit");
        auto tag=std::to_string(Clock::now().time_since_epoch().count());
        auto tmp=p.path/("mcm-"+tag+".tmp"),backup=p.path/("mcm-"+tag+".bak");
        std::error_code ec;
#ifdef _WIN32
        // Hold the exact newly created source until commit: no substitution
        // or reopening with the wrong identity. The target read guard below
        // excludes concurrent write handles while the rename is performed.
        ExclusiveHandle source(CreateFileW(tmp.c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!source.valid())return fail("temporary-create",GetLastError());
        auto cleanup=[&]{source.close();fs::remove(tmp,ec);};
        DWORD written=0;
        if(!WriteFile(source.h,next.data(),DWORD(next.size()),&written,nullptr)||written!=next.size()||!FlushFileBuffers(source.h)){
            auto code=GetLastError();cleanup();return fail("temporary-write",code);
        }
#else
        if(!create_new(tmp,next))return fail("temporary-create");
        auto cleanup=[&]{fs::remove(tmp,ec);};
#endif
        if(Clock::now()>=deadline||!unchanged(p)){cleanup();return fail("external-change-or-expired");}
        if(!create_new(backup,p.bytes)){cleanup();return fail("backup-create");}
        if(Clock::now()>=deadline||!unchanged(p)){cleanup();return fail("external-change-or-expired");}
#ifdef _WIN32
        // A legacy MoveFileEx replacement rejects an open destination on
        // Windows despite delete sharing. Keep this guard; the POSIX rename
        // semantics documented for FileRenameInfoEx allow replacement while
        // the verified old file remains open. Never release the guard then
        // retry by pathname; an unsupported filesystem fails closed.
        ExclusiveHandle held(CreateFileW(p.file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!held.valid()){auto code=GetLastError();cleanup();return fail("target-guard",code);}
        BY_HANDLE_FILE_INFORMATION info{};DWORD got=0;std::string current_bytes(p.bytes.size()+1,'\0');
        bool safe=GetFileInformationByHandle(held.h,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&info.nNumberOfLinks==1&&
            ReadFile(held.h,current_bytes.data(),DWORD(current_bytes.size()),&got,nullptr)&&got==p.bytes.size()&&std::string_view(current_bytes.data(),got)==p.bytes;
        if(!safe){cleanup();return fail("target-conflict");}
        // Verify current pathname still identifies our open destination.
        ExclusiveHandle named(CreateFileW(p.file.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        BY_HANDLE_FILE_INFORMATION named_info{};
        safe=named.valid()&&GetFileInformationByHandle(named.h,&named_info)&&
            !(named_info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&named_info.nNumberOfLinks==1&&
            named_info.dwVolumeSerialNumber==info.dwVolumeSerialNumber&&named_info.nFileIndexHigh==info.nFileIndexHigh&&named_info.nFileIndexLow==info.nFileIndexLow;
        if(!safe||!ordinary_chain(p.path)||!ordinary(p.file,false,false)||Clock::now()>=deadline){
            cleanup();return fail("target-conflict-or-expired");
        }
        if(!replace_held(source.h,p.file)){auto code=GetLastError();cleanup();return fail("atomic-replace",code);}
        // After the operation succeeds, the source handle now names the new
        // destination. Never run cleanup (which would search for old tmp).
        source.close();
#else
        if(Clock::now()>=deadline||!unchanged(p)){cleanup();return fail("external-change-or-expired");}
        auto permissions=fs::status(p.file,ec).permissions();
        if(ec){cleanup();return fail("permissions",ec.value());}fs::permissions(tmp,permissions,ec);if(ec){cleanup();return fail("permissions",ec.value());}
        fs::rename(tmp,p.file,ec);if(ec){cleanup();return fail("atomic-replace",ec.value());}
#endif
        p.bytes=std::move(next);f->row["value"]=cv;
        for(auto& row:p.registration["settings"])if(str(row,"id")==id)row["value"]=cv;
        return true;
    }catch(...){return fail("exception");}
}
}
