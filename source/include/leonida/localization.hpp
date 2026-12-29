#pragma once
#include <string_view>
namespace mcm {
enum class Language { English=0, Russian=1 };
inline std::string_view tr(Language l,std::string_view en,std::string_view ru){return l==Language::Russian?ru:en;}
inline std::string_view localized_name(Language l){return tr(l,"Leonida MCM","Леонида MCM");}
} // namespace mcm
