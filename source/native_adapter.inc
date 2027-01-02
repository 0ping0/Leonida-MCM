// Included inside Adapter in pause_overlay.cpp. Private experimental entry;
// the original renderer and mod transport stay available independently.
#if MCM_NATIVE_HOOKS_AVAILABLE
    native::Hooks native_ui;
    native::NativeRegistration native_alternate;
    native::ApplyGesture native_gesture;
    bool native_footer_gesture=false,native_footer_latched=false;
    Time native_footer_quiet{},native_footer_wait{};bool native_footer_unavailable=false;
#ifdef _WIN32
    native::SDLPadReader native_sdl_pad;
#endif
    std::string native_note;
    Time native_note_until{};
    bool native_active=false,native_hooks_ready=false,native_blocked=false;
    Time native_opened{},native_seen{},next_native_prepare{};
    std::string native_signature;
    // VISE >= 1.2.6 supplies a synchronous close signal. The callback never
    // enters Adapter::mu, calls UI functions, allocates, or persists settings.
    // Consume it from the usual serialized paths, where Back already discards
    // drafts. Keep the last watched ID until unregister has drained callbacks.
    const vise_gameui_api_v1* native_watch_api=nullptr;
    uint32_t native_watched_page=0;
    std::atomic<uint32_t> native_watch_target{0},native_close_event{0};
    static bool native_close_api(const vise_gameui_api_v1& g)noexcept{
        return g.version==VISE_GAMEUI_API_VERSION&&g.available&&g.size>=offsetof(vise_gameui_api_v1,on_settings_page_closed)+sizeof(g.on_settings_page_closed)&&g.on_settings_page_closed;
    }
    static void VISE_CALL native_closed_callback(void* user,uint32_t page)noexcept{
        auto& a=*static_cast<Adapter*>(user);
        if(page&&a.native_watch_target.load(std::memory_order_acquire)==page)
            a.native_close_event.store(page,std::memory_order_release);
    }
    bool native_close_pending()const noexcept{
        const auto page=native_ui.reg.page_id;
        return page&&native_watch_target.load(std::memory_order_acquire)==page&&native_close_event.load(std::memory_order_acquire)==page;
    }
    bool native_unwatch()noexcept{
        native_watch_target.store(0,std::memory_order_release);
        if(native_watched_page&&native_watch_api){
            // VISE drains even after destruction (NOT_FOUND). This cannot
            // deadlock on our mutex: the callback performs only atomic stores.
            const auto rc=native_watch_api->on_settings_page_closed(native_watch_api->ctx,native_watched_page,nullptr,nullptr);
            if(rc!=VISE_OK&&rc!=VISE_ERR_NOT_FOUND)return false;
        }
        native_close_event.store(0,std::memory_order_release);
        native_watched_page=0;native_watch_api=nullptr;return true;
    }
    void native_watch_close(){
        // Drain the previous visit before rearming, including when reopening
        // the same retained page ID or switching the prebuilt language page.
        if(!native_unwatch()){
            native_close_event.store(0,std::memory_order_release);
            log("[Leonida MCM] Native close callback retirement refused; using poll fallback",VISE_LOG_WARN);return;
        }
        auto* api=native_ui.reg.api;const auto id=native_ui.reg.page_id;
        if(!api||!id||!native_close_api(*api))return;
        native_watch_target.store(id,std::memory_order_release);
        const auto rc=api->on_settings_page_closed(api->ctx,id,&native_closed_callback,this);
        if(rc==VISE_OK){native_watch_api=api;native_watched_page=id;}
        else{
            native_watch_target.store(0,std::memory_order_release);
            native_close_event.store(0,std::memory_order_release);
            log("[Leonida MCM] Native close callback unavailable: status="+std::to_string(rc)+"; using poll fallback",VISE_LOG_WARN);
        }
    }
    // Capture only after a real owned native ACTION row and a successful
    // documented VISE modal open. No title input hooks or injected input.
    KeyCapture native_capture;
    uint64_t native_capture_alert=0;
    uint32_t native_capture_row=0,native_capture_page=0;
    std::optional<int> native_captured;
    Time native_capture_deadline{},native_capture_return{};
    bool native_capture_unavailable=false,native_capture_refresh=false;
    static std::string key_help(const native::Row& row,int value,Language l){
        return native::NativeRegistration::bounded(keybind_name(value,l)+"~n~~n~"+row.help);
    }
    bool capture_api()const noexcept{
        auto& g=assets.game;
        return g.available&&g.size>=offsetof(vise_gameui_api_v1,page_poll)+sizeof(g.page_poll)&&g.page_show&&g.page_poll&&g.page_close;
    }
    std::string capture_identity(const native::RegisteredRow& binding)const{
        const auto& row=native_ui.reg.spec(binding);
        return row.mod+":"+std::to_string(row.generation)+":"+row.id;
    }
    bool native_begin_capture(const native::RegisteredRow& binding,Time now){
        auto& reg=native_ui.reg;
        const auto& row=reg.spec(binding);
        if(!native_active||native_close_pending()||native_capture_alert||native_capture_unavailable||!native_ui.input_ready()||
           row.type!=native::RowType::Keybind||!native::resolve(f.session,row)||!capture_api())return false;
        uint32_t focused=0;
        if(reg.api->settings_page_get_focused_row(reg.api->ctx,reg.page_id,&focused)!=VISE_OK||focused!=binding.id)return false;
        std::string title(tr(reg.locale,"Bind","Назначить"));
        // Include actual target identity in the body to avoid sharing unrelated alert handles.
        std::string body=row.label+"\n\n"+std::string(tr(reg.locale,"Press a keyboard key (Ctrl/Shift optional). Delete clears.","Нажмите клавишу (Ctrl/Shift необязательно). Delete очищает."));
        std::string cancel(tr(reg.locale,"Cancel","Отмена"));const char* buttons[]={cancel.c_str()};
        uint64_t handle=0;
        const auto status=assets.game.page_show(assets.game.ctx,title.c_str(),body.c_str(),buttons,1,1,6,&handle);
        if(status!=VISE_OK||!handle){
            native_capture_unavailable=true;
            native_note=std::string(tr(reg.locale,"Key capture unavailable. Close and reopen MCM.","Захват клавиши недоступен. Закройте и откройте MCM снова."));
            native_note_until=now+std::chrono::seconds(5);
            log("[Leonida MCM] Native key capture alert unavailable: status="+std::to_string(status)+"; next open uses compatibility capture",VISE_LOG_WARN);
            return false;
        }
        native_capture_alert=handle;native_capture_row=binding.id;native_capture_page=reg.page_id;
        native_capture.begin(capture_identity(binding),now);native_captured.reset();native_capture_deadline=now+std::chrono::seconds(22);
        native_footer_gesture=false;native_gesture.clear();native_ui.request_focus(false);
        log("[Leonida MCM] Native key capture opened: "+row.mod+"."+row.id);return true;
    }
    void finish_native_capture(Time now,bool accept){
        if(!native_capture_alert)return;
        // Closing from the render thread is an explicitly queued VISE operation.
        const auto result=assets.game.page_close(assets.game.ctx,native_capture_alert);
        if(result!=VISE_OK){native_capture_unavailable=true;log("[Leonida MCM] Native capture close refused: "+std::to_string(result),VISE_LOG_WARN);accept=false;}
        if(accept&&native_captured&&native_capture_page==native_ui.reg.page_id){
            if(auto* binding=native_ui.reg.lookup(native_capture_row)){
                auto& row=native_ui.reg.spec(*binding);
                if(auto* setting=native::resolve(f.session,row);setting&&setting->kind==Kind::Keybind&&capture_identity(*binding)==native_capture.target){
                    const auto& mod=f.session.registered().at(row.mod);
                    f.stage(mod,*setting,*native_captured);native_capture_refresh=true;
                    log("[Leonida MCM] Native key capture draft: "+row.mod+"."+row.id);
                }
            }
        }
        native_capture_refresh=true;native_capture={};native_capture_alert=0;native_capture_page=0;native_capture_row=0;native_captured.reset();
        native_capture_return=now+std::chrono::milliseconds(750);native_seen=now;
    }
    void sample_native_capture(KeyInput input,Time now,bool cancel_action=false){
        if(!native_capture_alert)return;
        if(now>=native_capture_deadline){finish_native_capture(now,false);return;}
        auto* binding=native_ui.reg.lookup(native_capture_row);
        if(native_capture_page!=native_ui.reg.page_id||!binding||!native::resolve(f.session,native_ui.reg.spec(*binding))){finish_native_capture(now,false);return;}
        if(cancel_action&&native_capture.phase==CapturePhase::Listening&&!native_captured&&!input.key&&!input.clear){native_capture.cancel();native_captured.reset();}
        auto target=native_capture.target;
        auto v=native_capture.sample(input,now,capture_identity(*binding));
        if(v)native_captured=*v;
        if(input.cancel){native_captured.reset();native_capture.cancel();}
        if(!native_capture.active()){
            // KeyCapture clears its identity on neutral drain; restore it only for exact final validation.
            native_capture.target=std::move(target);finish_native_capture(now,native_captured.has_value());
        }
    }

    const J& native_current(const Mod& mod,const Setting& setting)const{
        if(auto d=f.find_edit(f.drafts,mod,setting))return d->value;
        if(auto d=f.find_edit(f.approved,mod,setting))return d->value;
        auto b=f.session.state_for(mod.id,setting.id);
        return b&&b->pending?b->shown:setting.value;
    }
    static std::string signature(const native::Snapshot& snapshot){
        J out=J::array();
        for(const auto& page:snapshot.pages){
            J p={{"id",page.id},{"title",page.title},{"sections",J::array()}};
            for(const auto& section:page.sections){
                J sec={{"title",section.title},{"owner",section.owner},{"generation",section.generation},{"rows",J::array()}};
                for(const auto& r:section.rows)sec["rows"].push_back(J{{"id",r.id},{"kind",int(r.type)},{"label",r.label},{"help",r.help},{"options",r.options},{"website",r.website}});
                p["sections"].push_back(std::move(sec));
            }
            out.push_back(std::move(p));
        }
        return out.dump();
    }
    void close_native(){
        if(!native_active)return;
        if(native_capture_alert)finish_native_capture(Clock::now(),false);
        native_capture_refresh=false;native_capture_return={};
        // Pending but unapproved native edits are discarded just like the own screen.
        native_ui.diagnostics();native_ui.closed();native_active=false;native_opened=native_seen={};native_gesture.clear();native_footer_gesture=native_footer_latched=false;native_footer_quiet={};native_footer_wait={};native_footer_unavailable=false;native_note.clear();f.discard();
        if(native_ui.reg.locale!=effective_language(f.saved_language))next_native_prepare={};
        log("[Leonida MCM] Native settings closed; unapproved edits discarded");
    }
    void observe_native(Time now){
        if(!native_active)return;
        // A genuine VISE exit takes precedence over modal/activation grace
        // periods. Legacy hosts or refused registrations keep the old poll.
        if(native_close_pending()){close_native();return;}
        if(native_capture_alert||now<native_capture_return)return;
        if(native_ui.is_open())native_seen=now;
        else if(now-(native_seen==Time{}?native_opened:native_seen)>std::chrono::milliseconds(750))close_native();
    }
    bool native_write_widget(const native::RegisteredRow& binding,const J& value){
        auto& reg=native_ui.reg;auto& row=reg.spec(binding);auto* api=reg.api;if(!api)return false;
        switch(row.type){
            case native::RowType::Boolean:return api->settings_page_row_set_int(api->ctx,binding.id,value.get<bool>()?1:0)==VISE_OK;
            case native::RowType::Language:case native::RowType::Integer:case native::RowType::List:
                return api->settings_page_row_set_int(api->ctx,binding.id,value.get<int32_t>())==VISE_OK;
            case native::RowType::Float:return api->settings_page_row_set_float(api->ctx,binding.id,value.get<float>())==VISE_OK;
            case native::RowType::Keybind:{auto help=key_help(row,value.get<int>(),reg.locale);return api->settings_page_row_set_help(api->ctx,binding.id,help.c_str())==VISE_OK;}
            default:return true;
        }
    }
    bool native_sync(){
        auto& reg=native_ui.reg;if(!reg.api)return false;
        // A newly registered adapter or a changed generation invalidates this
        // snapshot immediately, even before the next background rebuild.
        std::map<std::string,uint64_t> represented;
        for(const auto& page:reg.snap.pages)for(const auto& section:page.sections)
            if(!section.owner.empty())represented[section.owner]=section.generation;
        for(const auto& id:f.session.pages()){
            auto mi=f.session.registered().find(id);auto seen=represented.find(id);
            if(mi==f.session.registered().end()||seen==represented.end()||seen->second!=mi->second.generation)return false;
            for(const auto& setting:mi->second.settings)if(setting.kind==Kind::Keybind&&(!capture_api()||native_capture_unavailable))return false;
        }
        if(represented.size()!=f.session.pages().size())return false;
        for(auto& binding:reg.rows){
            const auto& row=reg.spec(binding);
            if(row.type==native::RowType::Apply||row.type==native::RowType::Information)continue;
            if(row.type==native::RowType::Website){
                // Clear stale flags without opening. A live Press pair is the
                // only website activation path, never ordinary row polls.
                int32_t count=0,changed=0;float fv=0;
                if(reg.api->settings_page_row_poll(reg.api->ctx,binding.id,&count,&fv,&changed)!=VISE_OK)return false;
                continue;
            }
            if(row.type==native::RowType::Language){if(!native_write_widget(binding,J(int(f.session.language()))))return false;}
            else{
                auto* setting=native::resolve(f.session,row);
                if(!setting)return false;
                const auto& mod=f.session.registered().at(row.mod);
                if(!native_write_widget(binding,native_current(mod,*setting)))return false;
            }
            // A previous closed-page draft may have a residual changed flag.
            int32_t i=0,changed=0;float fv=0;
            if(reg.api->settings_page_row_poll(reg.api->ctx,binding.id,&i,&fv,&changed)!=VISE_OK)return false;
        }
        return true;
    }
    static bool try_native_select(void* u)noexcept{
        auto& a=*static_cast<Adapter*>(u);
        try{
            {
                std::scoped_lock l(a.mu);
                if(!a.started||a.active||a.refreshing_pause||a.native_blocked||a.native_capture_unavailable||!a.native_ui.ready()||!a.native_ui.footer_supported()||!a.draw_ready||Clock::now()-a.last_draw>std::chrono::seconds(2)){a.log("[Leonida MCM] Native UI not ready; compatibility fallback",VISE_LOG_WARN);return false;}
                if(a.native_active){if(!a.native_close_pending()&&a.native_ui.is_open())return true;a.close_native();}
                // Both localized registries are prepared on the script
                // thread. Switching at re-entry does not require unpausing.
                const auto wanted=effective_language(a.f.saved_language);
                if(a.native_ui.reg.locale!=wanted&&
                   a.native_alternate.page_id&&a.native_alternate.locale==wanted)
                    a.native_ui.reg.swap(a.native_alternate);
                if(a.native_ui.reg.locale!=wanted){
                    a.log("[Leonida MCM] Native language requires leaving Pause before re-entry",VISE_LOG_WARN);return true;
                }
                if(!a.native_sync()){
                    a.log("[Leonida MCM] Native text snapshot not current; reopen after leaving Pause",VISE_LOG_WARN);return false;
                }
                a.native_watch_close();
                a.native_gesture.clear();a.native_footer_gesture=a.native_footer_latched=false;a.native_footer_quiet={};a.native_footer_wait={};a.native_footer_unavailable=false;a.native_note.clear();a.native_active=true;a.native_opened=Clock::now();a.native_seen={};
            }
            // VISE opens the title menu after the selector returns; no own
            // renderer/foreground input capture is acquired by this entry.
            if(!a.native_ui.open()){
                std::scoped_lock l(a.mu);a.close_native();
                return false;
            }else {a.log("[Leonida MCM] Native settings opened: "+std::string(language_code(a.native_ui.reg.locale)));return true;}
        }catch(...){std::scoped_lock l(a.mu);a.close_native();}
        return false;
    }
    void prepare_native(Time now){
        if(!native_hooks_ready||native_active||active||native_ui.failed()||now<next_native_prepare)return;
        next_native_prepare=now+std::chrono::seconds(2);
        // Native keybinds use the documented modal API; retain the working
        // compatible renderer on hosts without that capability.
        for(const auto& [id,mod]:f.session.registered())for(const auto& setting:mod.settings)if(setting.kind==Kind::Keybind&&(!capture_api()||native_capture_unavailable)){
            // A stale native snapshot must not be offered after a schema changes.
            native_blocked=true;return;
        }
        std::vector<native::InventoryLine> items;
        for(const auto& item:f.inventory_cache.entries)items.push_back({item.name,item.version,item.disabled,item.description,item.description_ru,item.source,installed_website(item,f.session)});
        auto current=[&](const Mod& m,const Setting& s){return native_current(m,s);};
        auto en=native::snapshot(f.session,items,current,Language::English);
        if(!en){native_blocked=true;return;}
        auto sig=signature(*en);
        const auto desired=effective_language(f.saved_language);
        if(native_ui.reg.page_id&&sig==native_signature&&native_ui.ready()){
            if(native_ui.reg.locale!=desired&&native_alternate.page_id&&native_alternate.locale==desired)
                native_ui.reg.swap(native_alternate);
            // On a very large catalogue the alternate can exceed the VISE
            // pool. Build the saved language once a script tick is available.
        }
        if(!native_ui.reg.page_id||sig!=native_signature||native_ui.reg.locale!=desired){
            native_alternate.clear();
            // The title's pool cannot hold 13 complete pages. Prepare only
            // the selected display locale and one useful alternative.
            auto other=effective_language(Language::Auto);
            if(other==desired)other=desired==Language::Russian?Language::English:Language::Russian;
            auto main=native::snapshot(f.session,items,current,desired);
            auto alternate=native::snapshot(f.session,items,current,other);
            if(!main||!native_ui.reg.build(assets.game,std::move(*main),std::string(localized_name(desired)),desired)){
                if(!native_blocked)log("[Leonida MCM] Native page registration failed; will retry after title readiness",VISE_LOG_WARN);
                native_blocked=true;native_signature.clear();return;
            }
            if(alternate&&!native_alternate.build(assets.game,std::move(*alternate),std::string(localized_name(other)),other))
                log("[Leonida MCM] Alternate native language awaits a gameplay tick (capacity)",VISE_LOG_WARN);
            native_signature=std::move(sig);
            log("[Leonida MCM] Native settings prepared: "+std::to_string(native_ui.reg.snap.pages.size())+" logical tabs; alternate="+(native_alternate.page_id?"ready":"deferred"));
        }
        native_blocked=false;
    }
    std::optional<native::ActionPress> native_website_before(){
        std::unique_lock lock(mu,std::try_to_lock);
        if(!lock.owns_lock()||!started||!native_active||native_close_pending()||native_capture_alert||!native_ui.input_ready())return {};
        auto& reg=native_ui.reg;uint32_t focus=0;
        if(!reg.api||reg.api->settings_page_get_focused_row(reg.api->ctx,reg.page_id,&focus)!=VISE_OK)return {};
        auto* binding=reg.lookup(focus);if(!binding||binding->page!=1)return {};
        const auto& row=reg.spec(*binding);
        if(row.type!=native::RowType::Website||!website_current({row.id,row.website},f.inventory_cache,f.session))return {};
        int32_t count=0,changed=0;float fv=0;
        if(reg.api->settings_page_row_poll(reg.api->ctx,focus,&count,&fv,&changed)!=VISE_OK||count<0||count==std::numeric_limits<int32_t>::max())return {};
        return native::ActionPress{reg.page_id,focus,count};
    }
    void native_website_after(native::ActionPress press){
        std::unique_lock lock(mu,std::try_to_lock);
        if(!lock.owns_lock()||!started||!native_active||native_close_pending()||native_capture_alert||!native_ui.input_ready())return;
        auto& reg=native_ui.reg;uint32_t focus=0;
        if(!reg.api||!press.page||press.page!=reg.page_id||reg.api->settings_page_get_focused_row(reg.api->ctx,reg.page_id,&focus)!=VISE_OK||focus!=press.row)return;
        auto* binding=reg.lookup(focus);if(!binding||binding->page!=1)return;
        const auto& row=reg.spec(*binding);
        if(row.type!=native::RowType::Website||!website_current({row.id,row.website},f.inventory_cache,f.session))return;
        int32_t count=0,changed=0;float fv=0;
        if(reg.api->settings_page_row_poll(reg.api->ctx,focus,&count,&fv,&changed)!=VISE_OK||!changed||press.count<0||press.count==std::numeric_limits<int32_t>::max()||count!=press.count+1)return;
        queue_website({row.id,row.website},Clock::now());
    }
    bool native_poll(uint32_t mask){
        std::unique_lock l(mu,std::try_to_lock);if(!l.owns_lock())return false;
        return native_poll_locked(mask);
    }
    bool native_poll_locked(uint32_t mask,bool allow_capture=true){
        if(!started||!native_active||native_close_pending()||native_capture_alert)return true;
        auto& reg=native_ui.reg;auto* api=reg.api;if(!api)return true;

        for(auto& binding:reg.rows){
            if(!(mask&(1u<<binding.page)))continue;
            const auto& row=reg.spec(binding);
            if(row.type==native::RowType::Website)continue; // Press pair only; never Apply/navigation.
            int32_t iv=0,changed=0;float fv=0;
            if(api->settings_page_row_poll(api->ctx,binding.id,&iv,&fv,&changed)!=VISE_OK)continue;
            if(row.type==native::RowType::Information)continue;
            if(row.type==native::RowType::Apply)continue;
            if(row.type==native::RowType::Language){
                if(language_valid(iv)){if(Language(iv)!=f.session.language())log("[Leonida MCM] Native language draft: "+std::string(language_code(Language(iv))));f.session.set_language(Language(iv));f.language_dirty=f.session.language()!=f.approved_language.value_or(f.saved_language);}
                continue;
            }
            if(!changed)continue;
            if(row.type==native::RowType::Keybind){
                if(allow_capture&&Clock::now()>=native_capture_return&&native_begin_capture(binding,Clock::now()))return true;
                continue;
            }
            auto* s=native::resolve(f.session,row);
            if(!s)continue;
            const auto& mod=f.session.registered().at(row.mod);
            J v;
            switch(row.type){
                case native::RowType::Boolean:if(iv<0||iv>1)continue;v=iv!=0;break;
                case native::RowType::Integer:case native::RowType::List:v=iv;break;
                case native::RowType::Float:v=double(fv);break;
                default:continue;
            }
            if(value_ok(*s,v,true))f.stage(mod,*s,canonical(*s,v));
        }
        return true;
    }
    std::size_t native_apply_locked(){
        if(!started||!native_active||native_close_pending()||native_capture_alert||Clock::now()<native_capture_return)return 0;
        // A confirmed Apply reads pending values from every registered MCM
        // row once. This covers VISE list changes even if they bypass the
        // title's value_changed hook or occur shortly before a tab switch.
        native_poll_locked((1u<<native::MaxLogical)-1u,false);
        if(native_close_pending())return 0;
        auto previous=f.saved_language;
        const auto count=approve_persisted();
        auto lang=native_ui.reg.locale;
        if(f.approval_save_error||f.language_save_error)native_note=std::string(tr(lang,"Could not save changes; try again.","Не удалось сохранить изменения; повторите."));
        else if(previous!=f.saved_language)native_note=std::string(tr(lang,"Language saved. Close the pause menu and reopen MCM to refresh text.","Язык сохранён. Выйдите из паузы и откройте MCM снова."));
        else if(count)native_note=std::string(tr(lang,"Applied. Close the pause menu for changes to take effect.","Применено. Закройте меню паузы, чтобы изменения вступили в силу."));
        else native_note=std::string(tr(lang,"No pending changes.","Нет изменений."));
        if(count&&f.session.restart_notice_pending())native_note+=tr(lang," Restart required."," Требуется перезапуск.");
        native_note_until=Clock::now()+std::chrono::seconds(5);
        log("[Leonida MCM] Native Apply: "+std::to_string(count));return count;
    }
    // Actual stock RestoreSingle event is the only activation source in
    // reused-footer mode. Track release/hold for supported mapped inputs.
    // Unknown remaps still work through the actual game's callback.
    void native_footer_activate_locked(const native::RegisteredRow& target,bool pressed,bool pad,bool cancel,Time now){
        if(native_footer_gesture||now<native_footer_quiet||cancel)return;
        if(!native_footer_latched){native_gesture.clear();native_footer_latched=true;}
        if(pressed){
            native_gesture.clear();native_gesture.armed=true;
            native_gesture.sample(true,pad,false,target.id,now);
            native_footer_gesture=true;native_ui.request_focus(true);
        }else{
            native_apply_locked();native_footer_quiet=now+std::chrono::milliseconds(200);
        }
    }
    void native_footer_sample_locked(bool pressed,bool pad,bool cancel,uint32_t focus,Time now){
        if(!native_footer_gesture)return;
        auto event=native_gesture.sample(pressed,pad,cancel,focus,now);
        if(event.action==native::ApplyAction::Apply)native_apply_locked();
        else if(event.action==native::ApplyAction::ResetOne){
            if(auto* r=native_ui.reg.lookup(event.focused))native_reset_locked(*r,false);
        }
        if(!native_gesture.down){native_footer_gesture=false;native_footer_quiet=now+std::chrono::milliseconds(180);native_ui.request_focus(false);}
    }
    void native_reset(const native::RegisteredRow& target,bool all){
        std::unique_lock l(mu,std::try_to_lock);if(!l.owns_lock()||!started||!native_active||native_close_pending()||native_capture_alert||Clock::now()<native_capture_return)return;
        if(!all&&native_ui.footer_mode()){
            auto now=Clock::now();bool west=false,kb=false,cancel=false;
#ifdef _WIN32
            auto pad=read_pad();auto sdl=native_sdl_pad.read();
            west=(pad&XINPUT_GAMEPAD_X)||sdl.west;
            kb=(GetAsyncKeyState(VK_SPACE)&0x8000)||(GetAsyncKeyState('X')&0x8000);
            cancel=(pad&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_Y))||sdl.east||sdl.north;
#endif
            native_footer_activate_locked(target,west||kb,west,cancel,now);
            return;
        }
        native_reset_locked(target,all);
    }
    void native_reset_locked(const native::RegisteredRow& target,bool all){
        const auto& row=native_ui.reg.spec(target);
        if(row.type==native::RowType::Language){f.session.set_language(Language::English);f.language_dirty=f.approved_language.value_or(f.saved_language)!=Language::English;native_write_widget(target,J(0));return;}
        if(!native::resolve(f.session,row))return;
        // A series tab still contains separate mods. Never reset a second mod
        // by means of a shared physical category or an identical setting ID.
        for(const auto& b:native_ui.reg.rows){
            const auto& r=native_ui.reg.spec(b);
            if(r.mod!=row.mod||r.generation!=row.generation||(!all&&b.id!=target.id))continue;
            if(auto* s=native::resolve(f.session,r)){
                const auto& mod=f.session.registered().at(r.mod);
                f.stage(mod,*s,s->def);native_write_widget(b,s->def);
            }
        }
        log("[Leonida MCM] Native reset staged for "+row.mod);
    }
