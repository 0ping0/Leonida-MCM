#pragma once
#include "native_registration.hpp"
#include "native_polish.hpp"
#include <atomic>
#include <cstring>
#include <functional>
#include <string_view>

namespace mcm::native {struct ActionPress {uint32_t page=0,row=0;int32_t count=0;};}

#if defined(_WIN32) && (defined(_MSC_VER) || defined(__clang__)) && !defined(MCM_NATIVE_ADAPTER_TEST)
#define MCM_NATIVE_HOOKS_AVAILABLE 1
#include <windows.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
namespace mcm::native {
// All extra title calls are guarded and restricted to the MCM page.
// register/clear/open are serialized by the Adapter on the script thread or
// pause selection callback. Never clear registration while a native page is open.
class Hooks {
 using Fill=void(VISE_CALL*)(void*);
 using Rows=void(VISE_CALL*)(void*,const uint32_t*);
 using Add=void(VISE_CALL*)(void*,const uint32_t*,uint32_t,uint32_t,uint32_t);
 using Find=void*(VISE_CALL*)(void*,const uint32_t*);
 using Text=void*(VISE_CALL*)(void*,uint32_t,uint8_t,void*);
 using RowsCountFn=void(VISE_CALL*)(void*,uint32_t);
 using Tell=void(VISE_CALL*)(void*,uint32_t,void*,uint32_t);
 using TellBool=void(VISE_CALL*)(void*,uint8_t,void*,uint32_t);
 enum H:std::size_t {AddTab,FindSection,FillRows,FillTabs,Update,Changed,Press,RestoreOne,RestoreAll,TitleText,RowsCount,TellNumber,FooterTell,Count};
 struct Capture {void* screen=nullptr;std::array<uint32_t,Physical> keys{};std::size_t count=0;bool valid=true;};
 inline static Hooks* self=nullptr;
 inline static thread_local Capture* capture=nullptr;
 inline static thread_local Filter filter{};
 inline static thread_local bool native_scope=false;
 struct InventoryScope {std::uintptr_t rows;uint32_t key,count;std::array<bool,PerTabRows> information;};
 inline static thread_local InventoryScope inventory_scope{};
 const vise_host_api_v1* host=nullptr;
 HMODULE module=nullptr;
 std::array<vise_handle_t,Count> handles{};
 std::array<void*,Count> original{};
 std::array<std::atomic<uint32_t>,Physical> key{};
 std::atomic<uintptr_t> screen{0};
 std::atomic<std::size_t> logical{0};
 std::atomic<uint32_t> dirty{0};
 std::atomic<bool> armed{false},valid{false};
 std::atomic<bool> aliases_published{false};
 std::atomic<bool> faulted{false};
 std::atomic<bool> focus_requested{false};
 std::atomic<uint32_t> focused_id{0},title_hits{0},info_pass{0},info_refused{0},footer_hits{0},footer_outside{0},footer_flags{0},footer_bindings{0};
 std::atomic<bool> footer_hook{false};
 std::atomic<uint64_t> observed_footer{0};

