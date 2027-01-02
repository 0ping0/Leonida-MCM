#include <vise.h>
#include <vise/vise_luau.h>
#include <leonida/core.hpp>
#include "language.hpp"
#include "pending.hpp"
#include "update_notice.hpp"
#include "ui_feedback.hpp"
#include "native_hooks.hpp"
#include "native_apply.hpp"
#include "native_pad.hpp"
#include <mutex>
#include <array>
#include <atomic>
#include <iomanip>
#include <sstream>
#include <thread>
#include <condition_variable>
#ifdef _WIN32
#include <xinput.h>
#include <shellapi.h>
#endif
namespace mcm {
inline vise_str_view_t view(std::string_view s){return {s.data(),s.size()};}
inline std::optional<J> parse(vise_str_view_t s){return s.data?parse(std::string_view(s.data,s.len)):std::nullopt;}
}
#include "inventory.hpp"
#include "declarative_ini.hpp"
#include "automatic_ini.hpp"
#include <deque>
namespace mcm {
enum class Nav { PrevTab,NextTab,Up,Down,Less,More,ResetOne,ResetMod };
enum class CapturePhase { Idle,WaitNeutral,Listening,Drain };
struct KeyInput {int key=0,modifiers=0;bool neutral=false,cancel=false,clear=false,blocked=false;};
struct KeyCapture {
    CapturePhase phase=CapturePhase::Idle;std::string target;Time expires{};
    bool active()const{return phase!=CapturePhase::Idle;}
    void begin(std::string t,Time now){target=std::move(t);phase=CapturePhase::WaitNeutral;expires=now+std::chrono::seconds(20);}
    void cancel(){if(active())phase=CapturePhase::Drain;}
    std::optional<int> sample(const KeyInput& i,Time now,std::string_view focus){
        if(!active())return {};
        if(phase==CapturePhase::Drain){if(i.neutral)*this={};return {};}
        if(focus!=target||now>=expires||i.cancel){cancel();return {};}
        if(phase==CapturePhase::WaitNeutral){if(i.neutral)phase=CapturePhase::Listening;return {};}
        if(i.blocked){phase=CapturePhase::WaitNeutral;return {};}
        if(i.clear){cancel();return 0;}
        if(i.key&&keybind_code(i.key|i.modifiers)){cancel();return i.key|i.modifiers;}
        return {};
    }
};
struct Front {
    Session session;
    InstalledList inventory_cache;
    size_t tab=0,focus=0; // 0 language, 1 installed, 2+ individual configurable mods
    bool language_dirty=false,language_save_error=false,approval_save_error=false,group_reset_prompt=false;Language saved_language=Language::English;
    std::optional<Language> approved_language;
    struct Draft {uint64_t generation;J value;bool startup_recovery=false,notice_shown=false;};
    using Edits=std::map<std::pair<std::string,std::string>,Draft>;
    Edits drafts,approved;
    bool approval_restart_prompt=false,approval_needs_gameplay=false;
    bool pad_last=true;float x_progress=0.f,y_progress=0.f;KeyCapture capture;
    const J& actual(const Setting& setting)const{
        auto b=session.state(setting.id);return b&&b->pending?b->shown:setting.value;
    }
    const Draft* find_edit(const Edits& edits,const Mod& mod,const Setting& setting)const{
        auto i=edits.find({mod.id,setting.id});return i!=edits.end()&&i->second.generation==mod.generation?&i->second:nullptr;
    }
    const J& base(const Mod& mod,const Setting& setting)const{
        auto d=find_edit(approved,mod,setting);auto b=session.state_for(mod.id,setting.id);return d?d->value:(b&&b->pending?b->shown:setting.value);
    }
    const J& current(const Mod& mod,const Setting& setting)const{
        auto d=find_edit(drafts,mod,setting);return d?d->value:base(mod,setting);
    }
    bool changed(const Mod& mod,const Setting& setting)const{
        auto d=find_edit(drafts,mod,setting);return d&&!equal(setting,d->value,base(mod,setting));
    }
    bool pending(const Mod& mod,const Setting& setting)const{
        auto b=session.state_for(mod.id,setting.id);return find_edit(approved,mod,setting)||(b&&b->pending);
    }
    void stage(const Mod& mod,const Setting& setting,J v){
        if(!value_ok(setting,v))return;
        auto key=std::make_pair(mod.id,setting.id);v=canonical(setting,v);
        if(equal(setting,v,base(mod,setting)))drafts.erase(key);
        else drafts.insert_or_assign(std::move(key),Draft{mod.generation,std::move(v)});
    }
    bool dirty()const{return !drafts.empty()||language_dirty;}
    size_t approve(){
        auto selected=std::string(session.selected_page());size_t count=0;
        for(auto& [key,d]:drafts){
            auto m=session.registered().find(key.first);
            if(m==session.registered().end()||m->second.generation!=d.generation||!session.select_page(key.first))continue;
            auto& settings=m->second.settings;
            auto it=std::find_if(settings.begin(),settings.end(),[&](auto& s){return s.id==key.second;});
            if(it==settings.end())continue;
            if(equal(*it,d.value,actual(*it)))approved.erase(key);
            else approved.insert_or_assign(key,d);
            ++count;
        }
        drafts.clear();session.select_page(selected);
        if(language_dirty){approved_language=session.language();if(*approved_language==saved_language)approved_language.reset();language_dirty=false;++count;}
        return count;
    }
    void discard(){
        capture={};group_reset_prompt=false;drafts.clear();session.set_language(approved_language.value_or(saved_language));language_dirty=false;language_save_error=false;approval_save_error=false;
    }
    size_t flush_approved(){
        auto selected=std::string(session.selected_page());size_t count=0;
        for(auto& [key,d]:approved){
            auto m=session.registered().find(key.first);
            if(m==session.registered().end()||m->second.generation!=d.generation||!session.select_page(key.first))continue;
            auto& settings=m->second.settings;auto it=std::find_if(settings.begin(),settings.end(),[&](auto& s){return s.id==key.second;});
            if(it!=settings.end()&&!equal(*it,d.value,actual(*it))&&session.edit(key.second,d.value,d.startup_recovery,d.notice_shown))++count;
        }
        approved.clear();session.select_page(selected);return count;
    }
    bool can_reset(bool all)const{
        if(tab==0)return session.language()!=Language::English || approved_language.value_or(saved_language)!=Language::English;
        if(tab==1)return false;
        auto m=session.registered().find(std::string(session.selected_page()));if(m==session.registered().end())return false;
        for(size_t i=0;i<m->second.settings.size();++i){auto& s=m->second.settings[i];
            if((all||i==focus)&&(!equal(s,current(m->second,s),s.def)||!equal(s,base(m->second,s),s.def)))return true;
        }return false;
    }
    size_t reset_approved(bool all){
        normalize();if(!can_reset(all))return 0;
        if(tab==0){
            session.set_language(Language::English);
            if(saved_language==Language::English)approved_language.reset();else approved_language=Language::English;
            language_dirty=false;language_save_error=false;return 1;
        }
        auto it=session.registered().find(std::string(session.selected_page()));
        if(it==session.registered().end())return 0;
        auto& m=it->second;size_t changed=0;
        for(size_t i=0;i<m.settings.size();++i){
            if(!all&&i!=focus)continue;
            auto& setting=m.settings[i];auto key=std::make_pair(m.id,setting.id);
            bool diff=!equal(setting,current(m,setting),setting.def)||!equal(setting,base(m,setting),setting.def);
            drafts.erase(key);
            if(equal(setting,actual(setting),setting.def))approved.erase(key);
            else approved.insert_or_assign(key,Draft{m.generation,setting.def});
            if(diff)++changed;
        }
        return changed;
    }
    std::optional<WebsiteTarget> focused_website()const{
        if(tab!=1||focus>=inventory_cache.entries.size())return {};
        return website_target(inventory_cache.entries[focus],session);
    }
    bool can_toggle()const{
        if(tab<2)return false;auto m=session.registered().find(std::string(session.selected_page()));
        return m!=session.registered().end()&&focus<m->second.settings.size()&&m->second.settings[focus].kind==Kind::Bool;
    }
    bool toggle_focused(){normalize();if(!can_toggle())return false;navigate(Nav::More);return true;}
    bool can_keybind()const{
        if(tab<2)return false;auto m=session.registered().find(std::string(session.selected_page()));
        return m!=session.registered().end()&&focus<m->second.settings.size()&&m->second.settings[focus].kind==Kind::Keybind;
    }
    bool begin_capture(Time now){
        normalize();if(capture.active()||!can_keybind())return false;
        capture.begin(focus_tag(),now);return true;
    }
    void capture_input(const KeyInput& input,Time now){
        normalize();auto v=capture.sample(input,now,focus_tag());if(!v||!can_keybind())return;
        auto& m=session.registered().at(std::string(session.selected_page()));stage(m,m.settings[focus],*v);
    }
    std::string page_tag()const{
        if(tab<2)return "internal:"+std::to_string(tab);
        auto m=session.registered().find(std::string(session.selected_page()));
        if(m==session.registered().end())return {};
        return m->first+":"+std::to_string(m->second.generation);
    }
    std::string focus_tag()const{
        if(tab<2)return std::to_string(tab)+":"+std::to_string(focus);
        auto m=session.registered().find(std::string(session.selected_page()));
        if(m==session.registered().end()||focus>=m->second.settings.size())return {};
        return m->first+":"+std::to_string(m->second.generation)+":"+m->second.settings[focus].id;
    }
    std::vector<std::string> pages()const{return session.pages();}
    size_t count()const{
        if(tab==0)return 1;
        if(tab==1)return inventory_cache.entries.size();
        auto i=session.registered().find(std::string(session.selected_page()));
        return i==session.registered().end()?0:i->second.settings.size();
    }
    void normalize(){
        auto p=pages(); if(tab>=p.size()+2){tab=0;focus=0;}
        if(tab>=2&&session.selected_page()!=p[tab-2]){session.select_page(p[tab-2]);focus=0;}
        auto n=count();if(!n)focus=0;else focus=std::min(focus,n-1);
    }
    UiFeedback navigate(Nav k){
        normalize();if(k==Nav::ResetOne||k==Nav::ResetMod)
            return reset_approved(k==Nav::ResetMod)?UiFeedback::Confirm:UiFeedback::None;
        auto p=pages();auto n=p.size()+2;
        if(k==Nav::PrevTab||k==Nav::NextTab){
            auto former=tab;
            tab=(tab+n+(k==Nav::NextTab?1:n-1))%n;focus=0;normalize();
            return tab!=former?UiFeedback::Tab:UiFeedback::None;
        }
        auto rows=count();if(k==Nav::Up||k==Nav::Down){
            auto former=focus;
            if(rows)focus=(focus+rows+(k==Nav::Down?1:rows-1))%rows;
            return focus!=former?UiFeedback::Row:UiFeedback::None;
        }
        if(tab==0){
            if(k==Nav::Less||k==Nav::More){
                auto current=session.language();auto next=cycle_language(current,k==Nav::More?1:-1);
                if(next!=current){session.set_language(next);language_dirty=next!=approved_language.value_or(saved_language);language_save_error=false;return UiFeedback::Value;}
            }return UiFeedback::None;
        }
        if(tab==1||!rows)return UiFeedback::None;
        auto& m=session.registered().at(std::string(session.selected_page()));
        auto& s=m.settings[focus];
        auto v=current(m,s);if(s.kind==Kind::Keybind)return UiFeedback::None;int d=k==Nav::More?1:-1;
        if(s.kind==Kind::Bool)stage(m,s,!v.get<bool>());
        else if(s.kind==Kind::List){auto n=int(s.options.size());stage(m,s,(v.get<int>()+d+n)%n);}
        else if(s.kind==Kind::Int){
            auto a=v.get<int>();auto next=std::clamp(a+d*int(s.step),int(s.lo),int(s.hi));
            if(d<0&&a==int(s.hi)&&std::fmod(s.hi-s.lo,s.step)!=0)next=int(s.lo+std::floor((s.hi-s.lo)/s.step)*s.step);
            stage(m,s,next);
        }else stage(m,s,std::clamp(v.get<double>()+d*s.step,s.lo,s.hi));
        return equal(s,v,current(m,s))?UiFeedback::None:UiFeedback::Value;
    }
};
static std::string value_text(const Setting&s,const J&v,Language l){
    if(s.kind==Kind::Bool)return std::string(v.get<bool>()?tr(l,"On","Вкл."):tr(l,"Off","Откл."));
    if(s.kind==Kind::List){auto& opts=effective_language(l)==Language::Russian&&!s.options_ru.empty()?s.options_ru:s.options;auto i=v.get<int>();return i>=0&&size_t(i)<opts.size()?opts[size_t(i)]:"?";}
    if(s.kind==Kind::Int)return std::to_string(v.get<int>());
    if(s.kind==Kind::Keybind)return keybind_name(v.get<int>(),l);
    std::ostringstream o;o<<std::fixed<<std::setprecision(3)<<v.get<double>();auto t=o.str();while(t.ends_with('0'))t.pop_back();if(t.ends_with('.'))t.pop_back();return t;
}
// Keep the selected tab visible, scroll a strip rather than cap the registry.
struct TabWindow {size_t first,last;};
static TabWindow tab_window(const std::vector<float>& widths,size_t selected,float area){
    if(widths.empty())return {0,0};
    selected=std::min(selected,widths.size()-1);
    size_t first=selected,last=selected+1;float used=widths[selected];
    while(first>0&&used+widths[first-1]<=area){used+=widths[--first];}
    while(last<widths.size()&&used+widths[last]<=area){used+=widths[last++];}
    return {first,last};
}
// Optional VISE overlay bridge. The game art stays in the player's installation.
// Oswald is a redistributable OFL fallback for the condensed Cyrillic headings.
// VISE's custom font loader 1.2.0 builds ImGui's default Latin-1 glyph
// range only. Alias the Cyrillic glyphs into that loaded range exclusively
// for the private condensed display font. Protocol, original text and
// fallback fonts always retain their original UTF-8.
static std::optional<std::string> condensed_alias(std::string_view in,bool native_extended=false){
    std::string out;out.reserve(in.size());
    for(size_t i=0;i<in.size();){
        auto b=(unsigned char)in[i++];uint32_t cp=b;
        if(b>=0xc2&&b<=0xdf&&i<in.size()){
            auto c=(unsigned char)in[i++];if((c&0xc0)!=0x80)return {};cp=((b&31)<<6)|(c&63);
        }else if(b>=0xe0&&b<=0xef&&i+1<in.size()){
            auto c=(unsigned char)in[i++],d=(unsigned char)in[i++];if((c&0xc0)!=0x80||(d&0xc0)!=0x80)return {};cp=((b&15)<<12)|((c&63)<<6)|(d&63);
        }else if(b>=0x80)return {};
        if(cp>=0x20&&cp<=0x7e){out+=char(cp);continue;}
        if(native_extended&&cp==0xa0){out+=' ';continue;}
        uint32_t ix=0;if(cp>=0x410&&cp<=0x42f)ix=cp-0x410;
        else if(cp==0x401)ix=32;
        else if(cp>=0x430&&cp<=0x44f)ix=33+cp-0x430;
        else if(cp==0x451)ix=65;
        else if(cp==0x2026)ix=66;
        else if(native_extended){
            constexpr std::array<uint32_t,8> extra={0x2014,0x2013,0xab,0xbb,0x201c,0x201d,0x2019,0xd7};
            auto at=std::find(extra.begin(),extra.end(),cp);if(at==extra.end())return {};ix=67+uint32_t(at-extra.begin());
        }else return {};
        auto alias=0xa1u+ix;out+=char(0xc0u|(alias>>6));out+=char(0x80u|(alias&63));
    }
    return out;
}
static constexpr unsigned tab_mask_w=256,tab_mask_h=70;
static std::vector<uint8_t> tab_mask(bool selected){
    // A single anti-aliased quadrilateral (not transparent overlapping stripes).
    struct Point{float x,y;};
    constexpr Point v[4]={{9,1},{255,1},{247,69},{1,69}};
    std::vector<uint8_t> rgba(tab_mask_w*tab_mask_h*4);
    for(unsigned y=0;y<tab_mask_h;++y)for(unsigned x=0;x<tab_mask_w;++x){
        float alpha=0;
        for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){
            float xx=float(x)+(sx+.5f)*.25f,yy=float(y)+(sy+.5f)*.25f,d=1000.f;
            for(int i=0;i<4;i++){auto a=v[i],b=v[(i+1)%4];float dx=b.x-a.x,dy=b.y-a.y;
                d=std::min(d,(dx*(yy-a.y)-dy*(xx-a.x))/std::sqrt(dx*dx+dy*dy));}
            if(d>=0)alpha+=selected?.97f:(d<2.f?.30f:.10f);
        }
        auto i=(y*tab_mask_w+x)*4;rgba[i]=rgba[i+1]=rgba[i+2]=255;rgba[i+3]=uint8_t(std::round(alpha*255.f/16.f));
    }
    return rgba;
}
constexpr unsigned row_mask_w=480,row_mask_h=64;
static std::vector<uint8_t> selected_row_mask(){
    // Measured reference: broad white field; diagonal fade through the right half.
    std::vector<uint8_t> rgba(row_mask_w*row_mask_h*4);
    for(unsigned y=0;y<row_mask_h;y++)for(unsigned x=0;x<row_mask_w;x++){
        float u=float(x)/(row_mask_w-1),v=float(y)/(row_mask_h-1);
        float t=std::clamp((u-.43f+(v-.5f)*.10f)/.57f,0.f,1.f);t=t*t*(3-2*t);
        float alpha=.985f-.64f*t;
        if(x==0||x+1==row_mask_w||y==0||y+1==row_mask_h)alpha=std::max(alpha,.30f);
        auto i=(y*row_mask_w+x)*4;rgba[i]=rgba[i+1]=rgba[i+2]=255;rgba[i+3]=uint8_t(std::lround(255*alpha));
    }
    return rgba;
}
enum class LocalArt : size_t { ArrowLeft, ArrowRight, Nub, Row };
struct LocalImage {
    const char* file;uint32_t w,h;std::vector<uint8_t> pixels;uint32_t id=0;
};
static std::vector<uint8_t> read_local_art(const std::filesystem::path& file,size_t expected){
    if(expected>512*1024||!ordinary(file,false,false))return {};
    std::error_code e;if(std::filesystem::file_size(file,e)!=expected||e)return {};
    std::vector<uint8_t> data(expected);
    std::ifstream in(file,std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(data.size())))return {};
    return data;
}
struct VisualAssets {
    vise_luau_ui_bridge_v1 bridge{};vise_gameui_api_v1 game{};
    const vise_gameui_atlas* atlas=nullptr;std::map<std::pair<int,int>,uint32_t> fonts;
    std::array<bool,3> local_fonts{};
    std::array<LocalImage,4> local_art={{{"arrow_left.rgba",64,64,{}},{"arrow_right.rgba",64,64,{}},{"slider_nub.rgba",12,44,{}},{"row_selected.rgba",960,128,{}}}};
    bool local_attempted=false;
    void read_local_assets(){
        auto [packages,runner]=module_roots();
        if(packages.empty())return;
        auto dir=packages/"mcm"/"assets"/"local_game";
        if(!ordinary_chain(dir))return;
        constexpr const char* names[]={"GameRegular.ttf","GameCondensed.ttf","GameHeavy.ttf"};
        for(size_t i=0;i<local_fonts.size();++i){
            auto file=dir/names[i];std::error_code e;
            if(ordinary(file,false,false)){auto n=std::filesystem::file_size(file,e);local_fonts[i]=!e&&n>=1024&&n<=128*1024;}
        }
        for(auto& art:local_art)art.pixels=read_local_art(dir/art.file,size_t(art.w)*art.h*4);
    }
    void prepare_local(const vise_draw_api_v1& d){
        if(local_attempted)return;
        if(d.size<offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(d.destroy_canvas)||!d.create_canvas||!d.update_canvas||!d.draw_canvas||!d.destroy_canvas||
           bridge.size<offsetof(vise_luau_ui_bridge_v1,destroy_canvas)+sizeof(bridge.destroy_canvas)||!bridge.destroy_canvas)return;
        local_attempted=true;
        for(auto& art:local_art){
            if(art.pixels.empty())continue;
            auto id=d.create_canvas(d.ctx,art.w,art.h);if(!id)continue;
            if(d.update_canvas(d.ctx,id,art.pixels.data(),art.pixels.size(),art.w*4))art.id=id;
            else d.destroy_canvas(d.ctx,id);
            art.pixels.clear();art.pixels.shrink_to_fit();
        }
    }
    bool local(const vise_draw_api_v1& d,LocalArt art,float x,float y,float w,float h,float r,float g,float b,float alpha){
        auto id=local_art[static_cast<size_t>(art)].id;
        return id&&d.draw_canvas&&d.draw_canvas(d.ctx,id,x,y,w,h,r,g,b,alpha)!=0;
    }
    Time next_atlas{};bool atlas_done=false,backdrop_used=false,tabs_attempted=false;std::array<uint32_t,2> tab_ids{};uint32_t row_canvas=0;
    unsigned glyph_budget=0;
    void acquire(){
#ifdef _WIN32
        auto h=GetModuleHandleW(L"vise_core.dll");if(!h)return;
        using Get=int(VISE_CALL*)(void*,uint32_t);
        auto u=reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(h,"vise_core_get_ui_bridge")));
        auto g=reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(h,"vise_core_get_gameui_api")));
        if(u)u(&bridge,sizeof bridge);if(g)g(&game,sizeof game);
