#pragma once
// Tiny independent mod: the documented VISE event bus + HUD API only.
#include <vise.h>
#include "heartbeat.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace native_example {
using Json = nlohmann::json;
inline constexpr std::string_view ModId = "leonida_mcm_native_example";
inline constexpr std::string_view Title = "Leonida MCM Native C++ Example";
inline constexpr std::string_view Version = "0.1.1";
inline constexpr std::string_view Website = "https://github.com/0ping0/Leonida-MCM";
inline constexpr std::string_view Register = "mcm.v1.register", Unregister = "mcm.v1.unregister";
inline constexpr std::string_view Discover = "mcm.v1.discover", Set = "mcm.v1.set", State = "mcm.v1.state";
inline constexpr std::uint64_t MaxRequest = 9007199254740991ULL;
inline vise_str_view_t view(std::string_view s) noexcept {return {s.data(),s.size()};}
inline std::string_view borrowed(vise_str_view_t s) noexcept {return s.data?std::string_view(s.data,s.len):std::string_view{};}

// Our three settings are temporary, NOT saved to game files. Intensity is
// quantized to twentieths so all three values fit in one coherent atomic word.
struct Values {bool enabled=true;int count=4;int intensity=12;};
inline constexpr std::uint32_t pack(Values v) noexcept {
    return (v.enabled?1u:0u)|(std::uint32_t(v.count)<<1)|(std::uint32_t(v.intensity)<<5);
}
inline constexpr Values unpack(std::uint32_t v) noexcept {
    return {(v&1u)!=0,int((v>>1)&15u),int((v>>5)&31u)};
}
inline Json actual(Values v,std::string_view id){
    if(id=="enabled")return v.enabled;
    if(id=="count")return v.count;
    return v.intensity/20.0;
}
inline bool supported_id(std::string_view id) noexcept {return id=="enabled"||id=="count"||id=="intensity";}
inline bool apply(Values& v,std::string_view id,const Json& value){
    if(id=="enabled"){
        if(!value.is_boolean())return false;
        v.enabled=value.get<bool>();return true;
    }
    if(id=="count"){
        if(!value.is_number_integer())return false;
        double n=value.get<double>();if(n<0||n>10)return false;
        v.count=static_cast<int>(n);return true;
    }
    if(id=="intensity"){
        if(!value.is_number())return false;
        double n=value.get<double>();if(!std::isfinite(n)||n<0||n>1)return false;
        v.intensity=static_cast<int>(std::lround(n*20.0));return true;
    }
    return false;
}
inline std::string_view field(const Json& j,const char* key) {
    auto i=j.find(key);return i!=j.end()&&i->is_string()?std::string_view(i->get_ref<const std::string&>()):std::string_view{};
}
inline std::optional<std::uint64_t> request_id(const Json& j){
    auto i=j.find("request_id");if(i==j.end()||!i->is_number_integer())return {};
    if(!i->is_number_unsigned()&&i->get<std::int64_t>()<=0)return {};
    auto rid=i->get<std::uint64_t>();if(!rid||rid>MaxRequest)return {};
    return rid;
}
inline std::optional<Json> parse(std::string_view raw){
    if(raw.empty()||raw.size()>VISE_EVENT_MAX_PAYLOAD_BYTES||raw.find('\0')!=raw.npos)return {};
    // Bound nesting before entering the JSON library. Strings may contain
    // escaped quotes/braces; those do not affect nesting depth.
    unsigned depth=0;bool quoted=false,escaped=false;
    for(char c:raw){
        if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;}
        else if(c=='"')quoted=true;
        else if(c=='{'||c=='['){if(++depth>8)return {};}
        else if(c=='}'||c==']'){if(!depth)return {};--depth;}
    }
    if(depth||quoted)return {};
    auto j=Json::parse(raw.begin(),raw.end(),nullptr,false);
    if(j.is_discarded()||!j.is_object())return {};
    return j;
}
inline Json registration(Values v){
    return {{"mod_id",ModId},{"title",Title},{"title_ru","Leonida MCM — нативный пример C++"},
        {"version",Version},{"website",Website},{"settings",Json::array({
        Json{{"id","enabled"},{"label","HUD enabled"},{"label_ru","Показывать HUD"},{"kind","bool"},{"value",v.enabled},{"default",true},{"session_only",true},
            {"help","Show/hide this demo only. Session-only, no saved settings."},{"help_ru","Показывает или скрывает только этот HUD. Не сохраняется после выхода."}},
        Json{{"id","count"},{"label","Filled tiles"},{"label_ru","Заполненные плитки"},{"kind","int"},{"min",0},{"max",10},{"step",1},{"value",v.count},{"default",4},{"session_only",true},
            {"help","Number of highlighted tiles, 0 to 10."},{"help_ru","Число подсвеченных плиток, от 0 до 10."}},
        Json{{"id","intensity"},{"label","Indicator intensity"},{"label_ru","Интенсивность индикатора"},{"kind","float"},{"min",0.0},{"max",1.0},{"step",0.05},{"value",actual(v,"intensity")},{"default",0.6},{"session_only",true},
            {"help","Fill the indicator bar from 0% to 100%, in 5% steps."},{"help_ru","Заполняет индикатор от 0% до 100% с шагом 5%."}}
    })}};
}
inline bool supports_events(const vise_host_api_v1* h) noexcept {
    return h&&h->size>=offsetof(vise_host_api_v1,emit_event)+sizeof(h->emit_event)&&h->abi_major==1&&h->abi_minor>=3&&
        h->subscribe_event&&h->unsubscribe_event&&h->emit_event;
}
inline bool supports_hud(const vise_host_api_v1* h) noexcept {
    return h&&h->size>=offsetof(vise_host_api_v1,unregister_hud)+sizeof(h->unregister_hud)&&h->abi_major==1&&h->abi_minor>=4&&
        h->register_hud&&h->unregister_hud&&h->register_tick&&h->unregister_tick;
}