 static constexpr uintptr_t RowsOffset=0x1008,KeyOffset=0x22C;
 static constexpr uint32_t Token=0x1723E64Bu,Style=0xE4DF46D5u;
 // Joaat of leonida_mcm_native_ui_virtual_08..17; no matches in the user-provided UI resources.
 static constexpr std::array<uint32_t,MaxLogical-Physical> VirtualKeys={0x80530A8Au,0xF2A56F2Du,0x5121AF48u,0x32EA72DAu,0x04959631u,0x1723BB4Du,0x3B03FF05u,0x1CCEC29Bu,0x0DAD2458u,0x01730BE4u};
 static bool read(const uint32_t* src,uint32_t& dst)noexcept{
  if(!src)return false;
  __try{dst=*src;return true;}__except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}
 }
 static bool add(void* fn,void* s,uint32_t k,uint32_t label)noexcept{
  __try{reinterpret_cast<Add>(fn)(s,&k,Token,label,Style);return true;}
  __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}
 }
 bool from_core(void* caller)const noexcept{
  MEMORY_BASIC_INFORMATION m{};
  return module&&caller&&VirtualQuery(caller,&m,sizeof m)==sizeof m&&m.AllocationBase==module&&m.Type==MEM_IMAGE;
 }
 void log(std::string_view value)noexcept{
  if(host&&host->log)host->log(host->ctx,VISE_LOG_INFO,{value.data(),value.size()});
 }
 static uint32_t virtual_key(std::size_t i)noexcept{return VirtualKeys[i-Physical];}
 static std::size_t virtual_index(uint32_t k)noexcept{auto i=std::find(VirtualKeys.begin(),VirtualKeys.end(),k);return i==VirtualKeys.end()?MaxLogical:Physical+static_cast<std::size_t>(i-VirtualKeys.begin());}
 static bool is_virtual(uint32_t k)noexcept{return virtual_index(k)!=MaxLogical;}
 bool owned()const noexcept{
  int32_t open=0;
  return reg.api&&reg.page_id&&reg.api->settings_page_is_open(reg.api->ctx,reg.page_id,&open)==VISE_OK&&open==1;
 }
 bool owns_screen(void* s)const noexcept{
  return s&&reinterpret_cast<uintptr_t>(s)==screen.load(std::memory_order_acquire)&&owned();
 }
 void mark()noexcept{auto i=logical.load(std::memory_order_acquire);if(i<MaxLogical)dirty.fetch_or(1u<<i,std::memory_order_release);}
 void drain()noexcept{
  if(!valid.load(std::memory_order_acquire)||faulted.load(std::memory_order_acquire))return;
  auto mask=dirty.exchange(0,std::memory_order_acq_rel);if(!mask)return;
  try{if(!on_change||!on_change(mask))dirty.fetch_or(mask,std::memory_order_release);}
  catch(...){faulted.store(true,std::memory_order_release);}
 }
 static void VISE_CALL on_add(void* s,const uint32_t* src,uint32_t token,uint32_t label,uint32_t style){
  auto& a=*self;auto* c=capture;uint32_t k=0;
  if(c&&s==c->screen){
   const bool ok=read(src,k)&&k>=0x4C415500u&&k<0x4C415540u&&token==Token&&style==Style;
   if(!ok||c->count>=Physical||std::find(c->keys.begin(),c->keys.begin()+c->count,k)!=c->keys.begin()+c->count)c->valid=false;
   else c->keys[c->count++]=k;
  }
  reinterpret_cast<Add>(a.original[AddTab])(s,src,token,label,style);
 }
 static void VISE_CALL on_fill(void* s){
  auto& a=*self;
  const bool arm=a.armed.exchange(false,std::memory_order_acq_rel);
  if(a.screen.load(std::memory_order_acquire))a.drain();
  a.screen.store(0,std::memory_order_release);a.valid.store(false,std::memory_order_release);
  Capture c{s};auto* old=capture;capture=arm?&c:nullptr;
  reinterpret_cast<Fill>(a.original[FillTabs])(s);
  capture=old;
  if(!arm||!a.owned())return;
  if(!c.valid||c.count!=a.reg.snap.layout.physical){a.faulted.store(true,std::memory_order_release);a.log("[Leonida MCM] Native header ownership mismatch; edits disabled");return;}
  for(std::size_t i=0;i<c.count;++i)a.key[i].store(c.keys[i],std::memory_order_release);
  a.screen.store(reinterpret_cast<uintptr_t>(s),std::memory_order_release);
  a.logical.store(0,std::memory_order_release);
  for(std::size_t i=c.count;i<a.reg.snap.pages.size();++i){
   const auto label=a.reg.virtual_labels[i];
   if(!label||!add(a.original[AddTab],s,virtual_key(i),label)){
    a.faulted.store(true,std::memory_order_release);a.log("[Leonida MCM] Native header extension failed; edits disabled");return;
   }
   a.aliases_published.store(true,std::memory_order_release);
  }
  a.valid.store(true,std::memory_order_release);a.log("[Leonida MCM] Native settings headers ready");
 }
 static void* VISE_CALL on_section(void* rows,const uint32_t* request){
  auto& a=*self;
  if(filter.rows&&filter.rows==reinterpret_cast<uintptr_t>(rows)){
   uint32_t current=0,label=0,priority=0;
   if(read(reinterpret_cast<const uint32_t*>(filter.rows+KeyOffset),current)&&read(request,label)&&read(request+1,priority)){
#if defined(_MSC_VER)
    auto* caller=_ReturnAddress();
#else
    auto* caller=__builtin_extract_return_addr(__builtin_return_address(0));
#endif
    const auto action=filter.section(reinterpret_cast<uintptr_t>(rows),current,a.from_core(caller),label,priority);
    if(action==SectionResult::Skip)return nullptr;
    if(action==SectionResult::Keep){auto* group=reinterpret_cast<Find>(a.original[FindSection])(rows,request);filter.created(group!=nullptr);return group;}
    if(action==SectionResult::Unexpected)a.faulted.store(true,std::memory_order_release);
   }
  }
  return reinterpret_cast<Find>(a.original[FindSection])(rows,request);
 }
 struct Scope {
  Filter old;InventoryScope prior_inventory;bool prior_native;
  Scope():old(filter),prior_inventory(inventory_scope),prior_native(native_scope){filter={};inventory_scope={};native_scope=false;}
  ~Scope(){filter=old;inventory_scope=prior_inventory;native_scope=prior_native;}
 };
 // The stock screen has exactly one PM_SCR_SET label in the supplied UI.
 // Redirect to a privately held VISE text key only during our opening/build
 // or owned native update. Never install a global stock text override.
 static void* VISE_CALL on_text(void* table,uint32_t hash,uint8_t exact,void* found){
  auto& a=*self;
  if((hash==SettingsTitleLower||hash==SettingsTitleExact)&&
     (a.armed.load(std::memory_order_acquire)||capture||native_scope)){
   auto changed=title_redirect(hash,a.reg.title_key,true);
   if(changed!=hash){a.title_hits.fetch_add(1,std::memory_order_relaxed);hash=changed;}
  }
  // The actual stock per-row reset caption. Only an observed successful
  // private-key lookup in the already claimed native screen arms reuse.
  if(restore_hint(hash)){
   // Some game text lookups are deferred beyond the update stack.
   // Only the exact stock caption, verified active MCM registration,
   // and non-core caller may use that late path. Do not query the
   // VISE mutex from a direct VISE text lookup.
#if defined(_MSC_VER)
   auto* caller=_ReturnAddress();
#else
   auto* caller=__builtin_extract_return_addr(__builtin_return_address(0));
#endif
   const bool scope=a.valid.load(std::memory_order_acquire)&&a.screen.load(std::memory_order_acquire)&&
      a.logical.load(std::memory_order_acquire)!=1&&(native_scope||(!a.from_core(caller)&&a.owned()));
   const auto changed=footer_redirect(hash,scope?a.reg.footer_key:0,scope,a.footer_hook.load(std::memory_order_acquire));
   if(changed!=hash){
    if(auto* entry=reinterpret_cast<Text>(a.original[TitleText])(table,changed,exact,found)){
     a.observed_footer.store(footer_identity(a.reg.page_id,changed),std::memory_order_release);
     a.footer_hits.fetch_add(1,std::memory_order_relaxed);return entry;
    }
   }else if(a.screen.load(std::memory_order_acquire)&&!scope)a.footer_outside.fetch_add(1,std::memory_order_relaxed);
  }
  return reinterpret_cast<Text>(a.original[TitleText])(table,hash,exact,found);
 }
 // GeneralInfo is the game's own read-only value-row prefab. Keep VISE's
 // synthetic list value/conversion and widget ownership exactly as before;
 // switch only the presentation type on the dedicated MCM inventory list.
 // Validate the entire list before making any change.
 static bool info_rows(void* rows,uint32_t expected,const std::array<bool,PerTabRows>& information)noexcept{
  if(!rows||!expected||expected>PerTabRows)return false;
  __try{
   auto* base=static_cast<uint8_t*>(rows);
   if(*reinterpret_cast<uint32_t*>(base+0x21C)!=1)return false;
   auto* section=*reinterpret_cast<uint8_t**>(base+0x220);if(!section)return false;
   if(*reinterpret_cast<uint32_t*>(section+0x4)!=expected)return false;
   auto** items=*reinterpret_cast<uint8_t***>(section+0x8);if(!items)return false;
   for(uint32_t i=0;i<expected;++i){
    auto* w=items[i];if(!w)return false;
    if(information[i]){if(!singleton_info(*reinterpret_cast<uint32_t*>(w+0x34),*reinterpret_cast<uint32_t*>(w+0x58),reinterpret_cast<int32_t*>(w+0x68)))return false;}
    else if(*reinterpret_cast<uint32_t*>(w+0x48)!=0x4C415531u)return false; // VISE ACTION; never convert it
   }
   for(uint32_t i=0;i<expected;++i)if(information[i])*reinterpret_cast<uint32_t*>(items[i]+0x34)=GeneralInfoLook;
   return true;
  }__except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}
 }
 static void VISE_CALL on_rows_count(void* rows,uint32_t count){
  auto& a=*self;
  if(inventory_scope.rows&&reinterpret_cast<uintptr_t>(rows)==inventory_scope.rows){
   uint32_t k=0;
#if defined(_MSC_VER)
   auto* caller=_ReturnAddress();
#else
   auto* caller=__builtin_extract_return_addr(__builtin_return_address(0));
#endif
   if(a.from_core(caller)&&read(reinterpret_cast<const uint32_t*>(inventory_scope.rows+KeyOffset),k)&&k==inventory_scope.key){
    if(info_rows(rows,inventory_scope.count,inventory_scope.information))a.info_pass.fetch_add(1,std::memory_order_relaxed);
    else a.info_refused.fetch_add(1,std::memory_order_relaxed);
   }
  }
  reinterpret_cast<RowsCountFn>(a.original[RowsCount])(rows,count);
 }
 static void VISE_CALL on_footer_tell(void* field,uint8_t value,void* path,uint32_t property){
  auto& a=*self;
  if(property==CanRestoreDefaultHash&&native_scope&&a.footer_mode()){
#if defined(_MSC_VER)
   auto* caller=_ReturnAddress();
#else
   auto* caller=__builtin_extract_return_addr(__builtin_return_address(0));
#endif
   const bool core=a.from_core(caller);
   if(core)a.footer_bindings.fetch_add(1,std::memory_order_relaxed);
   const auto next=footer_enable(value,property,true,core,true);
   if(next!=value)a.footer_flags.fetch_add(1,std::memory_order_relaxed);
   value=next;
  }
  reinterpret_cast<TellBool>(a.original[FooterTell])(field,value,path,property);
 }
 static void VISE_CALL on_tell_number(void* field,uint32_t value,void* path,uint32_t property){
  auto& a=*self;
  reinterpret_cast<Tell>(a.original[TellNumber])(field,value,path,property);
  if(native_scope&&property==ValuePropertyHash){
#if defined(_MSC_VER)
   auto* caller=_ReturnAddress();
#else
   auto* caller=__builtin_extract_return_addr(__builtin_return_address(0));
#endif
   // VISE's custom list vtable sends Value directly and bypasses the
   // title value_changed hook. Catch its actual redraw, not every frame.
   if(a.from_core(caller))a.mark();
  }
 }
 static void VISE_CALL on_rows(void* rows,const uint32_t* requested){
  auto& a=*self;Scope scope;uint32_t k=0;
  const auto screen=a.screen.load(std::memory_order_acquire);
  auto orig=reinterpret_cast<Rows>(a.original[FillRows]);
  if(!screen&&!a.aliases_published.load(std::memory_order_acquire)){orig(rows,requested);return;}
  if(!read(requested,k)){orig(rows,requested);return;}
  if(!screen||reinterpret_cast<uintptr_t>(rows)!=screen+RowsOffset||!a.owned()){
   if(a.aliases_published.load(std::memory_order_acquire)&&is_virtual(k))return;
   orig(rows,requested);return;
  }
  std::size_t index=MaxLogical;
  if(is_virtual(k))index=virtual_index(k);
  else for(std::size_t i=0;i<a.reg.snap.layout.physical;++i)if(a.key[i].load(std::memory_order_acquire)==k){index=i;break;}
  if(index>=a.reg.snap.pages.size()){
   if(is_virtual(k))return;
   orig(rows,requested);return;
  }
  a.drain();
  auto slice=a.reg.snap.layout.logical[index];
  uint32_t physical=a.key[slice.backing].load(std::memory_order_acquire);
  if(!physical){a.faulted.store(true,std::memory_order_release);return;}
  a.logical.store(index,std::memory_order_release);
  const auto total=a.reg.snap.layout.sections[slice.backing];
  native_scope=true;
  if(index==1&&a.reg.snap.pages[index].id=="@inventory"){
   inventory_scope={reinterpret_cast<uintptr_t>(rows),physical,static_cast<uint32_t>(slice.rows),{}};
   const auto& group=a.reg.snap.pages[index].sections;
   if(group.size()==1&&group.front().rows.size()==slice.rows&&slice.rows<=PerTabRows){
    for(std::size_t i=0;i<slice.rows;++i)inventory_scope.information[i]=group.front().rows[i].type==RowType::Information;
   }else inventory_scope={};
  }
  if(total!=slice.section_count)filter={reinterpret_cast<uintptr_t>(rows),physical,slice.first_section,slice.section_count,total};
  orig(rows,&physical);
  uint32_t installed=0;
  if(!read(reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(rows)+KeyOffset),installed)||installed!=physical||
     (total!=slice.section_count&&!filter.complete())){
    a.faulted.store(true,std::memory_order_release);a.log("[Leonida MCM] Native row isolation incomplete; edits disabled");
  }
 }
 static void VISE_CALL on_update(void* s){
  auto& a=*self;
  const bool prior=native_scope;
  native_scope=s&&reinterpret_cast<uintptr_t>(s)==a.screen.load(std::memory_order_acquire);
  reinterpret_cast<Fill>(a.original[Update])(s);
  native_scope=prior;
  if(a.owns_screen(s)){
   if(a.focus_requested.load(std::memory_order_acquire)){
    uint32_t id=0;if(a.reg.api->settings_page_get_focused_row(a.reg.api->ctx,a.reg.page_id,&id)==VISE_OK)a.focused_id.store(id,std::memory_order_release);
   }
   a.drain();
   if(a.valid.load(std::memory_order_acquire)&&!a.failed()&&a.on_input)
    try{a.on_input();}catch(...){a.faulted.store(true,std::memory_order_release);}
  }
 }
 static void VISE_CALL on_changed(void* v){
  auto& a=*self;reinterpret_cast<Fill>(a.original[Changed])(v);
  if(a.screen.load(std::memory_order_acquire)&&a.valid.load(std::memory_order_acquire))a.mark();
 }
 static void VISE_CALL on_press(void* s){
  auto& a=*self;std::optional<ActionPress> press;
  if(a.owns_screen(s)&&a.logical.load(std::memory_order_acquire)==1&&a.on_action_before)
   try{press=a.on_action_before();}catch(...){};
  reinterpret_cast<Fill>(a.original[Press])(s);
  if(a.owns_screen(s)){
   if(press&&a.logical.load(std::memory_order_acquire)==1&&a.on_action_after)
    try{a.on_action_after(*press);}catch(...){};
   a.mark();a.drain();
  }
 }
 static void restore(void* s,bool all){
  auto& a=*self;
  if(!a.owns_screen(s)){reinterpret_cast<Fill>(a.original[all?RestoreAll:RestoreOne])(s);return;}
  // VISE's default Restore All would reset every physical tab. Consume it
  // for MCM instead, even on a failed/retiring page; never touch other mods.
  if(!a.valid.load(std::memory_order_acquire)||a.faulted.load(std::memory_order_acquire))return;
  a.drain();uint32_t focused=0;
  if(a.reg.api->settings_page_get_focused_row(a.reg.api->ctx,a.reg.page_id,&focused)!=VISE_OK||!focused)return;
  auto* row=a.reg.lookup(focused);
  if(!row||row->page!=a.logical.load(std::memory_order_acquire))return;
  a.focused_id.store(focused,std::memory_order_release);
  try{if(a.on_reset)a.on_reset(*row,all);}catch(...){a.faulted.store(true,std::memory_order_release);}
 }
 static void VISE_CALL restore_one(void* s){restore(s,false);}
 static void VISE_CALL restore_all(void* s){restore(s,true);}
 bool install_one(H slot,uint64_t rva,void* fn,std::initializer_list<uint8_t> expected){
  vise_hook_desc_v1 d{};d.size=sizeof d;d.target_rva=rva;d.detour=fn;d.original=&original[slot];d.expected=expected.begin();d.expected_len=static_cast<uint32_t>(expected.size());
  return host->register_hook(host->ctx,&d,&handles[slot])==VISE_OK;
 }