#endif
    }
    void tick(Time t){
        if(atlas_done||t<next_atlas)return;
        next_atlas=t+std::chrono::seconds(10);
        if(game.size<offsetof(vise_gameui_api_v1,game_atlas)+sizeof(game.game_atlas)||!game.game_atlas||!game.available)return;
        const vise_gameui_atlas* a=nullptr;const char* reason=nullptr;
        auto rc=game.game_atlas(game.ctx,&a,&reason);
        if(rc==VISE_OK&&a&&a->width&&a->height&&a->width<=4096&&a->height<=4096&&a->icon_count<=256&&a->icons){atlas=a;atlas_done=true;}
        else if(rc!=VISE_OK&&rc!=VISE_ERR_NOT_FOUND&&rc!=VISE_ERR_UNAVAILABLE)atlas_done=true;
    }
    int face_index(int face)const{
        if(face==2&&!local_fonts[2])return 1;
        return face;
    }
    uint32_t font(float pixels,int face=1){
        if(bridge.size<offsetof(vise_luau_ui_bridge_v1,draw_text_ex)+sizeof(bridge.draw_text_ex)||!bridge.load_font||!bridge.measure_text||!bridge.draw_text_ex)return 0;
        face=face_index(face);if(face==0&&!local_fonts[0])return 0;
        int n=std::clamp(int(std::round(pixels)),10,100);
        auto key=std::make_pair(face,n);auto i=fonts.find(key);if(i!=fonts.end())return i->second;
        if(fonts.size()>=16)return 0;
        constexpr const char* paths[]={"mcm/assets/local_game/GameRegular.ttf","mcm/assets/local_game/GameCondensed.ttf","mcm/assets/local_game/GameHeavy.ttf"};
        auto path=local_fonts[face]?paths[face]:"mcm/assets/LeonidaCondensed-Bold.ttf";
        auto id=bridge.load_font(bridge.ctx,path,float(n));fonts[key]=id;return id;
    }
    struct AtlasLine {
        const vise_gameui_atlas_font* font=nullptr;float scale=0,width=0,height=0;
        std::array<const vise_gameui_glyph*,256> glyphs{};size_t count=0;
    };
    std::optional<AtlasLine> game_line(std::string_view text,float pixels,int face)const{
        // The overlay bridge can draw only the base atlas. Missing glyphs
        // must use the existing complete-font fallback, not question marks.
        if(!atlas||!atlas->fonts||!atlas->width||!atlas->height||atlas->width>4096||atlas->height>4096||atlas->font_count>16||text.size()>768||
           bridge.size<offsetof(vise_luau_ui_bridge_v1,draw_game_atlas)+sizeof(bridge.draw_game_atlas)||!bridge.draw_game_atlas)return {};
        const char* wanted=face==0?"plain":face==2?"heavy":"condensed";
        const vise_gameui_atlas_font* best=nullptr;
        for(uint32_t i=0;i<atlas->font_count;i++){
            auto& font=atlas->fonts[i];if(!font.face||std::string_view(font.face)!=wanted||!font.size||font.size>128||font.line<=0||font.line>256||!font.glyphs||font.glyph_count>2048)continue;
            if(!best||(best->size<pixels*.95f?font.size>best->size:font.size>=pixels*.95f&&font.size<best->size))best=&font;
        }
        if(!best)return {};
        AtlasLine out;out.font=best;out.scale=pixels/float(best->size);out.height=float(best->line)*out.scale;
        for(size_t i=0;i<text.size();){
            uint32_t cp=static_cast<unsigned char>(text[i++]);
            if(cp>=0xc2&&cp<=0xdf&&i<text.size()){
                auto c=static_cast<unsigned char>(text[i++]);if((c&0xc0)!=0x80)return {};cp=((cp&31)<<6)|(c&63);
            }else if(cp>=0xe0&&cp<=0xef&&i+1<text.size()){
                auto c=static_cast<unsigned char>(text[i++]),d=static_cast<unsigned char>(text[i++]);if((c&0xc0)!=0x80||(d&0xc0)!=0x80)return {};cp=((cp&15)<<12)|((c&63)<<6)|(d&63);
            }else if(cp>=0x80)return {};
            if(cp==0xa0)cp=32;
            const auto* begin=best->glyphs;const auto* end=begin+best->glyph_count;
            const auto* glyph=std::lower_bound(begin,end,cp,[](const auto& g,uint32_t code){return g.code<code;});
            if(glyph==end||glyph->code!=cp||glyph->advance<0||glyph->advance>256||out.count>=out.glyphs.size())return {};
            if(cp!=32&&(!glyph->w||!glyph->h||unsigned(glyph->x)+glyph->w>atlas->width||unsigned(glyph->y)+glyph->h>atlas->height))return {};
            out.glyphs[out.count++]=glyph;out.width+=glyph->advance*out.scale;
        }
        if(!out.count||out.width<=0)return {};return out;
    }
    void warm_one(float scale){
        // Pre-warm only one missing size in an idle frame, including the alert
        // face. No new file reads or font creation if already cached.
        for(auto request:std::array<std::pair<int,int>,12>{{{1,26},{1,31},{1,32},{1,44},{2,68},{0,18},{0,21},{0,23},{0,24},{0,25},{0,28},{2,26}}}){
            auto [face,px]=request;face=face_index(face);if(face==0&&!local_fonts[0])continue;
            auto n=std::clamp(int(std::round(px*scale)),10,100);
            if(!fonts.contains({face,n})){font(px*scale,face);break;}
        }
    }
    bool measure(std::string_view text,float pixels,float& w,float& h,int face=1){
        if(auto line=game_line(text,pixels,face)){w=line->width;h=line->height;return true;}
        auto id=font(pixels,face);if(!id)return false;auto t=condensed_alias(text,local_fonts[face_index(face)]);if(!t)return false;
        bridge.measure_text(bridge.ctx,t->c_str(),id,&w,&h);
        return w>0&&h>=pixels*.65f&&h<=pixels*1.6f;
    }
    bool text(std::string_view text,float pixels,float x,float y,float r,float g,float b,int align,float alpha=1,int face=1){
        if(auto line=game_line(text,pixels,face)){
            // Overlay atlas draws are bounded and use the original in-memory
            // glyph bitmap; no game font/texture is distributed by MCM.
            if(glyph_budget+line->count<=1400){
                float pen=x;if(align==VISE_TEXT_ALIGN_RIGHT)pen-=line->width;else if(align==VISE_TEXT_ALIGN_CENTER)pen-=line->width*.5f;
                bool drew=false,failed=false;
                for(size_t i=0;i<line->count;i++){
                    auto* gp=line->glyphs[i];float sc=line->scale;
                    if(gp->code!=32){
                        const auto ok=bridge.draw_game_atlas(bridge.ctx,pen+gp->xoff*sc,y-line->font->pad*sc,gp->w*sc,gp->h*sc,
                            float(gp->x)/atlas->width,float(gp->y)/atlas->height,float(gp->x+gp->w)/atlas->width,float(gp->y+gp->h)/atlas->height,r,g,b,alpha);
                        if(!ok){failed=true;break;}drew=true;++glyph_budget;
                    }
                    pen+=gp->advance*sc;
                }
                if(drew||!failed)return true;
            }
        }
        // Do not call measure() here: it can measure a native atlas line whose
        // texture is not ready. Measure the actual fallback font instead.
        float w=0,h=0;auto fid=font(pixels,face);if(!fid)return false;
        auto alias=condensed_alias(text,local_fonts[face_index(face)]);if(!alias)return false;
        bridge.measure_text(bridge.ctx,alias->c_str(),fid,&w,&h);if(!(w>0&&h>=pixels*.65f&&h<=pixels*1.6f))return false;
        auto id=font(pixels,face);auto t=condensed_alias(text,local_fonts[face_index(face)]);if(!t)return false;
        if(align==VISE_TEXT_ALIGN_RIGHT)x-=w;else if(align==VISE_TEXT_ALIGN_CENTER)x-=w*.5f;
        bridge.draw_text_ex(bridge.ctx,x,y,t->c_str(),r,g,b,alpha,id);return true;
    }
    void prepare_tabs(const vise_draw_api_v1& d){
        if(tabs_attempted)return;
        if(d.size<offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(d.destroy_canvas)||!d.create_canvas||!d.update_canvas||!d.draw_canvas||!d.destroy_canvas||
           bridge.size<offsetof(vise_luau_ui_bridge_v1,destroy_canvas)+sizeof(bridge.destroy_canvas)||!bridge.destroy_canvas)return;
        tabs_attempted=true;
        for(int i=0;i<2;++i){
            auto bits=tab_mask(i!=0);auto id=d.create_canvas(d.ctx,tab_mask_w,tab_mask_h);if(!id)continue;
            if(d.update_canvas(d.ctx,id,bits.data(),bits.size(),tab_mask_w*4))tab_ids[i]=id;
            else d.destroy_canvas(d.ctx,id);
        }
        auto bits=selected_row_mask();auto id=d.create_canvas(d.ctx,row_mask_w,row_mask_h);
        if(id&&d.update_canvas(d.ctx,id,bits.data(),bits.size(),row_mask_w*4))row_canvas=id;
        else if(id)d.destroy_canvas(d.ctx,id);
    }
    bool selected_row(const vise_draw_api_v1& d,float x,float y,float w,float h,float alpha){
        return row_canvas&&d.draw_canvas&&d.draw_canvas(d.ctx,row_canvas,x,y,w,h,1,1,1,alpha)!=0;
    }
    bool tab(const vise_draw_api_v1& d,float x,float y,float w,float h,bool active,float alpha=1){
        auto id=tab_ids[active?1:0];return id&&d.draw_canvas&&d.draw_canvas(d.ctx,id,x,y,w,h,1,1,1,alpha)!=0;
    }
    void release(){
        if(bridge.destroy_canvas){if(row_canvas){bridge.destroy_canvas(bridge.ctx,row_canvas);row_canvas=0;}for(auto& id:tab_ids)if(id){bridge.destroy_canvas(bridge.ctx,id);id=0;}for(auto& art:local_art)if(art.id){bridge.destroy_canvas(bridge.ctx,art.id);art.id=0;}}
    }
    bool icon_color(std::string_view name,float x,float y,float w,float h,float r,float g,float b,float alpha){
        if(!atlas||bridge.size<offsetof(vise_luau_ui_bridge_v1,draw_game_atlas)+sizeof(bridge.draw_game_atlas)||!bridge.draw_game_atlas)return false;
        for(uint32_t i=0;i<atlas->icon_count;++i){auto& a=atlas->icons[i];if(!a.name||name!=a.name||!a.w||!a.h)continue;
            if(unsigned(a.x)+a.w>atlas->width||unsigned(a.y)+a.h>atlas->height)return false;
            const float scale=std::min(w/float(a.w),h/float(a.h));
            const float iw=float(a.w)*scale,ih=float(a.h)*scale;
            x+=(w-iw)*.5f;y+=(h-ih)*.5f;w=iw;h=ih;
            return bridge.draw_game_atlas(bridge.ctx,x,y,w,h,float(a.x)/atlas->width,float(a.y)/atlas->height,float(a.x+a.w)/atlas->width,float(a.y+a.h)/atlas->height,r,g,b,alpha)!=0;
        }return false;
    }
    bool icon(std::string_view name,float x,float y,float w,float h,float tint){return icon_color(name,x,y,w,h,tint,tint,tint,1);}
};
static std::string caps(std::string_view text){
    // ASCII and Russian uppercase; leave other UTF-8 bytes intact.
    std::string out;out.reserve(text.size());
    for(size_t i=0;i<text.size();++i){auto c=static_cast<unsigned char>(text[i]);
        if(c>='a'&&c<='z'){out+=char(c-32);continue;}
        if(i+1<text.size()&&(c==0xd0||c==0xd1)){
            auto z=static_cast<unsigned char>(text[i+1]);
            if(c==0xd0&&z>=0xb0&&z<=0xbf){out+=char(0xd0);out+=char(z-0x20);++i;continue;}
            if(c==0xd1&&z>=0x80&&z<=0x8f){out+=char(0xd0);out+=char(z+0x20);++i;continue;}
            if(c==0xd1&&z==0x91){out+=char(0xd0);out+=char(0x81);++i;continue;}
        }out+=char(c);
    }return out;
}
static float ease_step(float current,float target,float dt){
    if(std::abs(current-target)<.35f)return target;
    return current+(target-current)*(1.f-std::exp(-std::clamp(dt,0.f,.1f)*24.f));
}
static float visible_target(float old,float start,float end,float extent,float room,float inset){
    float max=std::max(0.f,extent-room);old=std::clamp(old,0.f,max);
    if(start<old+inset)old=start-inset;
    if(end>old+room-inset)old=end-room+inset;
    return std::clamp(old,0.f,max);
}
struct ControlSlide {
    float shown=0;bool initialized=false;
    float sample(float target,float dt){
        target=std::isfinite(target)?std::clamp(target,0.f,1.f):0.f;
        if(!initialized){shown=target;initialized=true;}
        else{shown+=(target-shown)*(1.f-std::exp(-std::clamp(dt,0.f,.1f)*44.f));if(std::abs(shown-target)<.001f)shown=target;}
        return shown;
    }
};
struct Motion {
    size_t tab=SIZE_MAX,focus=SIZE_MAX;float x=0,x_target=0,y=0,y_target=0,dt=.033f;
    Time last{},page_start{},detail_start{},now{};
    bool changed=false;Time created{};
    std::shared_ptr<Front> outgoing;float outgoing_scroll=0.f;
    void capture_old(const Front& f){outgoing=std::make_shared<Front>(f);outgoing_scroll=y;}
    std::string control_mod;uint64_t control_generation=0;
    std::array<ControlSlide,16> controls{};
    std::array<size_t,16> choice_lines{};
    Language layout_language=Language::English;float layout_sx=0,layout_sy=0;
    void bind_controls(std::string_view id,uint64_t generation){
        if(control_mod!=id||control_generation!=generation){control_mod=id;control_generation=generation;controls={};choice_lines={};}
    }
    void bind_layout(Language l,float x,float y){
        if(layout_language!=l||layout_sx!=x||layout_sy!=y){layout_language=l;layout_sx=x;layout_sy=y;choice_lines={};}
    }
    float control(size_t row,float target){return row<controls.size()?controls[row].sample(target,dt):target;}
    void reset(){*this={};}
    void frame(size_t t,size_t f,Time at){
        now=at;if(created==Time{})created=at;dt=last==Time{}?.033f:std::clamp(std::chrono::duration<float>(at-last).count(),.001f,.05f);last=at;
        changed=t!=tab;
        if(changed){tab=t;page_start=detail_start=at;y=y_target=0;focus=f;controls={};choice_lines={};}
        else if(f!=focus){focus=f;detail_start=at;}
    }
    float fade(Time start,float seconds,float delay=0)const{
        auto f=std::clamp((std::chrono::duration<float>(now-start).count()-delay)/seconds,0.f,1.f);
        return f*f*(3.f-2.f*f);
    }
};
struct Renderer {
    const vise_draw_api_v1& d;float sx,sy,fs,opacity=1.f;VisualAssets* av;Motion* motion;
    Renderer(const vise_draw_api_v1& x,VisualAssets* v=nullptr,Motion* m=nullptr):d(x),sx(x.viewport_width/1920.f),sy(x.viewport_height/1080.f),fs(std::min(sx,sy)),av(v),motion(m){}
    void rect(float x,float y,float w,float h,float r,float g,float b,float a=1,float radius=0){if(w>0&&h>0)d.draw_rect(d.ctx,x*sx,y*sy,w*sx,h*sy,r,g,b,a*opacity,radius*fs);}
    void line(float x,float y,float xx,float yy,float r,float g,float b,float a=1,float thickness=1){
        if(d.draw_line)d.draw_line(d.ctx,x*sx,y*sy,xx*sx,yy*sy,r,g,b,a*opacity,thickness*fs);
    }
    bool gradient()const{return d.size>=offsetof(vise_draw_api_v1,draw_rect_gradient)+sizeof(d.draw_rect_gradient)&&d.draw_rect_gradient;}
    bool px()const{return d.size>=offsetof(vise_draw_api_v1,measure_text_px)+sizeof(d.measure_text_px)&&d.draw_text_px&&d.measure_text_px;}
    void txt(float x,float y,std::string_view s,float size,float r=1,float g=1,float b=1,int align=VISE_TEXT_ALIGN_LEFT,int weight=VISE_TEXT_WEIGHT_REGULAR,bool narrow=false,bool heavy=false){
        if(av&&av->text(s,size*fs,x*sx,y*sy,r,g,b,align,opacity,heavy?2:narrow?1:0))return;
        if(px())d.draw_text_px(d.ctx,x*sx,y*sy,view(s),size*fs,weight,r,g,b,opacity,align);
        else d.draw_text(d.ctx,x*sx,y*sy,view(s),size*fs/22.f,r,g,b,opacity,align);
    }
    float width(std::string_view text,float size,int weight=VISE_TEXT_WEIGHT_REGULAR,bool narrow=false,bool heavy=false){
        float w=0,h=0;if(av&&av->measure(text,size*fs,w,h,heavy?2:narrow?1:0))return w/sx;
        if(px())d.measure_text_px(d.ctx,view(text),size*fs,weight,&w,&h);
        else if(d.measure_text)d.measure_text(d.ctx,view(text),size*fs/22.f,&w,&h);
        else w=float(text.size())*size*.6f*sx;
        return w/sx;
    }
    std::string fit(std::string_view text,float size,float max,int weight=VISE_TEXT_WEIGHT_REGULAR,bool narrow=false){
        if(width(text,size,weight,narrow)<=max)return std::string(text);
        auto n=text.size();while(n){--n;while(n&&((static_cast<unsigned char>(text[n])&0xc0)==0x80))--n;
            auto out=std::string(text.substr(0,n))+"…";if(width(out,size,weight,narrow)<=max)return out;}
        return "…";
    }
    std::vector<std::string> wrap(std::string_view text,float size,float max,size_t limit){
        std::vector<std::string> rows;std::string line;size_t start=0;
        while(start<text.size()){
            auto end=text.find(' ',start);if(end==std::string_view::npos)end=text.size();
            auto token=text.substr(start,end-start);auto candidate=line.empty()?std::string(token):line+" "+std::string(token);
            if(width(candidate,size)>max&&!line.empty()){
                rows.push_back(fit(line,size,max));line=std::string(token);
                if(rows.size()+1==limit){if(end<text.size())line+=" "+std::string(text.substr(end+1));rows.push_back(fit(line,size,max));return rows;}
            }else line=std::move(candidate);
            start=end+1;
        }
        if(!line.empty())rows.push_back(fit(line,size,max));
        if(rows.empty())rows.push_back("");
        return rows;
    }
    void key(float x,float y,std::string_view label,std::string_view game,float size,bool gamepad,bool enabled){
        float tint=enabled?1.f:.46f;
        if(gamepad&&!game.empty()&&av&&av->icon(game,x*sx,y*sy,size*sx,size*sy,tint))return;
        float rad=gamepad&&label.size()==1?size*.5f:4;
        rect(x,y,size,size,.05f,.04f,.07f,1,rad);
        rect(x+1.5f,y+1.5f,size-3,size-3,tint,tint,tint,1,rad-1);
        txt(x+size/2,y+size*.17f,label,label.size()>1?size*.48f:size*.60f,.05f,.04f,.07f,VISE_TEXT_ALIGN_CENTER,VISE_TEXT_WEIGHT_BOLD);
    }
    // Footer only: keyboard legends use the same circular footprint as
    // controller face buttons, but retain their real keyboard labels.
    // The upper Q/E bumpers and modal key treatment are independent.
    void footer_keyboard_key(float x,float y,std::string_view label,float size,bool enabled){
        const float tint=enabled?1.f:.46f;
        rect(x,y,size,size,.05f,.04f,.07f,1,size*.5f);
        rect(x+1.5f,y+1.5f,size-3,size-3,tint,tint,tint,1,size*.5f-1);
        float text_size=label.size()==1?size*.60f:label.size()==3?size*.42f:size*.29f;
        // Full Esc/Enter labels, no truncation. Measure the active font and
        // fit long labels inside the circle, leaving room for its edge.
        const float measured=width(label,text_size,VISE_TEXT_WEIGHT_BOLD);
        if(measured>size*.76f)text_size*=size*.76f/measured;
        const float ty=label.size()==1?size*.17f:(size-text_size)*.5f;
        txt(x+size/2,y+ty,label,text_size,.05f,.04f,.07f,VISE_TEXT_ALIGN_CENTER,VISE_TEXT_WEIGHT_BOLD);
    }
    void native_apply_notice(std::string_view note){
        if(!note.empty())txt(32,942,note,21,1,.87f,.95f);
    }
    void bumper(float x,float y,std::string_view label,std::string_view game,bool pad){
        constexpr float w=33.f,h=20.f;
        if(pad&&av&&av->icon(game,x*sx,y*sy,w*sx,h*sy,1))return;
        rect(x,y,w,h,.05f,.04f,.07f,1,3);
        rect(x+1.5f,y+1.5f,w-3,h-3,.98f,.97f,.99f,1,2);
        txt(x+w/2,y+2,label,15,.05f,.04f,.07f,VISE_TEXT_ALIGN_CENTER,VISE_TEXT_WEIGHT_BOLD);
    }
    void ring(float cx,float cy,float radius,float progress,bool enabled){
        constexpr float pi=3.14159265f;progress=std::clamp(progress,0.f,1.f);
        for(int i=0;i<48;i++){float a=-pi/2+float(i)*2*pi/48,b=-pi/2+float(i+1)*2*pi/48;
            float x=cx+std::cos(a)*radius,y=cy+std::sin(a)*radius,xx=cx+std::cos(b)*radius,yy=cy+std::sin(b)*radius;
            line(x,y,xx,yy,.04f,.03f,.05f,.9f,4);if(float(i+1)/48<=progress)line(x,y,xx,yy,1,.84f,.90f,1,2.4f);
            else line(x,y,xx,yy,enabled?.66f:.32f,enabled?.58f:.28f,enabled?.66f:.32f,.9f,1.8f);
        }
    }
    static float lerp(float a,float b,float t){return a+(b-a)*t;}
    void slider(float x,float cy,float ratio){
        ratio=std::clamp(ratio,0.f,1.f);
        // Original screenshot proportions: 181 x 13 track, 5 x 19 thumb,
        // black edge and the same pink as the game's settings.
        constexpr float w=181.f,h=13.f,e=1.5f;
        rect(x,cy-h/2,w,h,37.f/255,34.f/255,47.f/255);
        rect(x+e,cy-h/2+e,w-2*e,h-2*e,.64f,.55f,.65f);
        rect(x+e,cy-h/2+e,(w-2*e)*ratio,h-2*e,253.f/255,138.f/255,180.f/255);
        float nx=std::clamp(x+e+(w-2*e)*ratio-2.5f,x,x+w-5);
        if(!(av&&av->local(d,LocalArt::Nub,nx*sx,(cy-9.5f)*sy,5*sx,19*sy,253.f/255,138.f/255,180.f/255,opacity))){
            rect(nx,cy-9.5f,5,19,37.f/255,34.f/255,47.f/255);
            rect(nx+1.25f,cy-8.25f,2.5f,16.5f,253.f/255,138.f/255,180.f/255);
        }
    }
    void toggle(float x,float cy,float ratio,bool selected){
        ratio=std::clamp(ratio,0.f,1.f);
        constexpr float w=62,h=28,e=1.5f;
        // Off has a pale outline and muted fill; on has the dark rim and pink
        // fill. The white disc moves continuously with a thin dark border.
        float off_r=selected?37.f/255:.76f,off_g=selected?34.f/255:.68f,off_b=selected?47.f/255:.78f;
        rect(x,cy-h/2,w,h,lerp(off_r,37.f/255,ratio),lerp(off_g,34.f/255,ratio),lerp(off_b,47.f/255,ratio),1,h/2);
        float vr=selected?.74f:.55f,vg=selected?.67f:.45f,vb=selected?.75f:.58f;
        rect(x+e,cy-h/2+e,w-2*e,h-2*e,lerp(vr,253.f/255,ratio),lerp(vg,138.f/255,ratio),lerp(vb,180.f/255,ratio),1,h/2-e);
        float kx=x+lerp(17.f,w-16.f,ratio);
        rect(kx-11,cy-11,22,22,37.f/255,34.f/255,47.f/255,1,11);
        rect(kx-9.5f,cy-9.5f,19,19,.98f,.97f,.99f,1,9.5f);
    }
    void choice_arrow(float cx,float cy,bool right,float r,float g,float b){
        constexpr float size=27.2f;
        if(av&&av->local(d,right?LocalArt::ArrowRight:LocalArt::ArrowLeft,(cx-size/2)*sx,(cy-size/2)*sy,size*sx,size*sy,r,g,b,opacity))return;
        if(av&&av->icon_color(right?"arrow_right":"arrow_left",(cx-size/2)*sx,(cy-size/2)*sy,size*sx,size*sy,r,g,b,opacity))return;
        txt(cx,cy-17,right?"›":"‹",28,r,g,b,VISE_TEXT_ALIGN_CENTER);
    }
    void slanted(float x,float y,float w,bool active){
        constexpr float height=35,skew=4;
        if(av&&av->tab(d,x*sx,y*sy,(w+skew)*sx,height*sy,active,opacity))return;
        // Smooth rectangular fallback until the canvas has uploaded. Never draw strip overlap.
        rect(x+2,y,w,height,1,1,1,active?.97f:.10f);
        if(!active){line(x+2,y,x+w+2,y,1,1,1,.28f);line(x+2,y+height,x+w+2,y+height,1,1,1,.28f);line(x+2,y,x+2,y+height,1,1,1,.28f);line(x+w+2,y,x+w+2,y+height,1,1,1,.28f);}
    }
    bool can_clip()const{return d.size>=offsetof(vise_draw_api_v1,pop_clip_rect)+sizeof(d.pop_clip_rect)&&d.push_clip_rect&&d.pop_clip_rect;}
    void draw_body(Front& f,float phase,std::optional<float> forced_scroll){
        auto l=f.session.language();auto p=f.pages();const bool clip=can_clip();
        constexpr float list_x=32,list_w=937,list_right=list_x+list_w,list_top=174,list_bottom=846;
        const size_t n=f.count();
        const Mod* m=f.tab>=2?&f.session.registered().at(p[f.tab-2]):nullptr;
        if(motion){motion->bind_controls(m?std::string_view(m->id):std::string_view{},m?m->generation:0);motion->bind_layout(l,sx,sy);}
        std::vector<float> heights;std::vector<std::vector<std::string>> names,choice_rows(n);
        for(size_t i=0;i<n;++i){
            std::string name=f.tab==0?std::string(tr(l,"Language","Язык")):f.tab==1?f.inventory_cache.entries[i].name:loc(l,m->settings[i].label,m->settings[i].label_ru);
            if(f.tab==1){
                if(f.inventory_cache.entries[i].disabled)name+=tr(l," (disabled)"," (отключён)");
                if(auto target=website_target(f.inventory_cache.entries[i],f.session))name+=" — "+std::string(website_domain(target->url));
            }
            // Reserve separate columns for long localized choices. Give a list
            // stable height based on its longest option so changing a value does
            // not push neighbouring rows up/down during animation.
            const Setting* s=m?&m->settings[i]:nullptr;
            bool choice=f.tab==0||(s&&s->kind==Kind::List);
            names.push_back(wrap(name,25,f.tab==1?680:choice?500:575,2));
            size_t lines=names.back().size();
            if(choice){
                auto val=s?value_text(*s,f.current(*m,*s),l):std::string(language_name(l,l));
                bool dirty=s?f.changed(*m,*s):f.language_dirty;
                constexpr float choice_width=186;
                choice_rows[i]=wrap(val,24,choice_width-20,2);
                if(dirty)choice_rows[i].back()+=" *";
                if(s){
                    auto* cached=motion&&i<motion->choice_lines.size()?&motion->choice_lines[i]:nullptr;
                    size_t option_lines=cached?*cached:0;
                    if(!option_lines){
                        auto& options=effective_language(l)==Language::Russian&&!s->options_ru.empty()?s->options_ru:s->options;
                        option_lines=1;for(auto& option:options)option_lines=std::max(option_lines,wrap(option,24,choice_width-20,2).size());
                        if(cached)*cached=option_lines;
                    }
                    lines=std::max(lines,option_lines);
                }
                lines=std::max(lines,choice_rows[i].size());
            }
            heights.push_back(lines>1?105.f:68.f);
        }
        auto heading=[&](size_t i){return (m&&(i==0||m->settings[i].section!=m->settings[i-1].section))||(f.tab==0&&i==0);};
        std::vector<float> row_pos(n),heading_pos(n,-1.f);float extent=0;
        for(size_t i=0;i<n;++i){if(heading(i)){heading_pos[i]=extent;extent+=64.f;}row_pos[i]=extent;extent+=heights[i];}
        float room=list_bottom-list_top,offset=0;
        if(n){
            auto index=std::min(f.focus,n-1);
            if(motion){motion->y_target=visible_target(motion->y_target,row_pos[index],row_pos[index]+heights[index],extent,room,32);
                if(!clip||motion->changed||std::abs(motion->y-motion->y_target)>room)motion->y=motion->y_target;
                else motion->y=ease_step(motion->y,motion->y_target,motion->dt);
                offset=std::clamp(motion->y,0.f,std::max(0.f,extent-room));
            }else offset=visible_target(0,row_pos[index],row_pos[index]+heights[index],extent,room,0);
        }
        if(forced_scroll)offset=std::clamp(*forced_scroll,0.f,std::max(0.f,extent-room));
        if(clip)d.push_clip_rect(d.ctx,list_x*sx,list_top*sy,list_w*sx,room*sy);
        size_t visible_idx=0;
        auto fade_edge=[&](float y,float h){
            float fade=1.f;
            if(offset>0.5f)fade=std::min(fade,std::clamp((y+h*.6f-list_top)/40.f,0.f,1.f));
            if(offset+room<extent-.5f)fade=std::min(fade,std::clamp((list_bottom-y-h*.4f)/40.f,0.f,1.f));
            return fade;
        };
        for(size_t i=0;i<n;++i){
            float y=list_top+row_pos[i]-offset;
            if(heading_pos[i]>=0){
                float hy=list_top+heading_pos[i]-offset;
                if(hy+64>list_top&&hy<list_bottom&&(clip||(hy>=list_top&&hy+64<=list_bottom))){
                    opacity=phase*fade_edge(hy,64)*(motion?motion->fade(motion->page_start,.20f,(motion->outgoing?.16f:0.f)+float(visible_idx)*.032f):1.f);
                    std::string h=f.tab==0?std::string(tr(l,"General","Основное")):loc(l,m->settings[i].section,m->settings[i].section_ru);
                    txt(list_x,hy+10,fit(caps(h),31,list_w,VISE_TEXT_WEIGHT_BOLD,true),31,1,1,1,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true);
                }
            }
            if(y+heights[i]<=list_top||y>=list_bottom||(!clip&&(y<list_top||y+heights[i]>list_bottom)))continue;
            opacity=phase*fade_edge(y,heights[i])*(motion?motion->fade(motion->page_start,.20f,(motion->outgoing?.16f:0.f)+float(visible_idx++)*.032f):1.f);
            bool selected=i==f.focus;float h=heights[i],cy=y+h*.5f;
            if(selected){
                if(av&&av->local(d,LocalArt::Row,list_x*sx,y*sy,list_w*sx,(h-1)*sy,1,1,1,opacity)){}
                else if(av&&av->selected_row(d,list_x*sx,y*sy,list_w*sx,(h-1)*sy,opacity)){}
                else if(gradient()){constexpr float plateau=.43f;rect(list_x,y,list_w*plateau,h-1,.98f,.98f,.98f);d.draw_rect_gradient(d.ctx,(list_x+list_w*plateau)*sx,y*sy,(list_w*(1-plateau))*sx,(h-1)*sy,1,1,1,opacity,1,1,1,.34f*opacity,VISE_GRADIENT_HORIZONTAL);}
                else rect(list_x,y,list_w,h-1,.96f,.92f,.97f);
            }else rect(list_x,y+h-1,list_w,1,1,1,1,.19f);
            float r=selected?.13f:.94f,g=selected?.10f:.92f,b=selected?.15f:.96f;
            for(size_t j=0;j<names[i].size();++j)txt(list_x+17,cy-float(names[i].size())*16+float(j)*32,names[i][j],25,r,g,b);
            if(f.tab==1){auto& item=f.inventory_cache.entries[i];txt(list_right-33,cy-16,item.version.empty()?std::string(tr(l,"Unknown","Неизвестна")):fit(std::string("v ")+item.version,25,210),25,r,g,b,VISE_TEXT_ALIGN_RIGHT);continue;}
            const Setting* s=m?&m->settings[i]:nullptr;const J* value=s?&f.current(*m,*s):nullptr;
            bool dirty=s?f.changed(*m,*s):f.language_dirty;
            std::string v=s?value_text(*s,*value,l):std::string(language_name(l,l));if(dirty)v+=" *";
            if(s&&(s->kind==Kind::Int||s->kind==Kind::Float)){
                float target=s->hi>s->lo?float(std::clamp((value->get<double>()-s->lo)/(s->hi-s->lo),0.0,1.0)):0.f;
                slider(list_right-293,cy,motion?motion->control(i,target):target);
                txt(list_right-31,cy-16,v,25,r,g,b,VISE_TEXT_ALIGN_RIGHT);
            }else if(s&&s->kind==Kind::Bool){
                float target=value->get<bool>()?1.f:0.f;
                toggle(list_right-96,cy,motion?motion->control(i,target):target,selected);
                txt(list_right-122,cy-16,v,25,r,g,b,VISE_TEXT_ALIGN_RIGHT);
            }else if(s&&s->kind==Kind::Keybind){
                bool waiting=selected&&f.capture.active();
                auto shown=waiting?std::string(f.capture.phase==CapturePhase::Listening?tr(l,"Press a key…","Нажмите клавишу…"):tr(l,"Release keys…","Отпустите клавиши…")):v;
                txt(list_right-33,cy-16,fit(shown,25,330),25,r,g,b,VISE_TEXT_ALIGN_RIGHT);
            }else{
                int idx=s?value->get<int>()+1:(int(l)+1);int total=s?int(s->options.size()):LanguageCount;
                choice_arrow(list_right-38,cy,true,r,g,b);choice_arrow(list_right-72,cy,false,r,g,b);
                txt(list_right-100,cy-16,std::to_string(total),24,r,g,b,VISE_TEXT_ALIGN_RIGHT);
                txt(list_right-132,cy-16,"/",24,r,g,b,VISE_TEXT_ALIGN_CENTER);
                txt(list_right-153,cy-16,std::to_string(idx),24,r,g,b,VISE_TEXT_ALIGN_RIGHT);
                auto& words=choice_rows[i];
                for(size_t j=0;j<words.size();++j)txt(list_right-190,cy-float(words.size())*15+30.f*float(j),words[j],24,r,g,b,VISE_TEXT_ALIGN_RIGHT);
            }
        }
        opacity=phase;if(clip)d.pop_clip_rect(d.ctx);
        if(n==0)txt(list_x+17,list_top+16,tr(l,"No inventory entries yet","Список пока пуст"),25);
        if(extent>room+1){float thumb=std::max(32.f,room*room/extent),pos=offset/std::max(1.f,extent-room);
            rect(list_right+8,list_top+(room-thumb)*std::min(pos,1.f),8,thumb,1,1,1,.31f,4);}
        if(n){
            auto a=std::to_string(f.focus+1),b=std::to_string(n);
            float x=list_x, y=871;
            auto counted=[&](std::string_view word,float shade){
                txt(x+1,y+1,word,24,.06f,.045f,.075f);
                txt(x,y,word,24,shade,shade,shade);
                x+=width(word,24)+19.f;
            };
            counted(a,.97f);counted("/",.58f);counted(b,.68f);
        }
        // Separate native-like right hand detail, not another all-width list.
        opacity=phase*(motion?motion->fade(motion->detail_start,.12f,motion->outgoing?.16f:0.f):1.f);
        if(m&&n){
            auto& s=m->settings[f.focus];float dx=1180,dy=193;
            auto text=wrap(loc(l,s.label,s.label_ru),32,715,2);
            for(size_t i=0;i<text.size();++i)txt(dx,dy+float(i)*38,caps(text[i]),32,1,1,1,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true);
            dy+=float(text.size())*40+7;
            if(gradient())d.draw_rect_gradient(d.ctx,dx*sx,dy*sy,710*sx,2*sy,.99f,.49f,.68f,opacity,.99f,.49f,.68f,0,VISE_GRADIENT_HORIZONTAL);
            dy+=29;for(auto& row:wrap(loc(l,s.help,s.help_ru),25,710,7)){txt(dx,dy,row,25,.96f,.92f,.97f);dy+=32;}
            if(s.requires_restart){
                txt(dx,dy+14,tr(l,"Requires a game restart","Требуется перезапуск игры"),23,1,.82f,.9f);dy+=35;
            }
            if(f.changed(*m,s))txt(dx,dy+20,tr(l,"Not yet applied","Изменение не применено"),23,1,.82f,.9f);
            else if(f.pending(*m,s))txt(dx,dy+20,s.requires_restart?tr(l,"Approved; confirmation pending","Подтверждено; ожидается ответ мода"):tr(l,"Applied. Close the pause menu to take effect.","Применено. Закройте меню паузы."),23,1,.82f,.9f);
            else if(auto b=f.session.state(s.id);b&&b->rejected)txt(dx,dy+20,fit(b->reason,21,710),21,1,.72f,.72f);
        }else if(f.tab==1&&n){
            // Preserve the installed-mod name/version row and show the
            // automatic-discovery hint in the existing detail pane.
            auto& item=f.inventory_cache.entries[f.focus];float dx=1180,dy=193;
            for(auto& row:wrap(item.name,32,710,2)){txt(dx,dy,row,32,1,1,1,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true);dy+=40;}
            dy+=18;auto desc=loc(l,item.description,item.description_ru);
            for(auto& row:wrap(desc,25,710,7)){txt(dx,dy,row,25,.96f,.92f,.97f);dy+=32;}
            dy+=12;auto version=std::string(tr(l,"Version: ","Версия: "))+
                (item.version.empty()?std::string(tr(l,"Unknown","Неизвестна")):"v "+item.version);
            txt(dx,dy,fit(version,25,710),25);
            if(auto target=f.focused_website()){
                auto caption=std::string(tr(l,"Open page in browser: ","Открыть страницу в браузере: "))+std::string(website_domain(target->url));
                txt(dx,dy+40,fit(caption,25,710),25,1,.82f,.9f);
            }
        }
        opacity=1;
    }
    void draw(Front& f){
        f.normalize();if(motion)motion->frame(f.tab,f.focus,Clock::now());auto l=f.session.language();auto p=f.pages();
        bool modal=f.session.restart_notice_pending()||f.group_reset_prompt;
        bool bg=!modal&&d.size>=offsetof(vise_draw_api_v1,draw_game_backdrop)+sizeof(d.draw_game_backdrop)&&d.draw_game_backdrop&&d.draw_game_backdrop(d.ctx,VISE_BACKDROP_SETTINGS,0,0,d.viewport_width,d.viewport_height,1,1,1,1);
        if(av)av->backdrop_used=bg;
        if(!bg&&!modal){rect(0,0,1920,1080,.30f,.17f,.34f);if(gradient())d.draw_rect_gradient(d.ctx,0,0,d.viewport_width,d.viewport_height,.49f,.31f,.50f,1,.24f,.15f,.29f,1,VISE_GRADIENT_VERTICAL);}
        if(f.session.restart_notice_pending()||f.group_reset_prompt){
            bool reset=f.group_reset_prompt;
            bool alert_bg=d.size>=offsetof(vise_draw_api_v1,draw_game_backdrop)+sizeof(d.draw_game_backdrop)&&d.draw_game_backdrop&&d.draw_game_backdrop(d.ctx,VISE_BACKDROP_ALERT_PALMS,0,0,d.viewport_width,d.viewport_height,1,1,1,1);
            if(!alert_bg){rect(0,0,1920,1080,.40f,.19f,.32f);if(gradient())d.draw_rect_gradient(d.ctx,0,0,d.viewport_width,d.viewport_height,.41f,.19f,.34f,1,.74f,.35f,.38f,1,VISE_GRADIENT_HORIZONTAL);}
            constexpr float mx=480,my=408,mw=850;
            auto title=reset?tr(l,"Restore default values?","Восстановить значения по умолчанию?"):tr(l,"Restart required","Требуется перезапуск");
            std::vector<std::string> title_rows;
            if(reset&&effective_language(l)==Language::Russian)title_rows={"ВОССТАНОВИТЬ ЗНАЧЕНИЯ ПО","УМОЛЧАНИЮ?"};
            else if(reset&&effective_language(l)==Language::English)title_rows={"RESTORE DEFAULT VALUES?"};
            else if(effective_language(l)==Language::English||effective_language(l)==Language::Russian)title_rows={caps(title)};
            else title_rows=wrap(caps(title),68,mw,2);
            for(size_t i=0;i<title_rows.size();++i)txt(mx,my+float(i)*86,title_rows[i],68,1,1,1,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true,true);
            float line_y=my+float(title_rows.size())*86+6;
            if(gradient())d.draw_rect_gradient(d.ctx,mx*sx,line_y*sy,mw*sx,2*sy,.99f,.49f,.68f,1,.99f,.49f,.68f,0,VISE_GRADIENT_HORIZONTAL);
            auto message=reset?tr(l,"All settings in this group will be restored to their original values.","Все настройки в этой группе будут приведены к изначальным значениям."):
                f.approval_restart_prompt?(f.approval_needs_gameplay?tr(l,"Changes approved. Return to gameplay so the mod can save them, then restart the game.","Изменения подтверждены. Вернитесь в игру, чтобы мод сохранил их, затем перезапустите игру."):tr(l,"Changes saved for the next launch. Restart the game to apply them.","Изменения сохранены для следующего запуска. Перезапустите игру для их применения.")):
                tr(l,"Settings saved. Restart the game to apply changes that require a restart.","Настройки сохранены. Перезапустите игру, чтобы применить изменения, требующие перезапуска.");
            auto words=wrap(message,26,mw,5);for(size_t i=0;i<words.size();++i)txt(mx,line_y+28+float(i)*38,words[i],26);
            float right=1880;auto hint=[&](std::string_view label,std::string_view k,std::string_view icon){auto text=caps(label);float tw=width(text,26,VISE_TEXT_WEIGHT_BOLD,true,true);right-=34.f;if(f.pad_last)key(right,1017,k,icon,34,true,true);else footer_keyboard_key(right,1017,k,34,true);right-=tw+14;txt(right,1018,text,26,1,1,1,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true,true);right-=24;};
            if(reset){hint(tr(l,"No","Нет"),f.pad_last?"B":"Esc","btn_b");hint(tr(l,"Yes","Да"),f.pad_last?"A":"Enter","btn_a");}
            else hint(tr(l,"OK","ОК"),f.pad_last?"A":"Enter","btn_a");
            return;
        }
        txt(33,16,caps(localized_name(l)),44,1,1,1,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true);
        std::vector<std::string> tabs={caps(tr(l,"Menu settings","Настройки меню")),caps(tr(l,"Installed mods","Установленные моды"))};
        for(auto& id:p){auto& m=f.session.registered().at(id);tabs.push_back(caps(loc(l,m.title,m.title_ru)));}
        std::vector<float> widths;for(auto& t:tabs)widths.push_back(std::clamp(width(t,32,VISE_TEXT_WEIGHT_BOLD,true)+24.f,76.f,340.f)+5.f);
        constexpr float list_x=32,list_w=937,list_right=list_x+list_w,list_top=174,list_bottom=846;
        bumper(33,82,f.pad_last?"LB":"Q","btn_lb",f.pad_last);
        const bool clip=can_clip();
        std::vector<std::string> tab_text;for(size_t i=0;i<tabs.size();++i)tab_text.push_back(fit(tabs[i],32,widths[i]-6.f-23,VISE_TEXT_WEIGHT_BOLD,true));
        const auto paint_tab=[&](size_t i,float x,float w){
            bool active=i==f.tab;slanted(x,74,w,active);
            txt(x+w*.5f+2,74.5f,tab_text[i],32,active?.09f:1,active?.07f:.97f,active?.11f:1,VISE_TEXT_ALIGN_CENTER,VISE_TEXT_WEIGHT_BOLD,true);
        };
        if(clip&&motion){
            constexpr float left=80.f,right=980.f,room=900.f,falloff=60.f;
            std::vector<float> positions{0};for(float w:widths)positions.push_back(positions.back()+w);
            motion->x_target=visible_target(motion->x_target,positions[f.tab],positions[f.tab+1],positions.back(),room,falloff);
            motion->x=ease_step(motion->x,motion->x_target,motion->dt);
            if(std::abs(motion->x-motion->x_target)>room)motion->x=motion->x_target;
            bool left_fade=motion->x>.5f,right_fade=motion->x+room<positions.back()-.5f;
            // Each band is clipped to disjoint pixel strips: a spatial opacity
            // ramp over both the tab surface and its text, not a dimmed whole tab.
            auto band=[&](float lo,float hi,float alpha){
                float a=std::round(lo*sx),b=std::round(hi*sx);if(a>=b||alpha<=.001f)return;
                d.push_clip_rect(d.ctx,a,72*sy,b-a,39*sy);opacity=alpha;
                for(size_t i=0;i<tabs.size();++i){float x=left+positions[i]-motion->x,w=widths[i]-6;
                    if(x+w+4<=lo||x>=hi)continue;
                    paint_tab(i,x,w);}
                d.pop_clip_rect(d.ctx);
            };
            float mid_l=left+(left_fade?falloff:0),mid_r=right-(right_fade?falloff:0);
            band(mid_l,mid_r,1);
            constexpr int steps=12;
            if(left_fade)for(int j=0;j<steps;++j){
                float a=float(j)/steps,b=float(j+1)/steps,t=(a+b)*.5f;band(left+a*falloff,left+b*falloff,t*t*(3-2*t));}
            if(right_fade)for(int j=0;j<steps;++j){
                float a=float(j)/steps,b=float(j+1)/steps,t=1-(a+b)*.5f;band(right-falloff+a*falloff,right-falloff+b*falloff,t*t*(3-2*t));}
            opacity=1;
        }else{
            auto win=tab_window(widths,f.tab,900.f);float x=80;
            for(size_t i=win.first;i<win.last;++i){float w=widths[i]-6.f;paint_tab(i,x,w);x+=widths[i];}
        }
        bumper(997,82,f.pad_last?"RB":"E","btn_rb",f.pad_last);
        if(motion&&motion->outgoing){
            // Old page is a copy captured on a tab action, not once per frame.
            // Keep its old scroll offset while it fades, then show the latest
            // page header and rows in a cascade; input always targets live f.
            float elapsed=std::chrono::duration<float>(motion->now-motion->page_start).count();
            if(elapsed<.16f){
                auto* saved=motion;auto old=saved->outgoing;motion=nullptr;
                draw_body(*old,1.f-saved->fade(saved->page_start,.16f),saved->outgoing_scroll);motion=saved;
            }else{
                draw_body(f,1.f,{});
                if(elapsed>=.68f)motion->outgoing.reset();
            }
        }else draw_body(f,1.f,{});
        if(f.approval_save_error)txt(list_x,911,tr(l,"Changes could not be saved. Press Apply to retry.","Не удалось сохранить изменения. Нажмите «Применить» ещё раз."),21,1,.72f,.72f);
        else if(f.language_save_error)txt(list_x,911,tr(l,"Language could not be saved. Press Apply to retry.","Не удалось сохранить язык. Нажмите «Применить» ещё раз."),21,1,.72f,.72f);
        else if(f.dirty())txt(list_x,911,tr(l,"Unapplied changes will be discarded on Back.","Неприменённые изменения будут отменены при выходе."),21,1,.87f,.95f);
        else if(!f.approved.empty()||f.approved_language){
            bool normal=false,restart=false;
            for(const auto& [key,edit]:f.approved){
                auto m=f.session.registered().find(key.first);if(m==f.session.registered().end()||m->second.generation!=edit.generation)continue;
                auto row=std::find_if(m->second.settings.begin(),m->second.settings.end(),[&](const auto& r){return r.id==key.second;});
                if(row!=m->second.settings.end()){restart|=row->requires_restart;normal|=!row->requires_restart;}
            }
            const auto message=restart&&!normal?
                tr(l,"Approved. A game restart is required.","Подтверждено. Потребуется перезапуск игры."):
                restart&&normal?
                tr(l,"Close the pause menu to apply normal settings.","Закройте меню паузы, чтобы применить обычные настройки."):
                tr(l,"Applied. Close the pause menu for changes to take effect.","Применено. Закройте меню паузы, чтобы изменения вступили в силу.");
            txt(list_x,911,message,21,1,.87f,.95f);
        }
        float right=1870;float fy=1005;
        auto prompt=[&](std::string_view k,std::string_view icon,std::string_view label,bool enabled,bool hold=false,float progress=0.f){
            constexpr float keysize=34, labelsize=26;
            auto title=caps(label);float tw=width(title,labelsize,VISE_TEXT_WEIGHT_BOLD,true,true);
            right-=keysize;
            if(f.pad_last)key(right,fy,k,icon,keysize,true,enabled);
            else footer_keyboard_key(right,fy,k,keysize,enabled);
            if(hold)ring(right+keysize/2,fy+keysize/2,keysize*.61f,progress,enabled);
            right-=14+tw;float light=enabled?1.f:.45f;
            // Black outline behind the condensed footer text, like the stock captions.
            for(auto o:std::array<std::pair<float,float>,4>{{{-1,0},{1,0},{0,-1},{0,1}}})txt(right+o.first,fy+1+o.second,title,labelsize,.04f,.03f,.06f,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true,true);
            txt(right,fy+1,title,labelsize,light,light,light,VISE_TEXT_ALIGN_LEFT,VISE_TEXT_WEIGHT_BOLD,true,true);right-=28;
        };
        if(f.capture.active()){
            const bool listening=f.capture.phase==CapturePhase::Listening;
            txt(list_x,946,listening?tr(l,"Press a keyboard key (Ctrl/Shift optional). Delete clears.","Нажмите клавишу (можно Ctrl/Shift). Delete — очистить."):tr(l,"Release all keys and buttons.","Отпустите все клавиши и кнопки."),22);
            prompt(f.pad_last?"B":"Esc","btn_b",tr(l,"Cancel","Отмена"),true);
            return;
        }
        prompt(f.pad_last?"B":"Esc","btn_b",tr(l,"Back","Назад"),true);
        if(f.tab!=1){
            prompt("X","btn_x",tr(l,"Default","По умолчанию"),f.can_reset(false),true,f.x_progress);
            prompt("Y","btn_y",tr(l,"Reset settings","Сбросить настройки"),f.can_reset(true),true,f.y_progress);
        }
        prompt("X","btn_x",tr(l,"Apply","Применить"),f.dirty());
        if(f.can_toggle())prompt(f.pad_last?"A":"Enter","btn_a",tr(l,"Toggle","Переключить"),true);
        else if(f.can_keybind())prompt(f.pad_last?"A":"Enter","btn_a",tr(l,"Bind","Назначить"),true);
        else if(f.focused_website())prompt(f.pad_last?"A":"Enter","btn_a",tr(l,"Open website","Открыть сайт"),true);
    }
};
static float hold_progress(Time start,Time now){
    return std::clamp(float(std::chrono::duration_cast<std::chrono::milliseconds>(now-start).count())/700.f,0.f,1.f);
}
enum class XAction { None, ApplyTap, ResetHold };
struct XGesture {
    bool down=false,done=false,cancelled=false;Time start{};std::string target;
    void reset(){*this={};}
    XAction sample(bool pressed,Time now,std::string_view focus){
        if(pressed&&!down){down=true;done=cancelled=false;start=now;target=focus;return XAction::None;}
        if(!down)return XAction::None;
        if(target!=focus)cancelled=true;
        XAction out=XAction::None;
        if(!done&&!cancelled&&hold_progress(start,now)>=1){done=true;out=XAction::ResetHold;}
        if(!pressed){if(!done&&!cancelled)out=XAction::ApplyTap;reset();}
        return out;
    }
    float progress(Time now)const{return down&&!cancelled?hold_progress(start,now):0.f;}
};
struct BackGesture{
    bool armed=false,pressed=false,released=false;
    Time release_time{},route_time{};
    void reset(){*this={};}
    void observe(bool down,Time now){
        if(!armed){if(!down)armed=true;return;}
        if(down){pressed=true;released=false;}
        else if(pressed&&!released){released=true;release_time=now;}
    }
    void route(Time now){route_time=now;}
    bool ready(Time now)const{return armed&&pressed&&released&&now-release_time>=std::chrono::milliseconds(90)&&
        (route_time==Time{}||now-route_time>=std::chrono::milliseconds(90));}
};
// Own the prompt through confirmation and a neutral-input/quiet drain.
// The accept that entered the menu must never also dismiss this notice.
struct RestartPrompt {
    bool armed=false,draining=false;Time opened{},last_command{};
    void reset(Time now={}){*this={};opened=now;last_command=now;}
    bool owns(bool pending)const{return pending||draining;}
    bool sample(bool pending,bool neutral,bool dismiss_down,Time now){
        if(pending){
            if(!armed){if(neutral&&now-opened>=std::chrono::milliseconds(300)&&now-last_command>=std::chrono::milliseconds(180))armed=true;return false;}
            if(dismiss_down){armed=false;draining=true;last_command=now;return true;}
        }else if(draining){
            if(!neutral)last_command=now;
            else if(now-last_command>=std::chrono::milliseconds(180))draining=false;
        }
        return false;
    }
    bool command(bool pending,bool accept,Time now){
        last_command=now;
        if(pending&&armed&&accept){armed=false;draining=true;return true;}
        return false;
    }
};
struct Adapter {
    const vise_host_api_v1* h=nullptr;Language pause_language=Language::English;bool refreshing_pause=false;std::optional<Language> label_refresh_requested;vise_handle_t pause{},hud{},tick{},key{};std::array<vise_handle_t,3> sub{};
    std::mutex mu;Front f;UpdateNotice update_notice;bool active=false,started=false,draw_ready=false,first_draw=false,visual_reported=false;
    Time opened{},last_draw{},y_start{},last_accept{};std::array<bool,8> held{};bool arm=false,y_fired=false;size_t y_tab=0;BackGesture back;XGesture xgesture;RestartPrompt restart_prompt,group_prompt;std::string reset_target;VisualAssets assets;Motion motion;std::array<Time,6> repeat_due{};unsigned samples=0;std::filesystem::path dir;
    std::filesystem::path journal_file;
    PendingMap journal;
    std::set<PendingKey> recovering,retiring;
    Time next_retire_retry{};
    Time recovery_deadline{};
    bool journal_invalid=false;
    std::mutex scan_mu;std::condition_variable scan_cv;std::thread scan_worker;bool scan_stop=false;
    // Scan worker owns package snapshots. The game thread only exchanges bounded messages.
    struct IniJob{Cmd cmd;Time deadline;};
    std::deque<IniJob> ini_jobs;
    struct WebsiteJob{WebsiteTarget target;Time deadline;};
    std::optional<WebsiteJob> website_job;
    std::optional<WebsiteTarget> compat_website_shown;
    Time next_website{};
    // All callers already own Adapter::mu. Only queue one explicit action;
    // the worker owns OS invocation and rechecks the exact URL and identity.
    bool queue_website(WebsiteTarget target,Time now){
        if(!started||now<next_website||!website_current(target,f.inventory_cache,f.session))return false;
        {std::scoped_lock l(scan_mu);if(scan_stop||website_job)return false;
         website_job=WebsiteJob{std::move(target),now+std::chrono::seconds(3)};}
        next_website=now+std::chrono::seconds(3);scan_cv.notify_one();return true;
    }
    void open_website_job(const WebsiteJob& job){
        {std::scoped_lock l(mu);if(!started||Clock::now()>job.deadline||!website_current(job.target,f.inventory_cache,f.session))return;}
        if(!website_valid(job.target.url))return;
#if defined(_WIN32) && !defined(MCM_PAUSE_TEST)
        // ASCII allowlisted HTTPS only. Pass as a URL; never construct a
        // command line, parameters, working directory, or executable name.
        const std::wstring url(job.target.url.begin(),job.target.url.end());
        const auto result=reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL));
        if(result<=32)log("[Leonida MCM] Could not open website in system browser: status="+std::to_string(result),VISE_LOG_WARN);
