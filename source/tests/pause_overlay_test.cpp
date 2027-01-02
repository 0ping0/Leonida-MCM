#define MCM_PAUSE_TEST
#include "../pause_overlay.cpp"
#include <cassert>
#include <iostream>
using namespace mcm;
static int draws=0,returns=0,owns=0,clips=0,adds=0,removes=0;
static bool fail_ru=false, fail_remove=false;static std::string last_label;
static void VISE_CALL pushclip(void*,float,float,float w,float h){assert(w>0&&h>0);++clips;}
static void VISE_CALL popclip(void*){assert(clips>0);--clips;}
static vise_status_t VISE_CALL register_row(void*,const vise_pause_entry_desc_v1*d,vise_handle_t*out){
    last_label=std::string(d->label.data,d->label.len);++adds;
    if(fail_ru&&last_label.find("Леонида")!=std::string::npos)return VISE_ERR_UNAVAILABLE;
    *out={uint32_t(10+adds),1};return VISE_OK;
}
static vise_status_t VISE_CALL unregister_row(void*,vise_handle_t h){assert(h.id);++removes;return fail_remove?VISE_ERR_UNAVAILABLE:VISE_OK;}

static vise_status_t VISE_CALL own(void*,vise_handle_t,int32_t state){owns=state;return VISE_OK;}
static vise_status_t VISE_CALL back(void*,vise_handle_t){++returns;owns=0;return VISE_OK;}
struct DrawRect {float x,y,w,h,r,g,b,a,radius;};
static std::vector<DrawRect> control_draws;
static bool capture_controls=false;
static bool capture_text=false;static std::vector<std::string> drawn_text;
struct DrawText {float x,y,size;std::string value;float r,g,b;};
static std::vector<DrawText> control_texts;
static void VISE_CALL rect(void*,float x,float y,float w,float h,float r,float g,float b,float a,float radius){
    ++draws;if(capture_controls)control_draws.push_back({x,y,w,h,r,g,b,a,radius});
}
static void VISE_CALL txt(void*,float x,float y,vise_str_view_t t,float scale,float r,float g,float b,float,int32_t){
    ++draws;if(capture_text)drawn_text.emplace_back(t.data,t.len);
    if(capture_controls)control_texts.push_back({x,y,scale*22.f,std::string(t.data,t.len),r,g,b});
}
static uint32_t next_canvas=100;static int uploaded=0,local_draws=0,destroyed=0;
static std::map<uint32_t,std::pair<uint32_t,uint32_t>> canvas_sizes;
static uint32_t VISE_CALL make_canvas(void*,uint32_t w,uint32_t h){assert(w&&h);auto id=++next_canvas;canvas_sizes[id]={w,h};return id;}
static int32_t VISE_CALL upload_canvas(void*,uint32_t id,const uint8_t* data,size_t n,uint32_t stride){
    auto [w,h]=canvas_sizes.at(id);assert(data&&n==size_t(w)*h*4&&stride==w*4);++uploaded;return 1;
}
static int32_t VISE_CALL paint_canvas(void*,uint32_t id,float,float,float w,float h,float,float,float,float a){
    assert(canvas_sizes.contains(id)&&w>0&&h>0&&a>=0&&a<=1);++local_draws;return 1;
}
static void VISE_CALL destroy_canvas(void*,uint32_t id){assert(canvas_sizes.erase(id)==1);++destroyed;}

