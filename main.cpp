// The style model lab: a sample UI whose colors all come from the prototype
// of the proposed style system (see docs/design/style_model.md). Alia's own
// widgets draw it, with resolved styles that the prototype fills in. The
// controls at the top change the theme, and the numbers under them show
// what each change cost. Any widget in the sample can be picked, to trace its
// colors back to the formulas that they come from.

#include "defaults.hpp"
#include "model.hpp"
#include "palettes.hpp"

#include <alia/abi/base/color.h>
#include <alia/abi/base/geometry.h>
#include <alia/abi/kernel/routing.h>
#include <alia/abi/ui/display/elements.h>
#include <alia/abi/ui/drawing/primitives.h>
#include <alia/abi/ui/geometry/api.h>
#include <alia/abi/ui/input/elements.h>
#include <alia/abi/ui/input/pointer.h>
#include <alia/abi/ui/library.h>
#include <alia/abi/ui/old_styling/context_api.h>
#include <alia/abi/ui/system/api.h>
#include <alia/abi/ui/system/work.h>
#include <alia/abi/ui/text.h>
#include <alia/impl/context.hpp>
#include <alia/impl/events.hpp>
#include <alia/kernel/actions/basic.hpp>
#include <alia/kernel/actions/operators.hpp>
#include <alia/kernel/macros.hpp>
#include <alia/kernel/signals/adaptors.hpp>
#include <alia/kernel/signals/basic.hpp>
#include <alia/kernel/signals/c_abi.hpp>
#include <alia/kernel/signals/lambdas.hpp>
#include <alia/kernel/signals/state.hpp>
#include <alia/platform/app.h>
#include <alia/ui/layout/api.hpp>
#include <alia/ui/library.hpp>

#include "common/demo_text.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace alia;
using namespace alia::operators;

namespace {

// THE LAB'S STATE

enum mode_choice
{
    MODE_LIGHT = 0,
    MODE_DARK = 1,
    MODE_BOTH = 2,
};

// a line in the style viewer
struct viewer_row
{
    // how far it's indented
    int depth = 0;
    // what goes before it if it's part of a definition (`=` for where the
    // formula starts, or `|`)
    char const* sign = "";
    std::string text;
    // what's shown at the end of the line (usually a value)
    std::string note;
    bool has_swatch = false;
    alia_srgba8 swatch = {};
    // Is this one of the widget's own fields?
    bool is_heading = false;
    // Is this the line that says where a definition is?
    bool is_site = false;
    // Is this a part of a formula that makes no difference at the moment?
    bool is_muted = false;
    // Can it be opened, to see how it was worked out?
    bool can_open = false;
    bool is_open = false;
    // what identifies it, if it can be opened
    std::string key;
};

// `viewer_state` is the state of the style viewer. It shows the widget that
// was picked, which reports on itself at each refresh. (Scopes don't outlive
// their theme, so a widget's scope isn't kept any longer than that.)
struct viewer_state
{
    // Is the user picking a widget?
    bool picking = false;
    bool has_picked = false;
    alia_element_id picked = {};

    // Is the part of the UI that's being emitted one that can be picked from?
    bool in_sample = false;

    // what the widget said about itself, if it was there for the last refresh
    bool is_there = false;
    std::string name;
    std::string path;
    sm::scope* scope = nullptr;
    std::uint32_t states = 0;
    std::vector<sm::symbol_base const*> fields;

    // the states that the viewer shows instead of the widget's own ones
    bool is_forced = false;
    std::uint32_t forced = 0;

    // the lines that were opened or closed by hand
    std::set<std::string> toggled;
    std::vector<viewer_row> rows;
};

struct lab_state
{
    alia_app* app = nullptr;
    int palette = 0;
    int mode = MODE_BOTH;

    // theme changes
    bool glossy = false;
    bool white_labels = false;
    bool high_contrast = false;
    bool theme_borders = false;
    bool outlined_delete = false;
    bool outlined_quiet = false;
    bool bold_selection = false;
    bool quiet_soft = false;
    double roundness = 0.5;
    bool live_accent = false;
    double accent_hue = 258;

    // how long a component takes to fade between two states
    double fade_ms = 150;

    // what's been resolved since the theme last changed
    std::string key;
    sm::stats since;
    // styles of Alia's own widgets, which are resolved as a whole
    int styles = 0;
    double resolve_us = 0;
    std::string error;

    // refresh passes
    int refreshes = 0;
    // refreshes that were asked for because the colors that a component gives
    // its contents changed with its state
    int state_refreshes = 0;
    // Has one been asked for since the last refresh?
    bool waiting_for_refresh = false;
    // the text that shows all of this, as of the last refresh
    std::string summary[2];

    viewer_state viewer;
};

lab_state g;

// THEMES

std::vector<sm::style>
theme_styles(bool is_dark)
{
    // Some groups of symbols share their names with functions in `alia` (e.g.,
    // `button`), so they have to be picked out wherever both are in use.
    using namespace sm;
    using sm::button;
    static style const glossy = set(solid, [](expr) {
        return previous | with_gradient(previous.fill() | darken(0.08), 90);
    });
    static style const white_labels
        = set(solid.text, [](expr) { return rgb(0xffffff); });
    static style const high_contrast = set(legibility, 7.0);
    static style const borders
        = set(button.paint, previous | with_border(border.strong));
    static style const outlined_delete = set(
        delete_button, previous + set(button.look, outline(button.accent)));
    static style const outlined_quiet = set(
        button.quiet, previous + set(button.look, outline(button.accent)));
    static style const bold_selection = set(
        ghost, [](expr a) { return previous | when(selected, solid(a)); });
    static style const quiet_soft = set(soft.strength, 0.1);

    std::vector<style> theme = {palette_style(g.palette)};
    if (g.glossy)
        theme.push_back(glossy);
    if (g.white_labels)
        theme.push_back(white_labels);
    if (g.high_contrast)
        theme.push_back(high_contrast);
    if (g.theme_borders)
        theme.push_back(borders);
    if (g.outlined_delete)
        theme.push_back(outlined_delete);
    if (g.outlined_quiet)
        theme.push_back(outlined_quiet);
    if (g.bold_selection)
        theme.push_back(bold_selection);
    if (g.quiet_soft)
        theme.push_back(quiet_soft);
    if (g.roundness != 0.5)
    {
        sm::value v;
        v.n = g.roundness;
        theme.push_back(set_value(sm::roundness, v));
    }
    if (g.live_accent)
    {
        sm::value v;
        v.k = kind::color;
        v.c = lch(0.55, 0.16, g.accent_hue);
        theme.push_back(set_value(primary, v));
    }
    sm::value d;
    d.n = is_dark ? 1 : 0;
    theme.push_back(set_value(dark, d));
    return theme;
}

std::string
theme_key(bool is_dark)
{
    char buffer[256];
    std::snprintf(
        buffer,
        sizeof buffer,
        "%d/%d%d%d%d%d%d%d%d/%.17g/%d/%.17g/%d",
        g.palette,
        g.glossy,
        g.white_labels,
        g.high_contrast,
        g.theme_borders,
        g.outlined_delete,
        g.outlined_quiet,
        g.bold_selection,
        g.quiet_soft,
        g.roundness,
        g.live_accent,
        g.live_accent ? g.accent_hue : 0.0,
        is_dark);
    return buffer;
}

sm::scope*
theme_root(bool is_dark)
{
    std::string const key = theme_key(is_dark);
    sm::scope* const root = sm::find_root(key);
    return root ? root : sm::make_theme(theme_styles(is_dark), key);
}

// RESOLVING COMPONENT STYLES

alia_srgba8
to_srgba(sm::color const& c)
{
    sm::rgb8 const p = sm::to_rgb8(c);
    return {
        p.r,
        p.g,
        p.b,
        std::uint8_t(std::lround(std::min(1.0, std::max(0.0, c.A)) * 255))};
}

std::uint32_t const state_of_status[]
    = {0,
       sm::state_hovered,
       sm::state_hovered | sm::state_pressed,
       sm::state_disabled};

// Resolve `e` (or its part `p`) in each interaction state, as Alia's widgets
// want it. `extra` adds states (e.g., selected).
alia_resolved_responsive_color
responsive(sm::expr e, sm::part p, sm::scope* s, std::uint32_t extra = 0)
{
    std::uint32_t states[4];
    for (int i = 0; i < 4; ++i)
        states[i] = state_of_status[i] | extra;
    sm::value v[4];
    sm::evaluate_states(e, p, s, states, 4, v);
    alia_srgba8 c[4];
    for (int i = 0; i < 4; ++i)
        c[i] = i > 0 && v[i] == v[i - 1] ? c[i - 1] : to_srgba(v[i].c);
    return {c[0], c[1], c[2], c[3]};
}

// Return the style that `compute` fills in for scope `s`, computing it only
// the first time it's asked for there. (Asking again is a lookup.)
template<class Style, class Compute>
Style const&
component_style(sm::scope* s, void const* key, Compute&& compute)
{
    auto i = s->components.find(key);
    if (i != s->components.end())
        return *static_cast<Style const*>(i->second.get());
    auto style = std::make_shared<Style>();
    auto const t0 = std::chrono::steady_clock::now();
    try
    {
        compute(*style);
    }
    catch (sm::style_error const& e)
    {
        g.error = e.what();
    }
    double const us = std::chrono::duration<double, std::micro>(
                          std::chrono::steady_clock::now() - t0)
                          .count();
    ++g.styles;
    g.resolve_us += us;
    s->components[key] = style;
    return *style;
}

alia_checkbox_resolved_style const&
checkbox_style(ui_context ctx, sm::scope* s)
{
    using namespace sm;
    using sm::checkbox;
    return component_style<alia_checkbox_resolved_style>(
        s, &checkbox.paint, [&](alia_checkbox_resolved_style& out) {
            out = *alia_checkbox_style_resolved_active(ctx);
            out.unchecked.fill = responsive(checkbox.paint, part::fill, s);
            out.unchecked.outline
                = responsive(checkbox.paint, part::border, s);
            out.checked.fill
                = responsive(checkbox.paint, part::fill, s, state_selected);
            out.checked.outline
                = responsive(checkbox.paint, part::border, s, state_selected);
            out.checkmark
                = responsive(checkbox.paint, part::text, s, state_selected);
            out.highlight = to_srgba(eval_color(checkbox.highlight, s));
            out.box_corner_radius = float(eval_number(shape.small, s) * 0.5);
        });
}

alia_radio_button_resolved_style const&
radio_style(ui_context ctx, sm::scope* s)
{
    using namespace sm;
    return component_style<alia_radio_button_resolved_style>(
        s, &radio.ring, [&](auto& out) {
            out = *alia_radio_button_style_resolved_active(ctx);
            out.outline = responsive(radio.ring, part::whole, s);
            out.dot = responsive(radio.dot, part::whole, s);
            out.highlight = to_srgba(eval_color(radio.highlight, s));
        });
}

alia_toggle_switch_resolved_style const&
toggle_style(ui_context ctx, sm::scope* s)
{
    using namespace sm;
    return component_style<alia_toggle_switch_resolved_style>(
        s, &toggle.track, [&](auto& out) {
            out = *alia_toggle_switch_style_resolved_active(ctx);
            out.off_track = responsive(toggle.track, part::whole, s);
            out.on_track
                = responsive(toggle.track, part::whole, s, state_selected);
            out.off_dot = responsive(toggle.thumb, part::whole, s);
            out.on_dot
                = responsive(toggle.thumb, part::whole, s, state_selected);
            out.highlight = to_srgba(eval_color(toggle.highlight, s));
        });
}

alia_slider_resolved_style const&
slider_style(ui_context ctx, sm::scope* s)
{
    using namespace sm;
    using sm::slider;
    return component_style<alia_slider_resolved_style>(
        s, &slider.track, [&](auto& out) {
            out = *alia_slider_style_resolved_active(ctx);
            out.track_color = responsive(slider.track, part::whole, s);
            out.track_fill = responsive(slider.fill, part::whole, s);
            out.thumb_color = responsive(slider.thumb, part::whole, s);
            out.highlight = to_srgba(eval_color(slider.highlight, s));
        });
}

// PLACES

// the scope that surrounds something in the UI, or a weighted mix of a few of
// them - It's a mix inside of a component that's fading between two states,
// since its contents are in the scope for each. The scopes are known on
// refresh, and the weights follow the fade on every pass.
struct place
{
    static constexpr int limit = 4;

