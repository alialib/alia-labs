#include "color_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sm {

bool use_reference_math = false;

namespace {

double const pi = 3.14159265358979323846;

double
clamp01(double x)
{
    return std::min(1.0, std::max(0.0, x));
}

double
to_linear(double v)
{
    return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
}

double
toe(double x)
{
    double const k = 1.206 / 1.03 * x - .206;
    return .5 * (k + std::sqrt(k * k + .12 * 1.206 / 1.03 * x));
}

double
untoe(double x)
{
    return (x * x + .206 * x) / (1.206 / 1.03 * (x + .03));
}

struct vec3
{
    double v[3];
};

// the rows of the matrix from (cubed) LMS to linear sRGB
double const lms_to_rgb[3][3]
    = {{4.0767416621, -3.3077115913, .2309699292},
       {-1.2684380046, 2.6097574011, -.3413193965},
       {-.0041960863, -.7034186147, 1.707614701}};

vec3
linear_rgb(double L, double a, double b)
{
    double const l = L + .3963377774 * a + .2158037573 * b;
    double const m = L - .1055613458 * a - .0638541728 * b;
    double const s = L - .0894841775 * a - 1.291485548 * b;
    double const l3 = l * l * l, m3 = m * m * m, s3 = s * s * s;
    vec3 v;
    for (int i = 0; i < 3; ++i)
    {
        v.v[i] = lms_to_rgb[i][0] * l3 + lms_to_rgb[i][1] * m3
               + lms_to_rgb[i][2] * s3;
    }
    return v;
}

// how far outside of sRGB a color can be and still count as inside
double const gamut_tolerance = .0005;

// Return how far outside of sRGB `v` is (or a negative number if it's
// inside).
double
gamut_excess(vec3 const& v)
{
    double const high = std::max(std::max(v.v[0], v.v[1]), v.v[2]) - 1;
    double const low = -std::min(std::min(v.v[0], v.v[1]), v.v[2]);
    return std::max(high, low) - gamut_tolerance;
}

// the linear sRGB colors along a line of constant lightness and hue, from
// the gray at 0 to the color (a, b) at 1 - LMS is linear in the distance
// before it's cubed, so each channel is a cubic.
struct chroma_line
{
    double c0, c1[3], c2[3], c3[3];

    chroma_line(double L, double a, double b)
    {
        double const d[3]
            = {.3963377774 * a + .2158037573 * b,
               -.1055613458 * a - .0638541728 * b,
               -.0894841775 * a - 1.291485548 * b};
        c0 = L * L * L;
        for (int i = 0; i < 3; ++i)
        {
            c1[i] = c2[i] = c3[i] = 0;
            for (int j = 0; j < 3; ++j)
            {
                double const x = lms_to_rgb[i][j] * d[j];
                c1[i] += x;
                c2[i] += x * d[j];
                c3[i] += x * d[j] * d[j];
            }
            c1[i] *= 3 * L * L;
            c2[i] *= 3 * L;
        }
    }

    vec3
    at(double k) const
    {
        vec3 v;
        for (int i = 0; i < 3; ++i)
            v.v[i] = c0 + k * (c1[i] + k * (c2[i] + k * c3[i]));
        return v;
    }
};

// Return how far along `line` sRGB reaches, as a multiple of `1 / steps`.
// (The caller has checked that it doesn't reach 1.)
double
gamut_edge(chroma_line const& line, double steps)
{
    // Close in on the edge with the Illinois form of false position, which
    // takes a handful of steps.
    double in = 0, out = 1;
    double f_in = gamut_excess(line.at(in)),
           f_out = gamut_excess(line.at(out));
    int side = 0;
    for (int i = 0; i < 30 && (out - in) * steps > .25; ++i)
    {
        double k = in - f_in * (out - in) / (f_out - f_in);
        // Aim slightly past the estimate, so that both ends close in.
        k += side * .05 / steps;
        k = k > in && k < out ? k : (in + out) / 2;
        double const f = gamut_excess(line.at(k));
        if (f > 0)
        {
            out = k;
            f_out = f;
            if (side < 0)
                f_in /= 2;
            side = -1;
        }
        else
        {
            in = k;
            f_in = f;
            if (side > 0)
                f_out /= 2;
            side = 1;
        }
    }
    double const k = std::floor(out * steps) / steps;
    return k <= in || gamut_excess(line.at(k)) <= 0 ? k : k - 1 / steps;
}

// tables for converting between linear values and 8-bit sRGB channels
struct channel_tables
{
    static constexpr int cells = 4096;

