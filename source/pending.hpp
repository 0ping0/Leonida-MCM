#pragma once
// Durable intent journal for explicit Apply/reset only, not mod-owned config.
// An interrupted approved request can be recovered against the same schema and
// expected old value. Never persist drafts or replay over a changed preference.
#include "language.hpp"
#include <leonida/core.hpp>
#include <set>
namespace mcm {
using PendingKey=std::pair<std::string,std::string>;
struct PendingValue {
    std::string version;
    J schema, before, value;
    int64_t created=0;
};
using PendingMap=std::map<PendingKey,PendingValue>;
inline int64_t wall_seconds(){
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
inline J pending_schema(const Setting& s){
    J schema{{"kind",int(s.kind)},{"default",s.def},{"lo",s.lo},{"hi",s.hi},{"step",s.step},{"options",s.options},{"requires_restart",s.requires_restart}};
    // Normal schema shape remains byte-compatible with 0.1.0 journals.
    if(s.session_only)schema["session_only"]=true;
    return schema;
}
inline constexpr size_t JournalLimit=262144;
inline std::optional<PendingMap> load_pending(const std::filesystem::path& file){
    try{
        if(file.empty()||!file.is_absolute())return {};
        if(!ordinary(file.parent_path(),true,true)||!ordinary(file,false,true))return {};
        if(!ordinary(file,false,false))return PendingMap{};
        std::error_code e;auto size=std::filesystem::file_size(file,e);
        if(e||size==0||size>JournalLimit)return {};
        std::ifstream stream(file,std::ios::binary);if(!stream)return {};
        std::string data(static_cast<size_t>(size),'\0');
        if(!stream.read(data.data(),static_cast<std::streamsize>(size))||stream.peek()!=std::char_traits<char>::eof())return {};
        // Own file is larger than one bus message, but still strictly bounded.
        unsigned depth=0;bool quoted=false,escape=false;
        for(char c:data){if(quoted){if(escape)escape=false;else if(c=='\\')escape=true;else if(c=='"')quoted=false;}
            else if(c=='"')quoted=true;else if(c=='{'||c=='['){if(++depth>8)return {};}else if(c=='}'||c==']'){if(!depth)return {};--depth;}}
        if(quoted||depth)return {};
        auto parsed=J::parse(data.begin(),data.end(),nullptr,false);
        if(parsed.is_discarded()||!parsed.is_object()||!parsed.contains("format")||parsed["format"]!=1||!parsed.contains("pending"))return {};
        auto* j=&parsed;
        auto& arr=(*j)["pending"];if(!arr.is_array()||arr.size()>MaxRows)return {};
        PendingMap out;
        for(auto& row:arr){
            if(!row.is_object())return {};
            auto mod=str(row,"mod"),id=str(row,"id"),version=str(row,"version");
            if(!id_ok(mod)||!id_ok(id)||!text_ok(version,64,true)||!row.contains("schema")||!row["schema"].is_object()||
                !row.contains("before")||!row.contains("value")||!row.contains("created")||!row["created"].is_number_integer())return {};
            auto primitive=[](const J& x){return x.is_boolean()||x.is_number();};
            if(!primitive(row["before"])||!primitive(row["value"]))return {};
            int64_t created=row["created"].get<int64_t>();
            if(created<wall_seconds()-86400||created>wall_seconds()+60)continue; // expire stale interrupted requests
            if(!out.emplace(PendingKey{mod,id},PendingValue{version,row["schema"],row["before"],row["value"],created}).second)return {};
        }
        return out;
    }catch(...){return {};}
}
inline bool save_pending(const std::filesystem::path& file,const PendingMap& rows){
    try{
        if(file.empty()||!file.is_absolute()||rows.size()>MaxRows||!ordinary(file.parent_path(),true,true)||!ordinary(file,false,true))return false;
        auto dir=file.parent_path();std::error_code ec;
        if(!ordinary(dir,true,false)){std::filesystem::create_directory(dir,ec);if(ec||!ordinary(dir,true,false))return false;}
        if(rows.empty()&&!ordinary(file,false,false))return true;
        J arr=J::array();
        for(auto& [key,v]:rows)arr.push_back(J{{"mod",key.first},{"id",key.second},{"version",v.version},{"schema",v.schema},{"before",v.before},{"value",v.value},{"created",v.created}});
        auto data=J{{"format",1},{"pending",arr}}.dump();
        if(data.size()>JournalLimit)return false;
        auto tmp=dir/("pending.tmp."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
#if defined(_WIN32)
        HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(f==INVALID_HANDLE_VALUE)return false;
        DWORD written=0;bool ok=WriteFile(f,data.data(),DWORD(data.size()),&written,nullptr)&&written==data.size()&&FlushFileBuffers(f);
        CloseHandle(f);
        if(!ok||!ordinary(file,false,true)||!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(tmp.c_str());return false;}
#else
        if(!ordinary(tmp,false,true)||std::filesystem::exists(tmp))return false;
        {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);f.write(data.data(),static_cast<std::streamsize>(data.size()));f.flush();if(!f){std::filesystem::remove(tmp,ec);return false;}}
        if(!ordinary(file,false,true)){std::filesystem::remove(tmp,ec);return false;}
        std::filesystem::rename(tmp,file,ec);if(ec){std::filesystem::remove(tmp,ec);return false;}
#endif
        auto loaded=load_pending(file);return loaded&&loaded->size()==rows.size()&&std::all_of(rows.begin(),rows.end(),[&](const auto& pair){
            auto i=loaded->find(pair.first);return i!=loaded->end()&&i->second.version==pair.second.version&&i->second.schema==pair.second.schema&&i->second.before==pair.second.before&&i->second.value==pair.second.value;
        });
    }catch(...){return false;}
}
inline std::filesystem::path pending_file(const std::filesystem::path& dir,std::string_view root){
    if(dir.empty()||root.empty())return {};
    uint64_t hash=14695981039346656037ull;
    for(unsigned char c:root){if(c>='A'&&c<='Z')c=static_cast<unsigned char>(c+32);hash^=c;hash*=1099511628211ull;}
    return dir/("pending-"+std::to_string(hash)+".json");
}
} // namespace mcm