    int count = 0;
    sm::scope* scopes[limit] = {};
    float weights[limit] = {};

    place() = default;
    place(sm::scope* s) : count(1), scopes{s}, weights{1.f}
    {
    }

    // Add `s` to the mix. Return false if there's no room for it.
    bool
    add(sm::scope* s, float weight)
    {
        for (int i = 0; i < count; ++i)
        {
            if (scopes[i] == s)
            {
                weights[i] += weight;
                return true;
            }
        }
        if (count == limit)
            return false;
        scopes[count] = s;
        weights[count] = weight;
        ++count;
        return true;
    }

    // Return the scope that a fade is heading for. (Alia's own widgets can
    // only draw one resolved style, so they jump to this one.)
    sm::scope*
    settled() const
    {
        return scopes[count - 1];
    }
};

// Apply `f` to each scope in `p`, and return the mix of what it returns.
template<class F>
place
map_place(place const& p, F&& f)
{
    place out;
    for (int i = 0; i < p.count; ++i)
        out.add(f(p.scopes[i]), p.weights[i]);
    return out;
}

place
enter(place const& p, sm::named_style const& c)
{
    return map_place(p, [&](sm::scope* s) { return sm::enter(s, c); });
}

place
enter(place const& p, sm::style const& o, char const* label = "inline")
{
    return map_place(p, [&](sm::scope* s) { return sm::enter(s, o, label); });
}

// Enter the scope of a popup that's declared in `p`.
place
enter_popup(place const& p)
{
    return map_place(p, [](sm::scope* s) { return sm::enter_popup(s); });
}

// what a call site asks for, for one widget: one of the component's variants,
// an override (normally of its accent), both or neither
struct own_style
{
    sm::style const* overrides = nullptr;

    own_style() = default;
    own_style(sm::named_style const& variant, sm::style const* extra = nullptr)
    {
        // Each combination is only built once.
        static std::map<std::pair<void const*, void const*>, sm::style> sets;
        auto const [i, is_new] = sets.try_emplace({&variant, extra});
        if (is_new)
        {
            i->second = sm::apply(variant);
            if (extra)
                i->second = i->second + *extra;
        }
        overrides = &i->second;
    }
};

sm::scope*
enter(sm::scope* s, own_style const& own)
{
    return own.overrides ? sm::enter(s, *own.overrides, "one widget") : s;
}
place
enter(place const& p, own_style const& own)
{
    return map_place(p, [&](sm::scope* s) { return enter(s, own); });
}

// Return what `field` looks like in `s`, or nothing much if it has an error
// (which is shown with the controls).
sm::look const&
look_of(sm::scope* s, sm::symbol_base const& field, std::uint32_t states)
{
    try
    {
        return sm::pick(s, field, states);
    }
    catch (sm::style_error const& e)
    {
        static sm::look const none;
        g.error = e.what();
        return none;
    }
}

// Return the scope for the contents of a component that's in `s`, with the
// override `own`, in the given states. `contents` is the named style that says
// what they get. If it has an error, they're in `s` itself.
sm::scope*
contents_scope(
    sm::scope* s,
    own_style const& own,
    sm::named_style const& contents,
    std::uint32_t states)
{
    try
    {
        return sm::enter_contents(
            s, enter(s, own), contents, states, sm::surface);
    }
    catch (sm::style_error const& e)
    {
        g.error = e.what();
        return s;
    }
}

// `look_mix` adds up weighted looks. Colors are mixed in Oklab, and a color
// counts in proportion to its opacity, so that fading in from a transparent
// one doesn't pass through black.
struct look_mix
{
    struct sum
    {
        double L = 0, a = 0, b = 0, A = 0;

        void
        add(sm::color const& c, double w)
        {
            L += w * c.A * c.L;
            a += w * c.A * c.a;
            b += w * c.A * c.b;
            A += w * c.A;
        }
        alia_srgba8
        result() const
        {
            if (A <= 0)
                return {0, 0, 0, 0};
            return to_srgba({L / A, a / A, b / A, A});
        }
    };

    // the only look in the mix, if there's just one
    sm::look const* only = nullptr;
    int count = 0;
    sum fill_start, fill_end, text, border;
    double border_width = 0;
    double angle = 0;
    bool gradient = false;

    void
    add(sm::look const& l, double w)
    {
        if (w <= 0 || &l == only)
            return;
        // Looks often turn out to be the same one, so don't add anything up
        // until there's a second one.
        if (count == 0)
        {
            only = &l;
            first_weight = w;
        }
        else
        {
            if (count == 1)
                accumulate(*only, first_weight);
            only = nullptr;
            accumulate(l, w);
        }
        ++count;
    }

    double first_weight = 0;