static int atlas_draw_calls=0;
static int VISE_CALL game_glyph(void*,float,float,float w,float h,float u0,float v0,float u1,float v1,float,float,float,float){assert(w>0&&h>0&&u0>=0&&v0>=0&&u1<=1&&v1<=1);++atlas_draw_calls;return 1;}
int main(int argc,char** argv){
    // Native glyph rendering uses only validated atlas bounds and full-string
    // coverage. Incomplete Russian coverage falls back as an entire line.
    const vise_gameui_glyph glyphs[]={{32,0,0,0,0,0,8},{65,1,1,12,22,0,13},{66,15,1,12,22,0,13}};
    vise_gameui_atlas_font font{"plain",30,34,27,7,2,6,20,3,glyphs};
    vise_gameui_atlas atlas{};atlas.width=128;atlas.height=128;atlas.font_count=1;atlas.fonts=&font;
    VisualAssets real_font;real_font.atlas=&atlas;real_font.bridge.size=sizeof(real_font.bridge);real_font.bridge.draw_game_atlas=game_glyph;
    auto line=real_font.game_line("A B",30,0);assert(line&&line->count==3&&line->width==34);assert(!real_font.game_line("А",30,0));
    assert(real_font.text("A B",30,10,10,1,1,1,VISE_TEXT_ALIGN_LEFT,1,0)&&atlas_draw_calls==2);
    auto selected_mask=selected_row_mask();assert(selected_mask.size()==row_mask_w*row_mask_h*4);
    auto row_alpha=[&](unsigned x,unsigned y){return selected_mask[(y*row_mask_w+x)*4+3];};
    assert(row_alpha(10,30)>row_alpha(240,30)&&row_alpha(240,30)>row_alpha(470,30));
    assert(row_alpha(280,5)>row_alpha(280,58));
    Adapter reset_dialog;reset_dialog.f.tab=0;reset_dialog.f.session.set_language(Language::Russian);reset_dialog.f.saved_language=Language::Russian;
    auto prompt_now=Clock::now();reset_dialog.request_group_reset(prompt_now);assert(reset_dialog.f.group_reset_prompt);
    reset_dialog.resolve_group_reset(false);assert(!reset_dialog.f.group_reset_prompt&&reset_dialog.f.session.language()==Language::Russian);
    reset_dialog.request_group_reset(prompt_now);assert(reset_dialog.f.group_reset_prompt);reset_dialog.f.tab=1;
    reset_dialog.resolve_group_reset(true);assert(reset_dialog.f.session.language()==Language::Russian); // target changed: no write
    Front transition;transition.session.set_language(Language::Russian);Motion transition_motion;
    transition_motion.frame(0,0,prompt_now);transition_motion.y=32;transition_motion.capture_old(transition);transition.navigate(Nav::NextTab);
    transition_motion.frame(1,0,prompt_now+std::chrono::milliseconds(20));assert(transition_motion.outgoing&&transition_motion.outgoing->tab==0&&transition_motion.outgoing_scroll==32);

    assert(release_version("v0.1.2")==ReleaseVersion({0,1,2}));
    for(auto invalid:{"v0.01.2","v0.1.2-rc.1","0.1","1.0.0.0","1..0","-1.0.0","1000000.1.0","V1.0.0","0.1.2+build"})assert(!release_version(invalid));
    auto response=[](std::string tag,bool draft=false,bool pre=false){return J{{"tag_name",tag},{"draft",draft},{"prerelease",pre}}.dump();};
    assert(!published_release(response("v1.0.0",true))&&!published_release(response("v1.0.0",false,true)));
    assert(!published_release("{}")&&!published_release("not JSON")&&!published_release(std::string(256*1024+1,'x')));
    assert(published_release(response("v0.1.10"))==ReleaseVersion({0,1,10}));
    auto encode=[](ReleaseVersion v){return pack_release(v)+1;};
    assert(release_state(0)==ReleaseState::Unknown);
    assert(release_state(encode({0,0,0}))==ReleaseState::Experimental);
    assert(release_state(encode({0,1,1}))==ReleaseState::Experimental);
    assert(release_state(encode({0,1,2}))==ReleaseState::Experimental);
    assert(release_state(encode({0,1,3}))==ReleaseState::Current);
    assert(release_state(encode({0,1,10}))==ReleaseState::UpdateAvailable);
    assert(release_state(encode({1,0,0}))==ReleaseState::UpdateAvailable);
    assert(release_text(pack_release({999999,100,2}))=="999999.100.2");
    auto nt=Clock::now();
    auto check=[&](uint64_t value,Language language,std::string_view title,std::string_view body){
        Adapter notice;notice.update_notice.result=std::make_shared<std::atomic<uint64_t>>(value);notice.update_notice.started=true;notice.f.session.set_language(language);
        vise_draw_api_v1 hud_draw{};hud_draw.size=sizeof hud_draw;hud_draw.viewport_width=1920;hud_draw.viewport_height=1080;hud_draw.draw_rect=rect;hud_draw.draw_text=txt;
        for(int sec=0;sec<8;++sec)notice.notify_update(nt+std::chrono::seconds(sec));assert(notice.update_notice.title.empty());
        notice.notify_update(nt+std::chrono::seconds(8));assert(notice.update_notice.title==title&&notice.update_notice.body==body);
        drawn_text.clear();capture_text=true;notice.active=true;notice.draw_update_notice(hud_draw,nt+std::chrono::seconds(8));assert(drawn_text.empty());notice.active=false;
        control_draws.clear();control_texts.clear();capture_controls=true;
        notice.draw_update_notice(hud_draw,nt+std::chrono::seconds(8));capture_controls=capture_text=false;
        if(title.empty())assert(drawn_text.empty());else {
            auto prefix=std::string(tr(language,"Closes in: ","До закрытия: "));
            assert(drawn_text.size()==3&&drawn_text[0]==title&&drawn_text[1]==body&&drawn_text[2]==prefix+"00:12");
            assert(control_draws.size()==2&&control_draws[0].w==480.f&&control_draws[0].h==88.f);
            assert(control_texts.size()==3&&control_texts[2].size<control_texts[1].size&&control_texts[2].size<control_texts[0].size);
            assert(control_texts[2].y>control_texts[1].y&&control_texts[2].y+control_texts[2].size<control_draws[0].y+control_draws[0].h);
            assert(control_texts[2].r==control_texts[2].g&&control_texts[2].r<.7f&&control_texts[2].b<.7f);
            notice.notify_update(nt+std::chrono::seconds(9));
            drawn_text.clear();capture_text=true;notice.draw_update_notice(hud_draw,nt+std::chrono::seconds(9));capture_text=false;
            assert(drawn_text.size()==3&&drawn_text[2]==prefix+"00:11");
            notice.notify_update(nt+std::chrono::seconds(19));
            drawn_text.clear();capture_text=true;notice.draw_update_notice(hud_draw,nt+std::chrono::seconds(19)+std::chrono::milliseconds(999));capture_text=false;
            assert(drawn_text.size()==3&&drawn_text[2]==prefix+"00:01");
        }
        notice.notify_update(nt+std::chrono::seconds(20));drawn_text.clear();capture_text=true;notice.draw_update_notice(hud_draw,nt+std::chrono::seconds(20));capture_text=false;assert(drawn_text.empty());
        notice.update_notice.reset();assert(!notice.update_notice.pending());
    };
    check(encode({0,2,0}),Language::English,"Leonida MCM v0.2.0","Update available on GitHub.");
    check(encode({0,1,1}),Language::Russian,"Leonida MCM v0.1.3","Экспериментальная версия.");
    check(encode({0,1,1}),Language::English,"Leonida MCM v0.1.3","Experimental version.");
    check(encode({0,1,3}),Language::Russian,"","");check(0,Language::Russian,"","");check(ReleaseCheckFailed,Language::Russian,"","");
    for(int i=2;i<LanguageCount-1;++i)assert(tr(Language(i),"Closes in: ","До закрытия: ")!="Closes in: ");
    UpdateNotice gap;assert(!gap.ready(nt));assert(!gap.ready(nt+std::chrono::seconds(10))); // loading or paused: reset timer
    assert(keybind_name(0x361,Language::English)=="Ctrl+Shift+Num 1");
    assert(keybind_name(0x175,Language::Russian)=="Ctrl+F6");
    assert(keybind_code(0)&&keybind_code(0x41)&&!keybind_code(0x1b)&&!keybind_code(0x2e)&&!keybind_code(0x400));
    J schema={{"mod_id","keys"},{"title","Key test"},{"version","1"},{"settings",J::array({
        J{{"id","hotkey"},{"label","Hotkey"},{"kind","keybind"},{"value",0},{"default",0}},
        J{{"id","enabled"},{"label","Enabled"},{"kind","bool"},{"value",false},{"default",false}}
    })}};
    // Legacy hosts do not advertise or accept the new kind.
    Session legacy;legacy.tick(Clock::now());assert(legacy.take_commands()[0].data.empty());
    legacy.receive(Reg,schema.dump());assert(legacy.registered().empty());
    // Reproduce the live startup race: initial discovery goes out before a
    // Luau adapter has loaded. It registers a compatible preset and requests
    // capability explicitly. Its targeted response must leave on the next
    // tick, not wait for the 30s discovery cycle.
    auto fallback=schema;fallback["request_keybind"]=true;
    fallback["settings"][0]["kind"]="list";fallback["settings"][0]["options"]=J::array({"Disabled","Preset"});
    Session late;late.enable_keybinds();auto startup=Clock::now();
    late.tick(startup);auto missed=late.take_commands();assert(missed.size()==1&&missed[0].topic==Discover);
    late.receive(Reg,fallback.dump());late.receive(Reg,fallback.dump());
    late.tick(startup+std::chrono::milliseconds(32));auto cap=late.take_commands();
    assert(cap.size()==1&&cap[0].topic==Capabilities&&cap[0].data["mod_id"]=="keys"&&cap[0].data["keybind"]==true);
    late.receive(Reg,schema.dump());assert(late.registered().at("keys").settings[0].kind==Kind::Keybind);
    late.tick(startup+std::chrono::milliseconds(64));assert(late.take_commands().empty());
    // Simultaneous initial discovery & late-capability response both survive
    // command deduplication (non-request commands are not all discoveries).
    Session together;together.enable_keybinds();together.receive(Reg,fallback.dump());together.tick(startup);
    auto both=together.take_commands();assert(both.size()==2&&both[0].topic==Discover&&both[1].topic==Capabilities);
    // Older builds retain the preset and do not send an unsupported capability.
    legacy.receive(Reg,fallback.dump());legacy.tick(startup);assert(legacy.take_commands().empty());
    assert(legacy.registered().at("keys").settings[0].kind==Kind::List);

    Front kb;kb.session.enable_keybinds();auto ktime=Clock::now();kb.session.tick(ktime);
    auto discovery=kb.session.take_commands();assert(discovery.size()==1&&discovery[0].data["keybind"]==true);
    kb.session.receive(Reg,schema.dump());kb.tab=2;kb.focus=0;kb.normalize();
    assert(kb.can_keybind()&&!kb.can_toggle());
    assert(kb.begin_capture(ktime));
    // The opening key is still held; do not capture it.
    kb.capture_input(KeyInput{0x0d},ktime);assert(kb.capture.phase==CapturePhase::WaitNeutral);
    KeyInput neutral;neutral.neutral=true;
    kb.capture_input(neutral,ktime);assert(kb.capture.phase==CapturePhase::Listening);
    KeyInput multi_key;multi_key.key=0x41;multi_key.blocked=true;
    kb.capture_input(multi_key,ktime);assert(kb.capture.phase==CapturePhase::WaitNeutral&&!kb.dirty());
    kb.capture_input(neutral,ktime);kb.capture_input(KeyInput{0x58,0x100},ktime);
    assert(kb.capture.phase==CapturePhase::Drain&&kb.dirty()&&kb.approved.empty());
    auto& km=kb.session.registered().at("keys");assert(kb.current(km,km.settings[0])==0x158);
    kb.capture_input(KeyInput{0x58,0x100},ktime);assert(kb.capture.active());
    kb.capture_input(neutral,ktime);assert(!kb.capture.active());
    assert(kb.session.take_commands().empty());kb.navigate(Nav::More);
    assert(kb.current(km,km.settings[0])==0x158); // arrows do not cycle a binding
    assert(kb.approve()==1&&kb.flush_approved()==1);
    auto keycmd=kb.session.take_commands();assert(keycmd.size()==1&&keycmd[0].data["value"]==0x158);
    auto keyack=keycmd[0].data;keyack["ok"]=true;kb.session.receive(State,keyack.dump());kb.session.tick(ktime);kb.session.take_commands();
    assert(kb.begin_capture(ktime));kb.capture_input(neutral,ktime);
    KeyInput cancel;cancel.cancel=true;kb.capture_input(cancel,ktime);kb.capture_input(neutral,ktime);
    assert(!kb.capture.active()&&!kb.dirty()&&kb.current(km,km.settings[0])==0x158);
    assert(kb.begin_capture(ktime));kb.capture_input(neutral,ktime);
    KeyInput clear;clear.clear=true;kb.capture_input(clear,ktime);kb.capture_input(neutral,ktime);
    assert(kb.dirty()&&kb.current(km,km.settings[0])==0);kb.discard();assert(!kb.dirty()&&kb.current(km,km.settings[0])==0x158);
    assert(kb.begin_capture(ktime));kb.capture_input(neutral,ktime);
    kb.capture_input(KeyInput{0x41},ktime+std::chrono::seconds(21));
    kb.capture_input(neutral,ktime+std::chrono::seconds(21));assert(!kb.dirty()&&!kb.capture.active());
    assert(kb.begin_capture(ktime));kb.capture_input(neutral,ktime);kb.focus=1;
    kb.capture_input(KeyInput{0x41},ktime);kb.capture_input(neutral,ktime);assert(!kb.dirty());
    auto invalid_key=schema;invalid_key["settings"][0]["value"]=0x400;assert(!decode_mod(invalid_key));
    invalid_key=schema;invalid_key["settings"][0]["default"]=0x2e;assert(!decode_mod(invalid_key));
    auto label=condensed_alias("ЛЕОНИДА MCM Ёж Я…");
    assert(label&&label->find(" MCM ")!=std::string::npos);
    assert(*condensed_alias("А")=="\xc2\xa1"&&*condensed_alias("Ё")=="\xc3\x81");
    assert(*condensed_alias("а")=="\xc3\x82"&&*condensed_alias("ё")=="\xc3\xa2");
    assert(*condensed_alias("…")=="\xc3\xa3"&&*condensed_alias("Example Mod")=="Example Mod");
    assert(!condensed_alias("é")&&!condensed_alias("中文"));
    assert(!condensed_alias("—")&&*condensed_alias("—",true)=="\xc3\xa4");
    assert(*condensed_alias("«»",true)=="\xc3\xa6\xc3\xa7");
    VisualAssets art;
    vise_draw_api_v1 art_draw{};art_draw.size=sizeof art_draw;art_draw.create_canvas=make_canvas;art_draw.update_canvas=upload_canvas;art_draw.draw_canvas=paint_canvas;art_draw.destroy_canvas=destroy_canvas;
    art.bridge.size=sizeof art.bridge;art.bridge.destroy_canvas=destroy_canvas;
    // No assets installed: no allocations. Then a fully populated local pack
    // uses exactly four canvases, uploads once, tints, and releases on unload.
    art.prepare_local(art_draw);assert(uploaded==0&&canvas_sizes.empty());
    art.local_attempted=false;
    for(auto& image:art.local_art)image.pixels.resize(size_t(image.w)*image.h*4,255);
    art.prepare_local(art_draw);art.prepare_local(art_draw);
    assert(uploaded==4&&canvas_sizes.size()==4);
    assert(art.local(art_draw,LocalArt::Nub,20,20,5,19,1,.5f,.7f,1)&&local_draws==1);
    art.release();assert(destroyed==4&&canvas_sizes.empty());

    auto mask=tab_mask(false),active_mask=tab_mask(true);
    auto alpha=[](auto& data,unsigned x,unsigned y){return data[(y*tab_mask_w+x)*4+3];};
    assert(alpha(mask,0,0)==0&&alpha(active_mask,0,0)==0);
    for(unsigned y=10;y<60;++y){assert(alpha(mask,128,y)==26);assert(alpha(active_mask,128,y)==247);}
    assert(alpha(mask,128,1)>alpha(mask,128,20)); // outline, no striped middle

    for(size_t n=1;n<=18;++n){
        std::vector<float> widths;for(size_t i=0;i<n;++i)widths.push_back(float(190+((i*37)%175)));
        for(size_t i=0;i<n;++i){auto w=tab_window(widths,i,900);assert(w.first<=i&&i<w.last&&w.last<=n);
            float total=0;for(size_t j=w.first;j<w.last;++j)total+=widths[j];assert(total<=900);}
    }
    Front f;f.session.tick(Clock::now());f.session.take_commands();
    for(int i=0;i<12;++i){
        std::string id="mod"+std::to_string(10+i);
        J schema={{"mod_id",id},{"title",id},{"version","1.0"},{"settings",J::array({
            J{{"id","enabled"},{"label","Enabled"},{"kind","bool"},{"value",false},{"default",false}},
            J{{"id","amount"},{"label","Amount"},{"kind","int"},{"min",0},{"max",10},{"step",3},{"value",10},{"default",0}},
            J{{"id","fraction"},{"label","Fraction"},{"kind","float"},{"min",0.0},{"max",1.0},{"step",0.25},{"value",0.5},{"default",0.0}},
            J{{"id","theme"},{"label","Theme"},{"kind","list"},{"options",{"A","B"}},{"value",0},{"default",0}}
        })}};
        assert(f.session.receive(Reg,schema.dump()));
    }
    // Multi-mod transaction: only explicitly approved final values are sent;
    // unapproved later edits disappear on Back, and no-op approval cancels old queued values.
    assert(f.session.select_page("mod10"));auto& m10=f.session.registered().at("mod10");auto& a10=m10.settings[0];f.stage(m10,a10,true);
    assert(f.session.select_page("mod11"));auto& m11=f.session.registered().at("mod11");auto& a11=m11.settings[0];f.stage(m11,a11,true);
    assert(f.approve()==2&&f.session.take_commands().empty());
    f.stage(m11,a11,false);f.discard();assert(f.current(m11,a11)==true);
    f.stage(m11,a11,false);assert(f.approve()==1); // approved back to original: cancel queued change
    assert(f.flush_approved()==1);auto multi=f.session.take_commands();assert(multi.size()==1&&multi[0].mod=="mod10");
    auto multi_ack=multi[0].data;multi_ack["ok"]=true;f.session.receive(State,multi_ack.dump());f.session.tick(Clock::now());f.session.take_commands();
    auto begin=Clock::now();assert(hold_progress(begin,begin)==0.f&&hold_progress(begin,begin+std::chrono::milliseconds(350))==.5f&&hold_progress(begin,begin+std::chrono::milliseconds(700))==1.f);
    assert(caps("Настройки меню")==std::string("НАСТРОЙКИ МЕНЮ"));
    f.tab=2;f.focus=0;f.normalize();assert(f.session.selected_page()=="mod10");
    auto& reset_mod=f.session.registered().at("mod10");auto& reset_s=reset_mod.settings[0];
    assert(reset_s.value==true);f.stage(reset_mod,reset_s,false);
    assert(f.changed(reset_mod,reset_s)&&f.can_reset(false)&&f.can_reset(true));
    // Other mod draft must survive and must not be approved by Default.
    f.session.select_page("mod11");f.stage(m11,a11,true);f.session.select_page("mod10");
    assert(f.reset_approved(false)==1&&!f.can_reset(false)&&f.dirty());
    assert(f.pending(reset_mod,reset_s)&&f.current(reset_mod,reset_s)==false);
    assert(f.flush_approved()==1);auto only=f.session.take_commands();assert(only.size()==1&&only[0].mod=="mod10"&&only[0].data["value"]==false);
    auto reset_ack=only[0].data;reset_ack["ok"]=true;f.session.receive(State,reset_ack.dump());f.session.tick(Clock::now());f.session.take_commands();
    f.discard();assert(!f.dirty());f.tab=0;f.focus=0;f.normalize();
    assert(f.pages().size()==12);for(int i=0;i<13;++i)f.navigate(Nav::NextTab);
    assert(f.tab==13&&f.session.selected_page()=="mod21");
    auto& m=f.session.registered().at("mod21");auto& enabled=m.settings[0];
    assert(f.can_toggle()&&f.toggle_focused());assert(f.changed(m,enabled)&&f.current(m,enabled)==true);
    assert(f.session.take_commands().empty());f.navigate(Nav::Less);
    assert(!f.changed(m,enabled)&&f.drafts.empty()&&f.flush_approved()==0&&f.session.take_commands().empty());
    f.navigate(Nav::More);f.navigate(Nav::ResetOne);
    assert(!f.changed(m,enabled)&&f.drafts.empty());
    f.navigate(Nav::More);f.discard();assert(!f.dirty()&&f.current(m,enabled)==false&&f.flush_approved()==0);
    f.navigate(Nav::More);assert(f.approve()==1&&!f.dirty()&&f.pending(m,enabled)&&!f.changed(m,enabled));
    assert(f.session.take_commands().empty());f.navigate(Nav::Less);assert(f.changed(m,enabled));f.discard();assert(f.current(m,enabled)==true);
    assert(f.flush_approved()==1);
    auto c=f.session.take_commands();assert(c.size()==1&&c[0].mod=="mod21"&&c[0].data["value"]==true);
    auto ack=c[0].data;ack["ok"]=true;assert(f.session.receive(State,ack.dump()));
    f.session.tick(Clock::now());f.session.take_commands();
    f.navigate(Nav::Down);f.navigate(Nav::Less);assert(f.approve()==1&&f.flush_approved()==1);c=f.session.take_commands();
    assert(c.size()==1&&c[0].data["value"]==9);ack=c[0].data;ack["ok"]=true;f.session.receive(State,ack.dump());f.session.tick(Clock::now());f.session.take_commands();
    f.navigate(Nav::ResetMod);assert(f.flush_approved()>0);c=f.session.take_commands();assert(!c.empty());for(auto& x:c)assert(x.mod=="mod21");
    f.navigate(Nav::NextTab);assert(f.tab==0);f.navigate(Nav::More);assert(f.session.language()==Language::Russian&&f.language_dirty);f.discard();assert(f.session.language()==Language::English);f.navigate(Nav::More);assert(f.approve()==1);f.discard();assert(f.session.language()==Language::Russian);
    f.navigate(Nav::NextTab);f.inventory_cache.entries.push_back({"x","Example","1.0","packages/x"});assert(f.count()==1);
    vise_draw_api_v1 d{};d.size=sizeof d;d.viewport_width=1920;d.viewport_height=1080;d.draw_rect=rect;d.draw_text=txt;Renderer(d).draw(f);assert(draws>0);
    for(size_t i=0;i<14;++i){Renderer(d).draw(f);f.navigate(Nav::NextTab);}
    capture_controls=true;Renderer controls_renderer(d);
    controls_renderer.slider(200,100,0);assert(control_draws.size()==4); // no zero-width pink fill
    assert(control_draws[0].w==181&&control_draws[0].h==13&&control_draws[2].x==200);
    control_draws.clear();controls_renderer.slider(200,100,1);
    assert(control_draws.size()==5&&control_draws[2].w==178&&control_draws[3].x==376);
    control_draws.clear();controls_renderer.toggle(400,100,0,true);
    assert(control_draws.size()==4&&control_draws[0].w==62&&control_draws[0].h==28);
    float off_x=control_draws[3].x;control_draws.clear();
    controls_renderer.toggle(400,100,.5f,true);float mid_x=control_draws[3].x;control_draws.clear();
    controls_renderer.toggle(400,100,1,true);float on_x=control_draws[3].x;
    assert(off_x<mid_x&&mid_x<on_x&&control_draws[3].w==19);
    assert(control_draws[0].r==37.f/255&&control_draws[1].r==253.f/255);
    capture_controls=false;control_draws.clear();
    auto st=Clock::now();XGesture x;
    assert(x.sample(true,st,"mod:bool")==XAction::None);
    assert(x.sample(false,st+std::chrono::milliseconds(125),"mod:bool")==XAction::ApplyTap);
    assert(x.sample(true,st,"mod:bool")==XAction::None);
    assert(x.sample(true,st+std::chrono::milliseconds(350),"mod:bool")==XAction::None&&x.progress(st+std::chrono::milliseconds(350))==.5f);
    assert(x.sample(true,st+std::chrono::milliseconds(700),"mod:bool")==XAction::ResetHold);
    assert(x.sample(false,st+std::chrono::milliseconds(900),"mod:bool")==XAction::None);
    assert(x.sample(true,st,"mod:bool")==XAction::None);
    assert(x.sample(false,st+std::chrono::milliseconds(900),"mod:bool")==XAction::ResetHold);
    assert(x.sample(true,st,"mod:bool")==XAction::None);
    assert(x.sample(false,st+std::chrono::milliseconds(100),"mod:other")==XAction::None);
    assert(visible_target(0,700,765,1400,600,30)==195);
    assert(visible_target(195,0,65,1400,600,30)==0);
    assert(ease_step(0,200,.033f)>0&&ease_step(0,200,.033f)<200);
    ControlSlide smooth;assert(smooth.sample(0.f,.016f)==0.f);
    auto first=smooth.sample(1.f,.016f);assert(first>0&&first<1);
    auto second=smooth.sample(1.f,.016f);assert(second>first&&second<1);
    auto reversed=smooth.sample(0.f,.016f);assert(reversed<second&&reversed>0);
    for(int i=0;i<60;++i)smooth.sample(0.f,.016f);
    assert(smooth.shown==0.f);
    ControlSlide invalid;assert(invalid.sample(NAN,.02f)==0.f&&invalid.sample(2.f,.02f)>0.f);
    Motion controls;controls.bind_controls("mode",1);assert(controls.control(0,0)==0);
    assert(controls.control(0,1)<1);assert(controls.control(1,1)==1);
    controls.choice_lines[0]=2;controls.bind_controls("mode",2);assert(controls.control(0,1)==1&&controls.choice_lines[0]==0);
    controls.bind_layout(Language::English,1,1);controls.choice_lines[0]=2;
    controls.bind_layout(Language::English,1,1);assert(controls.choice_lines[0]==2);
    controls.bind_layout(Language::Russian,1,1);assert(controls.choice_lines[0]==0);
    controls.frame(0,0,st);assert(controls.control(0,0)==0);
    controls.frame(1,0,st+std::chrono::milliseconds(16));assert(controls.control(0,1)==1);
    Motion motion;motion.frame(0,0,st);assert(motion.fade(motion.page_start,.20f)==0);
    motion.frame(0,0,st+std::chrono::milliseconds(200));assert(motion.fade(motion.page_start,.20f)==1);
    motion.frame(1,0,st+std::chrono::milliseconds(201));assert(motion.changed&&motion.y==0);
    for(size_t i=0;i<14;++i){Renderer(d,nullptr,&motion).draw(f);f.navigate(Nav::NextTab);}
    BackGesture bg;auto now=Clock::now();
    bg.observe(true,now);bg.observe(false,now+std::chrono::milliseconds(30));assert(!bg.ready(now+std::chrono::milliseconds(200)));
    bg.observe(true,now+std::chrono::milliseconds(210));bg.route(now+std::chrono::milliseconds(215));
    bg.observe(false,now+std::chrono::milliseconds(235));assert(!bg.ready(now+std::chrono::milliseconds(300)));
    assert(bg.ready(now+std::chrono::milliseconds(325))); // 25 ms tap
    bg.reset();bg.observe(false,now);bg.observe(true,now+std::chrono::milliseconds(5));assert(!bg.ready(now+std::chrono::seconds(2)));
    bg.observe(false,now+std::chrono::seconds(2));assert(bg.ready(now+std::chrono::milliseconds(2090)));
    // A restart is a preference-level property, not an instruction to run
    // anything. Old rows default to false, malformed declarations fail closed.
    auto restart_schema=schema;restart_schema["mod_id"]="restart";restart_schema["settings"].erase(restart_schema["settings"].begin());
    restart_schema["settings"][0]["requires_restart"]=true;
    auto decoded=decode_mod(restart_schema);assert(decoded&&decoded->settings[0].requires_restart);
    auto malformed=restart_schema;malformed["settings"][0]["requires_restart"]="yes";assert(!decode_mod(malformed));
    auto legacy_restart=restart_schema;legacy_restart["settings"][0].erase("requires_restart");assert(!decode_mod(legacy_restart)->settings[0].requires_restart);
    Front rf;rf.session.receive(Reg,restart_schema.dump());rf.tab=2;rf.normalize();
    auto& rm=rf.session.registered().at("restart");auto& rs=rm.settings[0];
    rf.stage(rm,rs,true);assert(!rf.session.restart_notice_pending());rf.discard();
    rf.stage(rm,rs,true);assert(rf.approve()==1&&!rf.session.restart_notice_pending());
    assert(rf.flush_approved()==1&&!rf.session.restart_notice_pending());
    auto rc=rf.session.take_commands();assert(rc.size()==1);
    auto wrong=rc[0].data;wrong["ok"]=true;wrong["request_id"]=wrong["request_id"].get<uint64_t>()+1;
    rf.session.receive(State,wrong.dump());assert(!rf.session.restart_notice_pending());
    auto fail=rc[0].data;fail["ok"]=false;fail["value"]=false;
    rf.session.receive(State,fail.dump());assert(!rf.session.restart_notice_pending());rf.session.tick(Clock::now());rf.session.take_commands();
    rf.stage(rm,rs,true);rf.approve();rf.flush_approved();rc=rf.session.take_commands();assert(rc.size()==1);
    auto same=rc[0].data;same["ok"]=true;same["value"]=false;
    rf.session.receive(State,same.dump());assert(!rf.session.restart_notice_pending());rf.session.tick(Clock::now());rf.session.take_commands();
    // Even an unsolicited changed value is not a successful user's request.
    auto ext=same;ext.erase("request_id");ext["value"]=true;rf.session.receive(State,ext.dump());assert(!rf.session.restart_notice_pending());
    rf.stage(rm,rs,false);rf.approve();rf.flush_approved();rc=rf.session.take_commands();assert(rc.size()==1);
    auto confirmed=rc[0].data;confirmed["ok"]=true;rf.session.receive(State,confirmed.dump());assert(rf.session.restart_notice_pending());
    capture_text=true;drawn_text.clear();Renderer(d).draw(rf);
    assert(std::find(drawn_text.begin(),drawn_text.end(),"RESTART REQUIRED")!=drawn_text.end());
    rf.session.set_language(Language::Russian);drawn_text.clear();Renderer(d).draw(rf);
    assert(std::find(drawn_text.begin(),drawn_text.end(),"ТРЕБУЕТСЯ ПЕРЕЗАПУСК")!=drawn_text.end());
    capture_text=false;drawn_text.clear();rf.session.dismiss_restart_notice();assert(!rf.session.restart_notice_pending());
    rf.session.receive(State,confirmed.dump());assert(!rf.session.restart_notice_pending()); // replay
    rf.session.tick(Clock::now());rf.session.take_commands();
    rf.stage(rm,rs,true);rf.approve();rf.flush_approved();rc=rf.session.take_commands();assert(rc.size()==1);
    auto new_ack=rc[0].data;new_ack["ok"]=true;rf.session.receive(State,new_ack.dump());assert(rf.session.restart_notice_pending());
    rf.session.dismiss_restart_notice();rf.session.tick(Clock::now());rf.session.take_commands();
    // Resetting a changed saved preference also requires a restart.
    assert(rf.reset_approved(false)==1&&rf.flush_approved()==1);rc=rf.session.take_commands();assert(rc.size()==1);
    new_ack=rc[0].data;new_ack["ok"]=true;rf.session.receive(State,new_ack.dump());assert(rf.session.restart_notice_pending());
    // Modal drain: the menu-opening Accept cannot dismiss; neither can any
    // repeat or unrelated native command reach settings underneath the prompt.
    RestartPrompt rp;rp.reset(now);
    assert(rp.owns(true)&&!rp.command(true,true,now));
    assert(!rp.sample(true,false,true,now+std::chrono::milliseconds(400))&&!rp.armed);
    assert(!rp.sample(true,true,false,now+std::chrono::milliseconds(410))&&rp.armed);
    assert(rp.command(true,true,now+std::chrono::milliseconds(420))&&rp.draining);
    assert(rp.owns(false)&&!rp.command(false,true,now+std::chrono::milliseconds(450)));
    assert(!rp.sample(false,false,true,now+std::chrono::milliseconds(600))&&rp.draining);
    assert(!rp.sample(false,true,false,now+std::chrono::milliseconds(790))&&!rp.owns(false));
    Adapter a;vise_host_api_v1 h{};h.set_pause_page_active=own;h.return_to_pause_entry=back;h.register_pause_entry=register_row;h.unregister_pause_entry=unregister_row;a.h=&h;a.started=true;
    auto langdir=std::filesystem::temp_directory_path()/("mcm_lang_test_"+std::to_string(Clock::now().time_since_epoch().count()));a.dir=langdir;
    // Confirm group reset through the actual owner prompt; cancellation and
    // neutral drain do not persist a value or expose a second action.
    Adapter group;group.dir=langdir/"group-reset";group.f.saved_language=Language::Russian;group.f.session.set_language(Language::Russian);
    std::filesystem::create_directories(group.dir);assert(save_language(group.dir,Language::Russian));auto group_time=Clock::now();group.request_group_reset(group_time);
    assert(group.f.group_reset_prompt&&load_language(group.dir)==Language::Russian);
    assert(!group.group_prompt.sample(true,false,true,group_time+std::chrono::milliseconds(100)));
    assert(!group.group_prompt.sample(true,true,false,group_time+std::chrono::seconds(1))&&group.group_prompt.armed);
    assert(group.group_prompt.sample(true,false,true,group_time+std::chrono::seconds(1)+std::chrono::milliseconds(20)));
    group.resolve_group_reset(true);assert(!group.f.group_reset_prompt&&load_language(group.dir)==Language::English&&group.group_prompt.draining);

    vise_handle_t handle{1,1};assert(Adapter::select(&a,handle)==1&&!a.active);
    Adapter::render(&a,&d);assert(a.draw_ready);
    assert(Adapter::select(&a,handle)==1&&a.active&&owns==1);
    Adapter::render(&a,&d);assert(!a.first_draw);
    // Actual native pause render entrypoint, both keyboard and controller.
    // Top bumpers retain their 33x20 footprint; normal footer keys are all
    // 34px circles including multi-character labels. Check dimmed state,
    // keyboard capture path, English/Russian headings and toggles/bind.
    Adapter prompt_test;prompt_test.active=true;prompt_test.started=true;
    prompt_test.f.session.enable_keybinds();prompt_test.f.session.receive(Reg,schema.dump());
    prompt_test.f.tab=2;prompt_test.f.focus=1;prompt_test.f.normalize();
    auto inspect_prompts=[&](bool pad,const std::vector<std::string>& expected){
        prompt_test.f.pad_last=pad;control_draws.clear();control_texts.clear();capture_controls=true;
        Adapter::render(&prompt_test,&d);capture_controls=false;
        for(float x:{33.f,997.f})assert(std::count_if(control_draws.begin(),control_draws.end(),[&](const auto& r){return r.x==x&&r.y==82&&r.w==33&&r.h==20&&r.radius==3;})==1);
        std::vector<DrawRect> keys;
        for(auto& r:control_draws)if(r.y==1005&&r.w==34&&r.h==34){
            assert(r.radius==17);keys.push_back(r);
            auto it=std::find_if(control_draws.begin(),control_draws.end(),[&](const auto& i){return i.x==r.x+1.5f&&i.y==r.y+1.5f&&i.w==31&&i.h==31;});
            assert(it!=control_draws.end()&&it->radius==16&&(it->r==1.f||it->r==.46f));
        }
        assert(keys.size()==expected.size());
        for(size_t i=0;i<keys.size();++i){
            auto& key=keys[i];
            auto it=std::find_if(control_texts.begin(),control_texts.end(),[&](const auto& t){return std::abs(t.x-key.x-17)<.01f&&t.y>=1005&&t.y<1039&&t.value==expected[i];});
            assert(it!=control_texts.end());
            if(!pad)assert(it->value.size()*it->size*.6f<=34*.76f+.01f);
        }
        for(const auto& r:control_draws)assert(!(r.y==1005&&r.w==49&&r.h==49));
        return keys;
    };
    auto keyboard_prompts=inspect_prompts(false,{"Esc","X","Y","X","Enter"});
    auto pad_prompts=inspect_prompts(true,{"B","X","Y","X","A"});
    for(size_t i=0;i<keyboard_prompts.size();++i)assert(keyboard_prompts[i].x==pad_prompts[i].x);
    prompt_test.f.session.set_language(Language::Russian);
    inspect_prompts(false,{"Esc","X","Y","X","Enter"});
    prompt_test.f.focus=0;prompt_test.f.normalize();
    inspect_prompts(false,{"Esc","X","Y","X","Enter"}); // Bind
    assert(prompt_test.f.begin_capture(Clock::now()));
    inspect_prompts(false,{"Esc"}); // Cancel
    inspect_prompts(true,{"B"});
    control_draws.clear();control_texts.clear();
    // Disk inventory through the production scanner and real pause render path.
    auto invroot=langdir/"inventory-fixture";fs::create_directories(invroot/"packages/.disabled/alpha");
    fs::create_directories(invroot/"packages/alpha/plugins");fs::create_directories(invroot/"plugins");
    fs::create_directories(invroot/"mods");fs::create_directories(invroot/"scripts");
    auto write_text=[](const fs::path& path,const std::string& data){std::ofstream w(path,std::ios::binary);w.write(data.data(),static_cast<std::streamsize>(data.size()));assert(w.good());};
    auto manifest=[](std::string id,std::string version){return J{{"schema","vise.mod.v1"},{"id",id},{"name",id},{"version",version}};};
    auto inv_alpha=manifest("alpha","2.7-beta");inv_alpha["plugins"]={"plugins/shadow.asi"};inv_alpha["description"]="Author description";inv_alpha["description_ru"]="Описание автора";inv_alpha["website"]="https://vise.website/mod/alpha";
    write_text(invroot/"packages/alpha/vise.mod.json",inv_alpha.dump());
    write_text(invroot/"packages/.disabled/alpha/vise.mod.json",manifest("alpha","0.1").dump());
    // Minimal PE64 with true standard version resource, not a byte-string guess.
    pe::Bytes pefile(1024);
    auto put16=[&](size_t o,uint16_t v){pefile[o]=uint8_t(v);pefile[o+1]=uint8_t(v>>8);};
    auto put32=[&](size_t o,uint32_t v){put16(o,uint16_t(v));put16(o+2,uint16_t(v>>16));};
    put16(0,0x5a4d);put32(60,0x80);put32(0x80,0x4550);
    put16(0x86,1);put16(0x94,240);put16(0x96,0x2002);put16(0x98,0x20b);
    put32(0x98+108,16);put32(0x98+128,0x1000);put32(0x98+132,0x100);
    put32(0x188+12,0x1000);put32(0x188+16,0x200);put32(0x188+20,0x200);
    put16(0x20e,1);put32(0x210,16);put32(0x214,0x80000020);
    put16(0x22e,1);put32(0x230,1);put32(0x234,0x80000040);
    put16(0x24e,1);put32(0x250,1033);put32(0x254,0x60);
    put32(0x260,0x1080);put32(0x264,92);
    put16(0x280,92);put16(0x282,52);constexpr char vk[]="VS_VERSION_INFO";
    for(size_t i=0;i<sizeof(vk);++i)put16(0x286+2*i,uint16_t(vk[i]));
    put32(0x2a8,0xfeef04bd);put32(0x2ac,0x10000);put32(0x2b0,0x00030004);put32(0x2b4,0x00050006);
    const auto binary=[&]{return std::string(reinterpret_cast<const char*>(pefile.data()),pefile.size());};
    auto plugin=invroot/"plugins/versioned.asi";write_text(plugin,binary());
    assert(pe::version(plugin)=="3.4.5.6");
    write_text(invroot/"plugins/shadow.asi",binary());write_text(invroot/"packages/alpha/plugins/shadow.asi",binary());
    // Manifest wins; an absent version may use only an explicitly declared
    // single ordinary ASI/DLL with actual PE VERSIONINFO. Ambiguity stays unknown.
    auto nover=manifest("alpha","");nover["plugins"]={"plugins/shadow.asi"};
    assert(package_version(invroot/"packages/alpha",inv_alpha)=="2.7-beta");
    assert(package_version(invroot/"packages/alpha",nover)=="3.4.5.6");
    nover["plugins"]={"plugins/shadow.asi","plugins/other.asi"};
    assert(package_version(invroot/"packages/alpha",nover).empty());
    nover["plugins"]={"../alpha/plugins/shadow.asi"};
    assert(package_version(invroot/"packages/alpha",nover).empty());
    nover["plugins"]={"plugins/shadow-9.9.asi"};
    assert(package_version(invroot/"packages/alpha",nover).empty());
    write_text(invroot/"mods/versioned.asi",binary()); // same basename already in plugins
    put32(0x2b0,0);put32(0x2b4,0);put32(0x2b8,0x00070008);put32(0x2bc,9);
    auto dll=invroot/"mods/product.dll";write_text(dll,binary());assert(pe::version(dll)=="7.8.0.9");
    put32(0x254,0xffffffff);write_text(invroot/"plugins/bad.asi",binary());
    assert(pe::version(invroot/"plugins/bad.asi").empty());
    write_text(invroot/"scripts/not-version-9.9.luau","-- version 9.9; not authoritative");
    assert(inventory_version("   ").empty()&&inventory_version("a\n1").empty()&&inventory_version("v\xe2\x80\xae""2").empty());
    if(argc>1){ // genuine LLVM/Win64 compiled VERSIONINFO fixture, supplied by build check
        assert(pe::version(fs::path(argv[1]))=="11.22.33.44");
    }
    auto scanned=inventory(invroot/"packages",invroot);
    assert(scanned.available&&!scanned.partial&&scanned.entries.size()==5);
    auto description=std::find_if(scanned.entries.begin(),scanned.entries.end(),[](const auto& e){return e.id=="alpha";});
    assert(description!=scanned.entries.end()&&description->description=="Author description"&&description->description_ru=="Описание автора"&&description->website=="https://vise.website/mod/alpha");
    auto has=[&](std::string_view name,std::string_view version){
        return std::count_if(scanned.entries.begin(),scanned.entries.end(),[&](const auto& e){return e.name==name&&e.version==version&&!e.disabled;})==1;
    };
    assert(has("alpha","2.7-beta")&&has("versioned.asi","3.4.5.6")&&has("product.dll","7.8.0.9")&&has("bad.asi","")&&has("not-version-9.9.luau",""));
    Adapter inv;inv.started=true;inv.active=true;inv.f.inventory_cache=scanned;inv.f.tab=1;inv.f.normalize();
    drawn_text.clear();capture_text=true;Adapter::render(&inv,&d);capture_text=false;
    for(auto expected:{"v 2.7-beta","v 3.4.5.6","v 7.8.0.9","Unknown"})assert(std::find(drawn_text.begin(),drawn_text.end(),expected)!=drawn_text.end());
    inv.f.session.set_language(Language::Russian);drawn_text.clear();capture_text=true;Adapter::render(&inv,&d);capture_text=false;
    assert(std::find(drawn_text.begin(),drawn_text.end(),"Неизвестна")!=drawn_text.end());
    // Metadata URL validation and exact entry identity; real browser launch is
    // disabled at compile time in MCM_PAUSE_TEST.
    for(auto url:{"https://github.com/owner/repo","https://github.com/0ping0/Leonida-MCM/releases","https://vise.website/mod/leonida-mcm"})assert(website_valid(url));
    for(auto url:{"http://github.com/o/r","file:///x","https://github.com.evil/o/r","https://github.com@evil/o/r","https://github.com:443/o/r","https://github.com/o/r?download=1","https://github.com/o/r#tag","https://github.com/o/%2e%2e","https://github.com/o/../r","https://github.com/o/r/issues","https://github.com/SETTINGS/profile","https://github.com/o/r/","https://vise.website/mod/a_b","https://vise.website/mod/a/b","https://vise.website/mod/a\\b","https://github.com/o/r\n"})assert(!website_valid(url));
    assert(!website_valid(std::string("https://github.com/o/r\0evil",27)));
    inv.f.session.set_language(Language::English);inv.f.focus=std::size_t(description-scanned.entries.begin());inv.f.normalize();
    auto target=inv.f.focused_website();assert(target&&target->url=="https://vise.website/mod/alpha");
     inv.compat_website_shown.reset();auto link_time=Clock::now();inv.opened=link_time-std::chrono::seconds(1);inv.last_draw=link_time;
    vise_pause_command_v1 click{};click.kind=VISE_PAUSE_CMD_ACCEPT;
    assert(Adapter::command(&inv,{},&click)==1&&!inv.website_job); // not rendered
    inv.last_accept={};inv.compat_website_shown=target;inv.f.inventory_cache.entries[inv.f.focus].website="https://github.com/owner/other";
    assert(Adapter::command(&inv,{},&click)==1&&!inv.website_job); // identity changed
    inv.last_accept={};inv.f.inventory_cache.entries[inv.f.focus].website=target->url;
    inv.f.navigate(Nav::Down);assert(!inv.website_job);inv.f.navigate(Nav::Up);
    assert(Adapter::command(&inv,{},&click)==1&&inv.website_job&&inv.website_job->target==*target);
    inv.website_job.reset();inv.last_accept={};assert(Adapter::command(&inv,{},&click)==1&&!inv.website_job); // rate-limited
    std::filesystem::remove_all(invroot);
    vise_pause_command_v1 cmd{};cmd.kind=VISE_PAUSE_CMD_ACCEPT;
    assert(Adapter::command(&a,handle,&cmd)==1&&a.active);
    a.opened=Clock::now()-std::chrono::seconds(1);
    a.f.navigate(Nav::More);assert(a.f.language_dirty);
    assert(Adapter::command(&a,handle,&cmd)==1&&a.active&&owns==1&&a.f.language_dirty&&!a.f.approved_language);
    auto when=Clock::now();a.sample_x(true,when);a.sample_x(false,when+std::chrono::milliseconds(100));
    // Apply while still in Pause must durably write the preference; no
    // simulated script tick or close is required. Reopen from disk.
    assert(!a.f.language_dirty&&!a.f.approved_language&&a.f.saved_language==Language::Russian);
    assert(load_language(langdir)==Language::Russian&&a.label_refresh_requested==Language::Russian);
    Front restarted;restarted.saved_language=load_language(langdir).value_or(Language::English);restarted.session.set_language(restarted.saved_language);
    assert(restarted.session.language()==Language::Russian);
    a.f.navigate(Nav::More);assert(a.f.language_dirty&&load_language(langdir)==Language::Russian);
    a.f.discard();assert(a.f.session.language()==Language::Russian);
    a.sample_x(true,when);a.sample_x(true,when+std::chrono::milliseconds(800));a.sample_x(false,when+std::chrono::milliseconds(900));
    assert(!a.f.language_dirty&&!a.f.approved_language&&a.f.session.language()==Language::English);
    assert(load_language(langdir)==Language::English&&!a.label_refresh_requested);
    // Disk write failure must not look like a successful Apply or discard
    // the requested preference. A retry should persist it.
    auto invalid_path=langdir/"language.txt";a.dir=invalid_path;
    a.f.navigate(Nav::More);a.sample_x(true,when);a.sample_x(false,when+std::chrono::milliseconds(100));
    assert(a.f.language_save_error&&a.f.language_dirty&&a.f.saved_language==Language::English&&load_language(langdir)==Language::English);
    a.dir=langdir;a.sample_x(true,when);a.sample_x(false,when+std::chrono::milliseconds(100));
    assert(!a.f.language_save_error&&!a.f.language_dirty&&load_language(langdir)==Language::Russian);
    a.sample_x(true,when);a.sample_x(true,when+std::chrono::milliseconds(800));a.sample_x(false,when+std::chrono::milliseconds(900));
    assert(load_language(langdir)==Language::English);
    a.close(handle,true);assert(!a.active&&returns==1&&owns==0&&!a.f.language_dirty&&a.f.session.language()==Language::English);
    assert(Adapter::command(&a,handle,&cmd)==0);
    // Real menu entrypoint begins key capture from Accept, then consumes
    // further native commands while waiting. The chosen value stays a draft.
    a.f.session.enable_keybinds();a.f.session.receive(Reg,schema.dump());
    Adapter::render(&a,&d);assert(Adapter::select(&a,handle)==1&&a.active);
    a.opened=Clock::now()-std::chrono::seconds(1);a.f.tab=2;a.f.focus=0;a.f.normalize();
    assert(Adapter::command(&a,handle,&cmd)==1&&a.f.capture.active());
    assert(Adapter::command(&a,handle,&cmd)==1&&a.f.capture.phase==CapturePhase::WaitNeutral);
    auto capture_at=Clock::now();a.f.capture_input(neutral,capture_at);
    a.f.capture_input(KeyInput{0x58},capture_at);assert(a.f.dirty()&&a.f.capture.active());
    assert(Adapter::command(&a,handle,&cmd)==1&&a.f.capture.phase==CapturePhase::Drain);
    a.f.capture_input(neutral,capture_at);assert(!a.f.capture.active());
    a.close(handle,true);assert(!a.f.dirty()&&!a.active);

    // Actual mocked VISE event/select/command/render entrypoints: a notice
    // persists across closing, then consumes the opening Accept and dismiss
    // Accept without toggling or changing capture state.
    a.f.session.receive(Reg,restart_schema.dump());a.f.session.select_page("restart");
    assert(a.f.session.edit("enabled",true));auto pending=a.f.session.take_commands();assert(pending.size()==1);
    auto payload=pending[0].data;payload["ok"]=true;auto raw=payload.dump();
    Adapter::event(&a,view(State),view(raw));assert(a.f.session.restart_notice_pending());
    Adapter::render(&a,&d);assert(Adapter::select(&a,handle)==1&&a.active);
    assert(Adapter::command(&a,handle,&cmd)==1&&a.f.session.restart_notice_pending());
    a.restart_prompt.sample(true,true,false,Clock::now()+std::chrono::seconds(1));assert(a.restart_prompt.armed);
    assert(Adapter::command(&a,handle,&cmd)==1&&!a.f.session.restart_notice_pending()&&a.active&&a.restart_prompt.draining);
    assert(Adapter::command(&a,handle,&cmd)==1&&a.active&&!a.f.capture.active()&&!a.f.dirty());
    a.close(handle,true);assert(!a.active);
    a.pause=handle;a.pause_language=Language::English;a.refreshing_pause=true;
    const auto initial_adds=adds,initial_removes=removes;
    for(auto locale:{Language::Russian,Language::French,Language::Japanese,Language::English}){
        a.refreshing_pause=true;a.refresh_pause_label(locale);
        assert(a.pause.id==handle.id&&a.pause_language==locale&&adds==initial_adds&&removes==initial_removes&&!a.refreshing_pause);
    }
    // Existing EN/RU tokens survive and every new setting round-trips,
    // including the seven-byte Chinese tags and the separate Auto preference.
    for(int i=0;i<LanguageCount;++i){
        auto locale=Language(i);
        assert(save_language(langdir,locale)&&load_language(langdir)==locale);
    }
    assert(save_language(langdir,Language::English));
    assert(!save_language(langdir,Language(999))&&load_language(langdir)==Language::English);
    assert(game_language_from_hash(language_hash("ru"))==Language::Russian);
    assert(game_language_from_hash(language_hash("zh-tw"))==Language::ChineseTraditional);
    assert(game_language_from_hash(language_hash("es-419"))==Language::SpanishLatinAmerican);
    assert(!game_language_from_hash(0x12345678));
    detected_game_language.store(Language::Japanese);
    assert(effective_language(Language::Auto)==Language::Japanese);
    assert(tr(Language::Auto,"Language","Язык")==tr(Language::Japanese,"Language","Язык"));
    assert(tr(Language::French,"Language","Язык")!="Language");
    detected_game_language.store(Language::English);
    struct GameLocaleMock {uint32_t raw;unsigned calls;bool fault=false;};
    GameLocaleMock locale_mock{language_hash("fr"),0};vise_host_api_v1 locale_host{};
    locale_host.ctx=&locale_mock;
    locale_host.resolve_native_name=[](void*,vise_str_view_t name,uint64_t* hash)->vise_status_t{
        assert(std::string_view(name.data,name.len)=="LOCALIZATION::GET_CURRENT_LANGUAGE");*hash=0x397CA033246E825AULL;return VISE_OK;};
    locale_host.invoke_native=[](void* c,uint64_t hash,vise_native_ctx_v1* call)->vise_status_t{
        assert(hash==0x397CA033246E825AULL&&call->arg_count==0&&call->size==sizeof(*call));
        auto& m=*static_cast<GameLocaleMock*>(c);++m.calls;if(m.fault)return VISE_ERR_INTERNAL;call->returns[0]=m.raw;call->return_count=1;return VISE_OK;};
    Adapter auto_lang;auto_lang.h=&locale_host;auto_lang.f.saved_language=Language::Auto;
    auto_lang.f.session.set_language(Language::Auto);
    auto now_language=Clock::now();auto_lang.f.saved_language=Language::Russian;auto_lang.observe_game_language(now_language);assert(locale_mock.calls==0);auto_lang.f.saved_language=Language::Auto;auto_lang.observe_game_language(now_language);
    assert(effective_language(Language::Auto)==Language::French&&auto_lang.f.session.language()==Language::Auto&&locale_mock.calls==1);
    auto_lang.observe_game_language(now_language+std::chrono::milliseconds(100));assert(locale_mock.calls==1);
    locale_mock.raw=language_hash("ja");auto_lang.observe_game_language(now_language+std::chrono::seconds(4));
    assert(effective_language(Language::Auto)==Language::Japanese&&locale_mock.calls==2);
    locale_mock.raw=0xDEADBEEF;auto_lang.observe_game_language(now_language+std::chrono::seconds(8));
    assert(effective_language(Language::Auto)==Language::Japanese&&locale_mock.calls==3);
    locale_mock.fault=true;auto_lang.observe_game_language(now_language+std::chrono::seconds(12));
    assert(auto_lang.language_probe_failed&&locale_mock.calls==4);
    auto_lang.observe_game_language(now_language+std::chrono::seconds(20));assert(locale_mock.calls==4);
    auto_lang.h=nullptr;detected_game_language.store(Language::English);
    d.push_clip_rect=pushclip;d.pop_clip_rect=popclip;Motion spatial;
    for(size_t i=0;i<14;++i){Renderer(d,nullptr,&spatial).draw(f);assert(clips==0);f.navigate(Nav::NextTab);}

    // Keep scan work outside the game tick and stop promptly while sleeping.
    a.started=true;a.scan_stop=false;a.scan_worker=std::thread([&]{a.scan_loop();});
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    auto t=Clock::now();{std::scoped_lock l(a.scan_mu);a.scan_stop=true;}a.scan_cv.notify_all();a.scan_worker.join();
    assert(Clock::now()-t<std::chrono::seconds(1));
    // Actual file-backed approval: no tick or even menu close before exit.
    auto journal_path=langdir/"pending-test.json";
    Adapter interrupted;interrupted.load_journal(journal_path);
    interrupted.f.session.receive(Reg,restart_schema.dump());
    interrupted.f.tab=2;interrupted.f.normalize();
    auto& im=interrupted.f.session.registered().at("restart");
    auto& is=im.settings[0];
    interrupted.f.stage(im,is,true);
    assert(interrupted.f.dirty()&&!std::filesystem::exists(journal_path));
    interrupted.f.discard();assert(!std::filesystem::exists(journal_path));
    interrupted.f.stage(im,is,true);
    assert(interrupted.approve_persisted()==1&&!interrupted.f.dirty());
    auto on_disk=load_pending(journal_path);assert(on_disk&&on_disk->size()==1&&on_disk->begin()->second.value==true);
    assert(interrupted.f.session.take_commands().empty()); // still in pause
    Adapter recovered;recovered.started=true;recovered.load_journal(journal_path);
    recovered.recover_intents(Clock::now());assert(recovered.f.approved.empty());
    recovered.f.session.receive(Reg,restart_schema.dump());recovered.recover_intents(Clock::now());
    assert(recovered.f.approved.size()==1&&recovered.recovering.empty());
    assert(recovered.f.flush_approved()==1);
    auto cmds=recovered.f.session.take_commands();assert(cmds.size()==1&&cmds[0].data["value"]==true);
    auto stored_ack=cmds[0].data;stored_ack["ok"]=true;auto ack_raw=stored_ack.dump();
    Adapter::event(&recovered,view(State),view(ack_raw));
    assert(recovered.f.session.restart_notice_pending()&&recovered.retiring.size()==1);
    recovered.flush_retired(Clock::now());assert(load_pending(journal_path)->empty());
    Adapter third;third.load_journal(journal_path);assert(third.recovering.empty());
    // Reverting an unshipped approval removes it; no hidden restore next launch.
    Adapter reverted;reverted.load_journal(journal_path);reverted.f.session.receive(Reg,restart_schema.dump());
    reverted.f.tab=2;reverted.f.normalize();auto& revmod=reverted.f.session.registered().at("restart");
    reverted.f.stage(revmod,revmod.settings[0],true);assert(reverted.approve_persisted()==1);
    reverted.f.stage(revmod,revmod.settings[0],false);assert(reverted.approve_persisted()==1&&load_pending(journal_path)->empty());
    // Disk failure retains drafts and emits no request; subsequent retry works.
    Adapter broken;broken.load_journal(langdir/"language.txt"/"pending.json");
    broken.f.session.receive(Reg,restart_schema.dump());broken.f.tab=2;broken.f.normalize();
    auto& brokenmod=broken.f.session.registered().at("restart");
    broken.f.stage(brokenmod,brokenmod.settings[0],true);
    assert(broken.approve_persisted()==0&&broken.f.approval_save_error&&broken.f.dirty()&&broken.f.approved.empty());
    broken.load_journal(journal_path);
    assert(broken.approve_persisted()==1&&!broken.f.approval_save_error);
    // Changed schema/version: fail closed; no replay against a different mod.
    Adapter changed_version;changed_version.load_journal(journal_path);
    auto upgraded=restart_schema;upgraded["version"]="2";changed_version.f.session.receive(Reg,upgraded.dump());
    changed_version.recover_intents(Clock::now()+std::chrono::seconds(90));
    changed_version.flush_retired(Clock::now());assert(changed_version.f.approved.empty()&&load_pending(journal_path)->empty());
    // An unsolicited new value that differs from both old and desired is not
    // overwritten by an old interrupted approval.
    auto numbers=restart_schema;auto& row=numbers["settings"][0];
    row["kind"]="int";row["min"]=0;row["max"]=10;row["step"]=1;row["default"]=0;row["value"]=0;
    Adapter numeric;numeric.load_journal(journal_path);numeric.f.session.receive(Reg,numbers.dump());numeric.f.tab=2;numeric.f.normalize();
    auto& num=numeric.f.session.registered().at("restart");
    numeric.f.stage(num,num.settings[0],1);assert(numeric.approve_persisted()==1);
    row["value"]=2;
    Adapter external;external.load_journal(journal_path);external.f.session.receive(Reg,numbers.dump());
    external.recover_intents(Clock::now());external.flush_retired(Clock::now());
    assert(external.f.approved.empty()&&load_pending(journal_path)->empty());
    // Immediate restart notice while still in Pause, no script tick.
    auto startup_schema=restart_schema;
    startup_schema["settings"][0]["startup_recovery"]=true;
    auto startup_decoded=decode_mod(startup_schema);assert(startup_decoded&&startup_decoded->settings[0].startup_recovery);
    auto bad_cap=startup_schema;bad_cap["settings"][0]["requires_restart"]=false;assert(!decode_mod(bad_cap));
    auto startup_file=langdir/"pending-startup.json";
    Adapter first_launch;first_launch.started=true;first_launch.load_journal(startup_file);
    first_launch.f.session.receive(Reg,startup_schema.dump());first_launch.f.tab=2;first_launch.f.normalize();
    auto& first_mod=first_launch.f.session.registered().at("restart");
    first_launch.f.stage(first_mod,first_mod.settings[0],true);
    assert(!first_launch.f.session.restart_notice_pending());
    assert(first_launch.approve_persisted()==1&&first_launch.f.session.restart_notice_pending());
    assert(first_launch.f.approval_restart_prompt&&!first_launch.f.approval_needs_gameplay);
    capture_text=true;drawn_text.clear();Renderer(d).draw(first_launch.f);
    assert(std::find(drawn_text.begin(),drawn_text.end(),"RESTART REQUIRED")!=drawn_text.end());
    capture_text=false;drawn_text.clear();
    first_launch.dismiss_notice();
    assert(!first_launch.f.session.restart_notice_pending()&&first_launch.f.session.take_commands().empty());
    // Abrupt game exit: no flush_approved() / ACK in first instance.
    Adapter boot;boot.started=true;boot.load_journal(startup_file);
    assert(boot.recovering.size()==1);
    boot.f.session.receive(Reg,startup_schema.dump());boot.recover_intents(Clock::now());
    assert(boot.f.flush_approved()==1);
    auto recovered_cmd=boot.f.session.take_commands();assert(recovered_cmd.size()==1&&recovered_cmd[0].data["startup_recovery"]==true);
    auto boot_ack=recovered_cmd[0].data;boot_ack["ok"]=true;boot_ack["applied_on_startup"]=true;
    auto boot_raw=boot_ack.dump();Adapter::event(&boot,view(State),view(boot_raw));
    assert(!boot.f.session.restart_notice_pending());
    boot.flush_retired(Clock::now());assert(load_pending(startup_file)->empty());
    // Ordinary X followed by gameplay ACK: no second prompt after OK dismissal.
    boot.f.tab=2;boot.f.normalize();auto& bm=boot.f.session.registered().at("restart");
    boot.f.stage(bm,bm.settings[0],false);assert(boot.approve_persisted()==1&&boot.f.session.restart_notice_pending());
    boot.dismiss_notice();assert(boot.f.flush_approved()==1);
    auto normal_cmd=boot.f.session.take_commands();assert(normal_cmd.size()==1&&!normal_cmd[0].data.contains("startup_recovery"));
    auto normal_ack=normal_cmd[0].data;normal_ack["ok"]=true;auto normal_raw=normal_ack.dump();
    Adapter::event(&boot,view(State),view(normal_raw));assert(!boot.f.session.restart_notice_pending());
    boot.flush_retired(Clock::now());assert(load_pending(startup_file)->empty());
    // Legacy/no startup capability: direct prompt explicitly asks to resume gameplay.
    Adapter generic;generic.load_journal(startup_file);generic.f.session.receive(Reg,restart_schema.dump());
    generic.f.tab=2;generic.f.normalize();auto& gm=generic.f.session.registered().at("restart");
    generic.f.stage(gm,gm.settings[0],true);assert(generic.approve_persisted()==1&&generic.f.session.restart_notice_pending()&&generic.f.approval_needs_gameplay);
    // A restore that is persisted but cannot activate at startup legitimately
    // needs a restart; never suppress that warning solely because it was replayed.
    Adapter late_boot;late_boot.started=true;late_boot.load_journal(startup_file);
    late_boot.f.session.receive(Reg,restart_schema.dump());late_boot.recover_intents(Clock::now());
    assert(late_boot.f.flush_approved()==1);
    auto late_cmd=late_boot.f.session.take_commands();assert(late_cmd.size()==1&&!late_cmd[0].data.contains("startup_recovery"));
    auto late_ack=late_cmd[0].data;late_ack["ok"]=true;late_ack["applied_on_startup"]=true; // unsupported claim ignored
    auto late_raw=late_ack.dump();Adapter::event(&late_boot,view(State),view(late_raw));
    assert(late_boot.f.session.restart_notice_pending());
    // Session-only requests travel through actual approval/Set/ACK paths but never survive a process.
    J probe={{"mod_id","probe"},{"title","Probe"},{"version","1"},{"settings",J::array({
        J{{"id","enabled"},{"label","Enabled"},{"kind","bool"},{"value",false},{"default",false},{"session_only",true}}
    })}};
    auto probe_malformed=probe;probe_malformed["settings"][0]["session_only"]="true";assert(!decode_mod(probe_malformed));
    probe_malformed=probe;probe_malformed["settings"][0]["requires_restart"]=true;assert(!decode_mod(probe_malformed));
    probe_malformed=probe;probe_malformed["settings"][0]["startup_recovery"]=true;assert(!decode_mod(probe_malformed));
    auto ef=langdir/"pending-probe.json";
    Adapter transient;transient.started=true;transient.load_journal(ef);
    transient.f.session.receive(Reg,probe.dump());transient.f.tab=2;transient.f.normalize();
    auto& pm=transient.f.session.registered().at("probe");
    transient.f.stage(pm,pm.settings[0],true);
    assert(transient.approve_persisted()==1&&!std::filesystem::exists(ef));
    Adapter killed;killed.load_journal(ef);killed.f.session.receive(Reg,probe.dump());
    killed.recover_intents(Clock::now());assert(killed.f.approved.empty()&&killed.f.session.take_commands().empty());
    assert(transient.f.flush_approved()==1);
    auto pc=transient.f.session.take_commands();assert(pc.size()==1&&pc[0].data["session_only"]==true);
    assert(!pc[0].data.contains("startup_recovery"));
    auto pa=pc[0].data;pa["ok"]=true;auto raw_pa=pa.dump();Adapter::event(&transient,view(State),view(raw_pa));
    assert(!transient.f.session.restart_notice_pending()&&!std::filesystem::exists(ef));
    assert(transient.approve_persisted(false)==1);
    assert(transient.f.flush_approved()==1);
    auto reset_probe=transient.f.session.take_commands();assert(reset_probe.size()==1&&reset_probe[0].data["session_only"]==true&&reset_probe[0].data["value"]==false);
    assert(!std::filesystem::exists(ef));
    // Legacy persisted probe + ordinary row: only registered durable row recovers.
    auto mixed=probe;mixed["settings"].push_back(J{{"id","durable"},{"label","Durable"},{"kind","bool"},{"value",false},{"default",false}});
    auto old=mixed;old["settings"][0].erase("session_only");
    Adapter oldhost;oldhost.load_journal(ef);oldhost.f.session.receive(Reg,old.dump());oldhost.f.tab=2;oldhost.f.normalize();
    auto& om=oldhost.f.session.registered().at("probe");
    for(auto& sr:om.settings)oldhost.f.stage(om,sr,true);
    assert(oldhost.approve_persisted()==2&&load_pending(ef)->size()==2);
    Adapter newhost;newhost.load_journal(ef);newhost.f.session.receive(Reg,mixed.dump());newhost.recover_intents(Clock::now());
    assert(newhost.f.approved.size()==1&&newhost.f.flush_approved()==1);
    auto dc=newhost.f.session.take_commands();assert(dc.size()==1&&dc[0].data["id"]=="durable"&&!dc[0].data.contains("session_only"));
    newhost.flush_retired(Clock::now());assert(load_pending(ef)->size()==1);
    // Mixed transaction with failed journal save must keep both drafts.
    Adapter mixedfail;mixedfail.load_journal(langdir/"language.txt"/"pending.json");
    mixedfail.f.session.receive(Reg,mixed.dump());mixedfail.f.tab=2;mixedfail.f.normalize();
    auto& mm=mixedfail.f.session.registered().at("probe");for(auto& sr:mm.settings)mixedfail.f.stage(mm,sr,true);
    assert(mixedfail.approve_persisted()==0&&mixedfail.f.dirty()&&mixedfail.f.approved.empty());
    mixedfail.load_journal(langdir/"pending-mixed.json");
    assert(mixedfail.approve_persisted()==2&&load_pending(langdir/"pending-mixed.json")->size()==1);
    std::filesystem::remove_all(langdir);
    std::cout<<"12 pages, typed edits/ACK, localized inventory, scoped reset, tab scrolling, short Back tap, X tap vs hold, A interaction, easing and fades, Cyrillic aliases, uniform antialiased tab, native local UI assets lifecycle, explicit Apply, immediate scoped resets, draft-aware hints, pause label replacement/rollback, immediate real-file language persistence/restart/failure/retry, late adapter handshake, free keybind negotiation/capture/cancel/clear/validation, discard, background worker, confirmed restart-notice, localized modal/drain, durable interrupted Apply recovery, journal error and schema/external-change guards, immediate first-Apply notice and single-start activated recovery, and pause ownership checks passed\n";
}
