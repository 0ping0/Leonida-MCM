#pragma once
#include <chrono>
#include <cstdint>
namespace mcm::native {
using GestureClock=std::chrono::steady_clock;
enum class ApplyAction{None,Apply,ResetOne};
struct GestureResult {ApplyAction action=ApplyAction::None;uint32_t focused=0;};
struct ApplyGesture {
 bool armed=false,down=false,done=false,cancelled=false,pad=false;
 uint32_t target=0;
 GestureClock::time_point started{},pad_release{};
 void clear() noexcept {*this={};}
 GestureResult sample(bool pressed,bool controller,bool cancel,uint32_t focus,GestureClock::time_point now)noexcept {
  if(!armed){if(!pressed&&!cancel)armed=true;return {};}
  if(pressed&&!down){down=true;done=cancelled=false;pad=controller;target=focus;started=now;return {};}
  if(!down)return {};
  if(cancel)cancelled=true;
  if(focus){if(!target)target=focus;else if(target!=focus)cancelled=true;}
  if(pressed&&!done&&!cancelled&&target&&focus==target&&now-started>=std::chrono::milliseconds(700)){
   done=true;return {ApplyAction::ResetOne,target};
  }
  if(!pressed){
   const auto result=!done&&!cancelled&&now-started<std::chrono::milliseconds(700)?GestureResult{ApplyAction::Apply,target}:GestureResult{};
   if(pad)pad_release=now;
   down=done=cancelled=pad=false;target=0;started={};return result;
  }
  return {};
 }
 bool pad_quiet(GestureClock::time_point t)const noexcept{
  return (down&&pad)||(pad_release!=GestureClock::time_point{}&&t-pad_release<std::chrono::milliseconds(180));
 }
};
}