    void
    accumulate(sm::look const& l, double w)
    {
        fill_start.add(l.fill_start, w);
        fill_end.add(l.fill_end, w);
        text.add(l.text, w);
        border.add(l.border, w);
        border_width += w * l.border_width;
        if (l.gradient)
        {
            gradient = true;
            angle = l.angle;
        }
    }
};

// a look that's ready to be drawn
struct drawn_look
{
    alia_srgba8 fill = {}, fill_end = {}, text = {}, border = {};
    float border_width = 0;
    float angle = 0;
    bool gradient = false;
};

alia_srgba8
pack(sm::rgb8 const& p, double alpha)
{
    return {p.r, p.g, p.b, std::uint8_t(std::lround(alpha * 255))};
}

drawn_look
finish(look_mix const& m)
{
    if (m.only)
    {
        sm::look const& l = *m.only;
        return {
            pack(l.fill_start_rgb, l.fill_start.A),
            pack(l.fill_end_rgb, l.fill_end.A),
            pack(l.text_rgb, l.text.A),
            pack(l.border_rgb, l.border.A),
            float(l.border_width),
            float(l.angle),
            l.gradient};
    }
    return {
        m.fill_start.result(),
        m.fill_end.result(),
        m.text.result(),
        m.border.result(),
        float(m.border_width),
        float(m.angle),
        m.gradient};
}

// Return what `field` looks like in `p` in the given states.
drawn_look
pick(place const& p, sm::symbol_base const& field, std::uint32_t states = 0)
{
    if (p.count == 1)
    {
        look_mix m;
        m.only = &look_of(p.scopes[0], field, states);
        return finish(m);
    }
    look_mix m;
    for (int i = 0; i < p.count; ++i)
        m.add(look_of(p.scopes[i], field, states), p.weights[i]);
    return finish(m);
}

// Return the color of `field` in `p`.
alia_srgba8
pick_color(
    place const& p,
    sm::symbol<sm::k::color> const& field,
    std::uint32_t states = 0)
{
    return pick(p, field, states).fill;
}

// Return the value of `field` in `p`. (Numbers that affect the layout can't be
// in between, so this is the one that a fade is heading for.)
float
pick_number(place const& p, sm::symbol<sm::k::number> const& field)
{
    return float(look_of(p.settled(), field, 0).number);
}

// STATES AND FADES

std::uint32_t
states_of(alia_interaction_status_t status)
{
    if (status & ALIA_INTERACTION_STATUS_DISABLED)
        return sm::state_disabled;
    if (status & ALIA_INTERACTION_STATUS_ACTIVE)
        return sm::state_hovered | sm::state_pressed;
    if (status & ALIA_INTERACTION_STATUS_HOVERED)
        return sm::state_hovered;
    return 0;
}

// the states that a component is in, and the fade that it got there with
struct state_fade
{
    bool initialized = false;
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    alia_nanosecond_count end = 0;
};

alia_nanosecond_count
fade_duration()
{
    return alia_nanosecond_count(g.fade_ms * 1000000);
}

// Return how far along `f` is, from 0 to 1.
float
progress(ui_context ctx, state_fade const& f)
{
    alia_nanosecond_count const duration = fade_duration();
    if (f.from == f.to || duration <= 0)
        return 1.f;
    alia_nanosecond_count const left
        = f.end - alia_timing_tick_count(alia_ctx_kernel(ctx));
    if (left <= 0)
        return 1.f;
    float const x = 1.f - float(double(left) / double(duration));
    // (This is the same backwards, so a fade that turns around is continuous.)
    return x <= 0.f ? 0.f : x * x * (3.f - 2.f * x);
}

// Start fading to `states`.
void
fade_to(ui_context ctx, state_fade& f, std::uint32_t states)
{
    if (f.to == states)
        return;
    alia_nanosecond_count const now
        = alia_timing_tick_count(alia_ctx_kernel(ctx));
    alia_nanosecond_count const duration = fade_duration();
    alia_nanosecond_count const left = f.end - now;
    if (left > 0 && f.from == states)
    {
        // Turn around, starting from here.
        std::swap(f.from, f.to);
        f.end = now + duration - left;
        return;
    }
    // (If another fade was still going, this jumps to the end of it.)
    f.from = f.to;
    f.to = states;
    f.end = now + duration;
}

// Return the place for the contents of a component that's in `s`, with the
// override `own`, while it's in the states that `f` describes. `contents` is
// the named style that says what they get.
//
// The contents' scope starts from the surrounding one, so an override in the
// component's own scope only reaches the contents through what's in
// `contents`.
place
contents_of(
    ui_context ctx,
    place const& s,
    own_style const& own,
    sm::named_style const& contents,
    state_fade const& f)
{
    float const t = progress(ctx, f);
    place out;
    auto add = [&](int i, std::uint32_t states, float weight) {
        out.add(contents_scope(s.scopes[i], own, contents, states), weight);
    };
    // A fade inside of fades can need more scopes than a place can hold. In
    // that case, the outer ones go on, and this one jumps.
    bool const fits = s.count * 2 <= place::limit;
    bool const fading = f.from != f.to && fits;
    if (fading)
    {
        for (int i = 0; i < s.count; ++i)
            add(i, f.from, s.weights[i] * (1 - t));
    }
    for (int i = 0; i < s.count; ++i)
        add(i, f.to, s.weights[i] * (fading ? t : 1));
    return out;
}

// Update `f` for the component's current states, `live`.
//
// If the component's contents get the same in both states (see `contents_of`),
// it follows its state on any pass. Otherwise, it can only change on refresh,
// so this asks for one, and the component draws what its contents were
// refreshed for until then.
void
update_fade(
    ui_context ctx,
    state_fade& f,
    std::uint32_t live,
    place const& s,
    own_style const& own,
    sm::named_style const& contents)
{
    if (!f.initialized)
    {
        f.initialized = true;
        f.from = f.to = live;
    }
    if (is_refresh_event(*ctx))
    {
        fade_to(ctx, f, live);
        // Once a fade is over, its contents go back to being in one scope.
        if (progress(ctx, f) >= 1.f)
            f.from = f.to;
        return;
    }
    if (f.to != live)
    {
        bool same = true;
        for (int i = 0; i < s.count; ++i)
        {
            same = same
                && contents_scope(s.scopes[i], own, contents, f.to)
                       == contents_scope(s.scopes[i], own, contents, live);
        }
        if (same)
            fade_to(ctx, f, live);
        else
        {
            alia_ui_mark_dirty(alia_ctx_system(ctx));
            if (!g.waiting_for_refresh)
                ++g.state_refreshes;
            g.waiting_for_refresh = true;
        }
    }
    if (alia_is_draw_pass(ctx) && progress(ctx, f) < 1.f)
        alia_timing_request_animation_refresh(alia_ctx_kernel(ctx));
}

// Return what `field` looks like in `own` at this point in the fade `f`.
drawn_look
pick_fading(
    ui_context ctx,
    place const& own,
    sm::symbol_base const& field,
    state_fade const& f)
{
    float const t = progress(ctx, f);
    look_mix m;
    for (int i = 0; i < own.count; ++i)
    {
        if (t < 1)
            m.add(
                look_of(own.scopes[i], field, f.from),
                own.weights[i] * (1 - t));
        m.add(look_of(own.scopes[i], field, f.to), own.weights[i] * t);
    }
    return finish(m);
}

// TEXT

// Emit `s`, which may change from pass to pass.
void
say(ui_context ctx,
    std::string const& s,
    alia_resolved_font const* font,
    alia_srgba8 c,
    layout_flag_set flags = NO_FLAGS)
{
    alia_text_style const style = {.font = font, .color = c};
    std::uint64_t const h = std::hash<std::string>()(s);
    alia_text(
        ctx,
        raw_code(flags),
        alia_text_input_signal_make(s.data(), s.size(), alia_id_make_u64(h)),
        &style);
}

// Run `content` with plain text in the color that `text` has in `p`. (In a
// component that's fading, that's a mix, so the text fades along with it. In
// the core, this would be part of entering a scope.)
template<class Content>
void
with_text(ui_context ctx, place const& p, Content&& content)
{
    bool const push = !is_refresh_event(*ctx);
    if (push)
        alia_text_color_push(ctx, pick_color(p, sm::text));
    std::forward<Content>(content)();
    if (push)
        alia_text_color_pop(ctx);
}

// OVERRIDES

// Return the override that sets the accent of a button (or a badge) to
// `accent`. It's only built once for each accent.
sm::style const*
accent_of_button(sm::symbol<sm::k::color> const& accent)
{
    static std::map<void const*, sm::style> sets;
    auto const [i, is_new] = sets.try_emplace(&accent);
    if (is_new)
        i->second = sm::set(sm::button.accent, accent);
    return &i->second;
}
sm::style const*
accent_of_badge(sm::symbol<sm::k::color> const& accent)
{
    static std::map<void const*, sm::style> sets;
    auto const [i, is_new] = sets.try_emplace(&accent);
    if (is_new)
        i->second = sm::set(sm::badge.accent, accent);
    return &i->second;
}

// PICKING

// Let the user pick the widget that's being emitted, to see it in the style
// viewer. `s` is the widget's own place, `fields` are what it's drawn with,
// and `b` is its box (which is ignored on refresh).
//
// Containers have to call this before emitting their contents, so that
// whatever is inside of them is in front of them.
void
inspect(
    ui_context ctx,
    char const* name,
    place const& s,
    std::uint32_t states,
    std::initializer_list<sm::symbol_base const*> fields,
    alia_box const& b)
{
    viewer_state& v = g.viewer;
    alia_element_id const id = alia_element_use_id(alia_ctx_kernel(ctx));
    if (!v.in_sample)
        return;
    bool const is_picked = v.has_picked && alia_element_id_equal(v.picked, id);
    if (is_refresh_event(*ctx))
    {
        if (is_picked)
        {
            v.is_there = true;
            v.name = name;
            // (Looking at a place doesn't count as asking it for a style.)
            v.scope = s.scopes[s.count - 1];
            v.states = states;
            v.fields = fields;
        }
        return;
    }
    if (is_picked && v.is_there && v.states != states)
        alia_ui_mark_dirty(alia_ctx_system(ctx));
    if (v.picking && get_event_category(*ctx) == ALIA_CATEGORY_INPUT
        && alia_element_detect_click(ctx, id, ALIA_BUTTON_LEFT))
    {
        // (This decides what the viewer emits, so it can't change in the
        // middle of a pass.)
        post_action(ctx, callback([&v, id] {
                        v.picking = false;
                        v.has_picked = true;
                        v.picked = id;
                        v.is_forced = false;
                        v.toggled.clear();
                    }));
        return;
    }
    if (get_event_category(*ctx) != ALIA_CATEGORY_OUTPUT)
        return;
    if (v.picking)
    {
        alia_element_box_region(
            ctx, id, &b, ALIA_Z_PLANE_ACCENT, ALIA_REGION_MOUSE);
    }
    if (alia_is_draw_pass(ctx)
        && (is_picked || (v.picking && alia_element_is_hovered(ctx, id))))
    {
        alia_srgba8 const c = pick_color(s.scopes[s.count - 1], sm::focus);
        alia_draw_box(
            ctx,
            {id.instance, 0},
            alia_z(ctx, ALIA_Z_PLANE_ACCENT),
            b,
            {.fill_color = {c.r, c.g, c.b, std::uint8_t(v.picking ? 40 : 0)},
             .corner_radius = alia_px(ctx, 3.f),
             .border_width = alia_px(ctx, 2.f),
             .border_color = c});
    }
}

// Emit `content`, which is a widget that doesn't say where its box is, in a
// way that lets the user pick it. (See `inspect`.)
template<class Content>
void
inspectable(
    ui_context ctx,
    char const* name,
    place const& s,
    std::uint32_t states,
    std::initializer_list<sm::symbol_base const*> fields,
    layout_flag_set flags,
    Content&& content)
{
    alia_box b{};
    inset(ctx, padding(0.f) | report_box(b), flags, [&] {
        content();
        inspect(ctx, name, s, states, fields, b);
    });
}

// CONTAINERS

// direction that a box lays out its contents in
enum class direction
{
    column,
    row
};

void
draw_look(
    ui_context ctx,
    alia_instance_id id,
    alia_box const& b,
    drawn_look const& l,
    float radius)
{
    alia_draw_box(
        ctx,
        {id, 0},
        alia_z(ctx, ALIA_Z_PLANE_BACKGROUND),
        b,
        {.fill_color = l.fill,
         .corner_radius = alia_px(ctx, radius),
         .border_width = alia_px(ctx, l.border_width),
         .border_color = l.border,
         .fill_end_color = l.fill_end,
         .border_end_color = l.border,
         .gradient = l.gradient,
         .gradient_angle = l.angle});
}

// Draw a box that looks like `l` behind `content`, which is laid out along
// `dir`, inset by `pad`. If `l` is the look of a panel in some place, `s` is
// that place.
template<class Content>
void
box(ui_context ctx,
    drawn_look const& l,
    float radius,
    float pad,
    direction dir,
    layout_flag_set flags,
    Content&& content,
    place const* s = nullptr)
{
    alia_instance_id const id
        = alia_substrate_use_id(alia_ctx_kernel(ctx), ALIA_SITE(nullptr));
    alia_box b{};
    inset(ctx, padding(pad) | report_box(b), flags, [&] {
        if (alia_is_draw_pass(ctx))
            draw_look(ctx, id, b, l, radius);
        if (s)
        {
            inspect(
                ctx,
                "Panel",
                *s,
                0,
                {&sm::panel.paint, &sm::panel.radius, &sm::surface, &sm::text},
                b);
        }
        // (Rows and columns are components, so this has to be an `ALIA_IF`
        // even though `dir` doesn't change.)
        ALIA_IF (dir == direction::row)
        {
            row(ctx, gap(8.f), content);
        }
        ALIA_ELSE
        {
            column(ctx, gap(8.f), content);
        }
    });
}

// Emit a panel in `s`, which decides everything about how it looks. To get a
// raised panel, a callout or a sidebar, enter that style first.
template<class Content>
void
panel(
    ui_context ctx,
    place const& s,
    direction dir,
    layout_flag_set flags,
    Content&& content)
{
    box(
        ctx,
        pick(s, sm::panel.paint),
        pick_number(s, sm::panel.radius),
        14.f,
        dir,
        flags,
        [&] { with_text(ctx, s, content); },
        &s);
}

template<class Content>
void
panel(ui_context ctx, place const& s, layout_flag_set flags, Content&& content)
{
    panel(ctx, s, direction::column, flags, std::forward<Content>(content));
}

// Emit a heading, a caption and a link in `s`.
void
heading(ui_context ctx, place const& s, char const* t)
{
    inspectable(ctx, "Heading", s, 0, {&sm::text}, NO_FLAGS, [&] {
        say(ctx, t, &demo_get_fonts(ctx).heading_14, pick_color(s, sm::text));
    });
}

void
caption(
    ui_context ctx,
    place const& s,
    char const* t,
    layout_flag_set flags = NO_FLAGS)
{
    inspectable(ctx, "Caption", s, 0, {&sm::text.muted}, flags, [&] {
        say(ctx,
            t,
            &demo_get_fonts(ctx).body_14,
            pick_color(s, sm::text.muted),
            flags);
    });
}

void
link_text(ui_context ctx, place const& s, char const* t)
{
    inspectable(ctx, "Link", s, 0, {&sm::link.text}, NO_FLAGS, [&] {
        say(ctx,
            t,
            &demo_get_fonts(ctx).heading_14,
            pick_color(s, sm::link.text));
    });
}

// Emit a badge, colored by `badge.paint` in `s`.
void
badge(ui_context ctx, place const& s, char const* t)
{
    drawn_look const l = pick(s, sm::badge.paint);
    alia_instance_id const id
        = alia_substrate_use_id(alia_ctx_kernel(ctx), ALIA_SITE(nullptr));
    alia_layout_inset_begin(
        ctx,
        alia_edge_offsets_make_xy(8.f, 2.f),
        ALIA_CENTER_Y | ALIA_REPORT_BOX);
    alia_box r{};
    if (!is_refresh_event(*ctx))
    {
        r = alia_layout_consume_box(ctx);
        if (alia_is_draw_pass(ctx))
            draw_look(ctx, id, r, l, 9.f);
    }
    inspect(ctx, "Badge", s, 0, {&sm::badge.paint}, r);
    say(ctx, t, &demo_get_fonts(ctx).heading_14, l.text, FLUSH);
    alia_layout_inset_end(ctx);
}

// Emit a row that can be selected. `content` receives the place for its
// contents. Return whether it was clicked.
template<class Content>
bool
select_row(
    ui_context ctx,
    place const& s,
    bool is_selected,
    Content&& content,
    float padding_y = 6.f)
{
    alia_element_id const id = alia_element_use_id(alia_ctx_kernel(ctx));
    state_fade& f = *use_memory<state_fade>(ctx);
    update_fade(
        ctx,
        f,
        states_of(alia_element_get_interaction_status(ctx, id, 0))
            | (is_selected ? sm::state_selected : 0),
        s,
        {},
        sm::row.contents);
    drawn_look const l = pick_fading(ctx, s, sm::row.paint, f);
    float const radius = pick_number(s, sm::shape.small);

    bool clicked = false;
    alia_box b{};
    alia_layout_inset_begin(
        ctx,
        alia_edge_offsets_make_xy(10.f, padding_y),
        ALIA_FILL_X | ALIA_REPORT_BOX);
    if (!is_refresh_event(*ctx))
    {
        b = alia_layout_consume_box(ctx);
        if (get_event_category(*ctx) == ALIA_CATEGORY_INPUT)
            clicked = alia_element_detect_click(ctx, id, ALIA_BUTTON_LEFT);
        if (alia_is_draw_pass(ctx))
            draw_look(ctx, id.instance, b, l, radius);
    }
    inspect(ctx, "Row", s, f.to, {&sm::row.paint, &sm::shape.small}, b);
    place const inner = contents_of(ctx, s, {}, sm::row.contents, f);
    alia_layout_row_begin(ctx, ALIA_FILL_X, 10.f);
    with_text(ctx, inner, [&] { content(inner); });
    alia_layout_row_end(ctx);
    alia_layout_inset_end(ctx);
    if (!is_refresh_event(*ctx)
        && get_event_category(*ctx) == ALIA_CATEGORY_OUTPUT)
    {
        alia_element_box_region(
            ctx, id, &b, ALIA_Z_PLANE_CONTENT, ALIA_REGION_MOUSE);
    }
    return clicked;
}

// WIDGETS

// Emit a button in `s`, with the one-widget override `own` if it's given.
// `content` receives the place for its contents.
//
// This is the lab's own version of `alia_button_begin`, since that one
// resolves its style for every state ahead of time and decides what state it's
// in by itself. (See "States and contents" in the design.) If `out_box` isn't
// null, the button's box is stored there.
template<class Content>
void
lab_button(
    ui_context ctx,
    place const& s,
    own_style const& own,
    action<> const& on_click,
    Content&& content,
    bool is_selected = false,
    alia_box* out_box = nullptr)
{
    place const o = enter(s, own);
    bool const is_disabled = !action_is_ready(on_click);
    alia_element_id const id = alia_element_use_id(alia_ctx_kernel(ctx));
    state_fade& f = *use_memory<state_fade>(ctx);
    update_fade(
        ctx,
        f,
        states_of(alia_element_get_interaction_status(
            ctx, id, is_disabled ? ALIA_INTERACTION_STATUS_DISABLED : 0))
            | (is_selected ? sm::state_selected : 0),
        s,
        own,
        sm::button.contents);
    drawn_look const l = pick_fading(ctx, o, sm::button.paint, f);
    float const radius = pick_number(o, sm::button.radius);

    // (The layout is the same as that of Alia's button.)
    alia_button_resolved_style const& metrics
        = *alia_button_style_resolved_active(ctx);
    alia_layout_inset_begin(
        ctx,
        alia_edge_offsets_make_uniform(alia_spacing_active(ctx)),
        ALIA_DEFAULT_ALIGN_LEFT | ALIA_DEFAULT_BASELINE_Y);
    alia_layout_inset_begin(
        ctx,
        alia_edge_offsets_make_xy(metrics.padding_x, metrics.padding_y),
        ALIA_REPORT_BOX);
    alia_layout_row_begin(ctx, ALIA_BASELINE_Y, 8.f);

    bool activated = false;
    alia_box b{};
    if (!is_refresh_event(*ctx))
    {
        b = alia_layout_consume_box(ctx);
        if (out_box)
            *out_box = b;
        if (get_event_category(*ctx) == ALIA_CATEGORY_INPUT && !is_disabled)
            activated = alia_element_detect_click(ctx, id, ALIA_BUTTON_LEFT);
        if (alia_is_draw_pass(ctx))
            draw_look(ctx, id.instance, b, l, radius);
        alia_text_selection_push(ctx, ALIA_TEXT_SELECTION_NONE);
    }
    inspect(
        ctx, "Button", o, f.to, {&sm::button.paint, &sm::button.radius}, b);
    place const inner = contents_of(ctx, s, own, sm::button.contents, f);
    with_text(ctx, inner, [&] { content(inner); });
    if (!is_refresh_event(*ctx))
        alia_text_selection_pop(ctx);

    alia_layout_row_end(ctx);
    alia_layout_inset_end(ctx);
    alia_layout_inset_end(ctx);
    if (!is_refresh_event(*ctx)
        && get_event_category(*ctx) == ALIA_CATEGORY_OUTPUT)
    {
        // This comes after the contents, so that the button owns the hit.
        alia_element_box_region(
            ctx, id, &b, ALIA_Z_PLANE_CONTENT, ALIA_REGION_MOUSE);
    }
    if (activated)
        post_action(ctx, on_click);
}

void
lab_button(
    ui_context ctx,
    place const& s,
    own_style const& own,
    char const* label,
    action<> const& on_click,
    bool is_selected = false)
{
    lab_button(
        ctx,
        s,
        own,
        on_click,
        [&](place const&) {
            alia_text(ctx, raw_code(FLUSH), alia_text_literal(label), nullptr);
        },
        is_selected);
}

// Emit a button that opens a menu, and that's selected while it's open. The
// menu is declared inside of the button's contents, but it starts from the
// base scope there, so it takes nothing from the button. It has a menu of its
// own, which is one step further up.
void
menu_button(
    ui_context ctx,
    place const& s,
    own_style const& own,
    char const* label,
    int levels = 2)
{
    auto open = use_state(ctx, false);
    alia_box b{};
    place declared;
    lab_button(
        ctx,
        s,
        own,
        open <<= !open,
        [&](place const& in) {
            alia_text(ctx, raw_code(FLUSH), alia_text_literal(label), nullptr);
            declared = in;
        },
        read_signal(open),
        &b);
    ALIA_IF (read_signal(open))
    {
        place const m = enter_popup(declared);
        popup(ctx, b, [&] {
            box(
                ctx,
                pick(m, sm::panel.paint),
                pick_number(m, sm::panel.radius),
                6.f,
                direction::column,
                FILL,
                [&] {
                    with_text(ctx, m, [&] {
                        static char const* const items[]
                            = {"Rename", "Duplicate", "Move to archive"};
                        static char const* const keys[] = {"F2", "D", "A"};
                        for (int i = 0; i < 3; ++i)
                        {
                            if (select_row(
                                    ctx, m, false, [&](place const& in) {
                                        alia_text(
                                            ctx,
                                            raw_code(FLUSH),
                                            alia_text_literal(items[i]),
                                            nullptr);
                                        column(ctx, GROW, [] {});
                                        caption(ctx, in, keys[i], FLUSH);
                                    }))
                            {
                                post_action(ctx, open <<= false);
                            }
                        }
                        ALIA_IF (levels > 1)
                        {
                            menu_button(
                                ctx,
                                m,
                                {sm::button.quiet,
                                 accent_of_button(sm::neutral)},
                                "More",
                                1);
                        }
                    });
                },
                &m);
        });
    }
}

// Return the states that a widget for a boolean value is in, as far as the
// style viewer is concerned. (The widgets are Alia's own, so they don't say
// whether they're hovered.)
template<class Signal>
std::uint32_t
states_of_value(Signal const& value)
{
    return signal_has_value(value) && read_signal(value)
             ? sm::state_selected
             : 0;
}

template<class Signal>
void
lab_checkbox(
    ui_context ctx, place const& s, Signal const& value, char const* label)
{
    auto const& st = checkbox_style(ctx, s.settled());
    inspectable(
        ctx,
        "Checkbox",
        s,
        states_of_value(value),
        {&sm::checkbox.paint, &sm::checkbox.highlight},
        ALIGN_LEFT | BASELINE_Y,
        [&] {
            detail::labeled_bool_control(ctx, label, layout_options{}, [&] {
                alia_element_id id{};
                apply_layout(ctx, default_layout, [&](layout_flag_set flags) {
                    auto c = to_inline_c_signal<alia_bool_signal>(value);
                    id = alia_checkbox(ctx, &c, raw_code(flags), &st);
                    write_back_c_signal(ctx, value, c);
                });
                return id;
            });
        });
}

template<class Signal>
void
lab_toggle(
    ui_context ctx, place const& s, Signal const& value, char const* label)
{
    auto const& st = toggle_style(ctx, s.settled());
    inspectable(
        ctx,
        "Switch",
        s,
        states_of_value(value),
        {&sm::toggle.track, &sm::toggle.thumb, &sm::toggle.highlight},
        ALIGN_LEFT | BASELINE_Y,
        [&] {
            detail::labeled_bool_control(ctx, label, layout_options{}, [&] {
                alia_element_id id{};
                apply_layout(ctx, default_layout, [&](layout_flag_set flags) {
                    auto c = to_inline_c_signal<alia_bool_signal>(value);
                    id = alia_toggle_switch(ctx, &c, raw_code(flags), &st);
                    write_back_c_signal(ctx, value, c);
                });
                return id;
            });
        });
}

template<class Selected>
void
lab_radio(
    ui_context ctx,
    place const& s,
    Selected const& selected,
    int index,
    char const* label)
{
    auto const& st = radio_style(ctx, s.settled());
    auto value = make_radio_signal(selected, index);
    inspectable(
        ctx,
        "Radio button",
        s,
        states_of_value(value),
        {&sm::radio.ring, &sm::radio.dot, &sm::radio.highlight},
        ALIGN_LEFT | BASELINE_Y,
        [&] {
            detail::labeled_bool_control(ctx, label, layout_options{}, [&] {
                alia_element_id id{};
                apply_layout(ctx, default_layout, [&](layout_flag_set flags) {
                    auto c = to_inline_c_signal<alia_bool_signal>(value);
                    id = alia_radio_button(ctx, &c, raw_code(flags), &st);
                    write_back_c_signal(ctx, value, c);
                });
                return id;
            });
        });
}

template<class Signal>
void
lab_slider(
    ui_context ctx,
    place const& s,
    Signal const& value,
    double minimum,
    double maximum,
    double step,
    layout_flag_set layout)
{
    auto const& st = slider_style(ctx, s.settled());
    inspectable(
        ctx,
        "Slider",
        s,
        0,
        {&sm::slider.thumb,
         &sm::slider.fill,
         &sm::slider.track,
         &sm::slider.highlight},
        layout,
        [&] {
            apply_layout(ctx, layout, [&](layout_flag_set flags) {
                auto c = to_inline_c_signal<alia_double_signal>(value);
                alia_slider(
                    ctx,
                    &c,
                    minimum,
                    maximum,
                    step,
                    raw_code(flags),
                    false,
                    &st);
                write_back_c_signal(ctx, value, c);
            });
        });
}

// THE SAMPLE

void
build_list(ui_context ctx, place const& r)
{
    auto selected = use_state(ctx, 1);
    struct build
    {
        char const* name;
        char const* when;
        char const* tag;
        sm::symbol<sm::k::color> const* tag_accent;
    };
    static build const builds[] = {
        {"windows-x64", "2 min ago", "Queued", &sm::neutral},
        {"linux-arm64", "12 min ago", "Running", &sm::primary},
        {"macos-universal", "1 hour ago", "Failed", &sm::danger},
        {"web-wasm", "3 hours ago", nullptr, nullptr},
    };
    panel(ctx, r, FILL_X, [&] {
        heading(ctx, r, "Builds");
        for (int i = 0; i < 4; ++i)
        {
            build const& b = builds[i];
            bool const is_selected = read_signal(selected) == i;
            if (select_row(ctx, r, is_selected, [&](place const& inner) {
                    alia_text(
                        ctx,
                        raw_code(FLUSH),
                        alia_text_literal(b.name),
                        nullptr);
                    column(ctx, GROW, [] {});
                    caption(ctx, inner, b.when, FLUSH | CENTER_Y);
                    if (b.tag)
                    {
                        badge(
                            ctx,
                            enter(
                                inner,
                                own_style(
                                    sm::badge.quiet,
                                    accent_of_badge(*b.tag_accent))),
                            b.tag);
                    }
                    // (The row says what color this is, so it can react to the
                    // row being hovered.)
                    say(ctx,
                        ">",
                        &demo_get_fonts(ctx).body_14,
                        pick_color(inner, sm::icon.tint),
                        CENTER_Y);
                }))
            {
                post_action(ctx, selected <<= i);
            }
        }
    });
}

void
danger_zone(ui_context ctx, place const& r)
{
    place const c = enter(r, sm::callout);
    panel(ctx, c, FILL_X, [&] {
        heading(ctx, c, "Delete this pipeline");
        caption(ctx, c, "Removes 214 builds and their logs.");
        row(ctx, ALIGN_LEFT, [&] {
            place const d = enter(c, sm::delete_button);
            lab_button(ctx, d, {}, "Delete", actions::noop());
            menu_button(ctx, d, sm::button.outlined, "Archive instead");
        });
    });
}

void
settings(ui_context ctx, place const& r)
{
    auto nightly = use_state(ctx, true);
    auto clean = use_state(ctx, false);
    auto notify = use_state(ctx, true);
    auto channel = use_state(ctx, 0);
    auto jobs = use_state(ctx, 6.0);
    // the days that the build runs on, as bits
    auto days = use_state(ctx, 0b01011);
    panel(ctx, r, FILL_X, [&] {
        heading(ctx, r, "Schedule");
        caption(ctx, r, "Times are in your local time zone.");
        lab_checkbox(ctx, r, nightly, "Run every night");
        lab_checkbox(ctx, r, clean, "Clean before building");
        lab_toggle(ctx, r, notify, "Notify me when a build fails");
        row(ctx, ALIGN_LEFT, [&] {
            lab_radio(ctx, r, channel, 0, "Stable");
            lab_radio(ctx, r, channel, 1, "Beta");
            lab_radio(ctx, r, channel, 2, "Nightly");
        });
        lab_slider(ctx, r, jobs, 1.0, 16.0, 1.0, FILL_X);
        // toggle buttons, which are quiet until they're selected
        row(ctx, ALIGN_LEFT, [&] {
            static char const* const names[] = {"Mo", "Tu", "We", "Th", "Fr"};
            for (int i = 0; i < 5; ++i)
            {
                int const now = read_signal(days);
                lab_button(
                    ctx,
                    r,
                    sm::button.quiet,
                    names[i],
                    days <<= now ^ (1 << i),
                    (now >> i & 1) != 0);
            }
        });
        place const r2 = enter(r, sm::raised);
        panel(ctx, r2, FILL_X, [&] {
            heading(ctx, r2, "Artifacts");
            caption(ctx, r2, "Kept for 30 days.");
            link_text(ctx, r2, "Change storage");
            row(ctx, ALIGN_LEFT, [&] {
                lab_button(
                    ctx,
                    r2,
                    {sm::button.outlined, accent_of_button(sm::neutral)},
                    "Browse",
                    actions::noop());
                lab_button(ctx, r2, {}, "Upload", actions::unready());
            });
        });
    });
}

void
side_areas(ui_context ctx, place const& root)
{
    row(ctx, gap(14.f), FILL_X, [&] {
        // a dark sidebar, which is the theme's dark mode for that area
        place const s = enter(root, sm::sidebar);
        column(ctx, GROW, [&] {
            panel(ctx, s, FILL_X, [&] {
                heading(ctx, s, "Sidebar (rebase_dark)");
                auto picked = use_state(ctx, 0);
                static char const* const items[]
                    = {"Overview", "Pipelines", "Runners"};
                for (int i = 0; i < 3; ++i)
                {
                    if (select_row(
                            ctx,
                            s,
                            read_signal(picked) == i,
                            [&](place const&) {
                                alia_text(
                                    ctx,
                                    raw_code(FLUSH),
                                    alia_text_literal(items[i]),
                                    nullptr);
                            }))
                    {
                        post_action(ctx, picked <<= i);
                    }
                }
                menu_button(ctx, s, {}, "New pipeline");
            });
        });
        // an inverse section, like a toast
        place const v = enter(root, sm::inverse);
        column(ctx, GROW, [&] {
            panel(ctx, v, direction::row, FILL_X, [&] {
                column(ctx, GROW | CENTER_Y, [&] {
                    heading(ctx, v, "Toast (inverse, a row)");
                    caption(ctx, v, "linux-arm64 finished.");
                });
                menu_button(ctx, v, sm::button.quiet, "View");
                lab_button(ctx, v, {}, "Dismiss", actions::noop());
            });
        });
    });
}

// Emit the sample UI in the theme root `root`.
void
sample(ui_context ctx, place const& root, layout_flag_set flags)
{
    box(
        ctx,
        pick(root, sm::panel.paint),
        10.f,
        16.f,
        direction::column,
        flags,
        [&] {
            with_text(ctx, root, [&] {
                row(ctx, FILL_X, [&] {
                    say(ctx,
                        "Nightly builds",
                        &demo_get_fonts(ctx).heading_18,
                        pick_color(root, sm::text),
                        CENTER_Y);
                    column(ctx, GROW, [] {});
                    lab_button(
                        ctx,
                        root,
                        {sm::button.quiet, accent_of_button(sm::neutral)},
                        "Logs",
                        actions::noop());
                    lab_button(
                        ctx,
                        root,
                        sm::button.secondary,
                        actions::noop(),
                        [&](place const& in) {
                            alia_text(
                                ctx,
                                raw_code(FLUSH | CENTER_Y),
                                alia_text_literal("Compare"),
                                nullptr);
                            // (in the contents' scope, so it has to follow
                            // the button's fill)
                            badge(
                                ctx,
                                enter(
                                    in,
                                    own_style(
                                        sm::badge.quiet,
                                        accent_of_badge(sm::neutral))),
                                "2");
                        });
                    // a danger badge inside a primary button (in its contents'
                    // scope)
                    lab_button(
                        ctx, root, {}, actions::noop(), [&](place const& in) {
                            alia_text(
                                ctx,
                                raw_code(FLUSH | CENTER_Y),
                                alia_text_literal("Run now"),
                                nullptr);
                            badge(ctx, in, "3");
                        });
                });
                place const r = enter(root, sm::raised);
                row(ctx, gap(14.f), FILL_X, [&] {
                    column(ctx, gap(14.f), GROW, [&] {
                        build_list(ctx, r);
                        danger_zone(ctx, r);
                    });
                    column(ctx, GROW, [&] { settings(ctx, r); });
                });
                side_areas(ctx, root);
            });
        },
        &root);
}

// THE CONTROLS

std::string
format(char const* f, double a, double b = 0, double c = 0, double d = 0)
{
    char buffer[256];
    std::snprintf(buffer, sizeof buffer, f, a, b, c, d);
    return buffer;
}

void
controls(ui_context ctx, place const& root)
{
    lab_state* const a = &g;
    auto flag = [a](bool lab_state::* m) {
        return lambda_binding(
            [a, m] { return a->*m; }, [a, m](bool v) { a->*m = v; });
    };
    auto mode
        = lambda_binding([a] { return a->mode; }, [a](int v) { a->mode = v; });
    auto round = lambda_binding(
        [a] { return a->roundness; }, [a](double v) { a->roundness = v; });
    auto hue = lambda_binding(
        [a] { return a->accent_hue; }, [a](double v) { a->accent_hue = v; });
    auto fade = lambda_binding(
        [a] { return a->fade_ms; }, [a](double v) { a->fade_ms = v; });
    int const n = sm::palette_count();

    panel(ctx, root, FILL_X, [&] {
        row(ctx, gap(10.f), FILL_X, [&] {
            lab_button(
                ctx,
                root,
                {sm::button.outlined, accent_of_button(sm::neutral)},
                "<",
                callback([a, n] { a->palette = (a->palette + n - 1) % n; }));
            say(ctx,
                sm::get_palette(g.palette).name,
                &demo_get_fonts(ctx).heading_18,
                pick_color(root, sm::text),
                CENTER_Y);
            lab_button(
                ctx,
                root,
                {sm::button.outlined, accent_of_button(sm::neutral)},
                ">",
                callback([a, n] { a->palette = (a->palette + 1) % n; }));
            column(ctx, GROW, [] {});
            lab_button(
                ctx,
                root,
                {sm::button.outlined, accent_of_button(sm::neutral)},
                "Pick a widget",
                callback([a] { a->viewer.picking = !a->viewer.picking; }),
                a->viewer.picking);
            lab_radio(ctx, root, mode, MODE_LIGHT, "Light");
            lab_radio(ctx, root, mode, MODE_DARK, "Dark");
            lab_radio(ctx, root, mode, MODE_BOTH, "Both");
        });
        caption(
            ctx, root, "Changes to the theme (each is a style in the theme):");
        flow(ctx, FILL_X, [&] {
            lab_checkbox(ctx, root, flag(&lab_state::glossy), "Glossy solid");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::white_labels),
                "White labels (solid.text)");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::high_contrast),
                "High contrast (legibility = 7)");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::theme_borders),
                "Borders on buttons (button.paint)");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::outlined_delete),
                "Outlined delete buttons (delete_button)");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::outlined_quiet),
                "Outlined quiet buttons (button.quiet)");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::bold_selection),
                "Bold selection (ghost)");
            lab_checkbox(
                ctx,
                root,
                flag(&lab_state::quiet_soft),
                "Quiet soft fills (soft.strength)");
            lab_checkbox(
                ctx, root, flag(&lab_state::live_accent), "Live accent");
        });
        row(ctx, gap(10.f), FILL_X, [&] {
            say(ctx,
                "Roundness",
                &demo_get_fonts(ctx).body_14,
                pick_color(root, sm::text),
                CENTER_Y);
            lab_slider(
                ctx, root, round, 0.0, 1.0, 0.05, GROW | FILL_X | CENTER_Y);
            say(ctx,
                "Accent hue",
                &demo_get_fonts(ctx).body_14,
                pick_color(root, sm::text),
                CENTER_Y);
            lab_slider(
                ctx, root, hue, 0.0, 360.0, 1.0, GROW | FILL_X | CENTER_Y);
            say(ctx,
                "Fades",
                &demo_get_fonts(ctx).body_14,
                pick_color(root, sm::text),
                CENTER_Y);
            lab_slider(
                ctx, root, fade, 0.0, 2000.0, 50.0, GROW | FILL_X | CENTER_Y);
        });
        for (std::string const& s : g.summary)
        {
            say(ctx,
                s,
                &demo_get_fonts(ctx).body_14,
                pick_color(root, sm::text.muted));
        }
        ALIA_IF (!g.error.empty())
        {
            say(ctx,
                "Error: " + g.error,
                &demo_get_fonts(ctx).heading_14,
                pick_color(root, sm::text));
        }
    });
}