class Example {
    std::atomic<const vise_host_api_v1*> host{nullptr};
    std::atomic<bool> running{false},adapter_ready{false};
    std::atomic<std::uint32_t> state{pack(Values{})};
    vise_handle_t hud{},tick{},discover{},set{};
    DemoHeartbeat heartbeat;

    bool emit(std::string_view topic,const Json& payload) noexcept {
        try{
            auto h=host.load(std::memory_order_acquire);if(!supports_events(h))return false;
            const auto body=payload.dump();if(body.size()>VISE_EVENT_MAX_PAYLOAD_BYTES)return false;
            // VISE copies the payload into its deferred event queue; no game
            // call or other plugin is invoked directly from our callback.
            return h->emit_event(h->ctx,view(topic),view(body),VISE_EVENT_EMIT_DEFERRED|VISE_EVENT_EMIT_EXCLUDE_SELF)==VISE_OK;
        }catch(...){return false;}
    }
    void announce(){emit(Register,registration(values()));}
    void receive_set(std::string_view payload){
        auto j=parse(payload);if(!j||field(*j,"mod_id")!=ModId)return;
        const auto id=field(*j,"id");const auto rid=request_id(*j);
        if(!supported_id(id)||!rid)return; // cannot acknowledge an unknown target/request
        auto v=values();auto incoming=j->find("value"),temporary=j->find("session_only");
        const bool ok=incoming!=j->end()&&temporary!=j->end()&&temporary->is_boolean()&&temporary->get<bool>()&&
            !j->contains("startup_recovery")&&apply(v,id,*incoming);
        if(ok)state.store(pack(v),std::memory_order_release);
        else v=values();
        Json ack={{"mod_id",ModId},{"id",id},{"request_id",*rid},{"ok",ok},{"value",actual(v,id)}};
        if(!ok){ack["reason"]="Invalid value or missing session-only marker";ack["reason_ru"]="Некорректное значение или нет признака session_only";}
        emit(State,ack); // ACK current canonical value, including any rejection.
    }
    static void VISE_CALL on_event(void* self,vise_str_view_t name,vise_str_view_t payload) noexcept {
        auto& m=*static_cast<Example*>(self);
        if(!m.running.load(std::memory_order_acquire)||!m.adapter_ready.load(std::memory_order_acquire))return;
        try{
            if(borrowed(name)==Discover)m.announce();
            else if(borrowed(name)==Set)m.receive_set(borrowed(payload));
        }catch(...){/* No C++ exception crosses the VISE callback. */}
    }
    static void VISE_CALL on_tick(void* self,double) noexcept {
        auto& m=*static_cast<Example*>(self);if(m.running.load(std::memory_order_acquire))m.heartbeat.mark();
    }
    static void VISE_CALL on_hud(void* self,const vise_draw_api_v1* d) noexcept {
        auto& m=*static_cast<Example*>(self);
        if(!m.running.load(std::memory_order_acquire)||!m.heartbeat.fresh()||!d||d->size<offsetof(vise_draw_api_v1,draw_text)+sizeof(d->draw_text)||
           !d->draw_rect||!d->draw_text||!std::isfinite(d->viewport_width)||!std::isfinite(d->viewport_height)||d->viewport_width<160||d->viewport_height<120)return;
        const auto v=m.values();if(!v.enabled)return;
        // Left side, away from the Luau Example (upper right) and bottom-left
        // minimap. Render-only: no file writes, events, or game natives.
        const float s=std::min({1.25f,d->viewport_width/800.0f,d->viewport_height/600.0f});
        const float left=20*s,top=d->viewport_height*.30f;
        const auto rect=[&](float x,float y,float w,float h,float r,float g,float b,float a,float round=0.0f){
            d->draw_rect(d->ctx,left+x*s,top+y*s,w*s,h*s,r,g,b,a,round*s);
        };
        const auto text=[&](float x,float y,std::string_view value,float scale=1.0f){
            d->draw_text(d->ctx,left+x*s,top+y*s,view(value),scale*s,.96f,.94f,1.0f,1.0f,VISE_TEXT_ALIGN_LEFT);
        };
        rect(0,0,252,116,.06f,.055f,.09f,.90f,7);rect(0,0,3,116,.70f,.47f,1.0f,1.0f,1);
        text(12,9,"Native C++ Example",1.05f);
        char label[48]{};std::snprintf(label,sizeof label,"Tiles: %d / 10",v.count);text(12,30,label,.90f);
        for(int i=0;i<10;++i){const bool filled=i<v.count;rect(12+i*23,49,19,15,filled?.66f:.15f,filled?.43f:.13f,filled?.96f:.2f,1.0f,3);}
        std::snprintf(label,sizeof label,"Intensity: %d%%",v.intensity*5);text(12,72,label,.90f);
        rect(12,93,226,11,.17f,.14f,.22f,1.0f,3);
        if(v.intensity>0)rect(12,93,226*v.intensity/20.0f,11,.76f,.55f,1.0f,1.0f,3);
    }
public:
    Values values()const noexcept{return unpack(state.load(std::memory_order_acquire));}
    bool start(const vise_host_api_v1* h) noexcept {
        if(running.load(std::memory_order_acquire)||!supports_hud(h))return false;
        host.store(h,std::memory_order_release);state.store(pack(Values{}),std::memory_order_release);heartbeat.reset();
        if(h->register_tick(h->ctx,on_tick,this,&tick)!=VISE_OK||!tick.id){if(tick.id)h->unregister_tick(h->ctx,tick);tick={};host.store(nullptr);return false;}
        if(h->register_hud(h->ctx,on_hud,this,&hud)!=VISE_OK||!hud.id){if(hud.id)h->unregister_hud(h->ctx,hud);h->unregister_tick(h->ctx,tick);tick={};hud={};host.store(nullptr);return false;}
        running.store(true,std::memory_order_release);
        if(supports_events(h)){
            const bool a=h->subscribe_event(h->ctx,view(Discover),on_event,this,&discover)==VISE_OK&&discover.id;
            const bool b=a&&h->subscribe_event(h->ctx,view(Set),on_event,this,&set)==VISE_OK&&set.id;
            if(a&&b){adapter_ready.store(true,std::memory_order_release);try{announce();}catch(...){};}
            else{
                if(set.id)h->unsubscribe_event(h->ctx,set);
                if(discover.id)h->unsubscribe_event(h->ctx,discover);
                set=discover={}; // HUD remains useful even with no event bus.
            }
        }
        return true;
    }
    void stop()noexcept{
        auto h=host.load(std::memory_order_acquire);if(!h)return;
        running.store(false,std::memory_order_release);
        if(adapter_ready.exchange(false,std::memory_order_acq_rel))try{emit(Unregister,Json{{"mod_id",ModId}});}catch(...){};
        if(set.id)h->unsubscribe_event(h->ctx,set);
        if(discover.id)h->unsubscribe_event(h->ctx,discover);
        if(hud.id)h->unregister_hud(h->ctx,hud);
        if(tick.id)h->unregister_tick(h->ctx,tick);
        heartbeat.reset();set=discover=hud=tick={};host.store(nullptr,std::memory_order_release);
    }
};
}
