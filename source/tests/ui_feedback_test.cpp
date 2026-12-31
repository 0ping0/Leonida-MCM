#define MCM_PAUSE_TEST
#include "../src/pause_overlay.cpp"
#include <cassert>
#include <iostream>
using namespace mcm;
int main(){
    Front f;
    assert(f.navigate(Nav::Down)==UiFeedback::None);
    assert(f.navigate(Nav::More)==UiFeedback::Value);
    assert(f.navigate(Nav::Less)==UiFeedback::Value);
    assert(f.navigate(Nav::NextTab)==UiFeedback::Tab);
    assert(f.navigate(Nav::Down)==UiFeedback::None);
    assert(f.navigate(Nav::More)==UiFeedback::None);
    f.session.receive(Reg,J{{"mod_id","settings"},{"title","Settings"},{"version","1"},{"settings",J::array({
        J{{"id","switch"},{"label","Switch"},{"kind","bool"},{"value",false},{"default",false}},
        J{{"id","step"},{"label","Step"},{"kind","int"},{"value",1},{"default",1},{"min",0},{"max",2},{"step",1}}
    })}}.dump());
    assert(f.navigate(Nav::NextTab)==UiFeedback::Tab);
    assert(f.navigate(Nav::More)==UiFeedback::Value);
    assert(f.navigate(Nav::ResetOne)==UiFeedback::Confirm);
    assert(f.navigate(Nav::ResetOne)==UiFeedback::None);
    assert(f.navigate(Nav::Down)==UiFeedback::Row);
    assert(f.navigate(Nav::More)==UiFeedback::Value);
    assert(f.navigate(Nav::More)==UiFeedback::None); // clamped at max: no false click
    assert(f.navigate(Nav::Less)==UiFeedback::Value);
    assert(f.navigate(Nav::Up)==UiFeedback::Row);
    using namespace std::chrono_literals;
    assert(feedback_pattern(UiFeedback::Tab,false).haptic==HapticIntent::None);
    assert(feedback_pattern(UiFeedback::Tab,true).haptic==HapticIntent::TabPulse);
    assert(feedback_pattern(UiFeedback::Row,true).haptic==HapticIntent::None);
    auto start=feedback_pattern(UiFeedback::Row,true,330ms);
    auto sustained=feedback_pattern(UiFeedback::Row,true,1000ms);
    auto long_hold=feedback_pattern(UiFeedback::Row,true,60s);
    assert(start.haptic==HapticIntent::HeldRowScroll);
    assert(start.level<sustained.level&&sustained.level<long_hold.level&&long_hold.level<=.25f);
    assert(feedback_pattern(UiFeedback::Row,false,60s).haptic==HapticIntent::None);
    for(auto e:{UiFeedback::None,UiFeedback::Value,UiFeedback::Confirm,UiFeedback::Back})
        assert(feedback_pattern(e,true,60s).haptic==HapticIntent::None);
    std::cout<<"Feedback intent and bounded held-scroll design tests passed (no audio/haptic backend)\n";
}