// THE STYLE VIEWER

// (The lines are in a fixed number of slots, since the C++ API doesn't have
// loops over changing lists yet.)
constexpr int max_viewer_rows = 120;

// Show `v` at the end of `row`.
void
show_value(viewer_row& row, sm::value const& v)
{
    row.note = sm::show(v);
    row.has_swatch = v.k == sm::kind::color;
    if (row.has_swatch)
        row.swatch = to_srgba(v.c);
}

void
add_line(
    sm::trace_line const& l,
    char const* sign,
    sm::scope const* from,
    std::string const& key,
    int depth,
    bool starts_open);

// Add a line that says where a definition is.
void
add_site(sm::definition_site const& site, int depth, bool is_muted)
{
    viewer_row r;
    r.depth = depth;
    r.text = site.scope;
    if (site.line != 0)
        r.text += ", " + site.file + ":" + std::to_string(site.line);
    r.is_site = true;
    r.is_muted = is_muted;
    g.viewer.rows.push_back(std::move(r));
}

// Add the lines for a definition. `key` is the key of the line for what it
// defines.
void
add_definition(
    sm::definition_site const& site,
    std::vector<sm::trace_line> const& lines,
    sm::scope const* from,
    std::string const& key,
    int depth,
    bool starts_open)
{
    add_site(site, depth, false);
    int position = 0;
    for (sm::trace_line const& l : lines)
    {
        add_line(
            l,
            l.is_stage ? "|" : "=",
            from,
            // (The same text can come up twice in a formula.)
            key + "/=" + std::to_string(position++),
            depth,
            starts_open && lines.size() == 1);
    }
}

