// A command-line check of the style model lab's resolver. It prints the
// colors that the JavaScript prototype was checked with (so that the two can
// be compared line by line), runs a few hard cases, and times resolving a
// button from nothing.

#include "defaults.hpp"
#include "palettes.hpp"
#include "steps.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace sm;

namespace {

struct pair_spec
{
    char const* name;
    expr e;
    std::vector<std::uint32_t> states;
};

std::vector<std::uint32_t> const default_states
    = {0, state_hovered, state_hovered | state_pressed, state_disabled};

std::vector<pair_spec>
pairs()
{
    std::vector<pair_spec> out = {
        {"text", text, default_states},
        {"surface", surface, default_states},
        {"well", well, default_states},
        {"text.muted", text.muted, default_states},
        {"border.strong", border.strong, default_states},
        {"button.fill", button.paint.fill(), default_states},
        {"button.text", button.paint.text(), default_states},
        {"button.border", button.paint.border(), default_states},
        {"row.fill",
         row.paint.fill(),
         {0, state_hovered, state_selected, state_selected | state_hovered}},
        {"row.text", row.paint.text(), {0, state_selected}},
        {"checkbox.fill",
         checkbox.paint.fill(),
         {0, state_selected, state_selected | state_hovered}},
        {"checkbox.border", checkbox.paint.border(), {0, state_selected}},
    };
    struct treatment
    {
        char const* name;
        recipe<k::paint(k::color)>* r;
    };
    treatment const ts[]
        = {{"solid", &solid},
           {"soft", &soft},
           {"ghost", &ghost},
           {"outline", &outline}};
    struct accent
    {
        char const* name;
        symbol<k::color>* s;
    };
    accent const as[]
        = {{"primary", &primary}, {"danger", &danger}, {"neutral", &neutral}};
    static std::vector<std::string> names;
    names.reserve(64);
    for (auto const& t : ts)
    {
        for (auto const& a : as)
        {
            expr const p = (*t.r)(*a.s);
            char const* parts[] = {"fill", "border", "text"};
            expr const es[] = {p.fill(), p.border(), p.text()};
            for (int i = 0; i < 3; ++i)
            {
                names.push_back(
                    std::string(t.name) + "(" + a.name + ")." + parts[i]);
                out.push_back({names.back().c_str(), es[i], default_states});
            }
        }
    }
    return out;
}

// Should formulas go through the steps of the draft ABI before they're used?
bool use_steps = false;

scope*
root_for(
    int palette,
    bool is_dark,
    std::vector<style> extra = {},
    char const* name = "")
{
    std::vector<style> theme = {palette_style(palette)};
    for (auto& s : extra)
        theme.push_back(s);
    theme.push_back(set(dark, is_dark ? 1.0 : 0.0));
    if (use_steps)
    {
        for (auto& s : theme)
            s = through_steps(s);
    }
    return make_theme(
        theme, std::to_string(palette) + (is_dark ? "d" : "l") + "/" + name);
}

void
dump()
{
    auto const ps = pairs();
    for (int p = 0; p < palette_count(); ++p)
    {
        for (int d = 0; d < 2; ++d)
        {
            clear_store();
            scope* const w = root_for(p, d);
            scope* const r = enter(w, raised);
            scope* const r2 = enter(r, raised);
            scope* const c = enter(r, callout);
            struct region
            {
                char const* name;
                scope* s;
            };
            region const regions[]
                = {{"window", w},
                   {"raised", r},
                   {"raised twice", r2},
                   {"callout", c}};
            for (auto const& g : regions)
            {
                for (auto const& pr : ps)
                {
                    for (std::uint32_t st : pr.states)
                    {
                        std::printf(
                            "%s|%d|%s|%s|%s|%s\n",
                            get_palette(p).name,
                            d,
                            g.name,
                            pr.name,
                            states_text(st).c_str(),
                            text_of(eval_color(pr.e, g.s, st)).c_str());
                    }
                }
            }
        }
    }
}

double
ratio_over(color fg, color bg, color surf)
{
    color const b = over(bg, surf);
    return contrast_ratio(over(fg, b), b);
}

std::uint32_t const button_states[]
    = {0, state_hovered, state_hovered | state_pressed, state_disabled};

void
cases()
{
    clear_store();
    // the default theme's window - The store only keeps a few roots, so this
    // has to be looked up again after anything that goes through the themes.
    scope* w = root_for(0, false);
    auto show_ratio = [](char const* what, double r) {
        std::printf("  %-44s %.1f:1\n", what, r);
    };

    std::printf("A dark sidebar in a light app (rebase_dark)\n");
    {
        scope* const s = enter(w, sidebar);
        color const surf = eval_color(surface, s);
        std::printf(
            "  surface %s, text %s\n",
            hex_of(surf).c_str(),
            hex_of(eval_color(text, s)).c_str());
        show_ratio(
            "button label on its fill",
            ratio_over(
                eval_part(button.paint, part::text, s),
                eval_part(button.paint, part::fill, s),
                surf));
        show_ratio(
            "muted text", ratio_over(eval_color(text.muted, s), surf, surf));
    }

    std::printf("An inverse section in a light app\n");
    {
        scope* const s = enter(w, inverse);
        color const surf = eval_color(surface, s);
        std::printf(
            "  surface %s, text %s, dark %g\n",
            hex_of(surf).c_str(),
            hex_of(eval_color(text, s)).c_str(),
            eval_number(dark, s));
    }

    std::printf(
        "A danger badge on a primary button (the button's contents)\n");
    {
        color const f = eval_part(button.paint, part::fill, w);
        color const c = eval_part(button.paint, part::text, w);
        scope* const s = enter_contents(w, w, button.contents, 0, surface);
        color const b = eval_part(badge.paint, part::fill, s);
        std::printf(
            "  badge %s on %s: %.2f:1\n",
            hex_of(b).c_str(),
            hex_of(f).c_str(),
            contrast_ratio(b, f));
        show_ratio(
            "plain text inside the button",
            ratio_over(eval_color(text, s), f, f));
    }

    std::printf("High contrast: legibility = 7 in the theme\n");
    {
        scope* const s
            = root_for(0, false, {set(legibility, 7.0)}, "high contrast");
        std::uint32_t const st = state_hovered | state_pressed;
        color const surf = eval_color(surface, s);
        show_ratio(
            "button, pressed",
            ratio_over(
                eval_part(button.paint, part::text, s, st),
                eval_part(button.paint, part::fill, s, st),
                surf));
        show_ratio(
            "soft, pressed",
            ratio_over(
                eval_part(soft(primary), part::text, s, st),
                eval_part(soft(primary), part::fill, s, st),
                surf));
        show_ratio(
            "ghost, pressed",
            ratio_over(
                eval_part(ghost(primary), part::text, s, st),
                eval_part(ghost(primary), part::fill, s, st),
                surf));
    }

    std::printf("A theme that adds a border to every button's paint\n");
    {
        scope* const s = root_for(
            0,
            false,
            {set(button.paint, previous | with_border(border.strong))},
            "borders");
        auto show = [](char const* what, scope* s) {
            std::printf(
                "  %-28s border %s, fill %s\n",
                what,
                text_of(eval_part(button.paint, part::border, s)).c_str(),
                text_of(eval_part(button.paint, part::fill, s)).c_str());
        };
        show("default button", s);
        show("quiet button", enter(s, button.quiet));
        show(
            "ghost, set as its look", enter(s, set(button.look, ghost(text))));
        show(
            "ghost, set as its paint",
            enter(s, set(button.paint, ghost(text))));
    }

    std::printf("A theme that changes one variant\n");
    {
        scope* const s = root_for(
            0,
            false,
            {set(
                button.quiet,
                previous + set(button.look, outline(button.accent)))},
            "outlined quiet");
        auto border_of = [](scope* s) {
            return text_of(eval_part(button.paint, part::border, s));
        };
        std::printf(
            "  border: quiet %s, secondary %s, default %s, inline ghost %s\n",
            border_of(enter(s, button.quiet)).c_str(),
            border_of(enter(s, button.secondary)).c_str(),
            border_of(s).c_str(),
            border_of(enter(s, set(button.look, ghost(button.accent))))
                .c_str());
    }

    std::printf("A variant and an accent combine in either order\n");
    {
        named_style const* const variants[]
            = {&button.secondary, &button.outlined, &button.quiet};
        style const red = set(button.accent, danger);
        int wrong = 0, count = 0;
        for (int p = 0; p < palette_count(); ++p)
        {
            for (int d = 0; d < 2; ++d)
            {
                scope* const s = enter(root_for(p, d), raised);
                for (named_style const* v : variants)
                {
                    scope* const a = enter(enter(s, *v), red);
                    scope* const b = enter(enter(s, red), *v);
                    for (std::uint32_t st : button_states)
                    {
                        look const& x = pick(a, button.paint, st);
                        look const& y = pick(b, button.paint, st);
                        bool const same = x.fill == y.fill && x.text == y.text
                                       && x.border == y.border;
                        ++count;
                        wrong += same ? 0 : 1;
                    }
                }
            }
        }
        std::printf("  %d combinations, %d wrong\n", count, wrong);
        w = root_for(0, false);
    }

    std::printf("Treatments that react to being selected\n");
    {
        auto show = [&](char const* what, scope* s, std::uint32_t st) {
            color const f = eval_part(button.paint, part::fill, s, st);
            color const c = eval_part(button.paint, part::text, s, st);
            std::printf(
                "  %-28s fill %s, label %.1f:1\n",
                what,
                text_of(f).c_str(),
                ratio_over(c, f, eval_color(surface, s)));
        };
        scope* const q = enter(w, button.quiet);
        show("quiet", q, 0);
        show("quiet, selected", q, state_selected);
        show("the same, hovered", q, state_selected | state_hovered);
        show("secondary", enter(w, button.secondary), 0);
        scope* const bold = root_for(
            0,
            false,
            {set(
                ghost,
                [](expr a) { return previous | when(selected, solid(a)); })},
            "bold");
        show(
            "a theme's ghost, selected",
            enter(bold, button.quiet),
            state_selected);
        show(
            "outline follows it",
            enter(bold, button.outlined),
            state_selected);

        // A state only counts for the component that's in it. What it's drawn
        // on is taken at rest, even if that's a treatment as well.
        scope* const on_ghost = enter(
            w,
            set(surface, outer(ghost(primary).fill() | when(selected, danger)))
                + set(text, outer(text)));
        bool const same
            = eval_color(surface, enter(w, callout), state_selected)
               == eval_color(surface, enter(w, callout))
           && eval_color(surface, on_ghost, state_selected)
                  == eval_color(surface, on_ghost);
        std::printf(
            "  a surface from a treatment, inside something selected: %s\n",
            same ? "unchanged" : "WRONG, it changes");
    }

    std::printf("Glossy: the theme redefines solid with previous\n");
    {
        scope* const s = root_for(
            0,
            false,
            {set(
                solid,
                [](expr a) {
                    return previous
                         | with_gradient(previous.fill() | darken(0.08), 90);
                })},
            "glossy");
        std::printf(
            "  button from %s to %s; checkbox (selected) gradient %g\n",
            text_of(eval_part(button.paint, part::fill_start, s)).c_str(),
            text_of(eval_part(button.paint, part::fill_end, s)).c_str(),
            evaluate(checkbox.paint, part::gradient, s, state_selected).n);
    }

    std::printf("Popups start from their base scope\n");
    {
        scope* const menu = enter_popup(w);
        auto show = [](char const* what, scope* s) {
            std::printf(
                "  %-28s panel %s, text %s, elevation %g\n",
                what,
                hex_of(eval_part(panel.paint, part::fill, s)).c_str(),
                hex_of(eval_color(text, s)).c_str(),
                eval_number(elevation, s));
        };
        show("from the window", menu);

        // From something colored, it has to be the very same scope.
        scope* const in_button
            = enter_contents(w, w, button.contents, state_hovered, surface);
        bool const same = enter_popup(in_button) == menu
                       && enter_popup(enter(w, callout)) == menu;
        std::printf(
            "  from a solid button or a callout: %s\n",
            same ? "the same scope" : "WRONG, a different scope");

        show("from a submenu", enter_popup(menu));
        show("from a raised panel", enter_popup(enter(w, raised)));
        show("from a dark sidebar", enter_popup(enter(w, sidebar)));
        show("from an inverse section", enter_popup(enter(w, inverse)));
    }

    std::printf("Contents follow a hovered button\n");
    {
        for (expr const& e : std::vector<expr>{solid(primary), soft(primary)})
        {
            scope* const s = enter(w, set(button.look, e));
            for (std::uint32_t st : {button_states[0], button_states[1]})
            {
                look const& l = pick(s, button.paint, st);
                scope* const c
                    = enter_contents(w, s, button.contents, st, surface);
                color const surf = eval_color(surface, c);
                std::printf(
                    "  %-8s fill %s, muted text %.1f:1, neutral badge %s\n",
                    st ? "hovered" : "at rest",
                    hex_of(surf).c_str(),
                    ratio_over(eval_color(text.muted, c), surf, surf),
                    hex_of(eval_part(soft(neutral), part::fill, c)).c_str());
            }
        }
    }

    std::printf("Labels of selected buttons, with every palette\n");
    {
        double lowest = 99;
        named_style const* const variants[]
            = {&button.outlined, &button.quiet};
        symbol<k::color> const* const accents[]
            = {&primary, &danger, &neutral};
        std::uint32_t const extra[]
            = {0, state_hovered, state_hovered | state_pressed};
        for (int p = 0; p < palette_count(); ++p)
        {
            for (int d = 0; d < 2; ++d)
            {
                scope* const w2 = root_for(p, d);
                for (scope* s : {w2, enter(w2, raised), enter(w2, callout)})
                {
                    for (named_style const* v : variants)
                    {
                        for (auto const* a : accents)
                        {
                            scope* const b
                                = enter(enter(s, *v), set(button.accent, *a));
                            for (std::uint32_t st : extra)
                            {
                                look const& l = pick(
                                    b, button.paint, st | state_selected);
                                lowest = std::min(
                                    lowest,
                                    ratio_over(
                                        l.text,
                                        l.fill,
                                        eval_color(surface, s)));
                            }
                        }
                    }
                }
            }
        }
        show_ratio("the lowest contrast", lowest);
    }

    std::printf("Toggle switches, with every palette\n");
    {
        for (std::uint32_t st :
             {button_states[0], std::uint32_t(state_selected)})
        {
            double on_surface = 99, on_track = 99, track_on_surface = 99;
            for (int p = 0; p < palette_count(); ++p)
            {
                for (int d = 0; d < 2; ++d)
                {
                    scope* const w2 = root_for(p, d);
                    for (scope* s :
                         {w2,
                          enter(w2, raised),
                          enter(w2, callout),
                          enter(w2, inverse)})
                    {
                        color const surf = eval_color(surface, s);
                        color const thumb = eval_color(toggle.thumb, s, st);
                        color const bar = eval_color(toggle.track, s, st);
                        on_surface = std::min(
                            on_surface, contrast_ratio(thumb, surf));
                        on_track
                            = std::min(on_track, contrast_ratio(thumb, bar));
                        track_on_surface = std::min(
                            track_on_surface, contrast_ratio(bar, surf));
                    }
                }
            }
            std::printf(
                "  %-4s lowest contrast: thumb on surface %.2f, thumb on "
                "track %.2f, track on surface %.2f\n",
                st ? "on" : "off",
                on_surface,
                on_track,
                track_on_surface);
        }
    }

    std::printf("Picking by state agrees with evaluating\n");
    {
        // Ask for the states in an order that would expose an outcome that's
        // shared by too many of them.
        std::uint32_t const bits[]
            = {state_hovered,
               state_pressed,
               state_disabled,
               state_selected,
               state_selected};
        symbol<k::paint> const* const fields[]
            = {&button.paint,
               &row.paint,
               &checkbox.paint,
               &panel.paint,
               &badge.paint};
        int wrong = 0, picks = 0, looks = 0;
        for (int p = 0; p < palette_count(); ++p)
        {
            for (int d = 0; d < 2; ++d)
            {
                scope* const s = enter(root_for(p, d), raised);
                std::uint64_t const before = counters().looks;
                for (auto const* f : fields)
                {
                    for (int m = 0; m < 32; ++m)
                    {
                        std::uint32_t st = 0;
                        for (int i = 0; i < 5; ++i)
                            st |= (m >> i & 1) ? bits[i] : 0;
                        look const& l = pick(s, *f, st);
                        ++picks;
                        bool const ok
                            = l.fill == evaluate(*f, part::fill, s, st).c
                           && l.text == evaluate(*f, part::text, s, st).c
                           && l.border == evaluate(*f, part::border, s, st).c;
                        wrong += ok ? 0 : 1;
                    }
                }
                looks += int(counters().looks - before);
            }
        }
        std::printf(
            "  %d picks in 32 states, %d looks resolved, %d wrong\n",
            picks,
            looks,
            wrong);
    }

    std::printf("Going back to the theme's buttons\n");
    {
        // Override everything about buttons in a region, along with some of
        // what their formulas read, and then go back. That should leave what
        // the region would be if it had only overridden the latter.
        symbol_base const* const fields[]
            = {&button.accent, &button.paint, &button.radius};
        int compared = 0, wrong = 0, unchanged = 0;
        auto compare = [&](scope* a, scope* b, bool count_same) {
            for (auto const* f : fields)
            {
                expr const e = ref_expr(f);
                bool const is_paint = f == &button.paint;
                for (std::uint32_t st : button_states)
                {
                    for (part p : {part::fill, part::text, part::border})
                    {
                        part const q = is_paint ? p : part::whole;
                        bool const same
                            = evaluate(e, q, a, st) == evaluate(e, q, b, st);
                        ++compared;
                        wrong += !count_same && !same;
                        unchanged += count_same && same;
                    }
                }
            }
        };
        // a theme that has its own idea of buttons
        style const own_buttons
            = set(button.look, outline(button.accent))
            + set(button.paint, previous | with_border(danger));
        style const region = set(primary, danger);
        style const buttons
            = set(button.accent, focus)
            + set(button.look, ghost(button.accent))
            + set(button.paint, previous | with_border(focus))
            + set(button.radius, 1.0);
        for (int p = 0; p < palette_count(); ++p)
        {
            for (int themed = 0; themed < 2; ++themed)
            {
                std::vector<style> extra;
                if (themed)
                    extra.push_back(own_buttons);
                scope* const root
                    = root_for(p, false, extra, themed ? "own buttons" : "");
                for (named_style const* c : {&raised, &sidebar, &inverse})
                {
                    scope* const s = enter(root, *c);
                    scope* const expected = enter(s, region);
                    // in a scope of its own, and then in the same style
                    compare(
                        enter(enter(expected, buttons), reset("button")),
                        expected,
                        false);
                    compare(
                        enter(expected, buttons + reset("button")),
                        expected,
                        false);
                    // What's written after it adds to the theme's.
                    compare(
                        enter(
                            enter(expected, buttons),
                            reset("button")
                                + set(
                                    button.paint,
                                    previous | with_border(focus))),
                        enter(
                            expected,
                            set(button.paint, previous | with_border(focus))),
                        false);
                    // The comparison has to be able to tell them apart.
                    compare(enter(expected, buttons), expected, true);
                }
            }
        }
        std::printf(
            "  %d values, %d wrong (%d were the same with the overrides)\n",
            compared,
            wrong,
            unchanged);
    }

    std::printf("Colors that change all the time leave nothing behind\n");
    {
        scope* const s = root_for(0, false, {}, "live");
        // Count what's kept further out than the region that has the color.
        auto kept_outside = [&] {
            std::size_t n
                = s->root->memo.entries.size() + s->memo.entries.size();
            for (scope const* x : {s->root, s})
                n += count_results_in(x);
            return n;
        };
        std::size_t before = 0;
        for (int i = 0; i < 2000; ++i)
        {
            value v;
            v.k = kind::color;
            v.c = lch(0.55, 0.16, i * 0.18);
            scope* const live = enter(s, set_value(primary, v));
            for (std::uint32_t st : {0u, 1u, 3u, 8u, 16u})
                pick(live, button.paint, st);
            if (i == 0)
                before = kept_outside();
        }
        std::printf(
            "  results kept by the theme and the window: %zu after one color, "
            "%zu after 2000\n",
            before,
            kept_outside());
    }

    std::printf("Overriding a color in a region leaves the window's alone\n");
    {
        int wrong = 0, count = 0;
        symbol<k::color> const* const colors[]
            = {&primary, &neutral, &danger, &border};
        for (int p = 0; p < palette_count(); ++p)
        {
            for (int d = 0; d < 2; ++d)
            {
                scope* const s = root_for(p, d);
                for (auto const* c : colors)
                {
                    for (auto const* to : colors)
                    {
                        if (c == to)
                            continue;
                        scope* const x = enter(s, set(*c, outer(*to)));
                        for (symbol_base const* f :
                             std::initializer_list<symbol_base const*>{
                                 &surface, &text})
                        {
                            ++count;
                            wrong += !(
                                eval_color(ref_expr(f), x)
                                == eval_color(ref_expr(f), s));
                            ++count;
                            wrong += !(
                                eval_color(
                                    ref_expr(f), enter(x, reset(f->name)))
                                == eval_color(ref_expr(f), s));
                        }
                    }
                }
            }
        }
        std::printf("  %d colors, %d wrong\n", count, wrong);
    }

    std::printf("Styles that apply named ones\n");
    {
        static named_style toolbar{"toolbar", apply(button.quiet)};
        static named_style loop{"loop", apply(toolbar)};
        static style const own
            = apply(button.quiet) + set(button.accent, neutral);
        static style const accent = set(button.accent, neutral);
        int wrong = 0, count = 0;
        auto same = [&](scope* a, scope* b) {
            for (std::uint32_t st = 0; st < 32; ++st)
            {
                look const& x = pick(a, button.paint, st);
                look const& y = pick(b, button.paint, st);
                ++count;
                wrong += !(
                    x.fill == y.fill && x.text == y.text
                    && x.border == y.border);
            }
        };
        for (int p = 0; p < palette_count(); ++p)
        {
            scope* const s = enter(root_for(p, false), callout);
            same(enter(s, own), enter(enter(s, button.quiet), accent));
            same(enter(s, toolbar), enter(s, button.quiet));
            // A region that changes the variant changes what applies it.
            scope* const t = enter(
                s,
                set(button.quiet, set(button.look, outline(button.accent))));
            same(enter(t, own), enter(enter(t, button.quiet), accent));
            same(enter(t, toolbar), enter(t, button.outlined));
            wrong += enter(t, own) != enter(t, own);
        }
        std::printf("  %d looks, %d wrong\n", count, wrong);
        scope* const w = root_for(0, false);
        try
        {
            enter(enter(w, set(toolbar, apply(loop))), toolbar);
            std::printf("  WRONG, a style that applies itself is accepted\n");
        }
        catch (style_error const& e)
        {
            std::printf("  %s\n", e.what());
        }
    }

    std::printf("Popups keep what was marked with carry\n");
    {
        // (The store only keeps a few themes.)
        scope* const w = root_for(0, false);
        static style const plain = set(primary, danger);
        static style const kept = carry(set(primary, danger));
        static style const more = carry(set(neutral, danger));
        auto primary_in = [](scope* s) {
            return hex_of(eval_color(primary, enter_popup(s)));
        };
        std::printf(
            "  primary is %s in the window's popup, %s in a region's, and %s "
            "if it's carried\n",
            primary_in(w).c_str(),
            primary_in(enter(w, plain)).c_str(),
            primary_in(enter(w, kept)).c_str());
        scope* const inner = enter(enter(w, kept), plain);
        std::printf(
            "  inside an override that isn't: %s, in a submenu: %s\n",
            primary_in(inner).c_str(),
            primary_in(enter_popup(enter(w, kept))).c_str());
        std::printf(
            "  in either order: %s\n",
            enter_popup(enter(enter(w, kept), more))
                    == enter_popup(enter(enter(w, more), kept))
                ? "the same scope"
                : "different scopes");
        std::printf(
            "  from a dark sidebar in the region: %s\n",
            primary_in(enter(enter(w, kept), sidebar)).c_str());
    }

    std::printf("A row says what its contents get\n");
    {
        // (The store only keeps a few themes.)
        scope* const w = root_for(0, false);
        auto tint = [&](scope* s, std::uint32_t st) {
            return hex_of(eval_color(
                icon.tint, enter_contents(s, s, row.contents, st, surface)));
        };
        std::printf(
            "  icon at rest %s, hovered %s, in a plain place %s\n",
            tint(w, 0).c_str(),
            tint(w, state_hovered).c_str(),
            hex_of(eval_color(icon.tint, w)).c_str());
        scope* const t = root_for(
            0,
            false,
            {set(
                row.contents,
                previous + set(icon.tint, danger)
                    + set(badge.look, outline(danger)))},
            "row contents");
        scope* const c = enter_contents(t, t, row.contents, 0, surface);
        std::printf(
            "  with a theme that adds to it: icon %s, badge border %s, text "
            "%s\n",
            tint(t, 0).c_str(),
            hex_of(pick(c, badge.paint, 0).border).c_str(),
            hex_of(eval_color(text, c)).c_str());
    }

    std::printf("A component's own states only count in its own group\n");
    {
        scope* const w = root_for(0, false);
        static symbol<k::color> const tab_color{
            "tab.color", neutral | when(state_t{state_own}, badge.accent)};
        static symbol<k::color> const other{
            "other.color", neutral | when(state_t{state_own}, danger)};
        static symbol<k::color> const tab_mixed{"tab.mixed", other};
        auto get = [&](symbol<k::color> const& s, std::uint32_t st) {
            return hex_of(pick(w, s, st).fill);
        };
        std::printf(
            "  its own: %s, %s - through another group: %s, %s - the other: "
            "%s, %s\n",
            get(tab_color, 0).c_str(),
            get(tab_color, state_own).c_str(),
            get(tab_mixed, 0).c_str(),
            get(tab_mixed, state_own).c_str(),
            get(other, 0).c_str(),
            get(other, state_own).c_str());
    }

    std::printf("A cycle is reported\n");
    {
        scope* const s = root_for(
            0,
            false,
            {set(text.muted, mix(border, text, 0.5))
             + set(border, mix(surface, text.muted, 0.2))},
            "cycle");
        try
        {
            eval_color(border, s);
            std::printf("  (no error)\n");
        }
        catch (style_error const& e)
        {
            std::printf("  %s\n", e.what());
        }
    }
}

void
resolve_button(scope* s)
{
    part const parts[]
        = {part::fill_start,
           part::fill_end,
           part::border,
           part::border_width,
           part::text};
    for (part p : parts)
    {
        value results[4];
        evaluate_states(button.paint, p, s, button_states, 4, results);
    }
}

// Run `f` enough times to time it, and return the time that each run takes,
// in nanoseconds (the best of several batches).
template<class F>
double
time_ns(F&& f)
{
    double best = 1e30;
    for (int batch = 0; batch < 20; ++batch)
    {
        int const n = 500;
        auto const t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i)
            f();
        best = std::min(
            best,
            std::chrono::duration<double, std::nano>(
                std::chrono::steady_clock::now() - t0)
                    .count()
                / n);
    }
    return best;
}