    // `to_linear` for each channel value
    double linear[256];
    // the smallest linear value that rounds to each channel value (with an
    // extra one that's never reached)
    double threshold[257];
    // the channel value at the start of each cell of the range from 0 to 1
    std::uint8_t start[cells + 1];

    channel_tables()
    {
        for (int i = 0; i < 256; ++i)
            linear[i] = to_linear(i / 255.0);
        threshold[0] = 0;
        for (int i = 1; i < 256; ++i)
        {
            double const v = (i - .5) / 255;
            threshold[i] = v <= 12.92 * .0031308
                             ? v / 12.92
                             : std::pow((v + .055) / 1.055, 2.4);
        }
        threshold[256] = 2;
        for (int i = 0, n = 0; i <= cells; ++i)
        {
            while (double(i) / cells >= threshold[n + 1])
                ++n;
            start[i] = std::uint8_t(n);
        }
    }

    // Convert a linear value to sRGB, rounded to 8 bits.
    std::uint8_t
    channel(double x) const
    {
        x = clamp01(x);
        int n = start[int(x * cells)];
        while (x >= threshold[n + 1])
            ++n;
        return std::uint8_t(n);
    }
};

channel_tables const&
tables()
{
    static channel_tables const t;
    return t;
}

// how precisely the edge of sRGB is found, as a fraction of a color's chroma
double const fast_steps = 1 << 12;

// Return the linear sRGB color for an (uncorrected) lightness and a chroma
// that's reduced as far as it has to be.
vec3
mapped_rgb(double L, double a, double b)
{
    vec3 const v = linear_rgb(L, a, b);
    if (gamut_excess(v) <= 0)
        return v;
    chroma_line const line(L, a, b);
    return line.at(
        gamut_edge(line, use_reference_math ? 1 << 18 : fast_steps));
}

// the luminance of a linear sRGB color
double
luminance_of(vec3 const& v)
{
    return .2126 * clamp01(v.v[0]) + .7152 * clamp01(v.v[1])
         + .0722 * clamp01(v.v[2]);
}

// Find the (uncorrected) lightness between `low` and `high` that gives the
// chroma (a, b) the luminance `goal`. (The caller knows that there is one.)
double
lightness_for(double goal, double a, double b, double low, double high)
{
    // A gray's luminance is the cube of its lightness, and other colors aren't
    // far off, so start there and correct it by how far off it is.
    double x = std::min(high, std::max(low, std::cbrt(goal)));
    for (int i = 0; i < 12; ++i)
    {
        double const y = luminance_of(mapped_rgb(x, a, b));
        double const error = y - goal;
        // (This is well under the rounding to 8 bits.)
        if (std::abs(error) <= .0005 * goal + 1e-6)
            break;
        (error > 0 ? high : low) = x;
        double const slope = 3 * std::max(x * x, 1e-4);
        double const next = x - error / slope;
        x = next > low && next < high ? next : (low + high) / 2;
    }
    return x;
}

double
luminance(color const& c)
{
    channel_tables const& t = tables();
    rgb8 const p = to_rgb8(c);
    return .2126 * t.linear[p.r] + .7152 * t.linear[p.g]
         + .0722 * t.linear[p.b];
}

double
ratio_of_luminances(double x, double y)
{
    return (std::max(x, y) + .05) / (std::min(x, y) + .05);
}

} // namespace

color
lch(double L, double c, double h, double A)
{
    return {L, c * std::cos(h * pi / 180), c * std::sin(h * pi / 180), A};
}

double
chroma_of(color const& c)
{
    return std::hypot(c.a, c.b);
}