#endif
    }
    std::map<std::string,J> ini_regs;
    std::set<std::string> ini_ids,native_ids,auto_ini_ids;
    std::deque<J> ini_acks;bool ini_dirty=false;
    #include "native_adapter.inc"
    void drop_ini_route(const std::string& id){
        f.session.receive(Unreg,J{{"mod_id",id}}.dump());
        ini_ids.erase(id);
        std::erase_if(f.drafts,[&](auto& edit){return edit.first.first==id;});
        std::erase_if(f.approved,[&](auto& edit){return edit.first.first==id;});
        std::scoped_lock q(scan_mu);
        std::erase_if(ini_jobs,[&](auto& job){return job.cmd.mod==id;});
    }
    void make_room_for_adapter(const Mod& incoming){
        auto fits=[&](bool exclude_automatic=false){
            auto count=size_t(1),rows=std::max<size_t>(1,incoming.settings.size());
            for(auto& [id,mod]:f.session.registered())if(id!=incoming.id&&
                !(exclude_automatic&&auto_ini_ids.contains(id)&&ini_ids.contains(id))){
                ++count;rows+=std::max<size_t>(1,mod.settings.size());
            }
            return count<=MaxMods&&rows<=MaxRows;
        };
        // Automatic routes are tentative; never displace a real adapter or
        // an explicit declaration. Late native registration has priority.
        if(!fits(true))return;
        while(!fits()){
            auto victim=std::find_if(auto_ini_ids.rbegin(),auto_ini_ids.rend(),[&](const auto& id){
                return id!=incoming.id&&ini_ids.contains(id)&&f.session.registered().contains(id);
            });
            if(victim==auto_ini_ids.rend())return;
            drop_ini_route(*victim);
        }
    }
    void register_ini(){
        for(bool automatic:{false,true})for(auto& [id,reg]:ini_regs){
            if(auto_ini_ids.contains(id)!=automatic||native_ids.contains(ascii_lower(id)))continue;
            if(f.session.registered().contains(id)&&!ini_ids.contains(id))continue;
            if(!automatic){if(auto incoming=decode_mod(reg))make_room_for_adapter(*incoming);}
            f.session.receive(Reg,reg.dump());
            if(f.session.registered().contains(id))ini_ids.insert(id);
        }
    }