// Add the lines for how the answer to `q` comes about. `key` is the key of the
// line that they're under, and `starts_open` is whether to go on until there's
// something to see.
void
add_answer(
    sm::question const& q,
    sm::trace const& t,
    std::string const& key,
    int depth,
    bool starts_open)
{
    add_definition(t.site, t.lines, q.where, key, depth, starts_open);
    for (sm::shown_definition const& d : t.replaced)
    {
        add_site(d.site, depth, true);
        viewer_row r;
        r.depth = depth;
        r.sign = "=";
        r.text = d.formula;
        r.note = "replaced";
        r.is_muted = true;
        g.viewer.rows.push_back(std::move(r));
    }
}

// Add `l` to the viewer, along with what's inside of it if it's open. `sign`
// is what goes before it if it's part of a definition, `from` is the scope of
// the formula that it's in, `key` is what identifies its place (aside from its
// text), and `starts_open` is whether it's open unless the user closes it.
void
add_line(
    sm::trace_line const& l,
    char const* sign,
    sm::scope const* from,
    std::string const& key,
    int depth,
    bool starts_open)
{
    viewer_state& v = g.viewer;
    if (int(v.rows.size()) >= max_viewer_rows)
        return;

    viewer_row row;
    row.depth = depth;
    row.sign = sign;
    row.text = l.text;
    if (l.has_next && l.next.where != from)
        row.text += " (in " + l.next.where->label + ")";
    row.is_muted = l.is_unused;
    if (l.is_unused)
        row.note = l.text.rfind("when(", 0) == 0 ? "off" : "replaced";
    else if (l.is_unchanged)
        row.note = "no change";
    else
        show_value(row, l.v);
    // (There's no need to say that 0.5 is 0.5.)
    if (row.note == l.text)
        row.note.clear();
    row.can_open = l.has_next || !l.parts.empty() || !l.inlined.empty();
    row.key = key + l.text;
    row.is_open
        = row.can_open && starts_open != (v.toggled.count(row.key) != 0);
    v.rows.push_back(row);
    if (!row.is_open)
        return;

    int position = 0;
    for (sm::trace_line const& p : l.parts)
    {
        add_line(
            p,
            "",
            from,
            row.key + "/" + std::to_string(position++),
            depth + 1,
            false);
    }
    if (!l.inlined.empty())
    {
        add_definition(
            l.inlined_site, l.inlined, from, row.key, depth + 1, false);
    }
    if (l.has_next)
    {
        add_answer(
            l.next, sm::explain(l.next), row.key, depth + 1, starts_open);
    }
}

