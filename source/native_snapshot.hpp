#pragma once
#include "native_layout_plan.hpp"
#include "native_series.hpp"
#include <leonida/core.hpp>
#include <functional>
#include <string>
#include <vector>

namespace mcm::native {
enum class RowType {Boolean,Integer,Float,List,Keybind,Language,Information,Apply,Website};
struct Row {
 RowType type=RowType::Information;
 std::string mod,id,label,help,website;
 uint64_t generation=0;
 J value,def;
 double lo=0,hi=1,step=1;
 std::vector<std::string> options;
};
struct Section {std::string title;std::vector<Row> rows;std::string owner;uint64_t generation=0;};
struct Page {std::string id,title;uint64_t generation=0;std::vector<Section> sections;bool series=false;};
struct InventoryLine {std::string name,version;bool disabled=false;std::string description,description_ru,source,website;};
struct Snapshot {std::vector<Page> pages;Layout layout;};
using Current=std::function<J(const Mod&,const Setting&)>;
inline std::string localized(Language l,std::string_view e,std::string_view r){return std::string(tr(l,e,r));}
inline Row info(std::string label,std::string text){
 Row r;r.type=RowType::Information;r.label=std::move(label);r.help=std::move(text);return r;
}
inline Row apply(Language l){
 Row r;r.type=RowType::Apply;r.label=localized(l,"Apply changes","Применить изменения");
 r.help=localized(l,"Approve all pending MCM changes. They are delivered after leaving Pause.","Подтвердить все изменения MCM. Они применятся после выхода из паузы.");
 return r;
}
inline std::optional<Snapshot> snapshot(const Session& session,const std::vector<InventoryLine>& installed,
                                        const Current& current,std::optional<Language> display_language={}){
 Snapshot out;const auto l=effective_language(display_language.value_or(session.language()));
 Page prefs{"@language",localized(l,"Menu settings","Настройки меню"),0,{}};
 Section general{localized(l,"General","Основное"),{},{},0};
 Row language;language.type=RowType::Language;language.label=localized(l,"Language","Язык");
 language.help=localized(l,"Change MCM language. After applying, close Pause and reopen MCM.","Изменить язык MCM. После применения выйдите из паузы и откройте MCM снова.");
 language.value=static_cast<int>(session.language());language.def=0;
 for(int i=0;i<LanguageCount;++i)language.options.emplace_back(language_name(Language(i),l));
 general.rows.push_back(std::move(language));prefs.sections.push_back(std::move(general));
 out.pages.push_back(std::move(prefs));
 Page inv{"@inventory",localized(l,"Installed mods","Установленные моды"),0,{}};
 Section list{localized(l,"Installed mods","Установленные моды"),{},{},0};
 for(const auto& item:installed){
  if(list.rows.size()>=PerTabRows)return {};
  auto name=item.name;
  if(item.disabled)name+=localized(l," (disabled)"," (отключён)");
  auto version=localized(l,"Version: ","Версия: ")+(item.version.empty()?localized(l,"Unknown","Неизвестна"):"v "+item.version);
  auto description=loc(l,item.description,item.description_ru);
  if(description.empty())description=localized(l,"No description provided.","Описание отсутствует.");
  if(!item.source.empty()&&website_valid(item.website)){
   auto domain=std::string(website_domain(item.website));
   name+=" — "+domain;
   auto tail="~n~~n~"+version+"~n~~n~"+localized(l,"Open page in browser: ","Открыть страницу в браузере: ")+domain;
   // Keep the version and clear browser warning even for long descriptions.
   const auto budget=tail.size()<255?255-tail.size():0;
   if(description.size()>budget){std::size_t n=budget>3?budget-3:0;while(n&&((static_cast<unsigned char>(description[n])&0xc0)==0x80))--n;description.resize(n);if(budget>=3)description+="...";}
   Row r=info(std::move(name),description+tail);r.type=RowType::Website;r.id=item.source;r.website=item.website;list.rows.push_back(std::move(r));
  }else list.rows.push_back(info(std::move(name),description+"~n~~n~"+version));
 }
 if(list.rows.empty())list.rows.push_back(info(localized(l,"No inventory entries","Нет записей"),localized(l,"No installed mods were found.","Установленные моды не найдены.")));
 inv.sections.push_back(std::move(list));out.pages.push_back(std::move(inv));
 for(const auto& g:groups(session)){
  Page p{g.id,loc(l,g.title,g.title_ru),0,{},g.series};
  for(const auto& id:g.mods){
   auto it=session.registered().find(id);if(it==session.registered().end())return {};
   const auto& mod=it->second;
   if(!g.series)p.generation=mod.generation;
   std::map<std::string,std::size_t> section_indices;
   for(const auto& setting:mod.settings){
    auto key=setting.section.empty()?std::string("General"):setting.section;
    auto [si,inserted]=section_indices.try_emplace(key,p.sections.size());
    if(inserted){
     auto section=loc(l,setting.section,setting.section_ru);
     if(section.empty())section=localized(l,"General","Основное");
     if(g.series){
      auto mod_title=loc(l,mod.title,mod.title_ru);
      const bool general=key=="General";
      section=general?mod_title:mod_title+" — "+section;
     }
     p.sections.push_back({std::move(section),{},mod.id,mod.generation});
    }
    Row r;r.mod=mod.id;r.id=setting.id;r.generation=mod.generation;
    r.label=loc(l,setting.label,setting.label_ru);r.help=loc(l,setting.help,setting.help_ru);
    r.value=current(mod,setting);r.def=setting.def;
    if(!value_ok(setting,r.value))return {};
    r.lo=setting.lo;r.hi=setting.hi;r.step=setting.step;
    switch(setting.kind){
     case Kind::Bool:r.type=RowType::Boolean;break;
     case Kind::Int:r.type=RowType::Integer;break;
     case Kind::Float:r.type=RowType::Float;break;
     case Kind::List:r.type=RowType::List;r.options=effective_language(l)==Language::Russian&&!setting.options_ru.empty()?setting.options_ru:setting.options;break;
     case Kind::Keybind:r.type=RowType::Keybind;break;
    }
    if(setting.requires_restart)r.help+=localized(l," | Restart required"," | Требуется перезапуск");
    p.sections[si->second].rows.push_back(std::move(r));
   }
  }
  if(p.sections.empty())p.sections.push_back({localized(l,"General","Основное"),
      {info(localized(l,"No settings","Нет настроек"),localized(l,"This mod has no configurable settings.","У мода нет доступных настроек."))},{},0});
  // Native Apply lives in the footer, not a row; a full 128-row series still fits.
  out.pages.push_back(std::move(p));
 }
 std::vector<Demand> demands;
 for(const auto& page:out.pages){
  Demand d{0,page.sections.size()};
  for(const auto& section:page.sections)d.rows+=section.rows.size();
  demands.push_back(d);
 }
 auto layout=allocate(demands);if(!layout)return {};
 out.layout=std::move(*layout);return out;
}
// Validate identity independently of physical tab and UI order immediately
// before staging. Re-registrations are never edited using stale controls.
inline const Setting* resolve(const Session& s,const Row& row){
 auto mi=s.registered().find(row.mod);
 if(mi==s.registered().end()||mi->second.generation!=row.generation)return nullptr;
 auto ri=std::find_if(mi->second.settings.begin(),mi->second.settings.end(),
   [&](const Setting& r){return r.id==row.id;});
 return ri==mi->second.settings.end()?nullptr:&*ri;
}
}
