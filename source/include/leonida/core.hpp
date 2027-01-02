#pragma once
// Portable Leonida MCM protocol core. No game, renderer or OS API.
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include <utility>
#include "localization.hpp"
#include "website.hpp"
namespace mcm {
using J=nlohmann::json;
using Clock=std::chrono::steady_clock;
using Time=Clock::time_point;
constexpr std::string_view Reg="mcm.v1.register", Unreg="mcm.v1.unregister", State="mcm.v1.state", Set="mcm.v1.set", Discover="mcm.v1.discover", Capabilities="mcm.v1.capabilities";
constexpr size_t MaxMods=16, MaxRows=128, MaxSettings=16, MaxSections=4, MaxOptions=12;
constexpr uint64_t MaxRequest=9007199254740991ULL;
enum class Kind { Bool, Int, Float, List, Keybind };
// Numeric Windows virtual key with optional Ctrl/Shift bits. Zero is unbound.
// The reserved cancel/clear keys, Alt, Windows and mouse keys are excluded.
inline bool keybind_base(int k){
    return (k>=0x30&&k<=0x39)||(k>=0x41&&k<=0x5a)||(k>=0x60&&k<=0x6b)||(k>=0x6d&&k<=0x6f)||
           (k>=0x70&&k<=0x87)||(k>=0x20&&k<=0x28)||k==0x2d||k==0x09||k==0x0d||
           (k>=0xba&&k<=0xc0)||(k>=0xdb&&k<=0xdf)||k==0xe2;
}
inline bool keybind_code(int code){return code==0||(code>0&&code<=0x3ff&&keybind_base(code&255));}
inline std::string keybind_name(int code,Language l){
    if(!code||!keybind_code(code))return std::string(tr(l,"Unbound","Не назначено"));
    std::string out;if(code&0x100)out+="Ctrl+";if(code&0x200)out+="Shift+";
    int k=code&255;
    if((k>=0x30&&k<=0x39)||(k>=0x41&&k<=0x5a))out+=char(k);
    else if(k>=0x60&&k<=0x69)out+="Num "+std::to_string(k-0x60);
    else if(k>=0x70&&k<=0x87)out+="F"+std::to_string(k-0x6f);
    else{switch(k){
        case 0x09:out+="Tab";break;case 0x0d:out+="Enter";break;case 0x20:out+="Space";break;
        case 0x21:out+="PgUp";break;case 0x22:out+="PgDn";break;case 0x23:out+="End";break;case 0x24:out+="Home";break;
        case 0x25:out+="Left";break;case 0x26:out+="Up";break;case 0x27:out+="Right";break;case 0x28:out+="Down";break;case 0x2d:out+="Insert";break;
        case 0x6a:out+="Num *";break;case 0x6b:out+="Num +";break;case 0x6d:out+="Num -";break;case 0x6e:out+="Num .";break;case 0x6f:out+="Num /";break;
        case 0xba:out+=";";break;case 0xbb:out+="=";break;case 0xbc:out+=",";break;case 0xbd:out+="-";break;
        case 0xbe:out+=".";break;case 0xbf:out+="/";break;case 0xc0:out+="`";break;case 0xdb:out+="[";break;
        case 0xdc:out+="\\";break;case 0xdd:out+="]";break;case 0xde:out+="'";break;case 0xdf:out+="OEM8";break;case 0xe2:out+="OEM102";break;
        default:out+="VK "+std::to_string(k);break;
    }}return out;
}
struct Setting {
    std::string id,label,help,section,label_ru,help_ru,section_ru;
    Kind kind{};bool requires_restart=false,startup_recovery=false,session_only=false;
    J value,def;
    double lo=0,hi=1,step=1;
    std::vector<std::string> options,options_ru;
    bool same(const Setting& b)const{
        return id==b.id&&label==b.label&&help==b.help&&section==b.section&&kind==b.kind&&requires_restart==b.requires_restart&&startup_recovery==b.startup_recovery&&session_only==b.session_only&&def==b.def&&lo==b.lo&&hi==b.hi&&step==b.step&&options==b.options&&label_ru==b.label_ru&&help_ru==b.help_ru&&section_ru==b.section_ru&&options_ru==b.options_ru;
    }
};
struct Series {
    std::string id,title,title_ru;
    bool operator==(const Series&) const = default;
};
struct Mod {
    std::string id,title,version,title_ru,website;
    std::optional<Series> series;
    std::vector<Setting> settings;
    uint64_t generation=0,seen=0;
    bool same(const Mod& b)const{
        if(id!=b.id||title!=b.title||title_ru!=b.title_ru||version!=b.version||series!=b.series||settings.size()!=b.settings.size())return false;
        for(size_t i=0;i<settings.size();++i)if(!settings[i].same(b.settings[i]))return false;
        return true;
    }
};
inline bool id_ok(const std::string& id){
    return !id.empty()&&id.size()<=64&&std::all_of(id.begin(),id.end(),[](unsigned char c){return(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-';});
}
inline bool text_ok(const std::string& s,size_t cap,bool empty=false){
    return (empty||!s.empty())&&s.size()<=cap&&std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;});
}
inline std::string str(const J& j,const char* key,const char* fallback=""){
    auto it=j.find(key);return it!=j.end()&&it->is_string()?it->get<std::string>():std::string(fallback);
}
inline std::string optional_translation(const J& j,const char* key,size_t cap){
    auto t=str(j,key);return text_ok(t,cap)?t:std::string{};
}
inline const std::string& loc(Language l,const std::string& en,const std::string& ru){return effective_language(l)==Language::Russian&&!ru.empty()?ru:en;}
// Explicit namespaced series metadata is presentation only. Old, omitted,
 // malformed or accidental IDs leave the adapter fully functional and standalone.
inline std::optional<Series> decode_series(const J& j){
    auto it=j.find("series");if(it==j.end()||!it->is_object())return {};
    Series s{str(*it,"id"),str(*it,"title"),optional_translation(*it,"title_ru",96)};
    auto dot=s.id.find('.');
    if(!id_ok(s.id)||dot==std::string::npos||dot==0||dot+1==s.id.size()||
       s.id.find("..")!=std::string::npos||s.id.back()=='.'||!text_ok(s.title,96))return {};
    return s;
}
inline bool int_ok(const J& v){if(!v.is_number())return false;double n=v.get<double>();return std::isfinite(n)&&std::trunc(n)==n&&std::abs(n)<=1000000000.0;}
inline bool float_ok(const J& v){return v.is_number()&&std::isfinite(v.get<double>())&&std::abs(v.get<double>())<=1000000.0;}
inline bool value_ok(const Setting& s,const J& v,bool native=false){
    if(s.kind==Kind::Bool)return v.is_boolean();
    if(s.kind==Kind::Keybind)return int_ok(v)&&v.get<double>()>=0&&v.get<double>()<=0x3ff&&keybind_code(v.get<int>());
    if(s.kind==Kind::List)return int_ok(v)&&v.get<double>()>=0&&v.get<double>()<(double)s.options.size();
    if(s.kind==Kind::Int){if(!int_ok(v))return false;auto n=v.get<double>();return n>=s.lo&&n<=s.hi&&(n==s.hi||std::fmod(n-s.lo,s.step)==0.0);}
    if(!float_ok(v))return false;
    auto n=v.get<double>();return native?static_cast<float>(n)>=static_cast<float>(s.lo)&&static_cast<float>(n)<=static_cast<float>(s.hi):n>=s.lo&&n<=s.hi;
}
inline J canonical(const Setting& s,const J& v){
    if(s.kind==Kind::Float)return std::clamp(v.get<double>(),s.lo,s.hi);
    if(s.kind==Kind::Int||s.kind==Kind::List||s.kind==Kind::Keybind)return static_cast<int32_t>(v.get<double>());
    return v;
}
inline bool equal(const Setting& s,const J& a,const J& b){
    return s.kind==Kind::Float&&a.is_number()&&b.is_number()?a.get<float>()==b.get<float>():a==b;
}
inline std::optional<J> parse(std::string_view v){
    if(v.empty()||v.size()>32768)return {};
    unsigned depth=0;bool q=false,esc=false;
    for(char c:v){
        if(q){if(esc)esc=false;else if(c=='\\')esc=true;else if(c=='"')q=false;}
        else if(c=='"')q=true;
        else if(c=='{'||c=='['){if(++depth>8)return {};}
        else if(c=='}'||c==']'){if(!depth)return {};--depth;}
    }
    if(q||depth)return {};
    auto j=J::parse(v.begin(),v.end(),nullptr,false);
    if(j.is_discarded()||!j.is_object())return {};
    return j;
}
inline std::optional<Mod> decode_mod(const J& j){
    Mod m; m.id=str(j,"mod_id");m.title=str(j,"title");m.version=str(j,"version");
    if(!id_ok(m.id)||!text_ok(m.title,96)||!text_ok(m.version,64,true))return {};
    m.title_ru=optional_translation(j,"title_ru",96);
    m.website=website_url(str(j,"website"));
    m.series=decode_series(j);
    auto ls=j.find("settings");
    if(ls==j.end()||(!ls->is_array()&&!(ls->is_object()&&ls->empty()))||ls->size()>MaxSettings)return {};
    std::set<std::string> ids,sections;
    for(auto& r:*ls){
        if(!r.is_object()||!r.contains("value")||!r.contains("default"))return {};
        Setting s; s.id=str(r,"id");s.label=str(r,"label");s.help=str(r,"help");s.section=str(r,"section","General");
        if(!id_ok(s.id)||!text_ok(s.label,96)||!text_ok(s.help,240,true)||!text_ok(s.section,96)||!ids.insert(s.id).second)return {};
        sections.insert(s.section);if(sections.size()>MaxSections)return {};
        s.label_ru=optional_translation(r,"label_ru",96);s.help_ru=optional_translation(r,"help_ru",240);s.section_ru=optional_translation(r,"section_ru",96);
        if(auto it=r.find("requires_restart");it!=r.end()){
            if(!it->is_boolean())return {};
            s.requires_restart=it->get<bool>();
        }
        if(auto it=r.find("startup_recovery");it!=r.end()){
            if(!it->is_boolean())return {};
            s.startup_recovery=it->get<bool>();if(s.startup_recovery&&!s.requires_restart)return {};
        }
        if(auto it=r.find("session_only");it!=r.end()){
            if(!it->is_boolean())return {};
            s.session_only=it->get<bool>();
            if(s.session_only&&(s.requires_restart||s.startup_recovery))return {};
        }
        auto k=str(r,"kind");
        if(k=="bool")s.kind=Kind::Bool;
        else if(k=="keybind")s.kind=Kind::Keybind;
        else if(k=="int"||k=="float"){
            s.kind=k=="int"?Kind::Int:Kind::Float;
            auto fn=s.kind==Kind::Int?int_ok:float_ok;
            if(!r.contains("min")||!r.contains("max")||!r.contains("step")||!fn(r["min"])||!fn(r["max"])||!fn(r["step"]))return {};
            s.lo=r["min"].get<double>();s.hi=r["max"].get<double>();s.step=r["step"].get<double>();
            if(s.hi<=s.lo||s.step<=0||s.step>s.hi-s.lo)return {};
            if(s.kind==Kind::Float&&(float(s.lo)>=float(s.hi)||float(s.step)<=0))return {};
        }else if(k=="list"){
            s.kind=Kind::List;auto o=r.find("options");
            if(o==r.end()||!o->is_array()||o->empty()||o->size()>MaxOptions)return {};
            for(auto& x:*o){if(!x.is_string()||!text_ok(x.get<std::string>(),64))return {};s.options.push_back(x.get<std::string>());}
            auto ru=r.find("options_ru");
            if(ru!=r.end()&&ru->is_array()&&ru->size()==s.options.size()){
                for(auto& x:*ru){if(!x.is_string()||!text_ok(x.get<std::string>(),64)){s.options_ru.clear();break;}s.options_ru.push_back(x.get<std::string>());}
            }
        }else return {};
        if(!value_ok(s,r["value"])||!value_ok(s,r["default"]))return {};
        s.value=canonical(s,r["value"]);s.def=canonical(s,r["default"]);m.settings.push_back(std::move(s));
    }
    return m;
}
struct Binding {
    std::string mod,id;uint64_t generation=0,pending=0;uint32_t row=0,tab=0;
    Setting schema;J shown;std::optional<J> queued;
    uint64_t deadline_tick=0;bool sync=false,rejected=false,help_dirty=false;bool startup_recovery=false,notice_shown=false,queued_startup=false,queued_notice=false;std::string reason;
};
struct Cmd{std::string topic;J data;std::string mod,id;uint64_t rid=0;};

enum class LogLevel { Info, Warn };
inline constexpr unsigned CoreApiVersion=1;
// Caller serializes access; dispatch returned commands outside the lock.
// row/tab tokens are opaque frontend identifiers, not dereferenced by core.
struct Core {
    std::map<std::string,Mod> mods;
    std::vector<Binding> rows;
    Language language=Language::English,page_language=Language::English;
    uint64_t generation=0,epoch=0,request=1,tick_count=0,discover_until_tick=0;
    bool dirty=true,discovery_requested=true,discovering=false,restart_notice=false;
    Time discovery_due{};bool keybind_supported=false;std::set<std::string> capability_requests;
    virtual ~Core()=default;
    virtual void log(LogLevel,std::string)const{}
    Setting* setting(Binding& b){
        auto m=mods.find(b.mod);if(m==mods.end()||m->second.generation!=b.generation)return nullptr;
        for(auto& s:m->second.settings)if(s.id==b.id)return &s;
        return nullptr;
    }
    Binding* binding(const std::string& mod,const std::string& id){
        for(auto& b:rows)if(b.mod==mod&&b.id==id&&setting(b))return &b;
        return nullptr;
    }
    void handle(std::string_view topic,const J& j){
        auto id=str(j,"mod_id");if(!id_ok(id))return;
        if(topic==Reg){
            auto m=decode_mod(j);if(m&&!keybind_supported&&std::any_of(m->settings.begin(),m->settings.end(),[](auto& s){return s.kind==Kind::Keybind;}))m.reset();if(!m){log(LogLevel::Warn,"invalid adapter schema: "+id);return;}
            auto old=mods.find(id);if(old==mods.end()&&mods.size()>=MaxMods)return;
            size_t total=std::max<size_t>(1,m->settings.size());
            for(auto& [key,v]:mods)if(key!=id)total+=std::max<size_t>(1,v.settings.size());
            if(total>MaxRows)return;
            // A Lua adapter can register after the host's first discovery.
            // Answer its explicit request separately, without advancing the
            // discovery epoch or rebroadcasting to all the other adapters.
            auto cap=j.find("request_keybind");
            if(keybind_supported&&cap!=j.end()&&cap->is_boolean()&&cap->get<bool>()&&capability_requests.size()<MaxMods)
                capability_requests.insert(id);
            m->seen=epoch;
            if(old!=mods.end()&&old->second.same(*m)){
                old->second.seen=epoch;
                old->second.website=std::move(m->website); // presentation only; never invalidates settings schema
                for(size_t i=0;i<m->settings.size();++i){
                    auto& s=old->second.settings[i];auto* b=binding(id,s.id);
                    if(b&&b->pending)continue;
                    if(!equal(s,s.value,m->settings[i].value)){s.value=m->settings[i].value;if(b)b->sync=true;}
                }
            }else{m->generation=++generation;mods.insert_or_assign(id,std::move(*m));dirty=true;log(LogLevel::Info,"registered "+id);}
        }else if(topic==Unreg){
            capability_requests.erase(id);if(mods.erase(id)){dirty=true;log(LogLevel::Info,"unregistered "+id);}
        }else if(topic==State){
            auto sid=str(j,"id");if(!id_ok(sid)||!j.contains("value"))return;
            auto m=mods.find(id);if(m==mods.end())return;
            auto s=std::find_if(m->second.settings.begin(),m->second.settings.end(),[&](auto& a){return a.id==sid;});
            if(s==m->second.settings.end()||!value_ok(*s,j["value"]))return;
            auto* b=binding(id,sid);auto rid=j.find("request_id");
            if(rid!=j.end()&&!rid->is_null()){
                if(!b||!b->pending||!rid->is_number()||rid->get<double>()!=double(b->pending)||!j.contains("ok")||!j["ok"].is_boolean())return;
                bool informed=b->notice_shown;
                bool startup_applied=b->startup_recovery&&s->startup_recovery&&j.contains("applied_on_startup")&&j["applied_on_startup"].is_boolean()&&j["applied_on_startup"].get<bool>();
                b->startup_recovery=b->notice_shown=false;
                b->pending=0;bool was_rejected=b->rejected;b->rejected=!j["ok"].get<bool>();b->help_dirty=was_rejected||b->rejected;
                if(b->rejected){
                    b->queued.reset();
                    auto msg=str(j,"reason");if(!text_ok(msg,120))msg=std::string(tr(page_language,"Not yet applied","Изменение не применено"));
                    auto ru=optional_translation(j,"reason_ru",120);
                    b->reason=effective_language(page_language)==Language::Russian?(ru.empty()?"Параметр не применён. См. журнал.":ru):msg;
                    log(LogLevel::Warn,id+"."+sid+" rejected: "+msg);
                }else{
                    // If the user saw the durable-approval prompt already,
                    // do not show it again on ACK. A recovered preference that
                    // the adapter has safely activated at startup needs no restart.
                    if(s->requires_restart&&!informed&&!startup_applied&&!equal(*s,s->value,canonical(*s,j["value"])))restart_notice=true;
                    log(LogLevel::Info,id+"."+sid+" confirmed");
                }
            }else if(b&&b->pending)return;
            s->value=canonical(*s,j["value"]);if(b){b->sync=true;}
        }
    }
    void request_set(Binding& b,Setting& s,J v,std::vector<Cmd>& commands,bool startup=false,bool informed=false){
        if(equal(s,s.value,v)){b.sync=true;return;}
        if(b.pending){b.queued=std::move(v);b.queued_startup=startup;b.queued_notice=informed;return;}
        if(request>=MaxRequest-1)request=1;
        b.pending=++request;b.shown=v;b.deadline_tick=tick_count+180;b.sync=false;
        b.startup_recovery=startup&&s.startup_recovery;b.notice_shown=informed;
        J payload={{"mod_id",b.mod},{"id",b.id},{"value",v},{"request_id",b.pending}};
        if(b.startup_recovery)payload["startup_recovery"]=true;
        // Opt-in row: older hosts omit this flag, so adapters may fail closed.
        if(s.session_only)payload["session_only"]=true;
        commands.push_back({std::string(Set),std::move(payload),b.mod,b.id,b.pending});
    }
    void begin_tick(Time now,std::vector<Cmd>& cmds){
            ++tick_count;
            if(discovery_requested||now>=discovery_due){
                discovery_requested=false;discovery_due=now+std::chrono::seconds(30);++epoch;discovering=true;discover_until_tick=tick_count+120;
                cmds.push_back({std::string(Discover),keybind_supported?J{{"keybind",true}}:J::object(),{}, {},0});
            }
            if(discovering&&tick_count>=discover_until_tick){
                discovering=false;for(auto it=mods.begin();it!=mods.end();){
                    if(it->second.seen!=epoch){log(LogLevel::Info,"adapter did not answer discovery: "+it->first);it=mods.erase(it);dirty=true;}else++it;
                }
            }
            if(keybind_supported)for(const auto& id:capability_requests)if(mods.contains(id))
                cmds.push_back({std::string(Capabilities),J{{"mod_id",id},{"keybind",true}},id,{},0});
            capability_requests.clear();
    }
    void advance_binding(Binding& b,Setting& s,std::vector<Cmd>& cmds){
                if(b.pending&&tick_count>=b.deadline_tick){
                    b.pending=0;b.queued.reset();b.sync=b.rejected=b.help_dirty=true;b.reason=tr(page_language,"No response. Reopen to refresh.","Нет ответа. Откройте меню снова.");
                    log(LogLevel::Warn,b.mod+"."+b.id+" timed out; no retry");discovery_requested=true;
                }
                if(!b.pending&&b.queued){auto v=std::move(*b.queued);b.queued.reset();auto startup=b.queued_startup,notice=b.queued_notice;b.queued_startup=b.queued_notice=false;request_set(b,s,std::move(v),cmds,startup,notice);}
    }
    void delivery_failed(const Cmd& c){
        if(c.rid){auto* b=binding(c.mod,c.id);if(b&&b->pending==c.rid){
            b->pending=0;b->queued.reset();b->sync=b->rejected=b->help_dirty=true;
            b->reason=tr(page_language,"Event delivery failed","Ошибка доставки запроса");
        }}else if(c.topic==Discover)discovering=false;
    }
    std::vector<std::string> mod_pages()const{
        std::vector<std::string> out;
        for(const auto& [id,m]:mods)if(!m.settings.empty())out.push_back(id);
        return out;
    }
};
// Versioned portable C++ facade. The transport is external and owns no settings.
class Session {
    Core core;
    std::vector<Cmd> commands;
    std::string selected;
    void refresh(){
        if(!core.dirty)return;
        std::vector<Binding> binds;
        for(const auto& [id,m]:core.mods)for(const auto& s:m.settings){
            auto* old=core.binding(id,s.id);
            if(old)binds.push_back(*old);
            else{Binding b{};b.mod=id;b.id=s.id;b.generation=m.generation;b.schema=s;b.shown=s.value;binds.push_back(std::move(b));}
        }
        core.rows=std::move(binds);core.dirty=false;
        auto pages=core.mod_pages();
        if(std::find(pages.begin(),pages.end(),selected)==pages.end())selected=pages.empty()?"":pages.front();
    }
public:
    static constexpr unsigned api_version=CoreApiVersion;
    explicit Session(uint64_t seed=1){core.request=seed>0&&seed<MaxRequest?seed:1;}
    bool receive(std::string_view topic,std::string_view json){
        if(topic!=Reg&&topic!=Unreg&&topic!=State)return false;
        auto j=parse(json);if(!j)return false;core.handle(topic,*j);refresh();return true;
    }
    void tick(Time now){
        core.begin_tick(now,commands);refresh();
        bool found_discover=false;std::set<std::string> seen_capabilities;
        std::erase_if(commands,[&](const Cmd& c){
            if(!c.rid){if(c.topic==Capabilities)return !core.mods.contains(c.mod)||!seen_capabilities.insert(c.mod).second;if(c.topic!=Discover)return false;if(found_discover)return true;found_discover=true;return false;}
            auto* b=core.binding(c.mod,c.id);return !b||b->pending!=c.rid;
        });
        for(auto& b:core.rows)if(auto* s=core.setting(b)){
            core.advance_binding(b,*s,commands);
            if(!b.pending&&b.sync){b.shown=s->value;b.sync=false;}
        }
    }
    std::vector<Cmd> take_commands(){
        auto out=std::exchange(commands,{});
        // Commands queued before adapter removal, schema replacement or timeout are stale.
        std::erase_if(out,[&](const Cmd& c){
            if(!c.rid)return c.topic==Capabilities&&!core.mods.contains(c.mod);
            auto* b=core.binding(c.mod,c.id);return !b||b->pending!=c.rid;
        });
        return out;
    }
    void delivery_failed(const Cmd& c){core.delivery_failed(c);}
    void discover(){core.discovery_requested=true;}
    bool restart_notice_pending()const{return core.restart_notice;}
    void queue_restart_notice(){core.restart_notice=true;}
    void dismiss_restart_notice(){core.restart_notice=false;}
    void enable_keybinds(bool enable=true){core.keybind_supported=enable;core.discovery_requested=true;}
    void set_language(Language l){core.language=core.page_language=l;}
    Language language()const{return core.language;}
    const std::map<std::string,Mod>& registered()const{return core.mods;}
    std::vector<std::string> pages()const{return core.mod_pages();}
    std::string_view selected_page()const{return selected;}
    bool select_page(std::string_view id){
        auto p=core.mods.find(std::string(id));
        if(p==core.mods.end()||p->second.settings.empty())return false;
        selected=id;return true;
    }
    bool move_page(int delta){
        auto p=pages();if(p.empty())return false;
        auto i=std::find(p.begin(),p.end(),selected)-p.begin();
        if(i==static_cast<decltype(i)>(p.size()))i=0;
        auto n=static_cast<int64_t>(p.size());auto next=(static_cast<int64_t>(i)+delta)%n;if(next<0)next+=n;
        selected=p[static_cast<size_t>(next)];return true;
    }
    const Binding* state_for(std::string_view mod,std::string_view id)const{
        for(auto& b:core.rows)if(b.mod==mod&&b.id==id)return &b;
        return nullptr;
    }
    const Binding* state(std::string_view id)const{return state_for(selected,id);}
    bool edit(std::string_view id,const J& value,bool startup=false,bool informed=false){
        auto* b=core.binding(selected,std::string(id));if(!b)return false;
        auto* s=core.setting(*b);if(!s||!value_ok(*s,value))return false;
        auto v=canonical(*s,value);
        if(b->pending){b->queued=v;b->shown=v;b->queued_startup=startup;b->queued_notice=informed;}
        else{b->queued.reset();core.request_set(*b,*s,std::move(v),commands,startup,informed);}
        return true;
    }
    bool reset_one(std::string_view id){
        auto* b=core.binding(selected,std::string(id));if(!b)return false;
        auto* s=core.setting(*b);return s&&edit(id,s->def);
    }
    size_t reset_page(){
        auto m=core.mods.find(selected);if(m==core.mods.end())return 0;
        size_t n=0;for(auto& s:m->second.settings)if(edit(s.id,s.def))++n;
        return n;
    }
};
} // namespace mcm
