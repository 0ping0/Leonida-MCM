#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace mcm::native {
// VISE 1.2.2/1.2.5 public limits. Native MCM deliberately retains the
// existing protocol capacity (16 mods + 2 internal pages).
constexpr std::size_t MaxLogical=18, Physical=8, PerTabRows=128,
                      GlobalRows=512, GlobalSections=128;
struct Demand {std::size_t rows=0,sections=0;};
struct Slice {
 std::size_t backing=0,first_section=0,section_count=0,rows=0;
};
struct Layout {
 std::array<std::size_t,Physical> rows{},sections{};
 std::vector<Slice> logical;
 std::size_t physical=0;
};
// The first eight pages use individual physical categories. Append virtual
// headers later in logical order; distribute additional groups over the least
// full registered mod tab, without ever exceeding VISE's real row capacity.
// The two internal tabs stay dedicated; opening the native screen cannot
// accidentally instantiate a multiplexed group before ownership is known.
inline std::optional<Layout> allocate(const std::vector<Demand>& demands){
 if(demands.empty()||demands.size()>MaxLogical)return {};
 Layout out;
 out.physical=std::min(demands.size(),Physical);
 std::size_t total_rows=0,total_sections=0;
 for(std::size_t i=0;i<demands.size();++i){
  auto d=demands[i];
  if(!d.rows||!d.sections||d.rows>PerTabRows||d.sections>d.rows||
     d.rows>GlobalRows-total_rows||d.sections>GlobalSections-total_sections)return {};
  std::size_t bin=i;
  if(i>=Physical){
   bin=Physical;
   for(std::size_t j=2;j<Physical;++j)
    if(d.rows<=PerTabRows-out.rows[j]&&
       (bin==Physical||out.rows[j]<out.rows[bin]||
        (out.rows[j]==out.rows[bin]&&out.sections[j]<out.sections[bin])))
        bin=j;
   if(bin==Physical)return {};
  }
  out.logical.push_back({bin,out.sections[bin],d.sections,d.rows});
  out.rows[bin]+=d.rows;out.sections[bin]+=d.sections;
  total_rows+=d.rows;total_sections+=d.sections;
 }
 return out;
}
enum class SectionResult {Pass,Keep,Skip,Unexpected};
// Scope is created for one verified native fill call; the current physical
// category, list pointer and caller are checked again by the real hook.
// No suppressed groups are allocated, and native indices stay contiguous.
struct Filter {
 std::uintptr_t rows=0;
 std::uint32_t key=0;
 std::size_t first=0,count=0,total=0,seen=0,kept=0,materialized=0;
 SectionResult section(std::uintptr_t actual,std::uint32_t current,bool core,
                       std::uint32_t label,std::uint32_t priority) noexcept {
  if(!rows||!key||actual!=rows||current!=key||!core)return SectionResult::Pass;
  if(count==0||first>total||count>total-first||total>GlobalSections||
     seen>=total||label<0x4C416000u||label>=0x4C417000u||
     priority!=1000u-kept)return SectionResult::Unexpected;
  auto i=seen++;
  if(i>=first&&i-first<count){++kept;return SectionResult::Keep;}
  return SectionResult::Skip;
 }
 void created(bool ok)noexcept{if(ok)++materialized;}
 bool complete()const noexcept{return total!=0&&seen==total&&kept==count&&materialized==count;}
};
}