double
hue_of(color const& c)
{
    return std::fmod(std::atan2(c.b, c.a) * 180 / pi + 360, 360);
}

color
from_hex(std::uint32_t rgb)
{
    double const r = to_linear(((rgb >> 16) & 0xff) / 255.0);
    double const g = to_linear(((rgb >> 8) & 0xff) / 255.0);
    double const b = to_linear((rgb & 0xff) / 255.0);
    double const l
        = std::cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b);
    double const m
        = std::cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b);
    double const n
        = std::cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
    return {
        toe(.2104542553 * l + .793617785 * m - .0040720468 * n),
        1.9779984951 * l - 2.428592205 * m + .4505937099 * n,
        .0259040371 * l + .7827717662 * m - .808675766 * n,
        1};
}

rgb8
to_rgb8(color const& c)
{
    vec3 const v = mapped_rgb(untoe(clamp01(c.L)), c.a, c.b);
    channel_tables const& t = tables();
    return {t.channel(v.v[0]), t.channel(v.v[1]), t.channel(v.v[2])};
}

std::string
hex_of(color const& c)
{
    rgb8 const p = to_rgb8(c);
    char buffer[8];
    std::snprintf(buffer, sizeof buffer, "#%02x%02x%02x", p.r, p.g, p.b);
    return buffer;
}

std::string
text_of(color const& c)
{
    if (c.A == 0)
        return "none";
    std::string s = hex_of(c);
    if (c.A < 1)
        s += " at " + std::to_string(int(std::lround(c.A * 100))) + "%";
    return s;
}

double
contrast_ratio(color const& x, color const& y)
{
    return ratio_of_luminances(luminance(x), luminance(y));
}

double
max_chroma(double L, double h)
{
    // (No color in sRGB has a chroma this high.)
    double const limit = .4;
    chroma_line const line(
        untoe(clamp01(L)),
        limit * std::cos(h * pi / 180),
        limit * std::sin(h * pi / 180));
    return limit * gamut_edge(line, 1 << 16);
}

double
saturation_of(color const& c)
{
    return clamp01(chroma_of(c) / std::max(max_chroma(c.L, hue_of(c)), .02));
}

color
mix(color const& p, color const& q, double t)
{
    return {
        p.L + (q.L - p.L) * t,
        p.a + (q.a - p.a) * t,
        p.b + (q.b - p.b) * t,
        p.A + (q.A - p.A) * t};
}

color
over(color const& p, color const& q)
{
    if (p.A >= 1)
        return p;
    return {
        q.L + (p.L - q.L) * p.A,
        q.a + (p.a - q.a) * p.A,
        q.b + (p.b - q.b) * p.A,
        1};
}

color
with_lightness(color const& c, double L)
{
    return {clamp01(L), c.a, c.b, c.A};
}

color
away_from(color const& c, color const& o, double d)
{
    double const s = c.L >= o.L ? 1 : -1, x = c.L + s * d;
    return with_lightness(c, x >= 0 && x <= 1 ? x : c.L - s * d);
}

color
separate_from(color const& c, color const& o, double d)
{
    if (std::abs(c.L - o.L) >= d - 1e-6)
        return c;
    double const L = c.L >= o.L && o.L + d <= 1 ? o.L + d
                   : o.L - d >= 0               ? o.L - d
                                                : o.L + d;
    return with_lightness(c, L);
}

namespace {

// Return what fraction of the chroma that fits in sRGB `c` has. (This is the
// same as `saturation_of`, without going through the hue.)
double
fast_saturation(color const& c, double chroma)
{
    if (chroma < 1e-9)
        return 0;
    // (No color in sRGB has a chroma this high.)
    double const limit = .4;
    double const k = limit / chroma;
    chroma_line const line(untoe(clamp01(c.L)), c.a * k, c.b * k);
    return clamp01(
        chroma / std::max(limit * gamut_edge(line, fast_steps), .02));
}

color
fast_tint(color const& s, color const& a, double t)
{
    double const u = 1 - t;
    double const u2 = u * u;
    double const k = 1 - u2 * std::sqrt(u);
    color c{
        s.L + (a.L - s.L) * t, s.a + (a.a - s.a) * k, s.b + (a.b - s.b) * k};
    auto chroma
        = [](color const& x) { return std::sqrt(x.a * x.a + x.b * x.b); };
    double const m = std::max(
        fast_saturation(s, chroma(s)) * u,
        fast_saturation(a, chroma(a)) * (1 - u2 * u2));
    double const x = fast_saturation(c, chroma(c));
    if (x > m)
    {
        c.a *= m / x;
        c.b *= m / x;
    }
    return c;
}

} // namespace

