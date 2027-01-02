#pragma once
#include <chrono>
#include <algorithm>

namespace mcm {
// Semantic intents only: not native IDs, audio samples, or hardware commands.
// VISE 1.2.2 has no known frontend sound IDs and exposes no ownership-safe
// haptic API. Keep this isolated until a verified backend can consume it.
enum class UiFeedback { None, Tab, Row, Value, Confirm, Back };
enum class HapticIntent { None, TabPulse, HeldRowScroll };
struct FeedbackPattern {
    UiFeedback sound=UiFeedback::None;
    HapticIntent haptic=HapticIntent::None;
    float level=0.f; // normalized design parameter, NOT a motor strength
};
inline FeedbackPattern feedback_pattern(UiFeedback event,bool pad,
                                       std::chrono::milliseconds held_row={}) {
    FeedbackPattern result{event};
    if(!pad)return result;
    if(event==UiFeedback::Tab){
        result.haptic=HapticIntent::TabPulse;
        result.level=.12f;
    }else if(event==UiFeedback::Row&&held_row>=std::chrono::milliseconds(330)){
        result.haptic=HapticIntent::HeldRowScroll;
        const float ramp=std::clamp(float(held_row.count()-330)/1600.f,0.f,1.f);
        result.level=.08f+.16f*ramp;
    }
    // Value changes, confirmations, Back, initial single-row movements,
    // keyboard input and no-op moves must not trigger this haptic design.
    return result;
}
}
