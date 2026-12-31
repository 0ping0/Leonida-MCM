#include "../src/native_apply.hpp"
#include <cassert>
#include <iostream>
using namespace mcm::native;
using namespace std::chrono_literals;
int main(){
 auto t=GestureClock::now();
 ApplyGesture x;
 assert(x.sample(true,false,false,1,t).action==ApplyAction::None);
 assert(x.sample(false,false,false,1,t+1ms).action==ApplyAction::None);
 assert(x.sample(true,true,false,5,t+10ms).action==ApplyAction::None);
 assert(x.sample(false,true,false,5,t+110ms).action==ApplyAction::Apply);
 assert(x.pad_quiet(t+150ms));assert(!x.pad_quiet(t+350ms));
 assert(x.sample(true,true,false,5,t+500ms).action==ApplyAction::None);
 auto hold=x.sample(true,true,false,5,t+1201ms);assert(hold.action==ApplyAction::ResetOne&&hold.focused==5);
 assert(x.sample(false,true,false,5,t+1300ms).action==ApplyAction::None);
 assert(x.sample(true,false,false,0,t+1400ms).action==ApplyAction::None);
 assert(x.sample(true,false,false,9,t+1410ms).action==ApplyAction::None);
 assert(x.sample(true,false,false,10,t+1420ms).action==ApplyAction::None);
 assert(x.sample(false,false,false,10,t+1430ms).action==ApplyAction::None);
 assert(x.sample(true,false,false,0,t+1500ms).action==ApplyAction::None);
 assert(x.sample(false,false,false,0,t+1510ms).action==ApplyAction::Apply);
 x.clear();
 assert(x.sample(true,false,false,8,t+1600ms).action==ApplyAction::None);
 assert(x.sample(false,false,false,8,t+1700ms).action==ApplyAction::None);
 std::cout<<"PASS: native footer X tap/hold, neutral arming, duplicate native reset guard, focus change cancels, missing focus cannot reset\n";
}
