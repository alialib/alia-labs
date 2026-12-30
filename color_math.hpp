#pragma once

// Color math for the style model lab. This is a port of the web mock-up's
// math, so that the two can be compared exactly. Lightness is corrected near
// black (Ottosson's L_r), and a color's channels are Oklab otherwise.

#include <cstdint>
#include <string>

namespace sm {

// a color in Oklab, with corrected lightness and an alpha
struct color
{
    double L = 0;
    double a = 0;
    double b = 0;
    double A = 1;
};

inline bool
operator==(color const& x, color const& y)
{
    return x.L == y.L && x.a == y.a && x.b == y.b && x.A == y.A;
}

// the color from its corrected lightness, chroma and hue (in degrees)
color
lch(double L, double c, double h, double A = 1);

double
chroma_of(color const& c);

double
hue_of(color const& c);

color
from_hex(std::uint32_t rgb);

// Should contrast, tints and mapping to sRGB be worked out exactly as the
// mock-up does it? This is slower, and the results can differ by a level or
// two in 8 bits.
extern bool use_reference_math;

// sRGB channels, gamut-mapped by reducing chroma, and rounded to 8 bits
struct rgb8
{
    std::uint8_t r, g, b;
};
rgb8
to_rgb8(color const& c);

std::string
hex_of(color const& c);

// the mock-up's text for a color: "none", "#rrggbb" or "#rrggbb at N%"
std::string
text_of(color const& c);

double
contrast_ratio(color const& x, color const& y);

double
max_chroma(double L, double h);

double
saturation_of(color const& c);

color
mix(color const& p, color const& q, double t);

// `p` composited over `q`
color
over(color const& p, color const& q);

color
with_lightness(color const& c, double L);

// Move the lightness of `c` by `d`, away from that of `o` (or toward it if
// there's no room).
color
away_from(color const& c, color const& o, double d);

// Move the lightness of `c` until it's at least `d` from that of `o`.
color
separate_from(color const& c, color const& o, double d);

color
tint(color const& s, color const& a, double t);

color
ensure_contrast(color const& c, color const& against, double target);

// white if it has at least 3:1 against `c`, and near-black otherwise
color
on_color(color const& c);

} // namespace sm