color
tint(color const& s, color const& a, double t)
{
    if (!use_reference_math)
        return fast_tint(s, a, t);
    double const k = 1 - std::pow(1 - t, 2.5);
    color const c{
        s.L + (a.L - s.L) * t, s.a + (a.a - s.a) * k, s.b + (a.b - s.b) * k};
    double const m = std::max(
        saturation_of(s) * (1 - t),
        saturation_of(a) * (1 - std::pow(1 - t, 4)));
    double const x = saturation_of(c);
    if (x <= m)
        return c;
    return lch(c.L, chroma_of(c) * m / x, hue_of(c));
}

namespace {

// Move `c`, which doesn't have enough contrast, to the nearest lightness that
// does, on the side of `pole`. `g` is the luminance that it's measured
// against. Report whether there is one.
bool
solve_contrast(color const& c, double g, double target, double pole, color& r)
{
    // The luminance to reach is known ahead of time, so this solves for the
    // lightness that has it.
    double const goal
        = pole == 1 ? (g + .05) * target - .05 : (g + .05) / target - .05;
    if (goal > 1 || goal < 0)
        return false;
    double const L = untoe(clamp01(c.L));
    double const x = pole == 1 ? lightness_for(goal, c.a, c.b, L, 1)
                               : lightness_for(goal, c.a, c.b, 0, L);
    // Rounding to 8 bits can lose a little, so move on until it's enough.
    double const step = pole == 1 ? .0012 : -.0012;
    r = with_lightness(c, toe(x));
    for (int i = 0; i < 12; ++i)
    {
        if (ratio_of_luminances(luminance(r), g) >= target)
            return true;
        r = with_lightness(c, r.L + step);
    }
    r = with_lightness(c, pole);
    return true;
}

} // namespace

color
ensure_contrast(color const& c, color const& against, double target)
{
    double const g = luminance(against);
    auto ratio
        = [&](color const& x) { return ratio_of_luminances(luminance(x), g); };
    if (ratio(c) >= target)
        return c;
    // Search for the lightness nearest to `c` that reaches the target, on
    // the side of `pole`, or report that there's none.
    auto search = [&](double pole, color* out) {
        if (!use_reference_math)
            return solve_contrast(c, g, target, pole, *out);
        if (ratio(with_lightness(c, pole)) < target)
            return false;
        double bad = c.L, ok = pole;
        for (int i = 0; i < 20; ++i)
        {
            double const m = (bad + ok) / 2;
            if (ratio(with_lightness(c, m)) >= target)
                ok = m;
            else
                bad = m;
        }
        *out = with_lightness(c, ok);
        return true;
    };
    double const up = c.L >= against.L ? 1 : 0;
    color r;
    if (search(up, &r))
        return r;
    // If the target is out of reach, stay on this side when that's still
    // readable rather than flipping.
    if (ratio(with_lightness(c, up)) >= 3)
        return with_lightness(c, up);
    if (search(1 - up, &r))
        return r;
    color const w = with_lightness(c, 1), k = with_lightness(c, 0);
    return ratio(w) > ratio(k) ? w : k;
}

color
on_color(color const& c)
{
    color const white{1, 0, 0, 1};
    if (contrast_ratio(white, c) >= 3)
        return white;
    if (use_reference_math)
        return lch(.07, std::min(.03, chroma_of(c) * .2), hue_of(c));
    double const chroma = std::sqrt(c.a * c.a + c.b * c.b);
    double const k = chroma > .15 ? .03 / chroma : .2;
    return {.07, c.a * k, c.b * k, 1};
}

} // namespace sm