#ifdef _WIN32
    using PadFn=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    HMODULE pad_lib=nullptr;PadFn pad_get=nullptr;
#endif
    static Adapter& inst(){static Adapter a;return a;}
    void log(std::string_view s,vise_log_level_t level=VISE_LOG_INFO){if(h&&h->log)h->log(h->ctx,level,view(s));}
    static void VISE_CALL event(void*u,vise_str_view_t name,vise_str_view_t payload)noexcept{
        auto&a=*static_cast<Adapter*>(u);try{std::scoped_lock l(a.mu);if(!a.started||!name.data||!payload.data)return;
            std::string_view topic{name.data,name.len},raw{payload.data,payload.len};
            std::string mod,id;uint64_t request=0;
            if(topic==Reg)if(auto j=parse(raw)){
                if(auto decoded=decode_mod(*j)){
                    auto incoming=decoded->id;auto incoming_key=ascii_lower(incoming);
                    bool matching=std::any_of(a.ini_ids.begin(),a.ini_ids.end(),[&](auto& id){return ascii_lower(id)==incoming_key;});
                    if(a.native_ids.size()<256||matching)a.native_ids.insert(incoming_key);
                    for(auto it=a.ini_ids.begin();it!=a.ini_ids.end();){
                        if(ascii_lower(*it)!=incoming_key){++it;continue;}
                        auto dropped=*it++;a.drop_ini_route(dropped);
                    }
                    a.make_room_for_adapter(*decoded);
                }
            }
            if(topic==State||topic==Unreg)if(auto j=parse(raw))if(a.ini_ids.contains(str(*j,"mod_id")))return;

            if(topic==State)if(auto j=parse(raw)){
                mod=str(*j,"mod_id");id=str(*j,"id");auto rid=j->find("request_id");
                if(rid!=j->end()&&rid->is_number()&&rid->get<double>()>=1&&rid->get<double>()<=double(MaxRequest)&&std::trunc(rid->get<double>())==rid->get<double>()){
                    auto* b=a.f.session.state_for(mod,id);if(b&&b->pending==uint64_t(rid->get<double>()))request=b->pending;
                }
            }
            const bool had_notice=a.f.session.restart_notice_pending();
            a.f.session.receive(topic,raw);
            if(!had_notice&&a.f.session.restart_notice_pending()){
                a.f.approval_restart_prompt=a.f.approval_needs_gameplay=false;
                a.restart_prompt.reset(Clock::now());
                a.log("[Leonida MCM 0.1.3] Restart notice queued after confirmed setting change");
            }
            if(request){auto* b=a.f.session.state_for(mod,id);if(b&&b->pending!=request){
                a.log("[Leonida MCM 0.1.3] Setting acknowledged: "+mod+"."+id+(b->rejected?" rejected":" accepted"),
                    b->rejected?VISE_LOG_WARN:VISE_LOG_INFO);
                PendingKey key{mod,id};
                if(!b->queued&&!a.f.approved.contains(key))a.retire_intent(key);
            }}
        }catch(...){}
    }
    // Called only during native Pause selection. No game title calls, no hooks.
    static int32_t VISE_CALL select(void*u,vise_handle_t id)noexcept{
        auto&a=*static_cast<Adapter*>(u);try{
#if MCM_NATIVE_HOOKS_AVAILABLE
            if(try_native_select(u))return 1;
#endif
            std::scoped_lock l(a.mu);
#if MCM_NATIVE_HOOKS_AVAILABLE
            if(a.native_active){if(!a.native_close_pending()&&a.native_ui.is_open())return 1;a.close_native();}
#endif
            if(!a.started||a.refreshing_pause||!a.draw_ready||Clock::now()-a.last_draw>std::chrono::seconds(2)){a.log("[Leonida MCM 0.1.3] Renderer unavailable; entry left inactive",VISE_LOG_WARN);return 1;}
            if(a.h->set_pause_page_active(a.h->ctx,id,1)!=VISE_OK){a.log("[Leonida MCM 0.1.3] Pause focus refused",VISE_LOG_WARN);return 1;}
            a.active=true;a.compat_website_shown.reset();a.first_draw=true;a.visual_reported=false;a.opened=Clock::now();a.restart_prompt.reset(a.opened);a.group_prompt.reset();a.reset_target.clear();a.f.group_reset_prompt=false;a.f.tab=a.f.focus=0;a.arm=false;a.back.reset();a.xgesture.reset();a.motion.reset();a.repeat_due={};a.held={};a.y_start={};a.last_accept={};a.y_fired=false;a.f.x_progress=a.f.y_progress=0;a.f.capture={};a.samples=0;a.log("[Leonida MCM 0.1.3] OPEN in native pause callback");
        }catch(...){}return 1;
    }
    void dismiss_notice(){f.session.dismiss_restart_notice();f.approval_restart_prompt=f.approval_needs_gameplay=false;}
    void close(vise_handle_t id,bool restore){
        if(!active)return;
        f.discard();active=false;compat_website_shown.reset();arm=false;restart_prompt.reset();group_prompt.reset();reset_target.clear();back.reset();xgesture.reset();f.x_progress=f.y_progress=0;
        auto rc=restore?h->return_to_pause_entry(h->ctx,id):h->set_pause_page_active(h->ctx,id,0);
        if(rc!=VISE_OK)h->set_pause_page_active(h->ctx,id,0);
        log("[Leonida MCM 0.1.3] CLOSE; return status "+std::to_string(rc));
    }
    void request_group_reset(Time now){
        f.normalize();if(!f.can_reset(true)||f.group_reset_prompt||f.session.restart_notice_pending())return;
        reset_target=f.page_tag();if(reset_target.empty())return;
        f.group_reset_prompt=true;group_prompt.reset(now);arm=false;back.reset();xgesture.reset();f.x_progress=f.y_progress=0;
    }
    void resolve_group_reset(bool yes){
        if(!f.group_reset_prompt)return;
        f.group_reset_prompt=false;f.normalize();
        // A re-registration/reordering while the prompt was open may invalidate
        // the intended page. Never reset a different mod by its numeric index.
        if(yes&&!reset_target.empty()&&f.page_tag()==reset_target){auto n=approve_persisted(true);log("[Leonida MCM 0.1.3] Reset tab confirmed: "+std::to_string(n));}
        reset_target.clear();
    }
    static int32_t VISE_CALL command(void*u,vise_handle_t id,const vise_pause_command_v1*c)noexcept{
        auto&a=*static_cast<Adapter*>(u);try{std::scoped_lock l(a.mu);if(!a.active||!c)return 0;
            auto now=Clock::now();
            if(now-a.last_draw>std::chrono::seconds(2)){a.close(id,true);return 0;}
            if(a.group_prompt.owns(a.f.group_reset_prompt)){
                if(a.group_prompt.command(a.f.group_reset_prompt,c->kind==VISE_PAUSE_CMD_ACCEPT,now)){a.resolve_group_reset(true);a.last_accept=now;}
                return 1;
            }
            // A restart notice and its post-confirmation drain consume every
            // native command. They never enter key capture or toggle a row.
            if(a.restart_prompt.owns(a.f.session.restart_notice_pending())){
                if(a.restart_prompt.command(a.f.session.restart_notice_pending(),c->kind==VISE_PAUSE_CMD_ACCEPT,now)){
                    a.dismiss_notice();a.last_accept=now;
                    a.log("[Leonida MCM 0.1.3] Restart notice acknowledged");
                }
                return 1;
            }
            // Capture owns navigation until everything is released; no Apply,
            // reset, tab change, or Back action can leak from an assigned key.
            if(a.f.capture.active())return 1;
            // Native Accept toggles a bool or starts key assignment, never commits all drafts.
            if(c->kind==VISE_PAUSE_CMD_ACCEPT){
                if(now-a.opened>std::chrono::milliseconds(300)&&now-a.last_accept>std::chrono::milliseconds(100)){
                    a.last_accept=now;
                    if(a.f.begin_capture(now)){a.arm=false;a.back.reset();a.xgesture.reset();a.y_start={};a.f.x_progress=a.f.y_progress=0;}
                    else if(a.f.tab==1){
                        // A refreshed/reordered inventory must not open a URL
                        // other than the row shown in the last rendered frame.
                        auto target=a.f.focused_website();
                        if(target&&a.compat_website_shown==target)a.queue_website(*target,now);
                    }else a.f.toggle_focused();
                    #ifdef _WIN32
                    WORD pad=a.read_pad();if(pad&XINPUT_GAMEPAD_A)a.f.pad_last=true;else if(GetAsyncKeyState(VK_RETURN)&0x8000)a.f.pad_last=false;
                    #endif
                }return 1;
            }
            // Observe Back in the router callback too, in case the click falls between render frames.
            // Keep ownership through release so even a held B cannot fall through to native Pause.
#ifdef _WIN32
            if(a.foreground()){
                WORD pad=a.read_pad();bool down=a.back_down(pad);a.back.observe(down,now);
                if(down)a.back.route(now);
                if(!down&&a.arm&&((pad&XINPUT_GAMEPAD_X)!=0||(GetAsyncKeyState('X')&0x8000)!=0))a.sample_x(true,now);
                if(down&&(pad&XINPUT_GAMEPAD_B))a.f.pad_last=true;
                else if(down)a.f.pad_last=false;
            }
#endif
            if(a.back.ready(now)){a.close(id,true);return 1;}
            if(a.samples++<8)a.log("[Leonida MCM 0.1.3] Pause command observed: "+std::to_string(c->event_rva));
            return 1;
        }catch(...){return 0;}
    }
    bool foreground()const{
#ifdef _WIN32
        DWORD proc=0;auto w=GetForegroundWindow();if(w)GetWindowThreadProcessId(w,&proc);return proc==GetCurrentProcessId();
#else
        return false;
#endif
    }
