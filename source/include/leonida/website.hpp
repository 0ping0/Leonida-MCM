#pragma once
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
namespace mcm {
// No URI normalization: only literal ASCII HTTPS links on explicitly allowed
// page shapes. No credentials, ports, percent escapes, query or fragment.
inline bool website_alnum(char c) noexcept{return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
inline bool website_valid(std::string_view u) noexcept{
 if(u.empty()||u.size()>192)return false;
 constexpr std::string_view gh="https://github.com/", vi="https://vise.website/mod/";
 if(u.starts_with(gh)){
  auto path=u.substr(gh.size());auto slash=path.find('/');if(slash==path.npos)return false;
  auto owner=path.substr(0,slash);auto repo=path.substr(slash+1);
  if(repo.ends_with("/releases"))repo.remove_suffix(9);
  if(owner.empty()||owner.size()>39||!website_alnum(owner.front())||!website_alnum(owner.back())||
     !std::all_of(owner.begin(),owner.end(),[](char c){return website_alnum(c)||c=='-';})||owner.find("--")!=owner.npos)return false;
  // Avoid known first-party non-repository route prefixes. This is a
  // structural check only, not a proof of ownership or page existence.
  constexpr std::array<std::string_view,27> reserved={"settings","account","accounts","login","logout","sessions","session","signup","join","search","topics","orgs","organizations","users","apps","marketplace","features","security","sponsors","collections","codespaces","notifications","new","site","enterprise","pricing","dashboard"};
  for(auto r:reserved)if(owner.size()==r.size()&&std::equal(owner.begin(),owner.end(),r.begin(),[](char a,char b){return (a>='A'&&a<='Z'?char(a+32):a)==b;}))return false;
  return !repo.empty()&&repo.size()<=100&&repo!="."&&repo!=".."&&repo.find("..")==repo.npos&&repo.back()!='.'&&
    std::all_of(repo.begin(),repo.end(),[](char c){return website_alnum(c)||c=='-'||c=='_'||c=='.';});
 }
 if(u.starts_with(vi)){
  auto slug=u.substr(vi.size());return !slug.empty()&&slug.size()<=128&&slug.front()!='-'&&slug.back()!='-'&&
   std::all_of(slug.begin(),slug.end(),[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';});
 }
 return false;
}
inline std::string website_url(std::string_view u){return website_valid(u)?std::string(u):std::string{};}
inline std::string_view website_domain(std::string_view u)noexcept{
 if(!website_valid(u))return {};
 return u.starts_with("https://github.com/")?"github.com":"vise.website";
}
}
