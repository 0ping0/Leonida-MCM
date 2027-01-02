#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
namespace mcm::native {
// Read-only borrow of pads the running game already opened. No new SDL
// subsystem, no opened/closed controllers, no events or rumble injection.
struct BorrowedPad {
 bool connected=false,west=false,north=false,east=false;
};
class SDLPadReader {
 using Was=uint32_t(__cdecl*)(uint32_t);
 using Get=uint32_t*(__cdecl*)(int*);
 using From=void*(__cdecl*)(uint32_t);
 using Button=bool(__cdecl*)(void*,int);
 using Free=void(__cdecl*)(void*);
 using Lock=void(__cdecl*)();
 HMODULE module=nullptr;
 Was was=nullptr;Get get=nullptr;From from=nullptr;Button button=nullptr;Free release=nullptr;Lock lock=nullptr,unlock=nullptr;
 std::array<uint32_t,16> ids{};size_t count=0;
 std::chrono::steady_clock::time_point scan{};
 template<typename T>static T load(HMODULE m,const char* name){return reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(m,name)));}
 bool ready(){
  auto m=GetModuleHandleW(L"SDL3.dll");
  if(m!=module){
   module=m;count=0;scan={};
   if(m){was=load<Was>(m,"SDL_WasInit");get=load<Get>(m,"SDL_GetGamepads");from=load<From>(m,"SDL_GetGamepadFromID");button=load<Button>(m,"SDL_GetGamepadButton");release=load<Free>(m,"SDL_free");lock=load<Lock>(m,"SDL_LockJoysticks");unlock=load<Lock>(m,"SDL_UnlockJoysticks");}
  }
  return m&&was&&get&&from&&button&&release&&lock&&unlock&&(was(0x00002000u)&0x00002000u);
 }
public:
 BorrowedPad read(){
  BorrowedPad result;if(!ready())return result;
  auto now=std::chrono::steady_clock::now();
  lock();struct Unlock {Lock f;~Unlock(){f();}} guard{unlock};
  if(now>=scan){
   scan=now+std::chrono::seconds(1);int n=0;auto* raw=get(&n);
   count=raw&&n>0?std::min<size_t>(static_cast<size_t>(n),ids.size()):0;
   for(size_t i=0;i<count;++i)ids[i]=raw[i];
   if(raw)release(raw);
  }
  for(size_t i=0;i<count;++i)if(auto p=from(ids[i])){
   result.connected=true;result.west|=button(p,2);result.north|=button(p,3);result.east|=button(p,1);
  }
  return result;
 }
};
}
#endif
