#include "../heartbeat.hpp"
#include "../hud.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

using namespace json_example;
struct Rect {float x,y,w,h,r,g,b;};
struct Frame {std::vector<Rect> rects;std::vector<std::string> captions;};
static void VISE_CALL rect(void* ctx,float x,float y,float w,float h,float r,float g,float b,float,float) {
    static_cast<Frame*>(ctx)->rects.push_back({x,y,w,h,r,g,b});
}
static void VISE_CALL text(void* ctx,float,float,vise_str_view_t s,float,float,float,float,float,int32_t) {
    static_cast<Frame*>(ctx)->captions.emplace_back(s.data,s.len);
}
int main(int argc,char** argv) {
    DemoHeartbeat hb; assert(!hb.fresh(100));hb.mark(100);assert(hb.fresh(450)&&!hb.fresh(451)&&!hb.fresh(99));hb.reset();assert(!hb.fresh(450));
    assert(argc==2);
    std::ifstream file(argv[1],std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(file),{}};
    auto initial=parse_config(bytes);
    assert(initial&&initial->enabled&&initial->count==4&&initial->level==0.5);

    auto changed=parse_config("\xef\xbb\xbf; note\r\n[GENERAL]\r\nEnabled = 1 # inline\r\nCount=8\r\nLevel=0.7\r\nExtra=keep\r\n");
    assert(changed&&changed->enabled&&changed->count==8&&changed->level==0.7);
    auto disabled=parse_config("[General]\nEnabled=FALSE\nCount=0\nLevel=0\n");
    assert(disabled&&!disabled->enabled&&disabled->count==0&&disabled->level==0.0);
    auto full=parse_config("[General]\nEnabled=true\nCount=10\nLevel=1e0");
    assert(full&&full->count==10&&full->level==1);
    for (auto bad:{
        "",
        "[General]\nEnabled=true\nCount=4",
        "[General]\nEnabled=maybe\nCount=4\nLevel=0.5",
        "[General]\nEnabled=true\nCount=-1\nLevel=0.5",
        "[General]\nEnabled=true\nCount=11\nLevel=0.5",
        "[General]\nEnabled=true\nCount=4.2\nLevel=0.5",
        "[General]\nEnabled=true\nCount=4\nLevel=1.1",
        "[General]\nEnabled=true\nCount=4\nLevel=0.55",
        "[General]\nEnabled=true\nCount=4\nLevel=nan",
        "[General]\nEnabled=true\nCount=4\nLevel=inf",
        "[General]\nEnabled=true\nCount=4\nLevel=0.5\ncount=3",
        "[General]\nEnabled=true\nCount=4\nLevel=0.5\n[GENERAL]\n",
        "[General]\nEnabled=true\nCount=4\nLevel=0.5\nMalformed"
    }) assert(!parse_config(bad));
    auto nul=bytes;nul.push_back('\0');assert(!parse_config(nul));
    assert(!parse_config(std::string(max_ini_bytes+1,' ')));

    Frame frame;
    vise_draw_api_v1 api{};
    api.size=sizeof(api);api.ctx=&frame;api.viewport_width=1920;api.viewport_height=1080;
    api.draw_rect=rect;api.draw_text=text;
    draw_hud(&*initial,&api);
    assert(frame.rects.size()==13&&frame.captions.size()==2);
    assert(frame.captions.back()=="4 / 10 tiles | level 50%");
    assert(frame.rects.front().x>api.viewport_width*0.75f&&frame.rects.front().y>api.viewport_height*0.75f);
    assert(frame.rects.back().w==128.f);
    auto tiles=[&](){int count=0;for(auto& r:frame.rects) if(r.g==0.72f) ++count;return count;};
    assert(tiles()==4);

    frame={};
    // A changed file produces a different startup snapshot, not an instant
    // mutation of the old one; the next initialization reads it.
    draw_hud(&*initial,&api);
    assert(tiles()==4);frame={};
    draw_hud(&*changed,&api);
    assert(tiles()==8&&frame.captions.back()=="8 / 10 tiles | level 70%");
    assert(std::abs(frame.rects.back().w-179.2f)<0.001f);

    frame={};
    draw_hud(&*disabled,&api);assert(frame.rects.empty()&&frame.captions.empty());
    api.size=0;draw_hud(&*initial,&api);assert(frame.rects.empty());
    std::cout<<"JSON INI Example config/HUD: all tests passed\n";
}
