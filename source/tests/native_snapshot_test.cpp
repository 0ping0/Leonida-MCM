#include "../src/native_snapshot.hpp"
#include <cassert>
#include <iostream>
using namespace mcm;
using namespace mcm::native;
J declaration(const std::string& id){
 return {{"mod_id",id},{"title",id},{"title_ru","Мод "+id},{"version","1.0"},{"settings",J::array({
 J{{"id","switch"},{"label","Switch"},{"kind","bool"},{"section","Main"},{"value",true},{"default",false}},
 J{{"id","slider"},{"label","Slider"},{"kind","int"},{"section","Main"},{"min",0},{"max",10},{"step",2},{"value",8},{"default",2}},
 J{{"id","list"},{"label","List"},{"kind","list"},{"section","Other"},{"options",{"Dark","Light"}},{"options_ru",{"Тёмный","Светлый"}},{"value",1},{"default",0}}
 })}};
}
int main(){
 Session s;s.set_language(mcm::Language::Russian);
 for(int i=0;i<16;++i)assert(s.receive(Reg,declaration("mod"+std::to_string(10+i)).dump()));
 assert(s.select_page("mod10"));
 auto selected=s.selected_page();
 auto result=snapshot(s,{{"Existing mod","0.1.1",false,"An example","Описание мода"},{"Disabled mod","",true}},[](const Mod&m,const Setting&v){
  if(m.id=="mod15"&&v.id=="slider")return J(6);
  return v.value;
 });
 assert(result&&result->pages.size()==18&&result->layout.logical.size()==18&&s.selected_page()==selected);
 assert(result->pages[0].sections[0].rows[0].type==RowType::Language);
 assert(result->pages[0].sections[0].rows[0].options.size()==LanguageCount);
 assert(result->pages[0].sections[0].rows[0].options[int(Language::Auto)]!="Auto");
 s.set_language(Language::Auto);detected_game_language.store(Language::French);
 auto automatic=snapshot(s,{},[](const Mod&,const Setting&v){return v.value;});
 assert(automatic&&automatic->pages[0].sections[0].rows[0].value==int(Language::Auto));
 assert(automatic->pages[0].sections[0].rows[0].label==tr(Language::French,"Language","Язык"));
 s.set_language(Language::Russian);detected_game_language.store(Language::English);

 assert(result->pages[1].sections[0].rows[0].type==RowType::Information);
 assert(result->pages[1].sections[0].rows[0].help=="Описание мода~n~~n~Версия: v 0.1.1");
 auto p=std::find_if(result->pages.begin(),result->pages.end(),[](auto&x){return x.id=="mod15";});
 assert(p!=result->pages.end()&&p->title=="Мод mod15"&&p->sections.size()==2);
 const auto& row=p->sections[0].rows[1];assert(row.value==6&&row.def==2&&row.generation>0&&resolve(s,row));
 assert(p->sections[1].rows[0].options[0]=="Тёмный");
 assert(std::none_of(p->sections.begin(),p->sections.end(),[](auto& section){return std::any_of(section.rows.begin(),section.rows.end(),[](auto& row){return row.type==RowType::Apply;});}));
 assert(s.registered().at("mod15").settings[1].value==8);
 assert(s.receive(Unreg,R"({"mod_id":"mod15"})"));assert(!resolve(s,row));
 assert(s.receive(Reg,declaration("mod15").dump()));assert(!resolve(s,row));
 auto bad=snapshot(s,{},[](const Mod&,const Setting&v){return v.kind==Kind::Bool?J(77):v.value;});
 assert(!bad);
 // Explicit grouping; same setting IDs are not merged or routed by label.
 Session series;series.set_language(mcm::Language::Russian);
 J a=declaration("native_fp"),b=declaration("native_quit"),c=declaration("native_camera");
 a["series"]={{"id","author.native-series"},{"title","Native Series"},{"title_ru","Серия Native"}};
 b["series"]={{"id","author.native-series"},{"title","Native Series"}};
 c["series"]=b["series"];
 assert(series.receive(Reg,a.dump()));assert(series.receive(Reg,b.dump()));assert(series.receive(Reg,c.dump()));
 assert(series.receive(Reg,declaration("standalone").dump()));
 auto sg=snapshot(series,{},[](const Mod&,const Setting&v){return v.value;});
 assert(sg&&sg->pages.size()==4);
 auto group=std::find_if(sg->pages.begin(),sg->pages.end(),[](auto&x){return x.series;});
 assert(group!=sg->pages.end()&&group->id=="@series:author.native-series"&&group->title=="Серия Native");
 assert(group->sections.size()==6);
 std::set<std::string> owners;
 std::vector<Row> same_id;
 for(const auto& section:group->sections)for(const auto& r:section.rows)
  if(r.id=="switch"){assert(r.mod==section.owner&&r.generation==section.generation);assert(resolve(series,r));owners.insert(r.mod);same_id.push_back(r);}
 assert(owners.size()==3&&same_id.size()==3);
 assert(series.select_page("native_fp"));assert(series.edit("switch",false));
 auto commands=series.take_commands();assert(commands.size()==1&&commands[0].mod=="native_fp");
 assert(series.registered().at("native_quit").settings[0].value==true);
 auto bad_series=declaration("conflicting");bad_series["series"]={{"id","author.native-series"},{"title","Other group"}};
 assert(series.receive(Reg,bad_series.dump()));
 auto conflicts=snapshot(series,{},[](const Mod&,const Setting&v){return v.value;});
 assert(conflicts&&conflicts->pages.size()==7&&std::none_of(conflicts->pages.begin(),conflicts->pages.end(),[](auto&x){return x.series;}));
 auto malformed=declaration("malformed");malformed["series"]={{"id","missing_namespace"},{"title","Ignored"}};
 assert(series.receive(Reg,malformed.dump()));assert(!series.registered().at("malformed").series);
 assert(series.registered().at("malformed").settings.size()==3);
 assert(series.receive(Unreg,R"({"mod_id":"conflicting"})"));
 assert(series.receive(Unreg,R"({"mod_id":"native_quit"})"));
 auto again=snapshot(series,{},[](const Mod&,const Setting&v){return v.value;});
 assert(again&&again->pages.size()==5);assert(!resolve(series,*std::find_if(same_id.begin(),same_id.end(),[](auto&r){return r.mod=="native_quit";})));
 std::cout<<"PASS: native snapshot retains 16 mods + preference/inventory, stable identities, localization, draft isolation, no apply row, optional series groups and isolated settings, conflicting metadata fallback, rejects stale generation and invalid values\n";
}
