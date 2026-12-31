#pragma once
#include <cstdint>
namespace mcm::native {
// The user-supplied settings_main selects these exact case-sensitive
// prefab identifiers. The Stepper/Value constants are also in VISE source.
constexpr uint32_t StepperLook=0xE87016BDu,GeneralInfoLook=0x19DC391Bu,
                   SyntheticListWords=0xFF1C2A78u,ValuePropertyHash=0xF4E53011u;
constexpr uint32_t RestoreHintLower=0x9D291409u,RestoreHintExact=0xD41C0665u,CanRestoreDefaultHash=0x654F7DF1u;
inline bool restore_hint(uint32_t hash)noexcept{return hash==RestoreHintLower||hash==RestoreHintExact;}
inline uint32_t footer_redirect(uint32_t hash,uint32_t key,bool scoped,bool available)noexcept{return scoped&&available&&key&&restore_hint(hash)?key:hash;}
inline uint8_t footer_enable(uint8_t value,uint32_t property,bool scoped,bool from_core,bool verified)noexcept{return scoped&&from_core&&verified&&property==CanRestoreDefaultHash?1:value;}
// Retain proof only for the identical live registration and private caption.
inline uint64_t footer_identity(uint32_t page,uint32_t key)noexcept{return page&&key?(uint64_t(page)<<32)|key:0;}
inline bool footer_verified(uint32_t page,uint32_t key,uint64_t observed)noexcept{return observed&&footer_identity(page,key)==observed;}
constexpr uint32_t SettingsTitleLower=0x7021D371u,SettingsTitleExact=0xD2EC3C66u;
inline bool singleton_info(uint32_t look,uint32_t words,const int32_t* n)noexcept{
 return n&&look==StepperLook&&words==SyntheticListWords&&n[0]==n[1]&&n[1]==n[2]&&n[3]==1&&n[4]==0&&n[5]==0;
}
inline uint32_t title_redirect(uint32_t hash,uint32_t private_title,bool scoped)noexcept{
 return scoped&&private_title&&(hash==SettingsTitleLower||hash==SettingsTitleExact)?private_title:hash;
}
}
