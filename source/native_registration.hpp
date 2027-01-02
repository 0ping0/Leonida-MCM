#pragma once
#include "native_snapshot.hpp"
#include <vise/game_ui.hpp>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace mcm::native {
struct RegisteredRow {
 uint32_t id=0;
 std::size_t page=0,section=0,index=0;
};
struct NativeRegistration {
 const vise_gameui_api_v1* api=nullptr;
 Snapshot snap;
 uint32_t page_id=0,title_key=0,footer_key=0;
 Language locale=Language::English;
 std::vector<uint32_t> physical_tabs,virtual_labels;
 std::vector<RegisteredRow> rows;
 NativeRegistration()=default;
 NativeRegistration(const NativeRegistration&)=delete;
 NativeRegistration& operator=(const NativeRegistration&)=delete;
 ~NativeRegistration(){clear();}
 void clear() noexcept {
  if(api){
   if(page_id&&api->settings_page_destroy)api->settings_page_destroy(api->ctx,page_id);
   if(api->text_key_release){if(title_key)api->text_key_release(api->ctx,title_key);if(footer_key)api->text_key_release(api->ctx,footer_key);for(auto key:virtual_labels)if(key)api->text_key_release(api->ctx,key);}
  }
  page_id=title_key=footer_key=0;physical_tabs.clear();virtual_labels.clear();rows.clear();snap={};api=nullptr;
 }
 void swap(NativeRegistration& other) noexcept {
  using std::swap;swap(api,other.api);swap(snap,other.snap);swap(page_id,other.page_id);
  swap(title_key,other.title_key);swap(footer_key,other.footer_key);swap(locale,other.locale);swap(physical_tabs,other.physical_tabs);
  swap(virtual_labels,other.virtual_labels);swap(rows,other.rows);
 }
 static std::string bounded(std::string text){
  if(text.size()<=255)return text;
  auto n=std::size_t(255);
  while(n&&((static_cast<unsigned char>(text[n])&0xc0)==0x80))--n;
  text.resize(n);return text;
 }
 bool available(const vise_gameui_api_v1& g)const noexcept {
  return g.available&&g.size>=offsetof(vise_gameui_api_v1,settings_page_get_focused_row)+sizeof(g.settings_page_get_focused_row)&&
    g.settings_page_create&&g.settings_page_destroy&&g.settings_page_tab_add&&g.settings_page_section_add&&g.settings_page_row_add&&
    g.settings_page_row_set_int&&g.settings_page_row_set_float&&g.settings_page_row_poll&&g.settings_page_open&&g.settings_page_is_open&&
    g.settings_page_get_focused_row&&g.settings_page_row_set_help&&g.text_key&&g.text_key_release;
 }
 bool build(const vise_gameui_api_v1& g,Snapshot input,std::string title,Language l){
  clear();
  if(!available(g)||input.pages.empty()||input.pages.size()!=input.layout.logical.size()||
     !input.layout.physical||input.layout.physical>Physical)return false;
  // Validate caller-supplied snapshot entirely before issuing game calls.
  std::vector<Demand> demands;
  for(const auto& page:input.pages){
   Demand d{0,page.sections.size()};
   for(const auto& section:page.sections)d.rows+=section.rows.size();
   demands.push_back(d);
  }
  auto planned=allocate(demands);if(!planned)return false;
  input.layout=std::move(*planned);
  api=&g;snap=std::move(input);locale=l;
  auto fail=[&](){clear();return false;};
  if(g.settings_page_create(g.ctx,title.c_str(),&page_id)!=VISE_OK||!page_id)return fail();
  if(g.text_key(g.ctx,title.c_str(),&title_key)!=VISE_OK||!title_key)return fail();
  // Optional footer key: failure keeps the known working separate hint.
  if(g.text_key(g.ctx,tr(l,"Apply","Применить").data(),&footer_key)!=VISE_OK)footer_key=0;
  for(std::size_t i=0;i<snap.layout.physical;++i){
   uint32_t tab=0;
   if(g.settings_page_tab_add(g.ctx,page_id,snap.pages[i].title.c_str(),&tab)!=VISE_OK||!tab)return fail();
   physical_tabs.push_back(tab);
  }
  virtual_labels.resize(snap.pages.size(),0);
  for(std::size_t i=snap.layout.physical;i<snap.pages.size();++i){
   uint32_t label=0;
   if(g.text_key(g.ctx,snap.pages[i].title.c_str(),&label)!=VISE_OK||!label)return fail();
   virtual_labels[i]=label;
  }
  for(std::size_t i=0;i<snap.pages.size();++i){
   auto& source=snap.pages[i];auto tab=physical_tabs[snap.layout.logical[i].backing];
   for(std::size_t j=0;j<source.sections.size();++j){
    auto& section=source.sections[j];uint32_t group=0;
    auto header=bounded(section.title);
    if(g.settings_page_section_add(g.ctx,tab,header.c_str(),&group)!=VISE_OK||!group)return fail();
    for(std::size_t k=0;k<section.rows.size();++k){
     auto& row=section.rows[k];uint32_t id=0;
     vise_gameui_settings_row_desc_v1 d{};d.size=sizeof d;
     auto label=bounded(row.label),help=bounded(row.help);
     std::vector<const char*> opts;
     if(row.type==RowType::Keybind){
      // Native settings exposes no key capture widget. This action is routed
      // into MCM's existing key capture, with value shown in help.
      help=bounded(keybind_name(row.value.get<int>(),l)+" | "+row.help);
     }
     d.label=label.c_str();d.help=help.c_str();
     switch(row.type){
      case RowType::Boolean:
       d.kind=VISE_SETTINGS_ROW_BOOL;d.int_value=row.value.get<bool>()?1:0;d.int_default=row.def.get<bool>()?1:0;break;
      case RowType::Integer:
       d.kind=VISE_SETTINGS_ROW_INT;d.int_value=row.value.get<int32_t>();d.int_default=row.def.get<int32_t>();
       d.int_min=static_cast<int32_t>(row.lo);d.int_max=static_cast<int32_t>(row.hi);d.int_step=static_cast<int32_t>(row.step);break;
      case RowType::Float:
       d.kind=VISE_SETTINGS_ROW_FLOAT;d.float_value=row.value.get<float>();d.float_default=row.def.get<float>();
       d.float_min=static_cast<float>(row.lo);d.float_max=static_cast<float>(row.hi);d.float_step=static_cast<float>(row.step);break;
      case RowType::List:case RowType::Language:
       d.kind=VISE_SETTINGS_ROW_LIST;d.int_value=row.value.get<int32_t>();d.int_default=row.def.get<int32_t>();
       for(auto& o:row.options)opts.push_back(o.c_str());
       d.options=opts.data();d.option_count=static_cast<uint32_t>(opts.size());break;
      case RowType::Information:
       d.kind=VISE_SETTINGS_ROW_LIST;d.int_value=d.int_default=0;
       opts.push_back(help.empty()?"—":help.c_str());d.options=opts.data();d.option_count=1;break;
      case RowType::Apply:case RowType::Keybind:case RowType::Website:
       d.kind=VISE_SETTINGS_ROW_ACTION;break;
     }
     if(g.settings_page_row_add(g.ctx,group,&d,&id)!=VISE_OK||!id)return fail();
     rows.push_back({id,i,j,k});
    }
   }
  }
  return true;
 }
 const RegisteredRow* lookup(uint32_t row)const noexcept {
  auto it=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return r.id==row;});
  return it==rows.end()?nullptr:&*it;
 }
 const Row& spec(const RegisteredRow& r)const noexcept {return snap.pages[r.page].sections[r.section].rows[r.index];}
};
}
