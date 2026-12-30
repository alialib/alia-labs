// The module behind a page that times the style model on a phone (see
// timing.html). The native timings are in check.cpp.

#include "defaults.hpp"
#include "palettes.hpp"

#include <emscripten.h>

#include <string>
#include <vector>

using namespace sm;

namespace {

// Return the window's scope for the `i`th of the palettes, in either mode.
scope*
window_for(int i)
{
    int const palette = i % palette_count();
    bool const is_dark = i / palette_count() % 2 != 0;
    return make_theme(
        {palette_style(palette), set(dark, is_dark ? 1.0 : 0.0)},
        std::to_string(palette) + (is_dark ? "d" : "l"));
}

// Return `region_count` different surfaces that a region can be on.
std::vector<style> const&
region_surfaces(int region_count)
{
    static std::vector<style> sets;
    while (int(sets.size()) < region_count)
    {
        value v;
        v.k = kind::color;
        v.c = lch(0.9, 0.03, double(sets.size()) * 47);
        sets.push_back(set_value(surface, v));
    }
    return sets;
}

std::uint32_t const button_states[]
    = {0, state_hovered, state_hovered | state_pressed, state_disabled};

// Ask for what six kinds of components look like in seven scopes, and in seven
// more for each of `region_count` regions. (This is the screen that check.cpp
// times, if there are no regions.)
void
show_screen(int theme, int state_count, int region_count)
{
    static symbol_base const* const fields[] = {
        &text,
        &text.muted,
        &panel.paint,
        &button.paint,
        &checkbox.paint,
        &radio.ring,
        &radio.dot,
        &toggle.track,
        &toggle.thumb,
        &slider.track,
        &slider.fill,
        &slider.thumb};
    scope* const window = window_for(theme);
    for (int i = -1; i < region_count; ++i)
    {
        scope* const w
            = i < 0 ? window : enter(window, region_surfaces(region_count)[i]);
        scope* const r = enter(w, raised);
        scope* const scopes[]
            = {w,
               r,
               enter(r, raised),
               enter(w, callout),
               enter(w, inverse),
               enter(w, sidebar),
               enter(r, callout)};
        for (scope* s : scopes)
        {
            for (symbol_base const* f : fields)
            {
                for (int j = 0; j < state_count; ++j)
                    pick(s, *f, button_states[j]);
            }
            pick(s, checkbox.paint, state_selected);
            pick(s, toggle.track, state_selected);
        }
    }
}

int next_theme = 0;

} // namespace

// Choose whether everything is resolved by the reference evaluator, with the
// reference color math (or else by the fast ones).
extern "C" EMSCRIPTEN_KEEPALIVE void
choose_reference(int choose)
{
    use_reference = use_reference_math = choose != 0;
    clear_store();
}

// Resolve a screen from nothing, `count` times, and return how long each one
// took on average, in microseconds. (The browser's clock can be as coarse as a
// millisecond, but that averages out.)
extern "C" EMSCRIPTEN_KEEPALIVE double
time_cold(int state_count, int region_count, int count)
{
    region_surfaces(region_count);
    double total = 0;
    for (int i = 0; i < count; ++i)
    {
        clear_store();
        double const t0 = emscripten_get_now();
        show_screen(next_theme++, state_count, region_count);
        total += emscripten_get_now() - t0;
    }
    return total * 1000 / count;
}

// Ask for a screen that's already been resolved, `count` times, and return how
// long each one took, in microseconds.
extern "C" EMSCRIPTEN_KEEPALIVE double
time_kept(int region_count, int count)
{
    clear_store();
    show_screen(0, 1, region_count);
    double const t0 = emscripten_get_now();
    for (int i = 0; i < count; ++i)
        show_screen(0, 1, region_count);
    return (emscripten_get_now() - t0) * 1000 / count;
}

// Do some plain arithmetic, `count` times, and return how long each one took,
// in microseconds. This shows how fast the processor is running at the time.
// (It takes about as long on a desktop as a small screen does.)
extern "C" EMSCRIPTEN_KEEPALIVE double
time_arithmetic(int count)
{
    static double volatile sink = 0;
    double const t0 = emscripten_get_now();
    for (int i = 0; i < count; ++i)
    {
        double x = sink;
        for (int j = 0; j < 120000; ++j)
            x = x * 0.999 + j;
        sink = x;
    }
    return (emscripten_get_now() - t0) * 1000 / count;
}
