#include "../native_registration.hpp"
#include <cassert>
#include <map>
#include <iostream>
using namespace mcm;
using namespace mcm::native;
struct Mock {
 uint32_t seq=100,live=0;unsigned tabs=0,sections=0,adds=0,labels=0,releases=0,destroyed=0,fail_at=0;
 std::map<uint32_t,uint32_t> parents;
 std::map<uint32_t,unsigned> per_tab;
 std::map<uint32_t,uint32_t> row_kind;
 vise_gameui_api_v1 api(){
  vise_gameui_api_v1 g{};g.size=sizeof g;g.available=1;g.ctx=this;
  g.settings_page_create=[](void* c,const char*,uint32_t* out)->vise_status_t{auto&m=*static_cast<Mock*>(c);*out=m.live=++m.seq;return VISE_OK;};
  g.settings_page_destroy=[](void* c,uint32_t p)->vise_status_t{auto&m=*static_cast<Mock*>(c);assert(p==m.live);m.live=0;++m.destroyed;return VISE_OK;};
  g.settings_page_tab_add=[](void* c,uint32_t p,const char*,uint32_t* out)->vise_status_t{auto&m=*static_cast<Mock*>(c);assert(p==m.live&&m.tabs<8);++m.tabs;*out=++m.seq;return VISE_OK;};
  g.settings_page_section_add=[](void* c,uint32_t tab,const char*,uint32_t* out)->vise_status_t{auto&m=*static_cast<Mock*>(c);++m.sections;*out=++m.seq;m.parents[*out]=tab;return VISE_OK;};
  g.settings_page_row_add=[](void* c,uint32_t section,const vise_gameui_settings_row_desc_v1*d,uint32_t*out)->vise_status_t{
   auto&m=*static_cast<Mock*>(c);if(++m.adds==m.fail_at)return VISE_ERR_OUT_OF_MEMORY;
   assert(++m.per_tab[m.parents.at(section)]<=128);
   assert(d->size==sizeof(*d)&&d->label&&*d->label);
   if(d->kind==VISE_SETTINGS_ROW_LIST)assert(d->options&&d->option_count);
   *out=++m.seq;m.row_kind[*out]=d->kind;return VISE_OK;};
  g.settings_page_row_set_int=[](void*,uint32_t,int32_t)->vise_status_t{return VISE_OK;};
  g.settings_page_row_set_float=[](void*,uint32_t,float)->vise_status_t{return VISE_OK;};
  g.settings_page_row_poll=[](void*,uint32_t,int32_t*,float*,int32_t*)->vise_status_t{return VISE_OK;};
  g.settings_page_open=[](void*,uint32_t)->vise_status_t{return VISE_OK;};
  g.settings_page_is_open=[](void*,uint32_t,int32_t*)->vise_status_t{return VISE_OK;};
  g.settings_page_get_focused_row=[](void*,uint32_t,uint32_t*)->vise_status_t{return VISE_OK;};
  g.settings_page_row_set_help=[](void*,uint32_t,const char*)->vise_status_t{return VISE_OK;};
  g.text_key=[](void*c,const char*,uint32_t*out)->vise_status_t{auto&m=*static_cast<Mock*>(c);++m.labels;*out=++m.seq;return VISE_OK;};
  g.text_key_release=[](void*c,uint32_t)->vise_status_t{++static_cast<Mock*>(c)->releases;return VISE_OK;};
  return g;
 }
};
int main(){
 Session session;
 for(int i=0;i<16;++i){
  auto id="mod"+std::to_string(10+i);
  J decl={{"mod_id",id},{"title",id},{"version","1.0"},{"settings",J::array({
   J{{"id","enabled"},{"kind","bool"},{"label","Enabled"},{"value",true},{"default",false}},
   J{{"id","count"},{"kind","int"},{"label","Count"},{"min",0},{"max",10},{"step",1},{"value",3},{"default",2}}
  })}};
  if(i<3)decl["series"]={{"id","author.series"},{"title","Series"}};
  assert(session.receive(Reg,decl.dump()));
 }
 auto build_snapshot=[&]{return snapshot(session,{{"Installed","1.2",false},{"Official page","1.3",false,"About","","packages/site","https://github.com/owner/repo"}},[](const Mod&,const Setting&s){return s.value;});};
 Mock mock;auto api=mock.api();NativeRegistration reg;
 auto snap=build_snapshot();assert(snap&&snap->pages.size()==16);
 assert(reg.build(api,std::move(*snap),"Leonida MCM",mcm::Language::English));
 assert(mock.tabs==8&&mock.labels==10&&reg.footer_key&&reg.physical_tabs.size()==8);
 assert(reg.snap.pages.size()==16&&reg.rows.size()==mock.adds);
 unsigned group_rows=0;
 for(auto& rr:reg.rows){
  auto& r=reg.spec(rr);assert(reg.lookup(rr.id)==&rr);
  if(r.mod=="mod10"||r.mod=="mod11"||r.mod=="mod12"){++group_rows;assert(reg.snap.pages[rr.page].series);}
  assert(r.type!=RowType::Apply);
  if(r.type==RowType::Information)assert(mock.row_kind[rr.id]==VISE_SETTINGS_ROW_LIST);
  if(r.type==RowType::Website)assert(mock.row_kind[rr.id]==VISE_SETTINGS_ROW_ACTION);
 }
 assert(group_rows==6);
 Mock alt_mock;auto alt_api=alt_mock.api();NativeRegistration alt;
 auto russian=snapshot(session,{},[](const Mod&,const Setting& r){return r.value;},mcm::Language::Russian);
 assert(russian&&alt.build(alt_api,std::move(*russian),"Леонида MCM",mcm::Language::Russian));
 auto old_id=reg.page_id;auto alt_id=alt.page_id;reg.swap(alt);
 assert(reg.locale==mcm::Language::Russian&&reg.page_id==alt_id&&alt.page_id==old_id);
 reg.swap(alt);assert(reg.locale==mcm::Language::English&&reg.page_id==old_id);alt.clear();reg.clear();assert(mock.live==0&&mock.destroyed==1&&mock.releases==mock.labels);
 Mock fail;fail.fail_at=7;auto api2=fail.api();snap=build_snapshot();assert(!reg.build(api2,std::move(*snap),"Leonida MCM",mcm::Language::English));
 assert(fail.live==0&&fail.destroyed==1&&fail.labels==fail.releases&&reg.rows.empty()&&!reg.page_id);
 std::cout<<"PASS: native API mock registers series + 16 logical pages into 8 physical tabs, typed rows without apply row, ownership mapping, rolls back incomplete registration\n";
}
