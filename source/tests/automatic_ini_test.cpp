#define MCM_PAUSE_TEST
#include "../pause_overlay.cpp"
#include <cassert>
#include <iostream>
using namespace mcm;
namespace automatic=ini::automatic;
static unsigned emitted_sets=0;
static vise_status_t VISE_CALL emit(void*,vise_str_view_t topic,vise_str_view_t,uint32_t){
    if(std::string_view(topic.data,topic.len)==Set)++emitted_sets;
    return VISE_OK;
}
static void write(const fs::path& file,std::string_view data){
    std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<data;assert(f.good());
}
static fs::path package(const fs::path& packages,const std::string& id,const std::string& version="1.2.3"){
    auto p=packages/id;fs::create_directories(p);
    write(p/"vise.mod.json",J{{"schema","vise.mod.v1"},{"id",id},{"name",id},{"version",version}}.dump());
    return p;
}
static J event_schema(std::string id,size_t count=1){
    J reg{{"mod_id",id},{"title",id},{"version","1.0"},{"settings",J::array()}};
    for(size_t i=0;i<count;++i)reg["settings"].push_back(J{{"id","s"+std::to_string(i)},{"label","Enabled"},{"kind","bool"},{"value",true},{"default",false}});
    return reg;
}
static void announce(Adapter& adapter,const J& reg){
    auto raw=reg.dump();Adapter::event(&adapter,view(Reg),view(raw));
}
int main(){
    auto root=fs::temp_directory_path()/("mcm-auto-ini-test-"+std::to_string(Clock::now().time_since_epoch().count()));
    auto packages=root/"packages",own=packages/"mcm";fs::create_directories(own);
    auto consent=own/"auto-ini.txt";
    auto p=package(packages,"simple");
    auto file=p/"Settings.ini";
    const std::string first="\xef\xbb\xbf; keep me\r\n[General]\r\nEnabled = true ; keep inline\r\nAmount=1\r\nSecret=false\r\nUnknownFlag=true\r\n[HUD]\r\nShowHud=false\r\n[Internal]\r\nEnabled=true\r\n[Audio]\r\nEnableMusic=0\r\n";
    write(file,first);
    assert(!automatic::permission(packages));
    auto read_only=automatic::discover(p,automatic::permission(packages));
    assert(read_only.switches==3&&read_only.filename=="Settings.ini"&&!read_only.editable&&ini::read(file)==first);
    // Exact per-package willingness; missing, wrong or malformed policies fail closed.
    write(consent,"simple=config.ini\n");assert(!automatic::discover(p,automatic::permission(packages)).editable);
    write(consent,"simple=Settings.ini\nSIMPLE=Settings.ini\n");assert(!automatic::permission(packages));
    write(consent,"simple=../Settings.ini\n");assert(!automatic::permission(packages));
    write(consent,"simple=Settings.ini\n");
    auto own_choice=automatic::permission(packages);assert(own_choice);
    auto found=automatic::discover(p,own_choice);assert(found.editable&&found.switches==3);
    auto& config=*found.editable;
    assert(config.registration["version"]=="1.2.3");
    assert(config.fields[0].schema.requires_restart&&config.fields[0].schema.def==true);
    assert(config.fields[1].schema.requires_restart&&config.fields[1].schema.def==false);
    assert(config.fields[0].id=="auto.general.enabled"&&config.fields[1].id=="auto.hud.showhud");
    assert(config.fields[2].id=="auto.audio.enablemusic"&&config.fields[2].schema.def==false);
    assert(!ini::apply(config,"Amount",3,Clock::now()+std::chrono::seconds(3)));
    assert(ini::apply(config,"auto.general.enabled",false,Clock::now()+std::chrono::seconds(3)));
    auto expected=first;expected.replace(expected.find("true ;"),4,"false");
    assert(ini::read(file)==expected);bool backup=false;
    for(auto& d:fs::directory_iterator(p))if(d.path().extension()==".bak")backup|=ini::read(d.path())==first;
    assert(backup);
    // Revocation or any file/declaration/manifest change invalidates the consent/snapshot.
    write(consent,"; revoked\n");assert(!ini::apply(config,"auto.hud.showhud",true,Clock::now()+std::chrono::seconds(3)));
    assert(ini::read(file)==expected);
    write(consent,"simple=Settings.ini\n");
    write(p/"mcm.json","{}");assert(!automatic::discover(p,automatic::permission(packages)).switches);
    assert(!ini::apply(config,"auto.hud.showhud",true,Clock::now()+std::chrono::seconds(3)));
    fs::remove(p/"mcm.json");
    write(file,expected+"; elsewhere\n");assert(!ini::apply(config,"auto.hud.showhud",true,Clock::now()+std::chrono::seconds(3)));
    write(file,first);
    write(p/"Other.ini","Enabled=true\n");assert(!automatic::discover(p,own_choice).switches);fs::remove(p/"Other.ini");
    write(file,"[General]\nEnabled=true\nenabled=false\n");assert(!automatic::discover(p,own_choice).switches);
    write(file,"[General]\nEnabled=true\n[GENERAL]\nShowHud=true\n");assert(!automatic::discover(p,own_choice).switches);
    write(file,"[General]\nAmount=1\nUnknownFlag=false\nShowHud=TrUe\n");assert(!automatic::discover(p,own_choice).switches);
    write(file,"[General]\nEnabled=1\nShowHud=TRUE\nShowFps=True\n");
    auto lexical=automatic::discover(p,own_choice);assert(lexical.editable&&lexical.switches==3);
    assert(ini::apply(*lexical.editable,"auto.general.enabled",false,Clock::now()+std::chrono::seconds(3)));
    assert(ini::apply(*lexical.editable,"auto.general.showhud",false,Clock::now()+std::chrono::seconds(3)));
    assert(ini::apply(*lexical.editable,"auto.general.showfps",false,Clock::now()+std::chrono::seconds(3)));
    assert(ini::read(file)=="[General]\nEnabled=0\nShowHud=FALSE\nShowFps=False\n");
    write(file,std::string(16385,'a'));assert(!automatic::discover(p,own_choice).switches);
    write(file,first);
    // Refuse path substitution, extra hard links, globals and technical names.
    write(root/"outside.ini",first);std::error_code ec;
    fs::remove(file);fs::create_symlink(root/"outside.ini",file,ec);
    if(!ec)assert(!automatic::discover(p,own_choice).switches);
    fs::remove(file);ec.clear();fs::create_hard_link(root/"outside.ini",file,ec);
    if(!ec)assert(!automatic::discover(p,own_choice).switches);
    fs::remove(file);write(file,first);
    fs::rename(file,p/"state.ini");assert(!automatic::discover(p,own_choice).switches);
    fs::rename(p/"state.ini",p/"vise.ini");assert(!automatic::discover(p,own_choice).switches);fs::rename(p/"vise.ini",file);
    fs::create_directories(p/"nested");write(p/"nested"/"Settings.ini",first);
    assert(automatic::discover(p,own_choice).editable);
    auto unknown=package(packages,"unknown","");
    write(unknown/"cfg.ini","Enabled=true\n");
    write(consent,"unknown=cfg.ini\n");auto u=automatic::discover(unknown,automatic::permission(packages));
    assert(u.editable&&u.editable->registration["version"]=="");
    // Bounded directory walk; no silently incomplete single-INI inference.
    for(size_t i=0;i<automatic::MaxDirectories+1;++i)write(unknown/("x"+std::to_string(i)),"");
    assert(!automatic::discover(unknown,automatic::permission(packages)).switches);
    // End-to-end pause adapter: mixed explicit and automatic routes; read-only
    // stays in Installed Mods and does not create a duplicate settings page.
    auto other=package(packages,"readonly");write(other/"cfg.ini","Enabled=true\n");
    auto declared=package(packages,"declared");write(declared/"cfg.ini","Enabled=true\n");
    write(declared/"mcm.json",R"({"schema":"leonida.ini.v1","ini":"cfg.ini","settings":[{"key":"Enabled","default":true}]})");
    auto late=package(packages,"late");write(late/"cfg.ini","Enabled=true\n");
    auto disabled=package(packages/".disabled","off");write(disabled/"cfg.ini","Enabled=true\n");
    write(consent,"simple=Settings.ini\nlate=cfg.ini\ndeclared=cfg.ini\noff=cfg.ini\n");
    Adapter adapter;vise_host_api_v1 host{};host.emit_event=emit;adapter.h=&host;adapter.started=true;adapter.update_notice.started=true;
    adapter.scan_worker=std::thread([&]{adapter.scan_loop({packages,root});});
    for(int i=0;i<80&&adapter.ini_ids.size()<3;++i){adapter.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    assert(adapter.ini_ids.contains("simple")&&adapter.ini_ids.contains("declared")&&adapter.ini_ids.contains("late"));
    assert(adapter.auto_ini_ids.contains("simple")&&adapter.auto_ini_ids.contains("late")&&!adapter.auto_ini_ids.contains("declared"));
    assert(!adapter.f.session.registered().contains("readonly")&&!adapter.f.session.registered().contains("off"));
    auto ro=std::find_if(adapter.f.inventory_cache.entries.begin(),adapter.f.inventory_cache.entries.end(),[](auto& item){return item.id=="readonly";});
    assert(ro!=adapter.f.inventory_cache.entries.end()&&ro->description.find("read-only")!=std::string::npos);
    announce(adapter,event_schema("late"));
    assert(!adapter.ini_ids.contains("late")&&adapter.f.session.registered().at("late").settings[0].id=="s0");
    adapter.f.tab=2;adapter.f.normalize();assert(adapter.f.session.select_page("simple"));
    auto& mod=adapter.f.session.registered().at("simple");auto& setting=mod.settings[0];
    adapter.f.stage(mod,setting,false);adapter.f.discard();assert(ini::read(file)==first);
    adapter.f.stage(mod,setting,false);assert(adapter.approve_persisted()==1);adapter.update();
    for(int i=0;i<80&&!adapter.f.session.restart_notice_pending();++i){adapter.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    assert(adapter.f.session.restart_notice_pending()&&ini::read(file)==expected&&emitted_sets==0);
    {std::scoped_lock l(adapter.mu);adapter.started=false;}
    {std::scoped_lock l(adapter.scan_mu);adapter.scan_stop=true;}adapter.scan_cv.notify_all();adapter.scan_worker.join();
    // A real adapter arriving late can reclaim an automatic slot, without
    // removing an explicitly declared mod or exceeding the row limit.
    Adapter crowded;crowded.started=true;
    for(size_t i=0;i<MaxMods-1;++i){auto id="real"+std::to_string(i);announce(crowded,event_schema(id));}
    auto automatic_reg=event_schema("auto");
    crowded.auto_ini_ids.insert("auto");crowded.ini_regs.emplace("auto",automatic_reg);crowded.register_ini();
    assert(crowded.ini_ids.contains("auto")&&crowded.f.session.registered().size()==MaxMods);
    announce(crowded,event_schema("real_final"));
    assert(!crowded.ini_ids.contains("auto")&&crowded.f.session.registered().contains("real_final"));
    assert(crowded.f.session.registered().size()==MaxMods);
    crowded.register_ini();assert(!crowded.ini_ids.contains("auto"));
    fs::remove_all(root);std::cout<<"automatic INI: discovery, consent, safety, mixed adapters, Apply and restart checks passed\n";
}
