// Optional protocol integration check against a real MCM source checkout.
// The production example and default mock tests have no MCM dependency.
#include "mock_host.hpp"
#include <leonida/core.hpp>
int main(){
    Mock host;auto api=host.api();native_example::Example ex;assert(ex.start(&api));
    auto schema=mcm::decode_mod(host.emitted.back().body);assert(schema&&schema->website==native_example::Website&&schema->settings.size()==3);
    for(auto& row:schema->settings)assert(row.session_only&&!row.requires_restart&&!row.startup_recovery);
    mcm::Session s;assert(s.receive(mcm::Reg,host.emitted.back().body.dump()));assert(s.select_page(native_example::ModId));
    auto drive=[&](std::string_view id,mcm::J value){assert(s.edit(id,value));auto cmds=s.take_commands();assert(cmds.size()==1&&cmds[0].topic==mcm::Set&&cmds[0].data["session_only"]==true&&cmds[0].mod==native_example::ModId);
        host.deliver(native_example::Set,cmds[0].data.dump());auto& ack=host.emitted.back();assert(ack.topic==native_example::State&&ack.body["ok"]==true&&ack.body["request_id"]==cmds[0].rid);
        assert(s.receive(mcm::State,ack.body.dump()));auto* st=s.state(id);assert(st&&!st->pending&&!st->rejected);};
    drive("enabled",false);host.render();assert(host.rectangles.empty());drive("enabled",true);host.render();assert(!host.rectangles.empty());
    drive("count",9);host.render();assert(host.labels[1]=="Tiles: 9 / 10");drive("intensity",0.77);host.render();assert(host.labels[2]=="Intensity: 75%");
    assert(s.registered().at(std::string(native_example::ModId)).settings[2].value==0.75);
    ex.stop();assert(s.receive(mcm::Unreg,host.emitted.back().body.dump())&&s.pages().empty());
    std::cout<<"PASS: actual MCM core decode/register, three session-only SET/ACK assignments and visible HUD effects, canonical 75%, UNREGISTER\n";
}