#ifdef _WIN32
    void native_input(){
        if(native_close_pending())return;
        if(native_capture_alert){
            uint32_t focused=0;
            if(native_ui.input_ready()&&native_ui.reg.api->settings_page_get_focused_row(native_ui.reg.api->ctx,native_capture_page,&focused)==VISE_OK&&focused&&focused!=native_capture_row)
                finish_native_capture(Clock::now(),false);
            return;
        }
        if(native_capture_refresh&&native_active&&native_ui.input_ready()){
            native_capture_refresh=false;
            // Reconcile all underlying widgets from the pre-existing drafts and
            // the captured key; never adopt stray UI edits while the modal owned input.
            if(!native_capture_unavailable&&!native_sync()){
                native_capture_unavailable=true;
                native_note=std::string(tr(native_ui.reg.locale,"Key capture unavailable. Close and reopen MCM.","Захват клавиши недоступен. Закройте и откройте MCM снова."));
                native_note_until=Clock::now()+std::chrono::seconds(5);
            }
        }
        if(Clock::now()<native_capture_return)return;
        if(native_active&&native_ui.input_ready()&&native_ui.footer_expected()){
            const auto now=Clock::now();
            if(native_ui.footer_mode()){native_footer_wait={};native_footer_unavailable=false;}
            else if(native_footer_wait==Time{})native_footer_wait=now;
            else if(!native_footer_unavailable&&now-native_footer_wait>=std::chrono::seconds(5)){
                native_footer_unavailable=true;
                native_note=std::string(tr(native_ui.reg.locale,"Native Apply unavailable. Close and reopen MCM.","Штатное применение недоступно. Закройте и откройте MCM снова."));
                native_note_until=now+std::chrono::seconds(5);
                log("[Leonida MCM] Native footer not observed; reopen native MCM to retry",VISE_LOG_WARN);
            }
        }else native_footer_wait={};
        if(!native_active||!native_ui.input_ready()||!foreground()||!native_ui.footer_mode()){
            native_gesture.clear();native_footer_gesture=native_footer_latched=false;native_ui.request_focus(false);return;
        }
        // Never initiate from raw X, Space, or a stale invisible hint.
        // Only a preceding owned stock action callback can arm this gesture.
        if(!native_footer_gesture)return;
        auto t=Clock::now();const auto pad=read_pad();const auto sdl=native_sdl_pad.read();
        const bool kb=(GetAsyncKeyState('X')&0x8000)||(GetAsyncKeyState(VK_SPACE)&0x8000);
        const bool west=(pad&XINPUT_GAMEPAD_X)||sdl.west;
        const bool cancel=(pad&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_Y))||sdl.east||sdl.north||
          (GetAsyncKeyState(VK_ESCAPE)&0x8000)||(GetAsyncKeyState('R')&0x8000);
        native_footer_sample_locked(kb||west,west,cancel,native_ui.focused(),t);

    }
#endif
#endif
