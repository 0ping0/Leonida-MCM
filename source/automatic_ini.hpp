#pragma once
// Conservative, opt-in player-side automatic discovery for ordinary VISE
// packages. No code inspection, generated mod files, numeric range guessing,
// or writes during discovery. Reuses the declarative worker and guarded writer.
namespace mcm::ini::automatic {
constexpr size_t MaxDirectories=64,MaxLines=512,MaxAutoMods=4;
struct Permission {fs::path file;std::string bytes;std::map<std::string,std::string> files;};
inline std::optional<Permission> permission(const fs::path& packages){
    if(!packages.is_absolute()||packages.filename()!="packages"||!ordinary_chain(packages))return {};
    auto file=packages/"mcm"/"auto-ini.txt";auto bytes=read(file);
    if(!bytes||bytes->find('\0')!=bytes->npos)return {};
    Permission out{file,*bytes,{}};
    std::set<std::string> ids;
    size_t pos=bytes->starts_with("\xef\xbb\xbf")?3:0,lines=0;
    while(pos<bytes->size()){
        if(++lines>MaxLines)return {};
        auto e=bytes->find('\n',pos);if(e==bytes->npos)e=bytes->size();
        auto line=std::string_view(*bytes).substr(pos,e-pos);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        auto t=trim(line);
        if(t.find('\r')!=t.npos)return {};
        if(!t.empty()&&t.front()!=';'&&t.front()!='#'){
            auto eq=t.find('=');if(eq==t.npos)return {};
            auto id=std::string(trim(t.substr(0,eq))),name=std::string(trim(t.substr(eq+1)));
            if(!package_id(id)||ascii_lower(id)=="mcm"||!local_ini(name)||!ids.insert(ascii_lower(id)).second||
               out.files.size()>=MaxMods)return {};
            out.files.emplace(std::move(id),std::move(name));
        }
        pos=e+1;
    }
    return out;
}
// Keep only a single top-level ordinary INI; reject ambiguity, technical and
// state files, junctions, hard links and oversized/unreadable candidates.
inline bool settings_filename(std::string name){
    if(!local_ini(name))return false;
    name=ascii_lower(name);
    for(auto marker:{"mcm.ini","state","save","cache","storage","session","account","login","token","credential","auth",
                     "secret","password","license","runtime","debug","log","internal","backup","private","telemetry"})
        if(name.find(marker)!=name.npos)return false;
    return true;
}
inline std::optional<fs::path> single_ini(const fs::path& p){
    std::optional<fs::path> found;std::error_code ec;size_t examined=0;
    fs::directory_iterator it(p,ec),end;
    for(;!ec&&it!=end;it.increment(ec)){
        if(++examined>MaxDirectories)return {};
        const auto candidate=it->path();
        if(ascii_lower(path_text(candidate.extension()))!=".ini")continue;
        if(found||!settings_filename(path_text(candidate.filename()))||!ordinary(candidate,false,false)||!unique_file(candidate))return {};
        found=candidate;
    }
    return ec?std::nullopt:found;
}
inline std::string normalized(std::string value){
    value=ascii_lower(std::move(value));std::erase_if(value,[](char c){return c=='_'||c=='-'||c==' ';});return value;
}
inline bool known_setting(std::string section,std::string key){
    section=normalized(std::move(section));key=normalized(std::move(key));
    // Intent is not inferable from a bare INI key. Restrict editable discovery
    // to ordinary user-facing names. A documented mcm.json remains the path
    // for other key names, numeric ranges, enums and non-boolean controls.
    static const std::set<std::string> sections{
        "","general","settings","options","display","ui","hud","interface","audio","sound","visual","visuals","graphics","gameplay"
    };
    static const std::set<std::string> keys{
        "enabled","enable","showhud","hudvisible","hudenabled","enablehud","showcompass","showminimap",
        "showmarkers","showhints","showtips","shownotifications","showclock","showtimer","showdistance","showhealth",
        "showstamina","showfps","showtext","showicons","showlabels","showcrosshair","showreticle",
        "enablehints","enablenotifications","enablemusic","musicenabled","playmusic","enablesound","soundenabled",
        "enablesfx","enablesoundeffects","soundeffectsenabled","showsubtitles","subtitlesenabled","enablevibration",
        "vibrationenabled","enablerumble","rumbleenabled","motionblurenabled","enablemotionblur","motionblur"
    };
    return sections.contains(section)&&keys.contains(key);
}
struct Candidate {std::string section,key;bool value=false;};
inline std::optional<std::vector<Candidate>> candidates(std::string_view bytes){
    if(bytes.size()>16384||bytes.find('\0')!=bytes.npos)return {};
    std::string section;
    std::set<std::string> sections;
    std::set<std::pair<std::string,std::string>> keys;
    std::vector<Candidate> rows;
    size_t pos=bytes.starts_with("\xef\xbb\xbf")?3:0,lines=0;
    while(pos<bytes.size()){
        if(++lines>MaxLines)return {};
        auto e=bytes.find('\n',pos);if(e==bytes.npos)e=bytes.size();
        auto line=bytes.substr(pos,e-pos);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        auto t=trim(line);if(t.find('\r')!=t.npos)return {};
        if(!t.empty()&&t.front()!=';'&&t.front()!='#'){
            if(t.front()=='['){
                if(t.size()<3||t.back()!=']')return {};
                section=std::string(trim(t.substr(1,t.size()-2)));
                if(section.empty()||section.find_first_of("[]")!=section.npos||
                   !sections.insert(ascii_lower(section)).second)return {};
            }else{
                auto eq=t.find('=');if(eq==t.npos)return {};
                auto key=std::string(trim(t.substr(0,eq)));
                if(key.empty()||!keys.emplace(ascii_lower(section),ascii_lower(key)).second)return {};
                auto v=t.substr(eq+1);auto comment=v.find_first_of(";#");if(comment!=v.npos)v=v.substr(0,comment);
                v=trim(v);
                // 0/1 is eligible only for a known boolean key in a known
                // user-facing section. Never infer numeric ranges or enum
                // semantics; mixed-case noncanonical booleans are skipped.
                // Keep names strictly ASCII, without display markup.
                const bool on=v=="true"||v=="True"||v=="TRUE"||v=="1";
                const bool off=v=="false"||v=="False"||v=="FALSE"||v=="0";
                if((on||off)&&id_ok(key)&&(section.empty()||id_ok(section))&&known_setting(section,key)){
                    auto sid="auto."+ascii_lower(section)+"."+ascii_lower(key);
                    if(id_ok(sid))rows.push_back({section,std::move(key),on});
                }
            }
        }
        pos=e+1;
    }
    return rows;
}
struct Discovery {std::string filename;size_t switches=0;std::optional<Package> editable;};
inline Discovery discover(const fs::path& p,const std::optional<Permission>& owner){
    Discovery out;
    try{
        if(!p.is_absolute()||p.parent_path().filename()!="packages"||!ordinary_chain(p)||!absent(p/"mcm.json"))return out;
        auto id=path_text(p.filename());
        if(!package_id(id)||ascii_lower(id)=="mcm")return out;
        auto m=read(p/"vise.mod.json");if(!m)return out;
        auto manifest=parse(std::string_view(*m));if(!manifest||str(*manifest,"schema")!="vise.mod.v1"||str(*manifest,"id")!=id)return out;
        auto file=single_ini(p);if(!file)return out;
        auto bytes=read(*file);if(!bytes)return out;
        auto rows=candidates(*bytes);if(!rows||rows->empty())return out;
        out.filename=path_text(file->filename());
        out.switches=rows->size();
        // Explicit owner-side consent, exact case-sensitive id and filename.
        if(!owner)return out;
        auto allow=owner->files.find(id);if(allow==owner->files.end()||allow->second!=out.filename)return out;
        auto expected_consent=p.parent_path()/"mcm"/"auto-ini.txt";
        if(owner->file!=expected_consent||read(expected_consent)!=owner->bytes)return out;
        if(rows->size()>MaxSettings)return out; // never silently truncate a mod
        auto title=str(*manifest,"name",id.c_str());if(inventory_plain(title,96).empty()||title.find('~')!=title.npos)title=id;
        Package package{p,*file,*m,{},*bytes,J{{"mod_id",id},{"title",title},{"version",package_version(p,*manifest)},{"settings",J::array()}},{},AutoConsent{owner->file,owner->bytes}};
        auto website=website_url(str(*manifest,"website"));if(!website.empty())package.registration["website"]=std::move(website);
        std::set<std::string> used;
        for(auto& row:*rows){
            auto sid="auto."+ascii_lower(row.section)+"."+ascii_lower(row.key);
            if(!used.insert(sid).second)return out;
            auto group=row.section.empty()?"General":row.section;
            J r{{"id",sid},{"label",row.key},{"section",group},{"kind","bool"},{"value",row.value},{"default",row.value},
                {"requires_restart",true},{"help","Automatic INI switch. Reset restores the value read on startup, not the mod's factory default."},
                {"help_ru","Автонастройка INI. Сброс возвращает значение при запуске, а не заводское значение мода."}};
            auto span=locate(*bytes,row.section,row.key);
            if(!span)return out;
            auto single=package.registration;single["settings"].push_back(r);
            auto md=decode_mod(single);if(!md)return out;
            auto schema=md->settings.back();
            auto actual=value(schema,std::string_view(*bytes).substr(span->start,span->end-span->start));
            if(!actual||*actual!=J(row.value))return out;
            package.registration["settings"].push_back(r);
            package.fields.push_back({sid,row.section,row.key,schema,r});
        }
        if(!decode_mod(package.registration))return out;
        out.editable=std::move(package);
    }catch(...){out.editable.reset();}
    return out;
}
inline void annotate_legacy(Installed& entry){
    auto original=entry.description,original_ru=entry.description_ru.empty()?original:entry.description_ru;
    entry.description=inventory_description("Standalone file: automatic INI requires a VISE package. "+original);
    entry.description_ru=inventory_description("Автоматические INI-настройки доступны только для пакетов VISE. "+original_ru);
}
inline void annotate(Installed& entry,const Discovery& found,bool enabled){
    if(!found.switches)return;
    const auto count=std::to_string(found.switches);
    auto en="Auto INI: "+count+(enabled?" switches (opted in) — ":" switches (read-only) — ")+found.filename+". ";
    auto ru="Авто INI: "+count+(enabled?" (разрешено) — ":" (только чтение) — ")+found.filename+". ";
    auto original=entry.description,original_ru=entry.description_ru.empty()?original:entry.description_ru;
    entry.description=inventory_description(en+original);
    entry.description_ru=inventory_description(ru+original_ru);
}
}