#ifdef _WIN32
    WORD read_pad()const{
        XINPUT_STATE st{};if(pad_get)for(DWORD i=0;i<4;i++)if(pad_get(i,&st)==ERROR_SUCCESS)return st.Gamepad.wButtons;return 0;
    }
    static bool back_down(WORD pad){return (pad&XINPUT_GAMEPAD_B)!=0||(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0||(GetAsyncKeyState(VK_BACK)&0x8000)!=0;}
    static KeyInput read_capture(WORD pad){
        auto down=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        KeyInput out;out.cancel=back_down(pad);out.clear=down(VK_DELETE);
        out.modifiers=(down(VK_CONTROL)?0x100:0)|(down(VK_SHIFT)?0x200:0);
        out.blocked=down(VK_MENU)||down(VK_LWIN)||down(VK_RWIN);
        int count=0;for(int k=1;k<256;++k)if(keybind_base(k)&&down(k)){++count;out.key=k;}
        if(count>1||((count>0||out.clear)&&out.blocked)||(count>0&&out.clear))out.blocked=true;
        out.neutral=count==0&&!out.modifiers&&!out.cancel&&!out.clear&&!out.blocked&&pad==0;
        return out;
    }
#endif
    bool commit_language(){
        if(!f.approved_language)return true;
        auto next=*f.approved_language;f.approved_language.reset();
        std::string detail;
        if(!save_language(dir,next,&detail)){
            // Keep the intended language as an uncommitted preview, rather
            // than discarding it or claiming that it has persisted.
            f.session.set_language(next);f.language_dirty=next!=f.saved_language;f.language_save_error=true;
            log("[Leonida MCM 0.1.3] Language save failed: "+detail,VISE_LOG_WARN);return false;
        }
        f.saved_language=next;f.session.set_language(next);f.language_dirty=false;f.language_save_error=false;
        const auto display=effective_language(next);
        if(display!=pause_language)label_refresh_requested=display;else label_refresh_requested.reset();
        log("[Leonida MCM 0.1.3] Language saved and verified: "+std::string(language_code(next)));return true;
    }
    bool persist_journal(const PendingMap& candidate){
        auto begin=Clock::now();
        const bool ok=!journal_invalid&&save_pending(journal_file,candidate);
        auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-begin).count();
        if(elapsed>=5000)log("[Leonida MCM 0.1.3] Pending journal I/O slow: "+std::to_string(elapsed)+" us, rows="+std::to_string(candidate.size()),VISE_LOG_WARN);
        if(!ok){
            log("[Leonida MCM 0.1.3] Pending settings journal write failed",VISE_LOG_WARN);return false;
        }
        journal=candidate;return true;
    }
    void load_journal(const std::filesystem::path& file){
        journal_file=file;recovering.clear();retiring.clear();journal.clear();journal_invalid=false;
        if(auto rows=load_pending(file)){
            journal=std::move(*rows);
            for(auto& [key,value]:journal)recovering.insert(key);
            recovery_deadline=Clock::now()+std::chrono::seconds(60);
            if(!recovering.empty())log("[Leonida MCM 0.1.3] Interrupted approved changes found: "+std::to_string(recovering.size()));
        }else journal_invalid=true;
    }
    // Save explicit intents before dismissing drafts, even with no game tick.
    // Save only rows modified by this approval; keep other in-flight requests.
    size_t approve_persisted(std::optional<bool> reset={}){
        auto old_drafts=f.drafts,old_approved=f.approved;
        auto old_language=f.session.language();
        auto old_language_dirty=f.language_dirty,old_language_error=f.language_save_error;
        auto old_approved_language=f.approved_language;
        auto selected=std::string(f.session.selected_page());
        auto n=reset?f.reset_approved(*reset):f.approve();
        auto candidate=journal;
        for(const auto& key:retiring)candidate.erase(key);
        std::set<PendingKey> touched;
        if(!reset){for(auto& [key,value]:old_drafts)touched.insert(key);}
        else if(f.tab>=2){
            auto it=f.session.registered().find(selected);
            if(it!=f.session.registered().end())for(size_t i=0;i<it->second.settings.size();++i)
                if(*reset||i==f.focus)touched.insert({selected,it->second.settings[i].id});
        }
        bool journal_needed=false;
        for(const auto& key:touched){
            auto mi=f.session.registered().find(key.first);
            if(mi==f.session.registered().end())continue;
            auto& mod=mi->second;
            auto si=std::find_if(mod.settings.begin(),mod.settings.end(),[&](const auto& x){return x.id==key.second;});
            if(si==mod.settings.end())continue;
            if(si->session_only||ini_ids.contains(key.first)){
                // Never journal an ephemeral assignment; remove legacy rows
                // for this key, if any, before finishing this approval.
                journal_needed|=journal.contains(key);
                candidate.erase(key);
                continue;
            }
            journal_needed=true;
            auto it=f.approved.find(key);
            if(it==f.approved.end()){
                // Approved value reverted to actual state. If there is a still
                // in-flight change it has its own existing intent.
                auto* b=f.session.state_for(key.first,key.second);
                if(!b||!b->pending)candidate.erase(key);
                continue;
            }
            auto schema=pending_schema(*si);
            auto before=si->value;
            auto saved=candidate.find(key);
            if(saved!=candidate.end()&&saved->second.version==mod.version&&saved->second.schema==schema)
                before=saved->second.before;
            candidate.insert_or_assign(key,PendingValue{mod.version,std::move(schema),before,it->second.value,wall_seconds()});
        }
        if(journal_needed&&!persist_journal(candidate)){
            f.drafts=std::move(old_drafts);f.approved=std::move(old_approved);
            f.session.set_language(old_language);f.language_dirty=old_language_dirty;f.language_save_error=old_language_error;f.approved_language=old_approved_language;
            f.approval_save_error=true;return 0;
        }
        if(journal_needed)retiring.clear();
        bool notice=false,requires_gameplay=false;
        for(auto& key:touched){
            recovering.erase(key);
            auto it=f.approved.find(key);
            auto mi=f.session.registered().find(key.first);
            if(it==f.approved.end()||mi==f.session.registered().end())continue;
            auto& mod=mi->second;
            auto si=std::find_if(mod.settings.begin(),mod.settings.end(),[&](const auto& x){return x.id==key.second;});
            if(si==mod.settings.end()||!si->requires_restart||ini_ids.contains(key.first))continue;
            auto former=old_approved.find(key);
            if(former!=old_approved.end()&&equal(*si,former->second.value,it->second.value)){
                it->second.notice_shown=former->second.notice_shown;continue;
            }
            it->second.notice_shown=true;notice=true;requires_gameplay|=!si->startup_recovery;
        }
        if(notice){
            f.approval_restart_prompt=true;f.approval_needs_gameplay=requires_gameplay;
            f.session.queue_restart_notice();restart_prompt.reset(Clock::now());
            log("[Leonida MCM 0.1.3] Restart notice shown on approved durable change");
        }
        f.approval_save_error=false;commit_language();
        if(journal_needed)log("[Leonida MCM 0.1.3] Pending preferences saved and verified: "+std::to_string(journal.size()));
        return n;
    }
    void retire_intent(const PendingKey& key){
        if(!journal.contains(key))return;
        recovering.erase(key);retiring.insert(key);
    }
    void flush_retired(Time now){
        if(retiring.empty()||now<next_retire_retry)return;
        auto candidate=journal;
        for(const auto& key:retiring)candidate.erase(key);
        if(persist_journal(candidate)){retiring.clear();next_retire_retry={};}
        else next_retire_retry=now+std::chrono::seconds(2);
    }
    void recover_intents(Time now){
        // No replay onto a different mod version/schema or externally
        // edited preference. Wait for discovery/late keybind negotiation.
        std::vector<PendingKey> completed;
        for(const auto& key:recovering){
            auto it=journal.find(key);
            if(it==journal.end()){completed.push_back(key);continue;}
            auto& value=it->second;
            auto mi=f.session.registered().find(key.first);
            if(mi!=f.session.registered().end()){
                auto& mod=mi->second;
                auto si=std::find_if(mod.settings.begin(),mod.settings.end(),[&](auto& x){return x.id==key.second;});
                // A legacy journal may hold an old ephemeral row. Never replay
                // it, regardless of version or prior unflagged journal schema.
                if(si!=mod.settings.end()&&(si->session_only||ini_ids.contains(key.first))){
                    log("[Leonida MCM 0.1.3] Session-only intent discarded on startup: "+key.first+"."+key.second);
                    completed.push_back(key);continue;
                }
                if(mod.version==value.version&&si!=mod.settings.end()&&pending_schema(*si)==value.schema&&value_ok(*si,value.before)&&value_ok(*si,value.value)){
                    if(equal(*si,si->value,value.value)){
                        completed.push_back(key);continue;
                    }
                    if(equal(*si,si->value,value.before)){
                        f.approved.insert_or_assign(key,Front::Draft{mod.generation,value.value,si->startup_recovery,false});
                        log("[Leonida MCM 0.1.3] Recovering interrupted approved change: "+key.first+"."+key.second);
                        // Once queued, ordinary matching ACK or failure retires it.
                        continue;
                    }
                    log("[Leonida MCM 0.1.3] Pending change ignored: current value changed externally: "+key.first+"."+key.second,VISE_LOG_WARN);
                    completed.push_back(key);continue;
                }
            }
            if(now>=recovery_deadline){log("[Leonida MCM 0.1.3] Pending change skipped: matching adapter not available: "+key.first+"."+key.second,VISE_LOG_WARN);completed.push_back(key);}
        }
        for(const auto& key:completed)retire_intent(key);
        // Any queued recovery is processed once; no retries on rejection.
        std::erase_if(recovering,[&](const PendingKey& key){return f.approved.contains(key);});
    }
    void sample_x(bool down,Time t){
        auto act=xgesture.sample(down,t,f.focus_tag());
        if(act==XAction::ApplyTap&&f.dirty()){auto n=approve_persisted();log("[Leonida MCM 0.1.3] Apply approved: "+std::to_string(n));}
        else if(act==XAction::ResetHold&&f.can_reset(false)){auto n=approve_persisted(false);log("[Leonida MCM 0.1.3] Reset row approved: "+std::to_string(n));}
        f.x_progress=xgesture.progress(t);
    }
    void input(){
#ifdef _WIN32
        if(!foreground()){arm=false;back.reset();xgesture.reset();if(f.group_reset_prompt)group_prompt.reset(Clock::now());else if(group_prompt.draining)group_prompt.last_command=Clock::now();if(f.session.restart_notice_pending())restart_prompt.reset(Clock::now());else if(restart_prompt.draining)restart_prompt.last_command=Clock::now();f.capture.cancel();f.x_progress=f.y_progress=0;y_start={};y_fired=false;return;}
        constexpr int keys[]={ 'Q','E',VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,'X','Y' };
        constexpr WORD buttons[]={XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y};
        WORD pad=read_pad();auto time=Clock::now();
        if(group_prompt.owns(f.group_reset_prompt)){
            auto pressed=[](int key){return (GetAsyncKeyState(key)&0x8000)!=0;};
            bool accept=(pad&XINPUT_GAMEPAD_A)!=0||pressed(VK_RETURN),cancel=back_down(pad);
            bool neutral=pad==0&&!accept&&!cancel;for(int key:keys)if(pressed(key))neutral=false;
            if(group_prompt.sample(f.group_reset_prompt,neutral,accept||cancel,time)){resolve_group_reset(accept&&!cancel);last_accept=time;}
            arm=false;back.reset();xgesture.reset();y_start={};y_fired=false;f.x_progress=f.y_progress=0;return;
        }
        if(restart_prompt.owns(f.session.restart_notice_pending())){
            auto pressed=[](int key){return (GetAsyncKeyState(key)&0x8000)!=0;};
            bool accept=(pad&XINPUT_GAMEPAD_A)!=0||pressed(VK_RETURN);
            bool cancel=back_down(pad);
            bool neutral=pad==0&&!accept&&!cancel;
            for(int key:keys)if(pressed(key))neutral=false;
            if(restart_prompt.sample(f.session.restart_notice_pending(),neutral,accept||cancel,time)){
                dismiss_notice();last_accept=time;
                log("[Leonida MCM 0.1.3] Restart notice acknowledged");
            }
            arm=false;back.reset();xgesture.reset();y_start={};y_fired=false;f.x_progress=f.y_progress=0;
            return;
        }
        if(f.capture.active()){
            f.capture_input(read_capture(pad),time);
            if(!f.capture.active())last_accept=time; // reject a late native Accept from the captured key
            // Drain the captured chord and any controller buttons even on
            // cancellation; normal action input rearms only on a fresh press.
            arm=false;back.reset();xgesture.reset();y_start={};y_fired=false;f.x_progress=f.y_progress=0;
            return;
        }
        back.observe(back_down(pad),time);
        // Only release active ownership here; do not call the game-widget focus restore from render.
        // On VISE 1.2.0 the inactive/no-restore path only updates locked bookkeeping,
        // and the selected stock Pause row was never changed by our overlay.
        if(back.ready(time)){log("[Leonida MCM 0.1.3] Back tap released; router quiet");close(pause,false);return;}
        if(back.pressed){xgesture.reset();f.x_progress=f.y_progress=0;return;}
        std::array<bool,8> now{};for(size_t i=0;i<8;i++)now[i]=(GetAsyncKeyState(keys[i])&0x8000)!=0||(pad&buttons[i])!=0;
        if(!arm){held=now;if(std::none_of(now.begin(),now.end(),[](bool v){return v;}))arm=true;return;}
        for(size_t i=0;i<6;i++){
            if(now[i]&&!held[i]){f.pad_last=(pad&buttons[i])!=0;if(i<2)motion.capture_old(f);f.navigate(static_cast<Nav>(i));repeat_due[i]=time+std::chrono::milliseconds(330);}
            else if(now[i]&&i>=2&&time>=repeat_due[i]){f.navigate(static_cast<Nav>(i));repeat_due[i]=time+std::chrono::milliseconds(i==2||i==3?170:85);}
        }
        if(now[6]&&!held[6])f.pad_last=(pad&buttons[6])!=0;
        if(now[6]&&now[7]){if(xgesture.down)xgesture.cancelled=true;sample_x(now[6],time);xgesture.cancelled=true;}else sample_x(now[6],time);
        if(now[7]){
            if(!held[7]){y_start=time;y_tab=f.tab;y_fired=false;f.pad_last=(pad&buttons[7])!=0;}
            if(y_tab!=f.tab)y_fired=true;
            if(!y_fired&&f.can_reset(true)){
                f.y_progress=hold_progress(y_start,time);
                if(f.y_progress>=1.f){request_group_reset(time);y_fired=true;}
            }else if(!y_fired)f.y_progress=0.f;
        }else{y_start={};y_fired=false;f.y_progress=0.f;}
        held=now;
#endif
    }
    static void VISE_CALL render(void*u,const vise_draw_api_v1*d)noexcept{
        auto&a=*static_cast<Adapter*>(u);try{std::scoped_lock l(a.mu);
            if(!d||d->size<offsetof(vise_draw_api_v1,measure_text)+sizeof(d->measure_text)||!d->draw_rect||!d->draw_text||!(d->viewport_width>0&&d->viewport_height>0))return;
            a.draw_ready=true;a.last_draw=Clock::now();
#if MCM_NATIVE_HOOKS_AVAILABLE
            a.observe_native(a.last_draw);
#ifdef _WIN32
            if(a.native_capture_alert){
                if(!a.foreground()){a.finish_native_capture(a.last_draw,false);}
                else {
                    int32_t slot=0;auto& g=a.assets.game;
                    if(g.page_poll(g.ctx,a.native_capture_alert,&slot)!=VISE_OK)a.finish_native_capture(a.last_draw,false);
                    else a.sample_native_capture(a.read_capture(a.read_pad()),a.last_draw,slot!=0);
                }
            }
#endif
            if(a.native_active){
                if(a.native_ui.input_ready()){
                    // The atlas glyph budget is per render frame, not per
                    // MCM session. Keep the original game face when available.
                    a.assets.glyph_budget=0;
                    auto message=a.last_draw<a.native_note_until?std::string_view(a.native_note):std::string_view{};
                    Renderer(*d,&a.assets,nullptr).native_apply_notice(message);
                }
                return;
            }
#endif
            a.assets.prepare_tabs(*d);a.assets.prepare_local(*d);a.assets.glyph_budget=0;
            if(!a.active){auto scale=std::min(d->viewport_width/1920.f,d->viewport_height/1080.f);a.assets.warm_one(scale);a.draw_update_notice(*d,a.last_draw);return;}
            const bool opening_frame=a.first_draw;const auto first_frame_start=opening_frame?Clock::now():Time{};
            if(a.first_draw){a.first_draw=false;a.log("[Leonida MCM 0.1.3] FIRST OWN SCREEN FRAME; mods="+std::to_string(a.f.pages().size()));}
            a.input();if(a.active){
                Renderer(*d,&a.assets,&a.motion).draw(a.f);
                a.compat_website_shown=a.f.session.restart_notice_pending()||a.f.group_reset_prompt||a.motion.outgoing?std::nullopt:a.f.focused_website();
                float opening=1.f-a.motion.fade(a.motion.created,.32f);if(opening>.01f)d->draw_rect(d->ctx,0,0,d->viewport_width,d->viewport_height,.10f,.085f,.13f,.80f*opening,0.f);
                if(opening_frame){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-first_frame_start).count();if(elapsed>=20000)a.log("[Leonida MCM 0.1.3] First menu render slow: "+std::to_string(elapsed)+" us",VISE_LOG_WARN);}
                if(!a.visual_reported){a.visual_reported=true;a.log("[Leonida MCM 0.1.3] visuals: backdrop="+std::to_string(a.assets.backdrop_used)+" game-atlas="+std::to_string(a.assets.atlas!=nullptr)+" tab-canvas="+std::to_string(a.assets.tab_ids[0]!=0&&a.assets.tab_ids[1]!=0)+" local-fonts="+std::to_string(std::count(a.assets.local_fonts.begin(),a.assets.local_fonts.end(),true))+" local-art="+std::to_string(std::count_if(a.assets.local_art.begin(),a.assets.local_art.end(),[](auto& v){return v.id!=0;}))+" font-handles="+std::to_string(std::count_if(a.assets.fonts.begin(),a.assets.fonts.end(),[](auto& v){return v.second!=0;})));}
            }
        }catch(...){}
    }
    static void VISE_CALL on_tick(void*u,double)noexcept{auto&a=*static_cast<Adapter*>(u);try{a.update();}catch(...){}}
    void scan_loop(std::pair<fs::path,fs::path> roots=module_roots())noexcept{
        try{
            const auto [pk,root]=roots;
            std::map<std::string,ini::Package> configs;
            std::map<std::string,ini::automatic::Discovery> automatic_found;
            std::set<std::string> automatic_ids;
            auto next=Time{};bool scanned=false;
            for(;;){
                std::deque<IniJob> jobs;std::optional<WebsiteJob> website;
                {std::scoped_lock l(scan_mu);if(scan_stop)return;jobs.swap(ini_jobs);website.swap(website_job);}
                for(auto& job:jobs){
                    auto& c=job.cmd;auto it=configs.find(c.mod);
                    if(it==configs.end())continue;
                    auto row=std::find_if(it->second.fields.begin(),it->second.fields.end(),[&](auto& x){return x.id==c.id;});
                    if(row==it->second.fields.end())continue;
                    bool allowed=false;
                    {std::scoped_lock l(mu);auto* b=f.session.state_for(c.mod,c.id);
                        allowed=started&&ini_ids.contains(c.mod)&&b&&b->pending==c.rid;}
                    ini::ApplyDiagnostic failure;
                    bool ok=allowed&&ini::apply(it->second,c.id,c.data.at("value"),job.deadline,&failure);
                    auto ack=J{{"mod_id",c.mod},{"id",c.id},{"request_id",c.rid},{"value",row->row["value"]},{"ok",ok},
                       {"reason","INI unchanged: unavailable or edited externally. Restart to reload."},
                       {"reason_ru","INI не изменён: недоступен или отредактирован извне. Перезапустите игру."}};
                    if(!ok){ack["ini_stage"]=allowed?failure.stage:"approval-invalid";ack["ini_code"]=failure.code;}
                    {std::scoped_lock l(mu);if(!started)return;ini_regs[c.mod]=it->second.registration;ini_acks.push_back(std::move(ack));}
                }
                // Approved settings take precedence over a browser launch.
                if(website)open_website_job(*website);
                if(Clock::now()>=next){
                    auto fresh=inventory(pk,root);
                    if(!scanned){
                        // First reserve capacity for explicit author declarations.
                        for(auto& entry:fresh.entries){
                            if(configs.size()>=MaxMods)break;
                            if(!entry.package||entry.disabled)continue;
                            if(auto config=ini::load(pk/entry.id))configs.emplace(entry.id,std::move(*config));
                        }
                        auto owner=ini::automatic::permission(pk);
                        // Only the startup snapshot may become editable. An
                        // external edit, changed consent or new declaration
                        // rejects Apply until the game is restarted.
                        for(auto& entry:fresh.entries){
                            if(!entry.package||entry.disabled||configs.contains(entry.id))continue;
                            auto discovered=ini::automatic::discover(pk/entry.id,owner);
                            if(!discovered.switches)continue;
                            if(discovered.editable&&configs.size()<MaxMods&&automatic_ids.size()<ini::automatic::MaxAutoMods){
                                configs.emplace(entry.id,std::move(*discovered.editable));
                                automatic_ids.insert(entry.id);
                            }
                            discovered.editable.reset(); // retain metadata only
                            automatic_found.emplace(entry.id,std::move(discovered));
                        }
                    }
                    {std::scoped_lock l(mu);if(!started)return;
                        for(auto& entry:fresh.entries){
                            if(!entry.package){ini::automatic::annotate_legacy(entry);continue;}
                            if(entry.disabled||native_ids.contains(ascii_lower(entry.id)))continue;
                            auto it=automatic_found.find(entry.id);
                            if(it!=automatic_found.end())ini::automatic::annotate(entry,it->second,automatic_ids.contains(entry.id));
                        }
                        f.inventory_cache=std::move(fresh);
                        if(!scanned){auto_ini_ids=automatic_ids;for(auto& [id,p]:configs)ini_regs.emplace(id,p.registration);ini_dirty=true;}}
                    scanned=true;next=Clock::now()+std::chrono::seconds(15);
                }
                std::unique_lock l(scan_mu);
                if(scan_cv.wait_until(l,next,[&]{return scan_stop||!ini_jobs.empty()||website_job.has_value();})&&scan_stop)return;
            }
        }catch(...){}
    }
    void notify_update(Time now){
        update_notice.gameplay_at=now;
        if(!update_notice.ready(now))return;
        update_notice.start_once();
        auto version=update_notice.pending();
        if(version==ReleaseCheckFailed){update_notice.shown=true;log("[Leonida MCM 0.1.3] Release check unavailable; no notice");return;}
        auto state=release_state(version);if(state==ReleaseState::Unknown)return;
        update_notice.shown=true;
        auto latest=release_text(version-1);
        if(state==ReleaseState::Current){log("[Leonida MCM 0.1.3] Release check: installed version is current");return;}
        auto lang=f.session.language();bool experimental=state==ReleaseState::Experimental;
        update_notice.title="Leonida MCM v"+(experimental?std::string(McmVersion):latest);
        update_notice.body=experimental?tr(lang,"Experimental version.","Экспериментальная версия."):tr(lang,"Update available on GitHub.","Вышла новая версия на GitHub.");
        log("[Leonida MCM 0.1.3] Release check: installed="+std::string(McmVersion)+" published="+latest+(experimental?" experimental":" update available")+" HUD notice queued");
    }
    void draw_update_notice(const vise_draw_api_v1& d,Time now){
        if(!update_notice.visible(now,active))return;
        // Use the existing HUD drawing callback and already-warmed MCM font sizes.
        // No title-native notice call, extra input handler, texture or network activity.
        Renderer r(d,&assets);constexpr float right=1860.f,w=480.f,h=88.f,x=right-w,y=998.f-h;
        r.rect(x,y,w,h,.07f,.06f,.09f,.89f,7.f);
        r.rect(x,y,3.f,h,.83f,.52f,.90f,1.f);
        r.txt(right-16,y+7,update_notice.title,24,1,1,1,VISE_TEXT_ALIGN_RIGHT);
        r.txt(right-16,y+35,update_notice.body,21,.93f,.86f,.96f,VISE_TEXT_ALIGN_RIGHT);
        const auto seconds=update_notice.seconds_left(now);
        auto countdown=std::string(tr(f.session.language(),"Closes in: ","До закрытия: "));
        countdown+="00:";if(seconds<10)countdown+='0';countdown+=std::to_string(seconds);
        r.txt(right-16,y+61,countdown,18,.64f,.64f,.67f,VISE_TEXT_ALIGN_RIGHT);
    }
    Time next_language_probe{};uint32_t last_game_language_hash=0;bool language_probe_failed=false;
    void observe_game_language(Time now){
        if(language_probe_failed||f.saved_language!=Language::Auto||now<next_language_probe||!h||!h->invoke_native||!h->resolve_native_name)return;
        next_language_probe=now+std::chrono::seconds(3);
        uint64_t hash=0;
        if(h->resolve_native_name(h->ctx,view("LOCALIZATION::GET_CURRENT_LANGUAGE"),&hash)!=VISE_OK||hash!=0x397CA033246E825AULL)return;
        vise_native_ctx_v1 ctx{};ctx.size=sizeof ctx;
        if(h->invoke_native(h->ctx,hash,&ctx)!=VISE_OK||ctx.return_count<1){language_probe_failed=true;log("[Leonida MCM] Automatic language detection unavailable; disabled for this session; manual language remains available",VISE_LOG_WARN);return;}
        const auto raw=static_cast<uint32_t>(ctx.returns[0]);
        if(raw==last_game_language_hash)return;
        last_game_language_hash=raw;
        auto found=game_language_from_hash(raw);
        if(!found){log("[Leonida MCM] Unrecognized game language hash "+std::to_string(raw)+"; keeping last valid locale",VISE_LOG_WARN);return;}
        detected_game_language.store(*found,std::memory_order_relaxed);
        log("[Leonida MCM] Game language detected: "+std::string(language_code(*found)));
        if(f.saved_language==Language::Auto&&*found!=pause_language)label_refresh_requested=*found;
    }
    void update(){
        std::vector<Cmd> cmds;std::optional<Language> refresh;
        {std::scoped_lock l(mu);if(!started)return;auto n=Clock::now();
            // The tested host stops game script ticks while in Pause. Release conservatively
            // if gameplay ticks return (or if host redraws Pause asynchronously).
            if(active&&n-opened>std::chrono::milliseconds(450))close(pause,false);
#if MCM_NATIVE_HOOKS_AVAILABLE
            observe_native(n);
            if(!active&&!native_active){
#else
            if(!active){
#endif
                assets.tick(n);
                // Do not invoke localization or request extra game text before
                // the title has successfully prepared our native page.
#if MCM_NATIVE_HOOKS_AVAILABLE
                if(native_ui.ready()&&native_ui.footer_supported()&&!native_blocked)observe_game_language(n);
#endif
                notify_update(n);
                recover_intents(n);
                auto nchanges=f.flush_approved();if(nchanges)log("[Leonida MCM 0.1.3] Approved changes queued: "+std::to_string(nchanges));
                if(f.approved_language)commit_language();
                if(label_refresh_requested&&pause.id&&!refreshing_pause){
                    if(*label_refresh_requested!=pause_language){refresh=*label_refresh_requested;refreshing_pause=true;}
                    label_refresh_requested.reset();
                }

            }
            for(auto& ack:ini_acks){
                auto id=str(ack,"mod_id");if(ini_ids.contains(id)){
                    const bool had_notice=f.session.restart_notice_pending();
                    f.session.receive(State,ack.dump());
                    if(!had_notice&&f.session.restart_notice_pending()){
                        f.approval_restart_prompt=false;
                        f.approval_needs_gameplay=false;
                        restart_prompt.reset(n);
                    }
                    auto diagnostic=ack["ok"]==true?std::string{}:" stage="+str(ack,"ini_stage")+
                        " code="+std::to_string(ack.value("ini_code",0UL));
                    log("[Leonida MCM 0.1.3] INI "+id+"."+str(ack,"id")+(ack["ok"]==true?" saved":" rejected")+diagnostic,ack["ok"]==true?VISE_LOG_INFO:VISE_LOG_WARN);
                }
            }
            ini_acks.clear();
            if(ini_dirty){ini_dirty=false;register_ini();}
            f.session.tick(n);cmds=f.session.take_commands();
            // Re-register in the new discovery epoch; same schema keeps row state.
            if(std::any_of(cmds.begin(),cmds.end(),[](auto& c){return c.topic==Discover;}))register_ini();
            std::erase_if(cmds,[&](const Cmd& c){
                if(c.topic!=Set||!ini_ids.contains(c.mod))return false;
                {std::scoped_lock q(scan_mu);
                    if(ini_jobs.size()<64)ini_jobs.push_back({c,Clock::now()+std::chrono::seconds(1)});
                    else f.session.delivery_failed(c);
                }
                scan_cv.notify_one();return true;
            });
            std::vector<PendingKey> rejected;
            for(auto& [key,value]:journal){
                if(recovering.contains(key)||f.approved.contains(key))continue;
                auto* b=f.session.state_for(key.first,key.second);
                if(b&&b->rejected&&!b->pending&&!b->queued)rejected.push_back(key);
            }
            for(const auto& key:rejected)retire_intent(key);
            flush_retired(n);
#if MCM_NATIVE_HOOKS_AVAILABLE
            prepare_native(n);
#endif
        }
        for(auto& c:cmds){auto p=c.data.dump();auto rc=h->emit_event(h->ctx,view(c.topic),view(p),VISE_EVENT_EMIT_DEFERRED|VISE_EVENT_EMIT_EXCLUDE_SELF);if(c.topic==Capabilities)log("[Leonida MCM 0.1.3] Keybind capability response: "+c.mod+" status="+std::to_string(rc));
            if(rc!=VISE_OK){std::scoped_lock l(mu);f.session.delivery_failed(c);if(c.topic==Set){if(!f.approved.contains({c.mod,c.id}))retire_intent({c.mod,c.id});log("[Leonida MCM 0.1.3] Setting delivery failed: "+c.mod+"."+c.id+" status="+std::to_string(rc),VISE_LOG_WARN);}}}
        if(refresh)refresh_pause_label(*refresh);
    }
    bool add_pause(Language lang,vise_handle_t& out){
        vise_pause_entry_desc_v1 d{};d.size=sizeof d;d.flags=VISE_PAUSE_ENTRY_FLAG_TOP_LEVEL;
        d.label=view(localized_name(lang));d.on_select=select;d.on_command=command;d.user=this;d.icon_kind=VISE_PAUSE_ICON_DEFAULT;
        out={};return h->register_pause_entry(h->ctx,&d,&out)==VISE_OK&&out.id!=0;
    }
    void refresh_pause_label(Language target){
        // VISE appends re-registered rows. Keep this handle alive instead of
        // ever unregistering/re-registering on a language change.
        std::scoped_lock l(mu);
        if(!refreshing_pause||active||!started){refreshing_pause=false;return;}
        pause_language=effective_language(target);refreshing_pause=false;
        log("[Leonida MCM] Pause entry position retained; screen locale "+std::string(language_code(pause_language)));
    }
    bool start(const vise_host_api_v1* host){
        if(!host||host->abi_major!=1||host->abi_minor<11||host->size<offsetof(vise_host_api_v1,return_to_pause_entry)+sizeof(host->return_to_pause_entry))return false;
        h=host;if(!h->register_hud||!h->unregister_hud||!h->register_pause_entry||!h->unregister_pause_entry||!h->set_pause_page_active||!h->return_to_pause_entry||!h->subscribe_event||!h->unsubscribe_event||!h->register_tick||!h->unregister_tick||!h->emit_event)return false;
        assets.acquire();
#if MCM_NATIVE_HOOKS_AVAILABLE
        native_hooks_ready=native_ui.install(h);
        if(native_hooks_ready){
            native_ui.on_change=[this](uint32_t m){return native_poll(m);};
#ifdef _WIN32
            native_ui.on_input=[this]{std::unique_lock l(mu,std::try_to_lock);if(l.owns_lock())native_input();};
#endif
            native_ui.on_reset=[this](const native::RegisteredRow& r,bool all){native_reset(r,all);};
            native_ui.on_action_before=[this]{return native_website_before();};
            native_ui.on_action_after=[this](native::ActionPress press){native_website_after(press);};
            next_native_prepare=Clock::now()+std::chrono::seconds(5);
        }
#endif
        assets.read_local_assets();assets.next_atlas=Clock::now()+std::chrono::seconds(5);
#ifdef _WIN32
        f.session.enable_keybinds(true);
#endif
        dir=user_settings_dir();auto [own_packages,runner]=module_roots();(void)own_packages;std::string install_key=path_text(runner);
#ifdef _WIN32
        if(install_key.empty()){HMODULE self=nullptr;wchar_t file[32768]{};
            if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&module_roots),&self)){
                auto n=GetModuleFileNameW(self,file,DWORD(std::size(file)));if(n&&n<std::size(file))install_key=path_text(std::filesystem::path(file));}}
