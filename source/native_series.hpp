#pragma once
#include <leonida/core.hpp>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mcm::native {
struct Group {
 std::string id,title,title_ru;
 bool series=false;
 std::vector<std::string> mods;
};
// First appearance determines tab order; membership is explicit and exact.
// If authors accidentally reuse a namespaced ID with conflicting labels,
// all such mods remain standalone rather than grouping ambiguously.
inline std::vector<Group> groups(const Session& session){
 struct Common {Series meta;bool conflict=false;};
 std::map<std::string,Common> common;
 for(const auto& id:session.pages()){
  const auto& mod=session.registered().at(id);
  if(!mod.series)continue;
  const auto& s=*mod.series;
  auto [it,inserted]=common.try_emplace(s.id,Common{s,false});
  if(!inserted){
   auto& c=it->second;
   if(c.meta.title!=s.title||(!c.meta.title_ru.empty()&&!s.title_ru.empty()&&c.meta.title_ru!=s.title_ru))c.conflict=true;
   else if(c.meta.title_ru.empty())c.meta.title_ru=s.title_ru;
  }
 }
 std::vector<Group> out;
 std::map<std::string,std::size_t> index;
 for(const auto& id:session.pages()){
  const auto& mod=session.registered().at(id);
  if(!mod.series||common.at(mod.series->id).conflict){
   out.push_back({id,mod.title,mod.title_ru,false,{id}});continue;
  }
  const auto& c=common.at(mod.series->id).meta;
  auto [it,inserted]=index.try_emplace(c.id,out.size());
  if(inserted)out.push_back({"@series:"+c.id,c.title,c.title_ru,true,{}});
  out[it->second].mods.push_back(id);
 }
 return out;
}
}
