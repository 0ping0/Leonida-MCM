#include <leonida/core.hpp>
#include <cstdlib>
#include <iostream>
using namespace mcm;
#define CHECK(x) do{if(!(x)){std::cerr<<"failed: "<<#x<<" line "<<__LINE__<<'\n';std::exit(1);}}while(false)
static J schema(std::string id,int n=3){
    J settings=J::array();
    if(n){settings.push_back({{"id","enabled"},{"label","Enabled"},{"label_ru","Включено"},{"kind","bool"},{"value",true},{"default",false}});
        settings.push_back({{"id","number"},{"label","Level"},{"kind","int"},{"min",0},{"max",10},{"step",2},{"value",8},{"default",2}});
        settings.push_back({{"id","theme"},{"label","Theme"},{"kind","list"},{"options",{"Dark","Light"}},{"options_ru",{"Тёмная","Светлая"}},{"value",1},{"default",0}});}
    return {{"mod_id",id},{"title",id},{"title_ru","Мод "+id},{"version","1.0"},{"settings",settings}};
}
static void ack(Session& s,const Cmd& c,bool ok,J v){
    CHECK(s.receive(State,J{{"mod_id",c.mod},{"id",c.id},{"request_id",c.rid},{"value",v},{"ok",ok}}.dump()));
}
static void reg(Session& s,const J& j){CHECK(s.receive(Reg,j.dump()));}
int main(){
    Session s(100);auto now=Clock::now();
    s.tick(now);CHECK(s.take_commands().size()==1);
    for(int i=0;i<12;i++)reg(s,schema("mod"+std::to_string(10+i)));
    reg(s,schema("readonly",0));CHECK(s.registered().size()==13);CHECK(s.pages().size()==12);
    CHECK(s.select_page("mod10"));for(int i=0;i<11;i++)CHECK(s.move_page(1));
    CHECK(s.selected_page()=="mod21");CHECK(s.move_page(1));CHECK(s.selected_page()=="mod10");
    CHECK(s.move_page(-1));CHECK(s.selected_page()=="mod21");CHECK(!s.select_page("readonly"));
    s.set_language(Language::Russian);auto& m=s.registered().at("mod21");
    CHECK(loc(s.language(),m.title,m.title_ru)=="Мод mod21");
    CHECK(!s.edit("number",3));CHECK(!s.edit("enabled",42));CHECK(!s.edit("theme",2));
    CHECK(s.reset_page()==3);auto cmds=s.take_commands();CHECK(cmds.size()==3);
    for(auto& c:cmds){CHECK(c.mod=="mod21");ack(s,c,true,c.data.at("value"));}
    s.tick(now);CHECK(s.state("enabled")->shown==false);
    CHECK(s.registered().at("mod20").settings[0].value==true);
    CHECK(s.edit("number",10));cmds=s.take_commands();CHECK(cmds.size()==1);
    auto stale=cmds[0];CHECK(s.edit("number",6));CHECK(s.take_commands().empty());
    ack(s,stale,true,10);s.tick(now);cmds=s.take_commands();CHECK(cmds.size()==1&&cmds[0].data["value"]==6);
    ack(s,stale,true,0);ack(s,cmds[0],false,10);s.tick(now);CHECK(s.state("number")->shown==10&&s.state("number")->rejected);
    CHECK(s.edit("number",4));cmds=s.take_commands();s.delivery_failed(cmds.at(0));s.tick(now);
    CHECK(s.state("number")->shown==10&&s.state("number")->rejected);
    CHECK(s.edit("number",4));cmds=s.take_commands();s.discover();s.tick(now);
    (void)s.take_commands();for(int i=0;i<12;i++)reg(s,schema("mod"+std::to_string(10+i)));
    reg(s,schema("readonly",0));
    // Refresh from adapters does not replace pending values; timeout has no automatic retry.
    for(int i=0;i<181;i++)s.tick(now);
    CHECK(s.state("number")->pending==0&&s.state("number")->rejected);
    auto after_timeout=s.take_commands();CHECK(std::none_of(after_timeout.begin(),after_timeout.end(),[](const Cmd& c){return c.rid!=0;}));
    CHECK(s.edit("number",6));CHECK(s.receive(Unreg,R"({"mod_id":"mod21"})"));CHECK(s.take_commands().empty());
    CHECK(s.pages().size()==11&&s.selected_page()!="mod21");
    // Up to 16 modules, not eight tabs; empty schemas consume one slot.
    for(int i=0;i<8;i++)reg(s,schema("extra"+std::to_string(i)));
    CHECK(s.registered().size()==16&&s.pages().size()==15);
    CHECK(!s.receive(Reg,"invalid json"));
    std::cout<<"Portable MCM: PASS, 15 configurable pages, scoped reset, validation, ACK/queue/reject/timeout, stale removal, localization, safety cap\n";
}
