#include "mock_host.hpp"
#include <thread>
int main(){
    Mock m;auto h=m.api();Example ex;assert(ex.start(&h));assert(!ex.start(&h));
    assert(m.subscriptions.size()==2&&m.subscriptions.contains(std::string(Discover))&&m.subscriptions.contains(std::string(Set)));
    assert(m.emitted.size()==1&&m.emitted.back().topic==Register);
    const auto& reg=m.emitted.back().body;assert(reg["mod_id"]==ModId&&reg["website"]==Website&&reg["settings"].size()==3);
    for(auto& row:reg["settings"])assert(row["session_only"]==true&&!row.contains("requires_restart"));
    const auto initial_events=m.emitted.size();
    m.render(1280,720,false);assert(m.rectangles.empty()); // no script tick yet
    m.render();assert(m.emitted.size()==initial_events);assert(m.labels.size()==3&&m.labels[0]=="Native C++ Example"&&m.labels[1]=="Tiles: 4 / 10"&&m.labels[2]=="Intensity: 60%");
    const auto fill=m.rectangles.back().w;assert(fill>0);
    std::this_thread::sleep_for(std::chrono::milliseconds(DemoHeartbeat::MaxGapMs+20));m.render(1280,720,false);assert(m.rectangles.empty()&&m.labels.empty());
    m.render();assert(!m.rectangles.empty()); // resume
    DemoHeartbeat hb;assert(!hb.fresh(100));hb.mark(100);assert(hb.fresh(450)&&!hb.fresh(451)&&!hb.fresh(99));hb.reset();assert(!hb.fresh(450));
    m.deliver_set("count",9,1);assert(ex.values().count==9&&m.emitted.back().topic==State&&m.emitted.back().body["value"]==9&&m.emitted.back().body["ok"]==true&&m.emitted.back().body["request_id"]==1);
    m.render();assert(m.labels[1]=="Tiles: 9 / 10");
    int bright=0;for(auto r:m.rectangles)if(r.r==.66f)++bright;assert(bright==9);
    m.deliver_set("intensity",0.77,2);assert(ex.values().intensity==15&&m.emitted.back().body["value"]==.75);
    m.render();assert(m.labels[2]=="Intensity: 75%"&&m.rectangles.back().w>fill);
    m.deliver_set("intensity",0.0,3);m.render();assert(m.labels[2]=="Intensity: 0%");
    m.deliver_set("intensity",1.0,4);m.render();assert(m.labels[2]=="Intensity: 100%");
    m.deliver_set("count",0,5);m.render();assert(m.labels[1]=="Tiles: 0 / 10");
    m.deliver_set("count",10,6);m.render();assert(m.labels[1]=="Tiles: 10 / 10");
    m.deliver_set("enabled",false,7);assert(!ex.values().enabled);m.render();assert(m.rectangles.empty()&&m.labels.empty());
    m.deliver_set("enabled",true,8);m.render(320,200);assert(!m.rectangles.empty());
    m.render(0,0);assert(m.rectangles.empty());
    const auto before=m.emitted.size();
    m.deliver_set("enabled",false,9,true,"other_mod");m.deliver_set("unknown",true,9);m.deliver_set("count",3,0);m.deliver_set("count",3,MaxRequest+1);
    m.deliver_set("count",3,-1);m.deliver_set("count",3,1.5);m.deliver_set("count",3,"1");
    m.deliver(Set,"[1,2]");m.deliver(Set,"{bad json");m.deliver(Set,std::string(32769,'x'));
    assert(m.emitted.size()==before&&ex.values().enabled&&ex.values().count==10);
    for(auto bad:{Json(11),Json(-1),Json(1.0),Json(true),Json("3")}){
        m.deliver_set("count",bad,10);assert(m.emitted.back().body["ok"]==false&&m.emitted.back().body["value"]==10&&ex.values().count==10);
    }
    m.deliver_set("enabled",1,11);assert(m.emitted.back().body["ok"]==false&&m.emitted.back().body["value"]==true);
    m.deliver_set("intensity",1.1,12);assert(m.emitted.back().body["ok"]==false&&m.emitted.back().body["value"]==1.0);
    m.deliver_set("intensity","0.5",13);assert(m.emitted.back().body["ok"]==false&&m.emitted.back().body["value"]==1.0);
    m.deliver_set("enabled",false,14,false);assert(m.emitted.back().body["ok"]==false&&ex.values().enabled);
    m.deliver(Set,Json{{"mod_id",ModId},{"id","enabled"},{"request_id",15},{"value",false},{"session_only",true},{"startup_recovery",true}}.dump());
    assert(m.emitted.back().body["ok"]==false&&ex.values().enabled);
    m.deliver(Discover,"{}");assert(m.emitted.back().topic==Register&&m.emitted.back().body["settings"][1]["value"]==10);
    auto old=m.subscriptions.at(std::string(Set));auto old_draw=m.hud_fn;auto old_user=m.hud_user;
    ex.stop();assert(m.emitted.back().topic==Unregister&&m.subscriptions.empty()&&!m.hud_fn&&m.unregisters==4);
    const auto count=m.emitted.size();old.callback(old.user,view(Set),view("{}"));old_draw(old_user,nullptr);ex.stop();assert(m.emitted.size()==count);
    assert(ex.start(&h)&&ex.values().enabled&&ex.values().count==4&&ex.values().intensity==12);ex.stop(); // session resets
    Mock rollback;rollback.fail_sub=true;auto hr=rollback.api();Example er;assert(er.start(&hr));assert(rollback.subscriptions.empty()&&rollback.emitted.empty());rollback.render();assert(!rollback.labels.empty());er.stop();
    Mock absent;absent.fail_emit=true;auto ha=absent.api();Example ea;assert(ea.start(&ha));absent.render();assert(!absent.labels.empty());ea.stop(); // no MCM/failed transport
    Mock missing;auto hm=missing.api();hm.emit_event=nullptr;Example em;assert(em.start(&hm)&&missing.subscriptions.empty());missing.render();assert(!missing.labels.empty());em.stop();
    Mock nohud;auto hn=nohud.api();nohud.fail_hud=true;Example en;assert(!en.start(&hn)&&nohud.subscriptions.empty());
    hn.size=offsetof(vise_host_api_v1,register_hud);assert(!en.start(&hn));
    std::cout<<"PASS: native registration/discovery, canonical ACKs, target/type/range/request/session-marker guards, actual HUD toggles/tiles/bar endpoints, no events from HUD, unload/session reset, absent MCM, failed subscription/HUD and ABI guards\n";
    return 0;
}