#endif
        load_journal(pending_file(dir,install_key));auto stored=load_language(dir);f.saved_language=stored.value_or(Language::English);f.session.set_language(f.saved_language);
        log("[Leonida MCM 0.1.3] Language loaded: "+std::string(stored?language_code(*stored):(dir.empty()?"profile unavailable; en":"no valid saved file; en")));
#ifdef _WIN32
        for(auto name:{L"xinput1_4.dll",L"xinput9_1_0.dll"}){pad_lib=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(pad_lib){pad_get=reinterpret_cast<PadFn>(reinterpret_cast<void*>(GetProcAddress(pad_lib,"XInputGetState")));if(pad_get)break;FreeLibrary(pad_lib);pad_lib=nullptr;}}
#endif
        std::array<std::string_view,3> topics={Reg,Unreg,State};
        for(size_t i=0;i<3;i++)if(h->subscribe_event(h->ctx,view(topics[i]),event,this,&sub[i])!=VISE_OK){stop();return false;}
        if(h->register_tick(h->ctx,on_tick,this,&tick)!=VISE_OK||h->register_hud(h->ctx,render,this,&hud)!=VISE_OK){stop();return false;}
        pause_language=effective_language(f.session.language());if(!add_pause(pause_language,pause)){stop();return false;}
        {std::scoped_lock l(mu);started=true;}
        {std::scoped_lock l(scan_mu);scan_stop=false;}
        scan_worker=std::thread([this]{scan_loop();});
        log("[Leonida MCM 0.1.3] Own screen ready; scrollable tabs; inventory worker; native pause bridge");
