#include "storage.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
using namespace vise::luau;
int main(int argc,char**argv){
  assert(argc==2);
  std::filesystem::path dir=argv[1];
  auto path=resolve_storage_path(dir,"leonida_mcm_example"); assert(path);
  ScriptStorage st(*path); assert(st.load());
  st.pause_writer(true);
  assert(st.set("example.count",8.0)); assert(st.get("example.count")==DataValue(8.0));
  assert(!std::filesystem::exists(*path));
  std::cout<<"set=true and get=8 but no disk file (writer paused)\n";
  st.pause_writer(false); assert(st.flush());
  ScriptStorage fresh(*path); assert(fresh.load()); assert(fresh.get("example.count")==DataValue(8.0));
  std::cout<<"flushed, fresh instance read=8\n";
}
