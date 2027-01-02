#pragma once

// A small parser for this example's own three documented settings.
// It never writes INI bytes; only MCM (or the user) may do that.
#include <charconv>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace json_example {
struct Config {
    bool enabled{};
    int count{};
    double level{};
};
constexpr size_t max_ini_bytes = 16 * 1024;
inline std::string_view trim(std::string_view s) {
    auto whitespace=[](char c){ return c==' ' || c=='\t'; };
    while (!s.empty() && whitespace(s.front())) s.remove_prefix(1);
    while (!s.empty() && whitespace(s.back())) s.remove_suffix(1);
    return s;
}
inline std::string ascii_lower(std::string_view s) {
    std::string out(s);
    for (auto& c:out) if (c>='A'&&c<='Z') c=static_cast<char>(c+('a'-'A'));
    return out;
}
inline std::optional<Config> parse_config(std::string_view text) {
    if (text.empty() || text.size()>max_ini_bytes || text.find('\0')!=text.npos)
        return {};
    if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
    std::string section;
    std::set<std::string> seen_sections;
    bool seen_enabled=false, seen_count=false, seen_level=false;
    Config result{};
    while (!text.empty()) {
        auto n=text.find('\n');
        auto line=text.substr(0,n);
        if (n==text.npos) text={}; else text.remove_prefix(n+1);
        if (!line.empty()&&line.back()=='\r') line.remove_suffix(1);
        if (line.find('\r')!=line.npos) return {};
        line=trim(line);
        if (line.empty()||line.front()==';'||line.front()=='#') continue;
        if (line.front()=='[') {
            if (line.size()<3||line.back()!=']') return {};
            section=ascii_lower(trim(line.substr(1,line.size()-2)));
            if (section.empty()||section.find_first_of("[]")!=section.npos||
                !seen_sections.insert(section).second) return {};
            continue;
        }
        auto eq=line.find('=');
        if (eq==line.npos) return {};
        auto key=ascii_lower(trim(line.substr(0,eq)));
        if (key.empty()) return {};
        if (section!="general") continue;
        auto raw=line.substr(eq+1);
        raw=trim(raw.substr(0,raw.find_first_of(";#")));
        if (key=="enabled") {
            if (seen_enabled) return {};
            auto value=ascii_lower(raw);
            if (value=="true"||value=="1") result.enabled=true;
            else if (value=="false"||value=="0") result.enabled=false;
            else return {};
            seen_enabled=true;
        } else if (key=="count") {
            if (seen_count||raw.empty()) return {};
            int value{};
            auto [end,error]=std::from_chars(raw.data(),raw.data()+raw.size(),value);
            if (error!=std::errc{}||end!=raw.data()+raw.size()||value<0||value>10)
                return {};
            result.count=value;
            seen_count=true;
        } else if (key=="level") {
            if (seen_level||raw.empty()) return {};
            // Formatting is locale-independent; a decimal JSON/MCM number
            // may also be expressed as an integer or scientific notation.
            double value{};
            auto [end,error]=std::from_chars(raw.data(),raw.data()+raw.size(),value,
                                             std::chars_format::general);
            if (error!=std::errc{}||end!=raw.data()+raw.size()||!std::isfinite(value)||
                value<0||value>1) return {};
            auto nearest=std::round(value*10.0)/10.0;
            if (std::abs(value-nearest)>0.000001) return {};
            result.level=nearest;
            seen_level=true;
        }
        // Unknown well-formed keys are ignored; the example never overwrites them.
    }
    if (!seen_enabled||!seen_count||!seen_level) return {};
    return result;
}
} // namespace json_example