// Add a line for `q`, which is about one of the widget's own fields.
void
add_field(sm::question const& q, bool starts_open)
{
    viewer_state& v = g.viewer;
    if (int(v.rows.size()) >= max_viewer_rows)
        return;
    sm::trace const t = sm::explain(q);
    viewer_row row;
    row.text = sm::show(q);
    row.is_heading = true;
    row.can_open = true;
    row.key = row.text;
    row.is_open = starts_open != (v.toggled.count(row.key) != 0);
    show_value(row, t.v);
    v.rows.push_back(row);
    if (row.is_open)
        add_answer(q, t, row.key, 1, starts_open);
}

// Work out the viewer's lines for the widget that was picked.
void
trace_picked()
{
    viewer_state& v = g.viewer;
    v.rows.clear();
    if (!v.is_there)
        return;
    // (This shouldn't show up in the numbers for the sample.)
    sm::stats const before = sm::counters();
    try
    {
        bool is_first = true;
        for (sm::symbol_base const* f : v.fields)
        {
            for (sm::question const& q : sm::questions_about(
                     *f, v.scope, v.is_forced ? v.forced : v.states))
            {
                add_field(q, is_first);
                is_first = false;
            }
        }
    }
    catch (sm::style_error const& e)
    {
        viewer_row r;
        r.text = e.what();
        v.rows.push_back(std::move(r));
    }
    sm::counters() = before;
    if (int(v.rows.size()) >= max_viewer_rows)
    {
        v.rows.resize(max_viewer_rows);
        v.rows.back() = viewer_row();
        v.rows.back().text = "There isn't room for the rest.";
        v.rows.back().is_muted = true;
    }
}

