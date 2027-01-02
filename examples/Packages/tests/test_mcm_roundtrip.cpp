// Optional integration fixture using the actual MCM source tree.
// Build with -I <MCM>/source -I <MCM>/source/include.
#define MCM_PAUSE_TEST
#include "pause_overlay.cpp"
#include "../config.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

using namespace mcm;
int main(int argc,char** argv) {
    assert(argc==2);
    auto root=fs::temp_directory_path()/("mcm-json-example-roundtrip-"+std::to_string(Clock::now().time_since_epoch().count()));
    auto package=root/"packages"/"leonida_mcm_json_example";
    fs::create_directories(package);
    struct Guard {fs::path p;~Guard(){std::error_code e;fs::remove_all(p,e);}} guard{root};
    const fs::path from=argv[1];
    // Only copy the three config files. Never edit the distribution.
    for(const auto* file:{"vise.mod.json","mcm.json","settings.ini"})
        fs::copy_file(from/file,package/file);
    auto installed=ini::load(package);assert(installed);
    assert(installed->fields.size()==3);
    const auto first=installed->bytes;
    auto defaults=json_example::parse_config(first);
    assert(defaults&&defaults->enabled&&defaults->count==4&&defaults->level==0.5);
    auto deadline=[](){return Clock::now()+std::chrono::seconds(3);};
    assert(ini::apply(*installed,"Count",8,deadline()));
    assert(ini::apply(*installed,"Level",0.7,deadline()));
    assert(ini::apply(*installed,"Enabled",false,deadline()));
    auto reloaded=ini::load(package);assert(reloaded);
    auto parsed=json_example::parse_config(reloaded->bytes);
    assert(parsed&&!parsed->enabled&&parsed->count==8&&parsed->level==0.7);
    auto expected=first;
    expected.replace(expected.find("true ;"),4,"false");
    expected.replace(expected.find("4 ;"),1,"8");
    expected.replace(expected.find("0.5 ;"),3,"0.7");
    assert(reloaded->bytes==expected);
    bool backup_contains_first=false;unsigned backups=0;
    for(const auto& item:fs::directory_iterator(package))if(item.path().extension()==".bak"){
        ++backups;backup_contains_first|=ini::read(item.path())==first;
    }
    assert(backups==3&&backup_contains_first);
    // MCM rejects external edits and the example rejects invalid config.
    std::ofstream bad(package/"settings.ini",std::ios::binary|std::ios::trunc);
    bad<<"[General]\nEnabled=true\nCount=999\nLevel=0.5\n";bad.close();
    assert(!ini::apply(*installed,"Count",4,deadline()));
    assert(!ini::load(package));
    assert(!json_example::parse_config(*ini::read(package/"settings.ini")));
    assert(ini::read(from/"settings.ini")==first);
    std::cout<<"JSON INI Example / actual MCM disk roundtrip: all tests passed\n";
}
