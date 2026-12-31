#define MCM_PAUSE_TEST
#define MCM_NATIVE_ADAPTER_TEST
#include "../src/pause_overlay.cpp"
#include <cassert>
#include <iostream>
using namespace mcm;
struct Sim {
 struct Value {int32_t i=0;float f=0;bool changed=false;};
 uint32_t seq=0,focus=0;int opens=0,closes=0;bool fail_modal=false;std::map<uint32_t,Value> values;
 vise_gameui_api_v1 api(){
  vise_gameui_api_v1 g{};g.size=sizeof g;g.available=1;g.ctx=this;
  g.settings_page_create=[](void*c,const char*,uint32_t*out)->vise_status_t{*out=++static_cast<Sim*>(c)->seq;return VISE_OK;};
  g.settings_page_destroy=[](void*c,uint32_t)->vise_status_t{static_cast<Sim*>(c)->values.clear();return VISE_OK;};
  g.settings_page_tab_add=[](void*c,uint32_t,const char*,uint32_t*out)->vise_status_t{*out=++static_cast<Sim*>(c)->seq;return VISE_OK;};
  g.settings_page_section_add=g.settings_page_tab_add;
  g.settings_page_row_add=[](void*c,uint32_t,const vise_gameui_settings_row_desc_v1*d,uint32_t*out)->vise_status_t{auto&s=*static_cast<Sim*>(c);*out=++s.seq;s.values[*out]={d->int_value,d->float_value,false};return VISE_OK;};
  g.settings_page_row_set_int=[](void*c,uint32_t id,int32_t v)->vise_status_t{static_cast<Sim*>(c)->values.at(id).i=v;return VISE_OK;};
  g.settings_page_row_set_float=[](void*c,uint32_t id,float v)->vise_status_t{static_cast<Sim*>(c)->values.at(id).f=v;return VISE_OK;};
  g.settings_page_row_poll=[](void*c,uint32_t id,int32_t*i,float*f,int32_t*changed)->vise_status_t{auto& v=static_cast<Sim*>(c)->values.at(id);*i=v.i;*f=v.f;*changed=v.changed;v.changed=false;return VISE_OK;};
  g.settings_page_open=[](void*,uint32_t)->vise_status_t{return VISE_OK;};
  g.settings_page_is_open=[](void*,uint32_t,int32_t*)->vise_status_t{return VISE_OK;};
  g.settings_page_get_focused_row=[](void* c,uint32_t,uint32_t*out)->vise_status_t{*out=static_cast<Sim*>(c)->focus;return VISE_OK;};
  g.page_show=[](void*c,const char*,const char*,const char*const*,uint32_t,uint32_t,uint32_t,uint64_t*out)->vise_status_t{auto& m=*static_cast<Sim*>(c);++m.opens;if(m.fail_modal)return VISE_ERR_UNAVAILABLE;*out=123;return VISE_OK;};
  g.page_close=[](void*c,uint64_t h)->vise_status_t{assert(h==123);++static_cast<Sim*>(c)->closes;return VISE_OK;};
  g.page_poll=[](void*,uint64_t,int32_t*out)->vise_status_t{*out=0;return VISE_OK;};
  g.settings_page_row_set_help=[](void*,uint32_t,const char*)->vise_status_t{return VISE_OK;};
  g.text_key=g.settings_page_create;
  g.text_key_release=[](void*,uint32_t)->vise_status_t{return VISE_OK;};
  return g;
 }
};
J mod(std::string id){
 return {{"mod_id",id},{"title",id},{"version","1.0"},{"series",{{"id","test.native"},{"title","Native test"}}},
 {"settings",J::array({J{{"id","enabled"},{"kind","bool"},{"label","Enabled"},{"value",true},{"default",false}},
                       J{{"id","amount"},{"kind","int"},{"label","Amount"},{"min",0},{"max",10},{"step",1},{"value",5},{"default",1}}})}};
}
int main(){
 Sim sim;auto api=sim.api();Adapter a;a.started=true;
 auto dir=fs::temp_directory_path()/("mcm-native-series-"+std::to_string(Clock::now().time_since_epoch().count()));
 fs::create_directories(dir);a.load_journal(dir/"journal.json");a.dir=dir;
 assert(a.f.session.receive(Reg,mod("first").dump()));assert(a.f.session.receive(Reg,mod("second").dump()));
 auto snapshot=native::snapshot(a.f.session,{},[&](const Mod&m,const Setting&s){return a.native_current(m,s);});
 assert(snapshot&&snapshot->pages.size()==3);
 assert(a.native_ui.reg.build(api,std::move(*snapshot),"MCM",Language::English));
 assert(a.native_sync());
 const native::RegisteredRow* first=nullptr,*second=nullptr,*lang_row=nullptr;
 for(const auto& r:a.native_ui.reg.rows){auto& row=a.native_ui.reg.spec(r);
  if(row.id=="enabled"&&row.mod=="first")first=&r;
  if(row.id=="enabled"&&row.mod=="second")second=&r;
  if(row.type==native::RowType::Language)lang_row=&r;
  assert(row.type!=native::RowType::Apply);
 }
 assert(first&&second&&lang_row&&first->page==second->page);
 a.native_active=true;uint32_t mask=1u<<first->page;
 sim.values[first->id]={0,0,true};
 assert(a.native_poll(mask));
 assert(a.f.drafts.size()==1&&a.f.drafts.contains({"first","enabled"}));
 assert(a.f.approved.empty()&&a.journal.empty()&&a.f.session.take_commands().empty());
 // Reset-all on a grouped tab stages only the actual selected mod.
 a.native_reset(*first,true);assert(a.f.drafts.size()==2);
 assert(a.f.drafts.contains({"first","amount"})&&!a.f.drafts.contains({"second","enabled"}));
 assert(a.journal.empty()&&a.f.session.take_commands().empty());
 assert(a.native_apply_locked()==2);
 assert(a.f.approved.size()==2&&a.journal.size()==2&&a.f.drafts.empty());
 for(auto& [key,v]:a.journal)assert(key.first=="first");
 assert(a.f.session.take_commands().empty());
 a.close_native();assert(a.f.approved.size()==2);assert(a.f.flush_approved()==2);
 auto commands=a.f.session.take_commands();assert(commands.size()==2);for(auto& command:commands)assert(command.mod=="first");
 // Invalid native inputs, unapproved edits and old generations do not escape.
 a.native_active=true;sim.values[second->id]={44,0,true};assert(a.native_poll(mask));assert(a.f.drafts.empty());
 sim.values[second->id]={0,0,true};assert(a.native_poll(mask));assert(a.f.drafts.contains({"second","enabled"}));
 a.close_native();assert(a.f.drafts.empty()&&a.f.approved.empty());
 a.native_active=true;assert(a.f.session.receive(Unreg,R"({"mod_id":"second"})"));assert(a.f.session.receive(Reg,mod("second").dump()));
 assert(!a.native_sync());
 sim.values[second->id]={0,0,true};assert(a.native_poll(mask));assert(a.f.drafts.empty());
 a.close_native();
 // Direct list change bypassing value_changed: Apply must read all registered
 // row flags and persist the language in either direction.
 a.native_active=true;sim.values[lang_row->id]={1,0,false};
 assert(a.native_apply_locked()==1&&a.f.saved_language==Language::Russian&&load_language(dir)==Language::Russian);
 a.close_native();a.native_active=true;sim.values[lang_row->id]={0,0,true};
 assert(a.native_apply_locked()==1&&a.f.saved_language==Language::English&&load_language(dir)==Language::English);
 a.close_native();a.native_ui.stop();
 {
  Sim dual;auto dual_api=dual.api();Adapter b;b.started=true;b.dir=dir;
  assert(b.f.session.receive(Reg,mod("fresh").dump()));
  auto cur=[&](const Mod&m,const Setting&v){return b.native_current(m,v);};
  auto en=native::snapshot(b.f.session,{},cur,Language::English);
  auto ru=native::snapshot(b.f.session,{},cur,Language::Russian);
  assert(en&&ru&&b.native_ui.reg.build(dual_api,std::move(*en),"MCM",Language::English));
  assert(b.native_alternate.build(dual_api,std::move(*ru),"Леонида MCM",Language::Russian));
  const uint32_t en_id=b.native_ui.reg.page_id,ru_id=b.native_alternate.page_id;
  auto language_id=[&]{for(auto&r:b.native_ui.reg.rows)if(b.native_ui.reg.spec(r).type==native::RowType::Language)return r.id;return 0u;};
  b.native_active=true;dual.values[language_id()]={1,0,true};
  assert(b.native_apply_locked()==1&&b.f.saved_language==Language::Russian);
  b.close_native();b.draw_ready=true;b.last_draw=Clock::now();
  assert(Adapter::select(&b,{})==1);assert(b.native_active&&!b.active&&b.native_ui.reg.page_id==ru_id&&b.native_ui.reg.locale==Language::Russian);
  dual.values[language_id()]={0,0,true};assert(b.native_apply_locked()==1&&b.f.saved_language==Language::English);
  b.close_native();b.last_draw=Clock::now();
  assert(Adapter::select(&b,{})==1);assert(b.native_active&&!b.active&&b.native_ui.reg.page_id==en_id&&b.native_ui.reg.locale==Language::English);
  // Stock footer mode is explicitly armed by an observed private caption.
  // Simulate the event, not arbitrary raw keys. Short tap applies language
  // and a long hold stages a factory default without writing it.
  b.native_ui.footer_state=true;
  const auto* lr=b.native_ui.reg.lookup(language_id());assert(lr);
  auto now=Clock::now();
  dual.values[lr->id]={1,0,true};
  b.native_footer_sample_locked(true,false,false,lr->id,now);
  assert(b.f.saved_language==Language::English); // no native callback, no Apply
  b.native_footer_activate_locked(*lr,true,false,false,now);
  b.native_footer_sample_locked(false,false,false,lr->id,now+std::chrono::milliseconds(100));
  assert(b.f.saved_language==Language::Russian&&load_language(dir)==Language::Russian);
  now+=std::chrono::seconds(1);
  b.native_footer_activate_locked(*lr,true,false,false,now);
  b.native_footer_sample_locked(true,false,false,lr->id,now+std::chrono::milliseconds(800));
  assert(b.f.session.language()==Language::English&&b.f.saved_language==Language::Russian);
  b.native_footer_sample_locked(false,false,false,lr->id,now+std::chrono::milliseconds(900));
  assert(b.f.saved_language==Language::Russian); // holding never silently approves
  now+=std::chrono::seconds(2);
  b.native_footer_activate_locked(*lr,false,false,false,now);
  assert(b.f.saved_language==Language::English); // actual event, arbitrary remap
  auto fresh_lang=language_id();
  dual.values[fresh_lang]={int(Language::Japanese),0,true};
  assert(b.native_apply_locked()==1&&load_language(dir)==Language::Japanese);
  detected_game_language.store(Language::French);
  dual.values[fresh_lang]={int(Language::Auto),0,false};
  assert(b.native_apply_locked()==1&&load_language(dir)==Language::Auto);
  assert(effective_language(b.f.saved_language)==Language::French);
  b.close_native();b.last_draw=Clock::now();
  // No third full UI is built while paused; re-entry is consumed, not the
  // old renderer. Localization will be rebuilt on the next gameplay tick.
  assert(Adapter::select(&b,{})==1&&!b.native_active&&!b.active);
  detected_game_language.store(Language::English);
  b.native_ui.stop();b.native_alternate.clear();
 }
 {
  Sim cap;Adapter b;b.started=true;b.dir=dir;b.load_journal(dir/"capture-journal.json");b.assets.game=cap.api();
  b.f.session.enable_keybinds(true);
  auto schema=mod("keydemo");schema["settings"].push_back(J{{"id","key"},{"label","Hotkey"},{"kind","keybind"},{"value",0},{"default",0}});
  assert(b.f.session.receive(Reg,schema.dump()));
  auto cur=[&](const Mod&m,const Setting&v){return b.native_current(m,v);};
  auto snap=native::snapshot(b.f.session,{},cur);
  assert(snap&&b.native_ui.reg.build(b.assets.game,std::move(*snap),"MCM",Language::English));
  assert(b.native_sync());b.native_active=true;assert(b.native_ui.open());
  const native::RegisteredRow* row=nullptr;for(auto& i:b.native_ui.reg.rows)if(b.native_ui.reg.spec(i).type==native::RowType::Keybind)row=&i;
  assert(row);cap.focus=row->id;auto now=Clock::now();
  // Just selecting/reading or Apply polling does not start capture.
  assert(b.native_poll_locked(1u<<row->page)&&cap.opens==0);
  cap.values[row->id].changed=true;assert(b.native_poll_locked(1u<<row->page,false)&&cap.opens==0);
  cap.values[row->id].changed=true;assert(b.native_poll_locked(1u<<row->page)&&cap.opens==1&&b.native_capture_alert);
  assert(b.native_apply_locked()==0&&b.f.drafts.empty());
  b.sample_native_capture(KeyInput{0x0d},now+std::chrono::milliseconds(100));assert(b.f.drafts.empty());
  b.sample_native_capture(KeyInput{.neutral=true},now+std::chrono::milliseconds(200));
  b.sample_native_capture(KeyInput{0x4b,0x100},now+std::chrono::milliseconds(300));assert(b.f.drafts.empty());
  b.sample_native_capture(KeyInput{.neutral=true},now+std::chrono::milliseconds(400));
  assert(!b.native_capture_alert&&cap.closes==1&&b.f.drafts.at({"keydemo","key"}).value==0x14b&&b.f.approved.empty());
  b.native_capture_return={};assert(b.native_apply_locked()==1);assert(b.f.approved.at({"keydemo","key"}).value==0x14b);
  b.native_capture_return={};assert(b.native_begin_capture(*row,now+std::chrono::seconds(2)));
  b.sample_native_capture(KeyInput{.neutral=true},now+std::chrono::seconds(3));
  b.sample_native_capture(KeyInput{.clear=true},now+std::chrono::seconds(4));
  b.sample_native_capture(KeyInput{.neutral=true},now+std::chrono::seconds(5));assert(b.f.drafts.at({"keydemo","key"}).value==0);
  b.native_capture_return={};assert(b.native_begin_capture(*row,now+std::chrono::seconds(6)));
  b.sample_native_capture(KeyInput{.cancel=true},now+std::chrono::seconds(7));b.sample_native_capture(KeyInput{.neutral=true},now+std::chrono::seconds(8));
  assert(b.f.drafts.at({"keydemo","key"}).value==0); // cancellation preserves draft
  assert(b.native_begin_capture(*row,now+std::chrono::seconds(9)));
  b.sample_native_capture(KeyInput{.neutral=true},now+std::chrono::seconds(35));assert(!b.native_capture_alert&&b.f.drafts.at({"keydemo","key"}).value==0);
  cap.focus=0;assert(!b.native_begin_capture(*row,now+std::chrono::seconds(36)));cap.focus=row->id;
  cap.fail_modal=true;assert(!b.native_begin_capture(*row,now+std::chrono::seconds(37))&&b.native_capture_unavailable&&!b.native_capture_alert);
  b.close_native();b.native_ui.stop();
 }
 fs::remove_all(dir);
 std::cout<<"PASS: native series same-ID isolation; reset only selected mod; explicit durable Apply via footer; direct list-language changes persist both directions; no writes for drafts; stale and invalid row values rejected; native key action, Ctrl chord, clear/cancel, timeout, modal refusal and explicit Apply\n";
}