// Emit a small square of color.
void
swatch(ui_context ctx, place const& s, alia_srgba8 c)
{
    alia_instance_id const id
        = alia_substrate_use_id(alia_ctx_kernel(ctx), ALIA_SITE(nullptr));
    if (is_refresh_event(*ctx))
    {
        alia_layout_leaf_emit(
            ctx,
            alia_layout_content_metrics_make({16.f, 16.f}),
            ALIA_FLUSH | ALIA_CENTER_Y);
        return;
    }
    alia_box const b = alia_layout_consume_box(ctx);
    if (!alia_is_draw_pass(ctx))
        return;
    drawn_look l;
    l.fill = l.fill_end = c;
    l.border = pick_color(s, sm::border.strong);
    l.border_width = 1;
    draw_look(ctx, id, b, l, 3.f);
}

// Emit `content` in a space that's at least `width` wide, so that the lines of
// the viewer have columns that line up.
template<class Content>
void
viewer_column(ui_context ctx, float width, Content&& content)
{
    alia_layout_min_size_begin(ctx, {width, 0.f});
    row(ctx, FLUSH | CENTER_Y, content);
    alia_layout_min_size_end(ctx);
}

// Emit the contents of a line in the viewer. `s` is the place that it's in.
void
viewer_line(ui_context ctx, place const& s, viewer_row const& r)
{
    demo_fonts const& fonts = demo_get_fonts(ctx);
    alia_srgba8 const muted = pick_color(s, sm::text.muted);
    alia_srgba8 const unused = pick_color(s, sm::disabled_text);
    viewer_column(ctx, 8.f, [&] {
        ALIA_IF (r.can_open)
        {
            say(ctx,
                r.is_open ? "-" : "+",
                &fonts.heading_14,
                muted,
                FLUSH | CENTER_Y);
        }
    });
    ALIA_IF (r.sign[0] != 0)
    {
        viewer_column(ctx, 8.f, [&] {
            say(ctx,
                r.sign,
                &fonts.heading_14,
                r.is_muted ? unused : muted,
                FLUSH | CENTER_Y);
        });
    }
    flow(ctx, GROW | CENTER_Y, [&] {
        say(ctx,
            r.text,
            r.is_heading ? &fonts.heading_14 : &fonts.body_14,
            r.is_muted  ? unused
            : r.is_site ? muted
                        : pick_color(s, sm::text),
            FLUSH);
    });
    say(ctx,
        r.note,
        &fonts.body_14,
        r.is_muted ? unused : muted,
        FLUSH | CENTER_Y);
    viewer_column(ctx, 16.f, [&] {
        ALIA_IF (r.has_swatch)
        {
            swatch(ctx, s, r.swatch);
        }
    });
}

