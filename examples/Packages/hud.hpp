#pragma once
#include "config.hpp"
#include <vise.h>
#include <algorithm>
#include <array>
#include <cstdio>

namespace json_example {
inline constexpr vise_str_view_t view(std::string_view s) { return {s.data(),s.size()}; }

// Pure presentation; the immutable startup snapshot is passed via user data.
// No gameplay natives, input, allocations, file reads or event callbacks.
inline void VISE_CALL draw_hud(void* user,const vise_draw_api_v1* d) noexcept {
    const auto* c=static_cast<const Config*>(user);
    if (!c||!c->enabled||!d||d->size<offsetof(vise_draw_api_v1,draw_text)+sizeof(d->draw_text)||
        !d->draw_rect||!d->draw_text||
        !std::isfinite(d->viewport_width)||!std::isfinite(d->viewport_height)||
        d->viewport_width<320||d->viewport_height<240) return;
    if (c->count<0||c->count>10||!std::isfinite(c->level)||c->level<0||c->level>1) return;
    float scale=std::clamp(std::min(d->viewport_width/1920.f,d->viewport_height/1080.f),0.50f,2.f);
    constexpr float W=280,H=102,MARGIN=26;
    float x=d->viewport_width-(W+MARGIN)*scale;
    float y=d->viewport_height-(H+MARGIN)*scale;
    auto rect=[&](float dx,float dy,float w,float h,float r,float g,float b,float a,float radius=0.f) {
        if(w>0&&h>0) d->draw_rect(d->ctx,x+dx*scale,y+dy*scale,w*scale,h*scale,r,g,b,a,radius*scale);
    };
    auto text=[&](float dx,float dy,std::string_view content,float r,float g,float b) {
        d->draw_text(d->ctx,x+dx*scale,y+dy*scale,view(content),0.78f*scale,r,g,b,1,VISE_TEXT_ALIGN_LEFT);
    };
    rect(0,0,W,H,0.07f,0.08f,0.10f,0.88f,5);
    text(12,9,"JSON INI Example",0.85f,0.90f,1);
    std::array<char,32> caption{};
    std::snprintf(caption.data(),caption.size(),"%d / 10 tiles | level %d%%",c->count,static_cast<int>(std::round(c->level*100.0)));
    text(12,32,caption.data(),0.76f,0.79f,0.85f);
    for(int i=0;i<10;++i) {
        bool filled=i<c->count;
        rect(12.f+i*26.f,53.f,23.f,10.f,filled?0.34f:0.19f,
             filled?0.72f:0.22f,filled?0.93f:0.27f,1,2);
    }
    rect(12,76,W-24,8,0.19f,0.22f,0.27f,1,2);
    rect(12,76,(W-24)*static_cast<float>(c->level),8,0.68f,0.54f,0.94f,1,2);
}
} // namespace json_example
