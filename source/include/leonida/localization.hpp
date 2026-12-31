#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>
#include <leonida/localized_words.hpp>
namespace mcm {
// The original EN/RU persisted values and native list indexes are unchanged.
enum class Language { English=0, Russian=1, French, German, Italian, Spanish,
    SpanishLatinAmerican, PortugueseBrazil, Polish, Korean, Japanese,
    ChineseSimplified, ChineseTraditional, Auto };
inline constexpr int LanguageCount=14;
inline constexpr std::array<std::string_view,LanguageCount> LanguageCodes={
 "en","ru","fr","de","it","es","es-419","pt-br","pl","ko","ja","zh-hans","zh-hant","auto"};
inline constexpr std::array<std::string_view,LanguageCount> LanguageNames={
 "English","Русский","Français","Deutsch","Italiano","Español",
 "Español (Latinoamérica)","Português (Brasil)","Polski","한국어","日本語","简体中文","繁體中文","Auto"};
inline std::atomic<Language> detected_game_language{Language::English};
inline bool language_valid(int i){return i>=0&&i<LanguageCount;}
inline Language effective_language(Language l){
 return l==Language::Auto?detected_game_language.load(std::memory_order_relaxed):
   language_valid(int(l))?l:Language::English;
}
inline std::string_view language_code(Language l){return language_valid(int(l))?LanguageCodes[size_t(l)]:LanguageCodes[0];}
inline std::optional<Language> parse_language(std::string_view code){
 for(int i=0;i<LanguageCount;++i)if(LanguageCodes[size_t(i)]==code)return Language(i);
 return {};
}
inline std::string_view tr(Language l,std::string_view en,std::string_view ru){
 l=effective_language(l);
 if(l==Language::English)return en;
 if(l==Language::Russian)return ru.empty()?en:ru;
 auto translated=lookup_localized_word(en,size_t(int(l)-2));
 return translated.empty()?en:translated;
}
inline std::string_view language_name(Language choice,Language display){
 if(choice==Language::Auto)return tr(display,"Automatic (game language)","Авто (язык игры)");
 return language_valid(int(choice))?LanguageNames[size_t(choice)]:LanguageNames[0];
}
inline std::string_view localized_name(Language l){return effective_language(l)==Language::Russian?"Леонида MCM":"Leonida MCM";}
inline Language cycle_language(Language l,int delta){
 const int i=language_valid(int(l))?int(l):0;
 return Language((i+(delta<0?LanguageCount-1:1))%LanguageCount);
}
// Build 1.0.2.1 returns a hash of the language code, not GTA V's ordinal.
// Treat unknown native values as unsupported; no guessed integer fallback.
constexpr uint32_t language_hash(std::string_view s){
 uint32_t h=0;for(unsigned char c:s){if(c>='A'&&c<='Z')c=static_cast<unsigned char>(c+32);h+=c;h+=h<<10;h^=h>>6;}
 h+=h<<3;h^=h>>11;return h+(h<<15);
}
struct LanguageAlias {std::string_view code;Language language;};
inline constexpr LanguageAlias LocaleAliases[]={
 {"en",Language::English},{"en-us",Language::English},{"en-gb",Language::English},{"english",Language::English},{"american",Language::English},
 {"ru",Language::Russian},{"ru-ru",Language::Russian},{"russian",Language::Russian},
 {"fr",Language::French},{"fr-fr",Language::French},{"fr-ca",Language::French},{"french",Language::French},
 {"de",Language::German},{"de-de",Language::German},{"german",Language::German},
 {"it",Language::Italian},{"it-it",Language::Italian},{"italian",Language::Italian},
 {"es",Language::Spanish},{"es-es",Language::Spanish},{"spanish",Language::Spanish},
 {"es-mx",Language::SpanishLatinAmerican},{"es_mx",Language::SpanishLatinAmerican},{"es-419",Language::SpanishLatinAmerican},{"es_419",Language::SpanishLatinAmerican},{"es-us",Language::SpanishLatinAmerican},{"mexican",Language::SpanishLatinAmerican},
 {"pt",Language::PortugueseBrazil},{"pt-br",Language::PortugueseBrazil},{"pt_br",Language::PortugueseBrazil},{"portuguese",Language::PortugueseBrazil},{"brazilian",Language::PortugueseBrazil},
 {"pl",Language::Polish},{"pl-pl",Language::Polish},{"polish",Language::Polish},
 {"ko",Language::Korean},{"ko-kr",Language::Korean},{"kr",Language::Korean},{"korean",Language::Korean},
 {"ja",Language::Japanese},{"ja-jp",Language::Japanese},{"jp",Language::Japanese},{"japanese",Language::Japanese},
 {"zh",Language::ChineseSimplified},{"zh-hans",Language::ChineseSimplified},{"zh-cn",Language::ChineseSimplified},{"zh_cn",Language::ChineseSimplified},{"zh_hans",Language::ChineseSimplified},{"zhs",Language::ChineseSimplified},{"chs",Language::ChineseSimplified},{"chinesesimp",Language::ChineseSimplified},
 {"zh-hant",Language::ChineseTraditional},{"zh-tw",Language::ChineseTraditional},{"zh_tw",Language::ChineseTraditional},{"zh_hant",Language::ChineseTraditional},{"zh-hk",Language::ChineseTraditional},{"zht",Language::ChineseTraditional},{"cht",Language::ChineseTraditional},{"chinesetrad",Language::ChineseTraditional}
};
inline std::optional<Language> game_language_from_hash(uint32_t hash){
 for(auto& a:LocaleAliases)if(language_hash(a.code)==hash)return a.language;
 return {};
}
} // namespace mcm
