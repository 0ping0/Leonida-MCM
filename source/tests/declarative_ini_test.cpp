#define MCM_PAUSE_TEST
#include "../pause_overlay.cpp"
#include <cassert>
#include <iostream>
using namespace mcm;
static unsigned emitted_sets=0;
static vise_status_t VISE_CALL emit(void*,vise_str_view_t topic,vise_str_view_t,uint32_t){if(std::string_view(topic.data,topic.len)==Set)++emitted_sets;return VISE_OK;}
int main(){
    auto root=fs::temp_directory_path()/("mcm-ini-test-"+std::to_string(Clock::now().time_since_epoch().count()));
    auto p=root/"packages"/"simple";fs::create_directories(p);
    auto write=[](auto file,auto txt){std::ofstream f(file,std::ios::binary);f<<txt;assert(f.good());};
    write(p/"vise.mod.json",R"({"schema":"vise.mod.v1","id":"simple","name":"Simple","version":"1.0"})");
    const auto decl=R"({"schema":"leonida.ini.v1","ini":"settings.ini","website":"https://github.com/owner/repo","series":{"id":"example.series","title":"Example Series"},"settings":[{"section":"General","key":"Enabled","default":true},{"section":"General","key":"Amount","default":5,"min":0,"max":10,"step":1},{"section":"Other","key":"Scale","default":1.0,"min":0.0,"max":2.0,"step":0.1}]})";
    auto file=p/"settings.ini";
    std::string first="; keep me\r\n[General]\r\nEnabled = 1 ; note\r\nAmount = 4\r\n[Other]\r\nScale=0.5\r\nUnrelated = 12\r\n";
    write(p/"mcm.json",decl);write(file,first);
    auto pkg=ini::load(p);assert(pkg);
    Session s;s.receive(Reg,pkg->registration.dump());s.select_page("simple");
    assert(s.state("Enabled")->schema.requires_restart);
    assert(s.registered().at("simple").website=="https://github.com/owner/repo");
    assert(s.registered().at("simple").series&&s.registered().at("simple").series->id=="example.series");
    assert(s.edit("Enabled",false));auto commands=s.take_commands();assert(commands.size()==1);auto c=commands[0];
    assert(ini::apply(*pkg,c.id,c.data.at("value"),Clock::now()+std::chrono::seconds(3)));
    s.receive(State,J{{"mod_id",c.mod},{"id",c.id},{"request_id",c.rid},{"value",false},{"ok",true}}.dump());
    assert(s.restart_notice_pending());
    auto expected=first;expected.replace(expected.find("1 ; note"),1,"0");
    assert(ini::read(file)==expected);bool backup=false;
    for(auto& d:fs::directory_iterator(p))if(d.path().extension()==".bak")backup|=ini::read(d.path())==first;
    assert(backup);
    assert(ini::apply(*pkg,"Amount",9,Clock::now()+std::chrono::seconds(3)));
    assert(ini::apply(*pkg,"Scale",1.3,Clock::now()+std::chrono::seconds(3)));
    // A restart reloads the actual bytes rather than the in-memory registration.
    auto restarted=ini::load(p);assert(restarted);
    assert(restarted->registration["settings"][0]["value"]==false);
    assert(restarted->registration["settings"][1]["value"]==9);
    assert(restarted->registration["settings"][2]["value"]==1.3);
    ini::ApplyDiagnostic failure;
    assert(!ini::apply(*pkg,"Amount",100,Clock::now()+std::chrono::seconds(3),&failure));
    assert(std::string_view(failure.stage)=="invalid-field-or-value");
    assert(!ini::apply(*pkg,"Amount",5,Clock::now()-std::chrono::seconds(1),&failure));
    assert(std::string_view(failure.stage)=="expired");
#ifdef _WIN32
    // A live writer must block MCM rather than make it drop the target guard.
    auto before_lock=ini::read(file);assert(before_lock);
    HANDLE adversary=CreateFileW(file.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(adversary!=INVALID_HANDLE_VALUE);
    assert(!ini::apply(*pkg,"Amount",5,Clock::now()+std::chrono::seconds(3),&failure));
    CloseHandle(adversary);
    assert(ini::read(file)==before_lock);
#endif
    write(file,first+"; external edit\r\n");
    assert(!ini::apply(*pkg,"Amount",5,Clock::now()+std::chrono::seconds(3),&failure));
    assert(std::string_view(failure.stage)=="external-change");
    assert(ini::read(file)==first+"; external edit\r\n");
    write(file,first+"[General]\r\nAmount=3\r\n");assert(!ini::load(p));
    write(file,first+"Amount=3\r\n"); // other section, not duplicate
    assert(ini::load(p));
    write(file,"[General]\r\nEnabled=1\r\nEnabled=0\r\nAmount=4\r\n[Other]\r\nScale=1.5\r\n");assert(!ini::load(p));
    write(file,first);write(p/"mcm.json",R"({"schema":"leonida.ini.v1","ini":"../settings.ini","settings":[]})");assert(!ini::load(p));
    write(p/"mcm.json",decl);fs::remove(file);write(root/"outside.ini",first);
    std::error_code ec;fs::create_symlink(root/"outside.ini",file,ec);if(!ec)assert(!ini::load(p));
    fs::remove(file);ec.clear();fs::create_hard_link(root/"outside.ini",file,ec);if(!ec)assert(!ini::load(p));
    // Exercise the real pause adapter update path, including the inventory
    // worker, explicit Apply, local routing, ACK and Discard.
    fs::remove(file);write(file,first);
    Adapter a;vise_host_api_v1 host{};host.emit_event=emit;a.h=&host;a.started=true;
    a.update_notice.started=true;
    a.scan_worker=std::thread([&]{a.scan_loop({root/"packages",root});});
    for(int i=0;i<80&&a.ini_ids.empty();++i){a.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    assert(a.ini_ids.contains("simple"));a.f.tab=2;a.f.normalize();
    auto& m=a.f.session.registered().at("simple");auto& setting=m.settings[0];
    a.f.stage(m,setting,false);a.f.discard();assert(ini::read(file)==first);
    a.f.stage(m,setting,false);assert(a.approve_persisted()==1);
    a.update();
    for(int i=0;i<80&&!a.f.session.restart_notice_pending();++i){a.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    assert(a.f.session.restart_notice_pending()&&ini::read(file)==expected&&emitted_sets==0);
    {std::scoped_lock l(a.mu);a.started=false;}
    {std::scoped_lock l(a.scan_mu);a.scan_stop=true;}a.scan_cv.notify_all();a.scan_worker.join();
    fs::remove_all(root);std::cout<<"declarative INI: all checks passed\n";
}