void
viewer(ui_context ctx, place const& root)
{
    viewer_state* const v = &g.viewer;
    if (is_refresh_event(*ctx))
        trace_picked();
    std::uint32_t const states = v->is_forced ? v->forced : v->states;

    panel(ctx, root, FILL_X, [&] {
        row(ctx, FILL_X, [&] {
            say(ctx,
                v->is_there ? v->name : std::string("Style viewer"),
                &demo_get_fonts(ctx).heading_18,
                pick_color(root, sm::text),
                CENTER_Y);
            column(ctx, GROW, [] {});
            // (The one in the controls can be out of sight while this is
            // open.)
            lab_button(
                ctx,
                root,
                {sm::button.outlined, accent_of_button(sm::neutral)},
                "Pick",
                callback([v] { v->picking = !v->picking; }),
                v->picking);
            lab_button(
                ctx,
                root,
                {sm::button.quiet, accent_of_button(sm::neutral)},
                "Close",
                callback([v] {
                    v->has_picked = false;
                    v->picking = false;
                }));
        });
        ALIA_IF (v->picking)
        {
            caption(ctx, root, "Click on something in the sample.");
        }
        ALIA_IF (!v->picking && !v->is_there)
        {
            caption(ctx, root, "What was picked isn't there at the moment.");
        }
        ALIA_IF (v->is_there)
        {
            std::string path;
            if (is_refresh_event(*ctx))
            {
                for (std::string const& label : sm::scope_path(v->scope))
                    path += (path.empty() ? "In " : " > ") + label;
                v->path = path;
            }
            flow(ctx, FILL_X, [&] {
                say(ctx,
                    v->path,
                    &demo_get_fonts(ctx).body_14,
                    pick_color(root, sm::text.muted));
            });
            // These show the states that the widget is really in until one of
            // them is changed.
            caption(ctx, root, "What if it were:");
            flow(ctx, FILL_X, [&] {
                struct choice
                {
                    char const* name;
                    std::uint32_t bit;
                };
                static choice const choices[]
                    = {{"Hovered", sm::state_hovered},
                       {"Pressed", sm::state_pressed},
                       {"Selected", sm::state_selected},
                       {"Disabled", sm::state_disabled}};
                for (choice const& c : choices)
                {
                    lab_button(
                        ctx,
                        root,
                        sm::button.quiet,
                        c.name,
                        callback([v, states, bit = c.bit] {
                            v->is_forced = true;
                            v->forced = states ^ bit;
                        }),
                        (states & c.bit) != 0);
                }
                ALIA_IF (v->is_forced)
                {
                    lab_button(
                        ctx,
                        root,
                        {sm::button.quiet, accent_of_button(sm::neutral)},
                        "Back to how it is",
                        callback([v] { v->is_forced = false; }));
                }
            });
            column(ctx, gap(0.f), FILL_X, [&] {
                for (int i = 0; i < max_viewer_rows; ++i)
                {
                    ALIA_IF (i < int(v->rows.size()))
                    {
                        viewer_row const& r = v->rows[i];
                        alia_layout_inset_begin(
                            ctx,
                            alia_edge_offsets{r.depth * 14.f, 0, 0, 0},
                            ALIA_FILL_X);
                        ALIA_IF (r.can_open)
                        {
                            if (select_row(
                                    ctx,
                                    root,
                                    false,
                                    [&](place const& in) {
                                        viewer_line(ctx, in, r);
                                    },
                                    3.f))
                            {
                                post_action(ctx, callback([v, key = r.key] {
                                                if (v->toggled.erase(key) == 0)
                                                    v->toggled.insert(key);
                                            }));
                            }
                        }
                        ALIA_ELSE
                        {
                            alia_layout_inset_begin(
                                ctx,
                                alia_edge_offsets_make_xy(10.f, 3.f),
                                ALIA_FILL_X);
                            alia_layout_row_begin(ctx, ALIA_FILL_X, 10.f);
                            viewer_line(ctx, root, r);
                            alia_layout_row_end(ctx);
                            alia_layout_inset_end(ctx);
                        }
                        alia_layout_inset_end(ctx);
                    }
                }
            });
        }
    });
}

// Describe what's been resolved and refreshed since the theme last changed.
// This only happens on refresh, since the text can't change between passes.
void
summarize()
{
    sm::stats const& now = sm::counters();
    sm::stats const& then = g.since;
    g.summary[0]
        = format(
              "Since the last change: %.0f looks and %.0f whole styles "
              "resolved, %.0f values computed and %.0f found again,",
              double(now.looks - then.looks),
              g.styles,
              double(now.computed - then.computed),
              double(now.reused - then.reused))
        + format(
              " %.0f us in all. The store has %.0f scopes.",
              (now.look_seconds - then.look_seconds) * 1e6 + g.resolve_us,
              sm::count_scopes());
    g.summary[1] = format(
        "%.0f refreshes, %.0f of them because the colors that a component "
        "gives its contents changed.",
        g.refreshes,
        g.state_refreshes);
}

void
controller(void*, alia_ui_context* raw_ctx)
{
    ui_context ctx{raw_ctx};

    // Only refresh when something is marked as dirty. Otherwise, the UI would
    // be refreshed before every frame, which would hide it if a component
    // failed to ask for the refreshes that it needs.
    alia_ui_set_state_tracking(
        alia_ctx_system(raw_ctx), ALIA_UI_STATE_TRACKED);

    // Reset the counts when the theme changes.
    std::string const key
        = theme_key(false) + "|" + theme_key(true) + std::to_string(g.mode);
    if (key != g.key)
    {
        g.key = key;
        g.since = sm::counters();
        g.styles = 0;
        g.resolve_us = 0;
        g.refreshes = 0;
        g.state_refreshes = 0;
        g.error.clear();
    }
    if (is_refresh_event(*ctx))
    {
        ++g.refreshes;
        g.waiting_for_refresh = false;
        g.viewer.is_there = false;
        summarize();
    }

    sm::scope* const light = theme_root(false);
    sm::scope* const dark = theme_root(true);
    sm::scope* const main_root = g.mode == MODE_DARK ? dark : light;

    drawn_look page = pick(place(main_root), sm::panel.paint);
    page.border_width = 0;
    box(ctx, page, 0.f, 0.f, direction::row, GROW, [&] {
        // (Both samples side by side can be wider than the window, especially
        // with the viewer beside them.)
        scroll_view(ctx, SCROLL_VIEW_X | SCROLL_VIEW_Y, GROW, [&] {
            alia_layout_inset_begin(
                raw_ctx, alia_edge_offsets_make_uniform(16.f), ALIA_FILL_X);
            alia_layout_column_begin(raw_ctx, ALIA_FILL_X, 8.f);
            with_text(ctx, main_root, [&] {
                controls(ctx, main_root);
                g.viewer.in_sample = true;
                ALIA_IF (g.mode == MODE_BOTH)
                {
                    row(ctx, gap(14.f), FILL_X, [&] {
                        sample(ctx, light, GROW);
                        sample(ctx, dark, GROW);
                    });
                }
                    ALIA_ELSE
                {
                    sample(ctx, main_root, FILL_X);
                }
                g.viewer.in_sample = false;
            });
            alia_layout_column_end(raw_ctx);
            alia_layout_inset_end(raw_ctx);
        });
        ALIA_IF (g.viewer.picking || g.viewer.has_picked)
        {
            scroll_view(
                ctx, SCROLL_VIEW_Y, GROW | growth(0.1f) | width(400.f), [&] {
                    alia_layout_inset_begin(
                        raw_ctx,
                        alia_edge_offsets_make_uniform(16.f),
                        ALIA_FILL_X);
                    viewer(ctx, main_root);
                    alia_layout_inset_end(raw_ctx);
                });
        }
    });
}

} // namespace

int
main()
{
    sm::counters().time_looks = true;
    alia_app_config const config = {
        .inner = {controller, nullptr},
        .continuous = false,
        .title = "Alia Style Model Lab",
        .window_state = alia_window_state_make(1440, 980),
    };
    g.app = alia_app_create(&config);
    if (!g.app)
        return 1;
    demo_setup_fonts(g.app);
    alia_app_run_loop(g.app);
#ifndef __EMSCRIPTEN__
    alia_app_destroy(g.app);
#endif
    return 0;
}
