#include "../src/native_polish.hpp"
#include <cassert>
#include <iostream>
using namespace mcm::native;
int main(){
 int32_t row[]={6200001,6200001,6200001,1,0,0};
 assert(singleton_info(StepperLook,SyntheticListWords,row));
 assert(!singleton_info(0x21FD55A2u,SyntheticListWords,row));
 assert(!singleton_info(StepperLook,0,row));
 ++row[2];assert(!singleton_info(StepperLook,SyntheticListWords,row));--row[2];
 row[4]=1;assert(!singleton_info(StepperLook,SyntheticListWords,row));
 assert(title_redirect(SettingsTitleLower,123,true)==123);
 assert(title_redirect(SettingsTitleExact,124,true)==124);
 assert(title_redirect(SettingsTitleLower,123,false)==SettingsTitleLower);
 assert(title_redirect(SettingsTitleExact,0,true)==SettingsTitleExact);
 assert(title_redirect(0x12345678,123,true)==0x12345678);
 auto verified=footer_identity(9,777);
 assert(footer_verified(9,777,verified)); // same page, including re-entry
 assert(!footer_verified(10,777,verified)&&!footer_verified(9,778,verified));
 assert(!footer_verified(0,777,verified)&&!footer_verified(9,777,0));
 assert(footer_redirect(RestoreHintExact,777,true,true)==777);
 assert(footer_redirect(RestoreHintLower,777,true,true)==777);
 assert(footer_redirect(RestoreHintExact,777,false,true)==RestoreHintExact);
 assert(footer_redirect(RestoreHintExact,777,true,false)==RestoreHintExact);
 assert(footer_redirect(SettingsTitleExact,777,true,true)==SettingsTitleExact);
 assert(footer_enable(0,CanRestoreDefaultHash,true,true,true)==1);
 assert(footer_enable(0,CanRestoreDefaultHash,false,true,true)==0);
 assert(footer_enable(0,CanRestoreDefaultHash,true,false,true)==0);
 assert(footer_enable(0,CanRestoreDefaultHash,true,true,false)==0);
 assert(footer_enable(0,ValuePropertyHash,true,true,true)==0);
 std::cout<<"PASS: native GeneralInfo conversion requires a singleton VISE list; scoped title redirection does not override other labels\n";
}