#if MCM_NATIVE_HOOKS_AVAILABLE
        log(native_hooks_ready?"[Leonida MCM] Native hooks installed; single MCM entry with compatibility fallback":"[Leonida MCM] Native hooks unavailable; single MCM entry uses compatibility fallback",native_hooks_ready?VISE_LOG_INFO:VISE_LOG_WARN);
#endif
        return true;
    }
    void stop(){
        {std::scoped_lock l(mu);started=false;active=false;compat_website_shown.reset();next_website={};update_notice.reset();ini_ids.clear();ini_regs.clear();ini_acks.clear();native_ids.clear();auto_ini_ids.clear();}
        {std::scoped_lock l(scan_mu);scan_stop=true;ini_jobs.clear();website_job.reset();}scan_cv.notify_all();if(scan_worker.joinable())scan_worker.join();
        if(h){if(pause.id){h->set_pause_page_active(h->ctx,pause,0);h->unregister_pause_entry(h->ctx,pause);}if(hud.id)h->unregister_hud(h->ctx,hud);if(tick.id)h->unregister_tick(h->ctx,tick);for(auto s:sub)if(s.id)h->unsubscribe_event(h->ctx,s);}
#ifdef _WIN32
        if(pad_lib){FreeLibrary(pad_lib);pad_lib=nullptr;pad_get=nullptr;}
#endif
#if MCM_NATIVE_HOOKS_AVAILABLE
        if(native_capture_alert)finish_native_capture(Clock::now(),false);
        // Unregister outside the actual VISE callback before destroying pages
        // or releasing the GameUI table. Retain the last ID even if a page was
        // already destroyed; VISE must drain any captured callback.
        const bool drained=native_unwatch();
        native_ui.stop();native_alternate.clear();native_active=false;native_hooks_ready=false;
        if(!drained&&!native_unwatch())log("[Leonida MCM] Native close callback shutdown refused",VISE_LOG_WARN);
#endif
        assets.release();pause=hud=tick=key={};sub={};h=nullptr;
    }
};
}
#ifndef MCM_PAUSE_TEST
VISE_PLUGIN_ENTRY(const vise_host_api_v1*h,vise_plugin_info_v1*info){
    if(!h||!info||h->abi_major!=1)return VISE_ERR_ABI_MISMATCH;
    *info={};info->size=sizeof *info;info->abi_major=1;info->abi_minor=11;info->name=mcm::view("Leonida MCM");info->version=mcm::view(mcm::McmVersion);info->author=mcm::view("Leonida MCM Contributors");
    try{if(mcm::Adapter::inst().start(h))return VISE_OK;mcm::Adapter::inst().stop();return VISE_ERR_UNAVAILABLE;}catch(...){mcm::Adapter::inst().stop();return VISE_ERR_INTERNAL;}
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){try{mcm::Adapter::inst().stop();}catch(...){}}
#endif