// Return what a screen of varied components costs, in microseconds: six of
// them in each of seven scopes, in the first `state_count` of the states of a
// button. If `is_cold` is true, nothing is kept from one run to the next.
double
time_screen(int state_count, bool is_cold)
{
    symbol_base const* const fields[] = {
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
    auto screen = [&](int i) {
        scope* const w
            = root_for(i % palette_count(), i / palette_count() % 2);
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
    };
    std::vector<double> times;
    for (int i = 0; i < 600; ++i)
    {
        if (is_cold)
            clear_store();
        auto const t0 = std::chrono::steady_clock::now();
        screen(is_cold ? i : 0);
        times.push_back(std::chrono::duration<double, std::micro>(
                            std::chrono::steady_clock::now() - t0)
                            .count());
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

// Time what the lab does most: resolving every state of a button in a raised
// panel with nothing kept, asking for it again and entering scopes again.
void
timing()
{
    int const runs = 2000;
    auto resolve_all = [&](std::vector<double>* times) {
        for (int i = 0; i < runs; ++i)
        {
            clear_store();
            scope* const r
                = enter(root_for(i % palette_count(), i % 2), raised);
            auto const t0 = std::chrono::steady_clock::now();
            resolve_button(r);
            auto const t1 = std::chrono::steady_clock::now();
            if (times)
            {
                times->push_back(
                    std::chrono::duration<double, std::micro>(t1 - t0)
                        .count());
            }
        }
    };
    // (This is about how much work there is, so it looks at the reference.)
    use_reference = use_reference_math = true;
    std::vector<double> times;
    stats const before = counters();
    resolve_all(&times);
    stats const after = counters();
    std::sort(times.begin(), times.end());
    std::printf(
        "A button resolved from nothing by the reference, every state: %.1f "
        "us "
        "median, %.1f at "
        "best, %.1f at the 90th percentile\n",
        times[runs / 2],
        times[0],
        times[runs * 9 / 10]);
    std::printf(
        "  values computed %.1f, found again %.1f, operations %.1f\n",
        double(after.computed - before.computed) / runs,
        double(after.reused - before.reused) / runs,
        double(after.ops - before.ops) / runs);

    // Time the operations in a separate run, since timing them slows it down.
    counters().time_ops = true;
    resolve_all(nullptr);
    counters().time_ops = false;
    stats const& c = counters();
    double total = 0;
    for (int i = 0; i < op_limit; ++i)
        total += c.op_seconds[i];
    std::printf("  %.1f us of that is in operations:\n", total * 1e6 / runs);
    for (int i = 0; i < op_limit; ++i)
    {
        if (c.op_seconds[i] > total * 0.02)
        {
            std::printf(
                "    %-14s %5.1f runs, %6.2f us\n",
                op_name(op(i)),
                double(c.op_count[i]) / runs,
                c.op_seconds[i] * 1e6 / runs);
        }
    }

    std::printf("A screen of 42 components in 7 scopes, from nothing:\n");
    for (int i = 0; i < 3; ++i)
    {
        use_reference = i == 0;
        use_reference_math = i < 2;
        std::printf(
            "  %-34s %3.0f us at rest, %3.0f us in every state, %.1f us to "
            "find again\n",
            i == 0   ? "the reference"
            : i == 1 ? "the fast evaluator"
                     : "the same with the fast color math",
            time_screen(1, true),
            time_screen(4, true),
            time_screen(1, false));
    }

    clear_store();
    scope* const w = root_for(0, false);
    scope* const r = enter(w, raised);
    for (std::uint32_t st : button_states)
        pick(r, button.paint, st);
    // The sum keeps the compiler from leaving the picks out.
    static double volatile sink = 0;
    std::printf(
        "Picking a look that's kept: %.1f ns for the first state, %.1f ns for "
        "the last\n",
        time_ns([&] { sink = pick(r, button.paint, 0).border_width; }),
        time_ns([&] {
            sink = pick(r, button.paint, state_disabled).border_width;
        }));
    static style const accent = set(button.accent, neutral);
    static style const one = set(button.look, ghost(neutral));
    color const fill = eval_part(button.paint, part::fill, r);
    color const content = eval_part(button.paint, part::text, r);
    std::printf(
        "Entering a scope again: a named style %.0f ns, a variant and an "
        "accent "
        "%.0f ns,\n  an inline style %.0f ns, contents %.0f ns\n",
        time_ns([&] { enter(w, raised); }),
        time_ns([&] { enter(enter(r, button.quiet), accent, "one widget"); }),
        time_ns([&] { enter(r, one, "one widget"); }),
        time_ns([&] { enter_contents(r, r, button.contents, 0, surface); }));
}

// Compare the fast evaluator with the reference: every field in many kinds of
// places, in every palette. With the same color math, they have to agree
// exactly. The fast color math can be off by a little.
void
comparison()
{
    std::vector<symbol_base const*> fields;
    for (symbol_base const* f : all_symbols())
    {
        if (!f->is_recipe && f->k != kind::style)
            fields.push_back(f);
    }
    std::uint32_t const states[]
        = {0,
           state_hovered,
           state_hovered | state_pressed,
           state_disabled,
           state_selected,
           state_selected | state_hovered,
           state_focused | state_error};
    auto resolve = [&](int palette, bool is_dark) {
        clear_store();
        scope* const w = root_for(palette, is_dark);
        scope* const r = enter(w, raised);
        scope* const places[] = {
            w,
            r,
            enter(r, raised),
            enter(w, callout),
            enter(w, inverse),
            enter(w, sidebar),
            enter(r, callout),
            enter(enter(r, button.quiet), set(button.accent, danger)),
            enter_contents(w, w, button.contents, state_hovered, surface),
            enter_popup(r)};
        std::vector<look> looks;
        for (scope* s : places)
        {
            for (symbol_base const* f : fields)
            {
                for (std::uint32_t st : states)
                    looks.push_back(pick(s, *f, st));
            }
        }
        return looks;
    };
    auto distance = [](rgb8 a, rgb8 b) {
        return std::max(
            {std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)});
    };
    bool const reference_before = use_reference;
    bool const reference_math_before = use_reference_math;
    std::uint64_t const fallbacks = counters().fallbacks;
    int count = 0, wrong = 0, other_states = 0;
    int by_a_level = 0, by_more = 0, by_a_lot = 0;
    for (int p = 0; p < palette_count(); ++p)
    {
        for (int d = 0; d < 2; ++d)
        {
            use_reference = use_reference_math = true;
            std::vector<look> const expected = resolve(p, d);
            use_reference = false;
            std::vector<look> const same_math = resolve(p, d);
            use_reference_math = false;
            std::vector<look> const fast = resolve(p, d);
            for (std::size_t i = 0; i < expected.size(); ++i)
            {
                look const& a = expected[i];
                look const& b = same_math[i];
                look const& c = fast[i];
                ++count;
                wrong += a.fill == b.fill && a.fill_start == b.fill_start
                              && a.fill_end == b.fill_end && a.text == b.text
                              && a.border == b.border
                              && a.border_width == b.border_width
                              && a.angle == b.angle && a.number == b.number
                              && a.gradient == b.gradient
                           ? 0
                           : 1;
                other_states += a.states_read != b.states_read;
                int const off = std::max(
                    {distance(a.fill_start_rgb, c.fill_start_rgb),
                     distance(a.fill_end_rgb, c.fill_end_rgb),
                     distance(a.text_rgb, c.text_rgb),
                     distance(a.border_rgb, c.border_rgb)});
                by_a_level += off == 1;
                by_more += off > 1 && off < 8;
                by_a_lot += off >= 8;
            }
        }
    }
    use_reference = reference_before;
    use_reference_math = reference_math_before;
    std::printf(
        "The fast evaluator against the reference: %d looks, %d wrong, %d "
        "depend on other\n  states, and %d had to be left to the reference. "
        "With the fast color math, %d\n  colors are off by 1 level in 8 "
        "bits, %d by 2 to 7 and %d by more.\n",
        count,
        wrong,
        other_states,
        int(counters().fallbacks - fallbacks),
        by_a_level,
        by_more,
        by_a_lot);
}

std::string
text_of_site(definition_site const& d)
{
    return d.scope
         + (d.line ? ", " + d.file + ":" + std::to_string(d.line) : "");
}

void
print_definition(
    definition_site const& site,
    std::vector<trace_line> const& lines,
    int depth,
    int indent);

// Print `l`, and (down to `depth`) how the values that it asks about are
// worked out.
void
print_line(trace_line const& l, char const* sign, int depth, int indent)
{
    std::printf(
        "%*s%s%s: %s%s\n",
        indent,
        "",
        sign,
        l.text.c_str(),
        l.is_unused ? "not used" : show(l.v).c_str(),
        l.is_unchanged ? ", as before" : "");
    for (trace_line const& p : l.parts)
        print_line(p, "", depth, indent + 4);
    if (!l.inlined.empty())
        print_definition(l.inlined_site, l.inlined, depth, indent + 4);
    if (l.has_next && depth > 1)
    {
        trace const t = explain(l.next);
        print_definition(t.site, t.lines, depth - 1, indent + 4);
    }
}

void
print_definition(
    definition_site const& site,
    std::vector<trace_line> const& lines,
    int depth,
    int indent)
{
    std::printf("%*s(%s)\n", indent, "", text_of_site(site).c_str());
    for (trace_line const& l : lines)
        print_line(l, l.is_stage ? "| " : "= ", depth, indent);
}

void
check_lines(
    std::vector<trace_line> const& lines, int depth, int& count, int& wrong);

// Trace `q` (down to `depth`), and count what was traced and the answers that
// aren't the same as what evaluating them gives.
void
trace_everything(question const& q, int depth, int& count, int& wrong)
{
    trace const t = explain(q);
    ++count;
    if (q.args.empty() && !q.has_def)
    {
        value const v = evaluate(ref_expr(q.sym), q.p, q.where, q.states);
        wrong += v == t.v ? 0 : 1;
    }
    // The last line that's used has to have the answer.
    trace_line const* last = nullptr;
    for (trace_line const& l : t.lines)
    {
        if (!l.is_unused)
            last = &l;
    }
    wrong += last && last->v == t.v ? 0 : 1;
    check_lines(t.lines, depth, count, wrong);
}

void
check_lines(
    std::vector<trace_line> const& lines, int depth, int& count, int& wrong)
{
    for (trace_line const& l : lines)
    {
        if (l.has_next)
        {
            wrong += explain(l.next).v == l.v ? 0 : 1;
            // What's shown instead of a parameter has to be what was passed.
            for (std::size_t i = 0; i < l.next.written.size(); ++i)
            {
                node const* const n = l.next.written[i];
                if (!n)
                    continue;
                value const v = evaluate(
                    expr(n), part::whole, l.next.where, l.next.states);
                wrong += v == l.next.args[i] ? 0 : 1;
            }
            if (depth > 1)
                trace_everything(l.next, depth - 1, count, wrong);
        }
        check_lines(l.inlined, depth, count, wrong);
        check_lines(l.parts, depth, count, wrong);
    }
}

// Print how the answer to `q` is worked out, down to `depth`.
void
print_trace(question const& q, int depth)
{
    trace const t = explain(q);
    std::printf("  %s: %s\n", show(q).c_str(), show(t.v).c_str());
    print_definition(t.site, t.lines, depth, 6);
    for (shown_definition const& d : t.replaced)
    {
        std::printf(
            "      (%s)\n      = %s: replaced\n",
            text_of_site(d.site).c_str(),
            d.formula.c_str());
    }
}

void
tracing()
{
    scope* const w = root_for(0, false);
    scope* const s = enter(
        enter(enter(w, callout), button.outlined),
        set(button.accent, neutral),
        "one widget");
    std::printf("Tracing a button in a callout:");
    for (std::string const& label : scope_path(s))
        std::printf(" > %s", label.c_str());
    std::printf("\n");
    for (question const& q : questions_about(button.paint, s, state_hovered))
        print_trace(q, q.p == part::border ? 4 : 3);

    // a recipe that a theme adjusts through `previous`
    scope* const glossy = root_for(
        0,
        false,
        {set(
            solid,
            [](expr) {
                return previous
                     | with_gradient(previous.fill() | darken(0.08), 90);
            })},
        "glossy");
    std::printf("Tracing a recipe that a theme adjusts\n");
    for (question const& q : questions_about(button.look, glossy))
        print_trace(q, q.p == part::fill_end ? 3 : 2);

    // everything, everywhere
    int count = 0;
    int wrong = 0;
    auto const t0 = std::chrono::steady_clock::now();
    for (int is_dark = 0; is_dark < 2; ++is_dark)
    {
        scope* const root = root_for(0, is_dark != 0);
        for (named_style const* c : {&raised, &callout, &inverse, &sidebar})
        {
            scope* const in = enter(root, *c);
            for (symbol_base const* f : all_symbols())
            {
                if (f->is_recipe || f->k == kind::style)
                    continue;
                for (question const& q :
                     questions_about(*f, in, state_hovered))
                    trace_everything(q, 3, count, wrong);
            }
        }
    }
    double const us = std::chrono::duration<double, std::micro>(
                          std::chrono::steady_clock::now() - t0)
                          .count();
    std::printf(
        "  %d traces of every field in 8 places, %d wrong, %.1f us each\n",
        count,
        wrong,
        us / count);
}

} // namespace

int
main(int argc, char** argv)
{
    try
    {
        // "reference" uses the reference for everything, and "reference-math"
        // only for the color math.
        char const* const mode = argc > 2 ? argv[2] : "";
        use_reference = std::strcmp(mode, "reference") == 0;
        use_reference_math = std::strncmp(mode, "reference", 9) == 0;
        if (argc > 1 && std::strcmp(argv[1], "dump") == 0)
            dump();
        else if (argc > 1 && std::strcmp(argv[1], "dump-steps") == 0)
        {
            use_steps = true;
            put_defaults_through_steps();
            dump();
        }
        else
        {
            cases();
            comparison();
            tracing();
            timing();
            measure_steps();
        }
    }
    catch (std::exception const& e)
    {
        std::printf("error: %s\n", e.what());
        return 1;
    }
    return 0;
}
