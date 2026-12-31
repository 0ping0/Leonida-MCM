#include "../src/native_layout_plan.hpp"
#include <cassert>
#include <iostream>
using namespace mcm::native;
int main(){
 auto small=allocate({{1,1},{5,1},{3,2}});
 assert(small&&small->physical==3&&small->logical[2].backing==2);
 std::vector<Demand> max(18,{9,3});max[1]={128,2};
 auto plan=allocate(max);assert(plan&&plan->physical==8&&plan->logical.size()==18);
 for(std::size_t bin=0;bin<Physical;++bin){
  std::size_t end=0;
  for(std::size_t logical=0;logical<max.size();++logical){
   auto p=plan->logical[logical];if(p.backing!=bin)continue;
   if(logical>=Physical)assert(p.backing>=2);
   assert(p.first_section==end);end+=p.section_count;
   Filter g{0x1008,0x4C415500u+static_cast<unsigned>(bin),p.first_section,p.section_count,plan->sections[bin]};
   assert(g.section(0x1009,g.key,true,0x4C416010,1000)==SectionResult::Pass);
   assert(g.section(g.rows,g.key+20,true,0x4C416010,1000)==SectionResult::Pass);
   assert(g.section(g.rows,g.key,false,0x4C416010,1000)==SectionResult::Pass);
   for(std::size_t i=0;i<g.total;++i){
    auto r=g.section(g.rows,g.key,true,0x4C416010,1000u-static_cast<unsigned>(g.kept));
    bool keep=i>=p.first_section&&i<p.first_section+p.section_count;
    assert(r==(keep?SectionResult::Keep:SectionResult::Skip));
    if(keep)g.created(true);
   }
   assert(g.complete());
   assert(g.section(g.rows,g.key,true,0x4C416010,1000u-static_cast<unsigned>(g.kept))==SectionResult::Unexpected);
  }
  assert(end==plan->sections[bin]&&plan->rows[bin]<=PerTabRows);
 }
 assert(!allocate({{129,1}}));assert(!allocate({{1,2}}));assert(!allocate({{0,0}}));
 assert(!allocate(std::vector<Demand>(19,{1,1})));
 assert(!allocate(std::vector<Demand>(8,{128,1})));
 assert(!allocate(std::vector<Demand>(9,{1,16})));
 Filter incomplete{0x1008,0x4C415501,0,1,1};
 assert(incomplete.section(incomplete.rows,incomplete.key,true,0x4C416010,1000)==SectionResult::Keep);
 incomplete.created(false);assert(!incomplete.complete());
 std::cout<<"PASS: 18 logical tabs; bounded physical allocation; isolated multi-section ranges; receive only selected widgets; out of scope and failed build safeguards\n";
}
