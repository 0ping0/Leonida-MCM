#pragma once
#include "example.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <vector>
using namespace native_example;
struct Mock {
    struct Subscription {vise_event_fn callback;void* user;vise_handle_t handle;};
    struct Event {std::string topic;Json body;};
    struct Rect {float x,y,w,h,r,g,b,a;};
    std::map<std::string,Subscription> subscriptions;
    std::vector<Event> emitted;std::vector<Rect> rectangles;std::vector<std::string> labels;
    vise_hud_fn hud_fn=nullptr;void* hud_user=nullptr;vise_handle_t hud_handle{};
    vise_tick_fn tick_fn=nullptr;void* tick_user=nullptr;vise_handle_t tick_handle{};
    std::uint32_t next=0;bool fail_sub=false,fail_hud=false,fail_emit=false;
    int unregisters=0;
    vise_host_api_v1 api(){
        vise_host_api_v1 h{};h.size=sizeof h;h.abi_major=1;h.abi_minor=11;h.ctx=this;
        h.register_tick=[](void*c,vise_tick_fn f,void*u,vise_handle_t*id)->vise_status_t{auto& m=*static_cast<Mock*>(c);m.tick_fn=f;m.tick_user=u;*id=m.tick_handle={++m.next,1};return VISE_OK;};
        h.unregister_tick=[](void*c,vise_handle_t id)->vise_status_t{auto& m=*static_cast<Mock*>(c);assert(m.tick_handle.id==id.id);m.tick_fn=nullptr;m.tick_handle={};++m.unregisters;return VISE_OK;};
        h.register_hud=[](void*c,vise_hud_fn f,void*u,vise_handle_t*id)->vise_status_t{
            auto& m=*static_cast<Mock*>(c);if(m.fail_hud)return VISE_ERR_UNAVAILABLE;
            m.hud_fn=f;m.hud_user=u;*id=m.hud_handle={++m.next,1};return VISE_OK;};
        h.unregister_hud=[](void*c,vise_handle_t id)->vise_status_t{
            auto& m=*static_cast<Mock*>(c);assert(m.hud_handle.id==id.id);m.hud_fn=nullptr;m.hud_handle={};++m.unregisters;return VISE_OK;};
        h.subscribe_event=[](void*c,vise_str_view_t name,vise_event_fn f,void*u,vise_handle_t*id)->vise_status_t{
            auto& m=*static_cast<Mock*>(c);if(m.fail_sub&&borrowed(name)==Set)return VISE_ERR_UNAVAILABLE;
            *id={++m.next,1};m.subscriptions.emplace(std::string(borrowed(name)),Subscription{f,u,*id});return VISE_OK;};
        h.unsubscribe_event=[](void*c,vise_handle_t id)->vise_status_t{
            auto& m=*static_cast<Mock*>(c);for(auto it=m.subscriptions.begin();it!=m.subscriptions.end();++it)if(it->second.handle.id==id.id){m.subscriptions.erase(it);++m.unregisters;return VISE_OK;}return VISE_ERR_NOT_FOUND;};
        h.emit_event=[](void*c,vise_str_view_t topic,vise_str_view_t payload,uint32_t flags)->vise_status_t{
            auto& m=*static_cast<Mock*>(c);assert(flags==(VISE_EVENT_EMIT_DEFERRED|VISE_EVENT_EMIT_EXCLUDE_SELF));
            if(m.fail_emit)return VISE_ERR_UNAVAILABLE;
            auto body=Json::parse(borrowed(payload));m.emitted.push_back({std::string(borrowed(topic)),std::move(body)});return VISE_OK;};
        return h;
    }
    void deliver(std::string_view topic,std::string_view payload){auto sub=subscriptions.at(std::string(topic));sub.callback(sub.user,view(topic),view(payload));}
    void deliver_set(std::string_view id,Json value,Json rid,bool marker=true,std::string_view mod=ModId){
        Json payload={{"mod_id",mod},{"id",id},{"value",value},{"request_id",rid}};
        if(marker)payload["session_only"]=true;
        deliver(Set,payload.dump());
    }
    void render(float w=1280,float h=720,bool refresh_tick=true){
        if(refresh_tick&&tick_fn)tick_fn(tick_user,1.0/60);
        assert(hud_fn);rectangles.clear();labels.clear();vise_draw_api_v1 d{};d.size=sizeof d;d.ctx=this;d.viewport_width=w;d.viewport_height=h;
        d.draw_rect=[](void*c,float x,float y,float w,float h,float r,float g,float b,float a,float){
            assert(w>=0&&h>=0);static_cast<Mock*>(c)->rectangles.push_back({x,y,w,h,r,g,b,a});};
        d.draw_text=[](void*c,float,float,vise_str_view_t t,float,float,float,float,float,int32_t){static_cast<Mock*>(c)->labels.emplace_back(borrowed(t));};
        hud_fn(hud_user,&d);
        for(auto r:rectangles)assert(r.x>=0&&r.y>=0&&r.x+r.w<=w&&r.y+r.h<=h);
    }
};
