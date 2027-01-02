#include "example.hpp"
namespace { native_example::Example example; }
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    if(!host||!info||host->size<offsetof(vise_host_api_v1,ctx)+sizeof(host->ctx)||host->abi_major!=1)return VISE_ERR_ABI_MISMATCH;
    *info={};info->size=sizeof(*info);info->abi_major=1;info->abi_minor=4;
    info->name=native_example::view(native_example::Title);info->version=native_example::view(native_example::Version);
    info->author=native_example::view("Leonida MCM Contributors");
    return example.start(host)?VISE_OK:VISE_ERR_UNAVAILABLE;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){example.stop();}