public:
 NativeRegistration reg;
 std::function<bool(uint32_t)> on_change;
 std::function<void()> on_input;
 std::function<void(const RegisteredRow&,bool)> on_reset;
 std::function<std::optional<ActionPress>()> on_action_before;
 std::function<void(ActionPress)> on_action_after;
 bool install(const vise_host_api_v1* h){
  if(!h||self||!h->register_hook||!h->unregister_hook)return false;
  module=GetModuleHandleW(L"vise_core.dll");if(!module)return false;
  host=h;self=this;
  bool ok=
   install_one(AddTab,0x23A5790u,reinterpret_cast<void*>(&on_add),{0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x40,0x48,0x8B})&&
   install_one(FindSection,0x239E120u,reinterpret_cast<void*>(&on_section),{0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x85,0xD2,0x74,0x0B,0x48,0x89,0xD0})&&
   install_one(FillRows,0x239D470u,reinterpret_cast<void*>(&on_rows),{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xEC,0xB8})&&
   install_one(FillTabs,0x23A5590u,reinterpret_cast<void*>(&on_fill),{0x56,0x57,0x48,0x83,0xEC,0x58,0x48,0x89,0xCE,0x48,0x81,0xC1,0xD8,0x0E,0x00,0x00})&&
   install_one(Update,0x23A5BF0u,reinterpret_cast<void*>(&on_update),{0x56,0x48,0x83,0xEC,0x20,0x80,0xB9,0x8C,0x1B,0x00,0x00,0x01,0x48,0x89,0xCE,0x75})&&
   install_one(Changed,0x23A3420u,reinterpret_cast<void*>(&on_changed),{0x56,0x57,0x48,0x83,0xEC,0x48,0x48,0x8D,0x7C,0x24,0x30,0x48,0x89,0xCE,0x48,0x8D})&&
   install_one(Press,0x23ACCD0u,reinterpret_cast<void*>(&on_press),{0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x89,0xCE,0x48,0x8D,0x7C,0x24,0x24,0x48,0x81})&&
   install_one(RestoreOne,0x23A70B0u,reinterpret_cast<void*>(&restore_one),{0x56,0x57,0x48,0x83,0xEC,0x58,0x48,0x8D,0x44,0x24,0x28,0x4C,0x8D,0x44,0x24,0x38})&&
   install_one(RestoreAll,0x23A6F10u,reinterpret_cast<void*>(&restore_all),{0x56,0x48,0x83,0xEC,0x50,0x48,0x89,0xCE,0x48,0x8D,0x4C,0x24,0x28,0x4C,0x8D,0x44})&&
   install_one(TitleText,0x37580D0u,reinterpret_cast<void*>(&on_text),{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x78})&&
   install_one(RowsCount,0x230F020u,reinterpret_cast<void*>(&on_rows_count),{0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x89,0xD6,0x48,0x89,0xCF,0xE8,0x4F,0xAA,0x89})&&
   install_one(TellNumber,0x23A38E0u,reinterpret_cast<void*>(&on_tell_number),{0x48,0x83,0xEC,0x38,0x4C,0x89,0xC0,0x4C,0x8B,0x05,0xBA,0x14,0xA8,0x07,0x89,0x54});
  if(!ok){stop();return false;}
  // Independent optional chain. On an unsupported build leave the old hint
  // and handler exactly as before; no cosmetic hook may disable the MCM.
  footer_hook.store(install_one(FooterTell,0x239EEE0u,reinterpret_cast<void*>(&on_footer_tell),
   {0x48,0x83,0xEC,0x38,0x4C,0x89,0xC0,0x4C,0x8B,0x05,0xBA,0x5E,0xA8,0x07,0x88,0x54}),std::memory_order_release);
  return true;
 }
 bool footer_supported()const noexcept{return footer_hook.load(std::memory_order_acquire)&&reg.footer_key!=0;}
 bool footer_expected()const noexcept{return valid.load(std::memory_order_acquire)&&logical.load(std::memory_order_acquire)!=1;}
 bool footer_mode()const noexcept{return footer_hook.load(std::memory_order_acquire)&&valid.load(std::memory_order_acquire)&&!failed()&&logical.load(std::memory_order_acquire)!=1&&footer_verified(reg.page_id,reg.footer_key,observed_footer.load(std::memory_order_acquire));}
 bool failed()const noexcept{return faulted.load(std::memory_order_acquire);}
 bool ready()const noexcept{return host&&reg.page_id&&!failed();}
 bool open(){
  if(!ready()||owned())return false;
  dirty.store(0,std::memory_order_release);valid.store(false,std::memory_order_release);footer_hits.store(0,std::memory_order_release);footer_outside.store(0,std::memory_order_release);footer_flags.store(0,std::memory_order_release);footer_bindings.store(0,std::memory_order_release);
  armed.store(true,std::memory_order_release);
  if(reg.api->settings_page_open(reg.api->ctx,reg.page_id)!=VISE_OK){armed.store(false,std::memory_order_release);return false;}
  return true;
 }
 bool is_open()const noexcept{return owned();}
 bool input_ready()const noexcept{return valid.load(std::memory_order_acquire)&&!failed()&&owned();}
 void request_focus(bool on)noexcept{focus_requested.store(on,std::memory_order_release);if(!on)focused_id.store(0,std::memory_order_release);}
 uint32_t focused()const noexcept{return focused_id.load(std::memory_order_acquire);}
 void diagnostics(){
  auto t=title_hits.exchange(0),i=info_pass.exchange(0),r=info_refused.exchange(0);
  if(t||i||r)log("[Leonida MCM] Native polish: title="+std::to_string(t)+" inventory="+std::to_string(i)+" refused="+std::to_string(r));
  log("[Leonida MCM] Native footer test: hook="+std::to_string(footer_hook.load())+" caption="+std::to_string(footer_hits.load())+" outside="+std::to_string(footer_outside.load())+" binding="+std::to_string(footer_bindings.load())+" enable="+std::to_string(footer_flags.load()));
 }
 void closed()noexcept{
  request_focus(false);footer_hits.store(0,std::memory_order_release);valid.store(false,std::memory_order_release);screen.store(0,std::memory_order_release);armed.store(false,std::memory_order_release);dirty.store(0,std::memory_order_release);
 }
 void stop()noexcept{
  closed();if(host)for(std::size_t i=Count;i>0;--i)if(handles[i-1].id)host->unregister_hook(host->ctx,handles[i-1]);
  observed_footer.store(0,std::memory_order_release);footer_hook.store(false,std::memory_order_release);handles={};original={};host=nullptr;self=nullptr;module=nullptr;
  reg.clear();on_change={};on_input={};on_reset={};on_action_before={};on_action_after={};
 }
};
}
#elif defined(MCM_NATIVE_ADAPTER_TEST)
#define MCM_NATIVE_HOOKS_AVAILABLE 1
namespace mcm::native {
// Mock hook transport; tests use the same Adapter and native registration
// logic, but never access the title or claim live-game verification.
struct Hooks {
 NativeRegistration reg;
 std::function<bool(uint32_t)> on_change;
 std::function<void()> on_input;
 std::function<void(const RegisteredRow&,bool)> on_reset;
 std::function<std::optional<ActionPress>()> on_action_before;
 std::function<void(ActionPress)> on_action_after;
 bool open_state=false,failed_state=false,footer_state=false;
 bool footer_supported()const noexcept{return reg.footer_key!=0;}
 bool footer_expected()const noexcept{return open_state;}
 bool footer_mode()const noexcept{return open_state&&!failed_state&&footer_state;}
 bool install(const vise_host_api_v1*){return true;}
 bool failed()const noexcept{return failed_state;}
 bool ready()const noexcept{return reg.page_id&&!failed();}
 bool open(){return open_state=ready();}
 bool is_open()const noexcept{return open_state;}
 bool input_ready()const noexcept{return open_state&&!failed();}
 void request_focus(bool){}
 uint32_t focused()const noexcept{return 0;}
 void diagnostics(){}
 void closed()noexcept{open_state=false;}
 void stop()noexcept{closed();reg.clear();}
};
}
#else
#define MCM_NATIVE_HOOKS_AVAILABLE 0
#endif
