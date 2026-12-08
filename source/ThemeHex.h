#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

namespace samplerTheme
{
// Opaque RGB only: accept #RRGGBB or RRGGBB, without interpreting partial input.
inline std::optional<std::uint32_t> parseThemeHex(std::string_view code) noexcept
{
    if (!code.empty() && code.front()=='#') code.remove_prefix(1);
    if (code.size()!=6) return std::nullopt;
    std::uint32_t rgb=0;
    for (const char c:code)
    {
        unsigned digit=0;
        if (c>='0' && c<='9') digit=static_cast<unsigned>(c-'0');
        else if (c>='a' && c<='f') digit=static_cast<unsigned>(c-'a'+10);
        else if (c>='A' && c<='F') digit=static_cast<unsigned>(c-'A'+10);
        else return std::nullopt;
        rgb=(rgb<<4u)|digit;
    }
    return rgb|0xff000000u;
}
}
