#pragma once

// The 20 palettes that the mock-up tested the default formulas with, and the
// theme styles that they become.

#include "model.hpp"

#include <cstdint>

namespace sm {

// colors given for one mode (-1 where a color isn't given)
struct mode_colors
{
    std::int64_t surface = -1;
    std::int64_t text = -1;
    std::int64_t primary = -1;
    std::int64_t danger = -1;
};

struct palette
{
    char const* name;
    // Each of these may be missing. `any` applies to both modes.
    bool has_light, has_dark, has_any;
    mode_colors light, dark, any;
};

int
palette_count();

palette const&
get_palette(int index);

// Return the colors that `p` gives in a mode. If a mode has none of its own,
// it takes the accents of the other one.
mode_colors
given(palette const& p, bool dark);

// Return the theme style for the palette at `index`. Each role is defined for
// both modes, and a mode that's missing falls through to the definition that
// it replaces (Alia's default).
style const&
palette_style(int index);

} // namespace sm
