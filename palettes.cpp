#include "palettes.hpp"

#include "defaults.hpp"

#include <vector>

namespace sm {

namespace {

mode_colors
mc(std::int64_t surface,
   std::int64_t text,
   std::int64_t primary,
   std::int64_t danger)
{
    return {surface, text, primary, danger};
}

mode_colors const nothing{};

std::int64_t const x = -1;

palette const palettes[] = {
    {"Alia default", true, true, false, nothing, nothing, nothing},
    {"GitHub",
     true,
     true,
     false,
     mc(0xffffff, 0x1f2328, 0x0969da, 0xcf222e),
     mc(0x0d1117, 0xe6edf3, 0x2f81f7, 0xf85149),
     nothing},
    {"Material 3",
     true,
     true,
     false,
     mc(0xfef7ff, 0x1d1b20, 0x6750a4, 0xb3261e),
     mc(0x141218, 0xe6e0e9, 0xd0bcff, 0xf2b8b5),
     nothing},
    {"Bootstrap",
     true,
     true,
     false,
     mc(0xffffff, 0x212529, 0x0d6efd, 0xdc3545),
     mc(0x212529, 0xdee2e6, 0x0d6efd, 0xdc3545),
     nothing},
    {"Solarized",
     true,
     true,
     false,
     mc(0xfdf6e3, 0x586e75, 0x268bd2, 0xdc322f),
     mc(0x002b36, 0x93a1a1, 0x268bd2, 0xdc322f),
     nothing},
    {"Nord",
     true,
     true,
     false,
     mc(0xeceff4, 0x2e3440, 0x5e81ac, 0xbf616a),
     mc(0x2e3440, 0xeceff4, 0x88c0d0, 0xbf616a),
     nothing},
    {"Gruvbox",
     true,
     true,
     false,
     mc(0xfbf1c7, 0x3c3836, 0xaf3a03, 0x9d0006),
     mc(0x282828, 0xebdbb2, 0xfe8019, 0xfb4934),
     nothing},
    {"Catppuccin",
     true,
     true,
     false,
     mc(0xeff1f5, 0x4c4f69, 0x8839ef, 0xd20f39),
     mc(0x1e1e2e, 0xcdd6f4, 0xcba6f7, 0xf38ba8),
     nothing},
    {"Rose Pine",
     true,
     true,
     false,
     mc(0xfaf4ed, 0x575279, 0x907aa9, 0xb4637a),
     mc(0x191724, 0xe0def4, 0xc4a7e7, 0xeb6f92),
     nothing},
    {"Dracula",
     false,
     true,
     false,
     nothing,
     mc(0x282a36, 0xf8f8f2, 0xbd93f9, 0xff5555),
     nothing},
    {"Tokyo Night",
     false,
     true,
     false,
     nothing,
     mc(0x1a1b26, 0xc0caf5, 0x7aa2f7, 0xf7768e),
     nothing},
    {"Ink on white",
     true,
     true,
     false,
     mc(0xffffff, 0x0a0a0a, 0x171717, x),
     mc(0x0a0a0a, 0xfafafa, 0xfafafa, x),
     nothing},
    {"High contrast",
     true,
     true,
     false,
     mc(0xffffff, 0x000000, 0x0000ee, 0xb00000),
     mc(0x000000, 0xffffff, 0xffff00, 0xff6b6b),
     nothing},
    {"Only yellow",
     false,
     false,
     true,
     nothing,
     nothing,
     mc(x, x, 0xffd400, x)},
    {"Only neon green",
     false,
     false,
     true,
     nothing,
     nothing,
     mc(x, x, 0x00e676, x)},
    {"Only navy", false, false, true, nothing, nothing, mc(x, x, 0x0b1f4b, x)},
    {"Only hot pink",
     false,
     false,
     true,
     nothing,
     nothing,
     mc(x, x, 0xff2e88, x)},
    {"Only red", false, false, true, nothing, nothing, mc(x, x, 0xd32f2f, x)},
    {"Only brown",
     false,
     false,
     true,
     nothing,
     nothing,
     mc(x, x, 0x7a4b2a, x)},
    {"Only gray", false, false, true, nothing, nothing, mc(x, x, 0x808080, x)},
};

// Define `role` from its colors in each mode.
style
role_style(symbol_base const& role, std::int64_t L, std::int64_t D)
{
    auto c = [](std::int64_t x) { return rgb(std::uint32_t(x)); };
    if (L >= 0 && D >= 0)
    {
        if (L == D)
            return set(role, c(L));
        return set(role, c(L) | when(dark, c(D)));
    }
    if (L >= 0)
        return set(role, c(L) | when(dark, previous));
    if (D >= 0)
        return set(role, expr(previous) | when(dark, c(D)));
    return {};
}

} // namespace

int
palette_count()
{
    return int(sizeof palettes / sizeof palettes[0]);
}

palette const&
get_palette(int index)
{
    return palettes[index];
}

mode_colors
given(palette const& p, bool is_dark)
{
    bool const has = is_dark ? p.has_dark : p.has_light;
    if (has)
        return is_dark ? p.dark : p.light;
    if (p.has_any)
        return p.any;
    mode_colors const& o = is_dark ? p.light : p.dark;
    mode_colors out;
    out.primary = o.primary;
    out.danger = o.danger;
    return out;
}

style const&
palette_style(int index)
{
    static std::vector<style> cache(palette_count());
    static std::vector<bool> made(palette_count());
    if (!made[index])
    {
        palette const& p = palettes[index];
        mode_colors const L = given(p, false), D = given(p, true);
        cache[index] = role_style(surface, L.surface, D.surface)
                     + role_style(text, L.text, D.text)
                     + role_style(primary, L.primary, D.primary)
                     + role_style(danger, L.danger, D.danger);
        made[index] = true;
    }
    return cache[index];
}

} // namespace sm
