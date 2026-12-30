#include "defaults.hpp"

namespace sm {

// SETTINGS

mode_symbol dark{"dark", 0.0};
symbol<k::number> elevation{"elevation", 0.0};
symbol<k::number> legibility{"legibility", 4.5};
symbol<k::number> roundness{"roundness", 0.5};

// RECIPES THAT RETURN COLORS

recipe<k::color(k::color, k::number)> strengthen{
    "strengthen", [](expr c, expr t) { return c | shift(surface, text, t); }};

recipe<k::color(k::color)> interaction{
    "interaction", [](expr c) {
        return c | when(hovered, strengthen(0.05))
             | when(pressed, strengthen(0.1));
    }};

recipe<k::color(k::color)> ink{
    "ink", [](expr a) { return a | contrast(surface, legibility); }};

recipe<k::color(k::color, k::number, k::number)> lift{
    "lift", [](expr c, expr n, expr k) {
        return c | shift(base(surface), peak, pow(0.6, n) - pow(0.6, n + k));
    }};

recipe<k::color(k::color)> wash{
    "wash", [](expr a) {
        return expr(none) | when(hovered, tint(surface, a, 0.1))
             | when(pressed, tint(surface, a, 0.18))
             | contrast(ghost.text(a), legibility) | when(disabled, none);
    }};

recipe<k::color(k::color)> halo{
    "halo",
    [](expr a) { return a | alpha(0.16) | when(pressed, alpha(0.28)); }};

// ROLES

symbol<k::color> primary{"primary", oklch(0.48, 0.17, 258)};
symbol<k::color> danger{"danger", oklch(0.49, 0.2, 25)};
symbol<k::color> surface{
    "surface",
    oklch(0.94, min(chroma(primary) * 0.06, 0.012), hue(primary))
        | when(dark, set_lightness(0.11))};
text_symbols text{
    {"text",
     oklch(0.15, min(chroma(primary) * 0.12, 0.02), hue(primary))
         | when(dark, set_lightness(0.92))},
    {"text.muted", mix(surface, text, 0.66) | contrast(surface, legibility)}};
symbol<k::color> peak{
    "peak", base(surface) | lighten(0.1) | separate(base(surface), 0.05)};
symbol<k::color> well{"well", surface | strengthen(-0.06)};
border_symbols border{
    {"border", mix(surface, text, 0.14)},
    {"border.strong", mix(surface, text, 0.4) | contrast(surface, 3)}};
symbol<k::color> neutral{"neutral", mix(surface, text, 0.5)};
symbol<k::color> focus{"focus", primary | contrast(surface, 3)};
symbol<k::color> highlight{"highlight", halo(primary)};
symbol<k::color> disabled_text{"disabled_text", mix(surface, text, 0.45)};
symbol<k::color> track{"track", mix(surface, text, 0.2)};

shape_symbols shape{
    {"shape.small", roundness * 12}, {"shape.medium", roundness * 20}};

// TREATMENTS

treatment solid{
    {"solid",
     [](expr a) {
         return paint(
             a | contrast(surface, 1.5) | contrast(solid.text(a), legibility)
                 | when(hovered, away(solid.text(a), 0.05))
                 | when(pressed, away(solid.text(a), 0.1))
                 | when(disabled, mix(surface, text, 0.1)),
             solid.text(a) | when(disabled, disabled_text));
     }},
    {"solid.text", [](expr a) { return on(a); }}};

soft_treatment soft{
    {{"soft",
      [](expr a) {
          return paint(
              tint(surface, a, soft.strength) | interaction
                  | contrast(soft.text(a), legibility)
                  | when(disabled, mix(surface, text, 0.06)),
              soft.text(a) | when(disabled, disabled_text));
      }},
     {"soft.text",
      [](expr a) {
          return mix(a, text, 0.35)
               | contrast(tint(surface, a, soft.strength), legibility + 1);
      }}},
    {"soft.strength", 0.18}};

treatment ghost{
    {"ghost",
     [](expr a) {
         return paint(wash(a), ghost.text(a) | when(disabled, disabled_text))
              | when(selected, soft(a));
     }},
    {"ghost.text",
     [](expr a) { return ink(a) | contrast(surface, legibility + 1); }}};

recipe<k::paint(k::color)> outline{
    "outline", [](expr a) {
        return ghost(a)
             | with_border(a | contrast(surface, 3) | when(disabled, border));
    }};

// HELPERS AND CONTEXTS

style
raise(double k)
{
    return set(surface, outer(surface) | lift(outer(elevation), k))
         + carry(set(elevation, outer(elevation) + k));
}

namespace {

style
as_base(style s)
{
    s.is_base = true;
    return s;
}

} // namespace

scope*
make_theme(std::vector<style> const& sets, std::string const& key)
{
    static style const window
        = as_base(set(surface, outer(surface)) + set(text, outer(text)));
    return make_root(sets, window, key);
}

style
rebase_dark()
{
    return as_base(
        set(dark, 1.0) + set(surface, theme(dark(surface)))
        + set(text, theme(dark(text))) + set(elevation, 0.0));
}

style
rebase_light()
{
    return as_base(
        set(dark, 0.0) + set(surface, theme(light(surface)))
        + set(text, theme(light(text))) + set(elevation, 0.0));
}

style
rebase_inverse()
{
    return as_base(
        set(dark, 1 - outer(dark))
        + set(
            surface, theme(light(surface)) | when(dark, theme(dark(surface))))
        + set(text, theme(light(text)) | when(dark, theme(dark(text))))
        + set(elevation, 0.0));
}

named_style raised{"raised", raise(1)};
named_style callout{"callout", set(surface, outer(soft(danger).fill()))};
named_style inverse{"inverse", rebase_inverse()};
named_style sidebar{"sidebar", rebase_dark()};
named_style delete_button{"delete_button", set(button.accent, danger)};
// (The surface is measured from the base scope's, so it depends on how high up
// the popup is and nothing else.)
named_style popup{
    "popup",
    carry(set(elevation, outer(elevation) + 1))
        + set(surface, base(surface) | lift(0.0, elevation))};

scope*
enter_popup(scope* declared)
{
    return enter(enter_popup_base(declared), popup);
}

icon_symbols icon{{"icon.tint", text.muted}};

// COMPONENTS

button_symbols button{
    {"button.accent", primary},
    {"button.look", solid(button.accent)},
    {"button.paint", button.look},
    {"button.radius", shape.small},
    {"button.secondary", set(button.look, soft(button.accent))},
    {"button.outlined", set(button.look, outline(button.accent))},
    {"button.quiet", set(button.look, ghost(button.accent))},
    {"button.contents",
     set(surface, button.paint.fill()) + set(text, button.paint.text())}};

badge_symbols badge{
    {"badge.accent", danger},
    {"badge.look", solid(badge.accent)},
    {"badge.paint", badge.look},
    {"badge.quiet", set(badge.look, soft(badge.accent))}};

checkbox_symbols checkbox{
    {"checkbox.paint",
     paint(well, solid(primary).text()) | with_border(border.strong)
         | when(selected, solid(primary))},
    {"checkbox.highlight", highlight}};

radio_symbols radio{
    {"radio.ring",
     border.strong | when(selected, solid(primary).fill())
         | when(disabled, border)},
    {"radio.dot", solid(primary).fill()},
    {"radio.highlight", highlight}};

// The thumb is larger than the track and hangs past its end, so it's mostly
// seen against the surface. It has to stand out from both.
toggle_symbols toggle{
    {"toggle.track",
     track | when(selected, tint(surface, primary, 0.4))
         | contrast(surface, 1.6)},
    {"toggle.thumb",
     expr(neutral) | when(selected, primary) | contrast(surface, 3)
         | contrast(toggle.track, 2)},
    {"toggle.highlight", highlight}};

slider_symbols slider{
    {"slider.track", track},
    {"slider.fill", solid(primary).fill()},
    {"slider.thumb", slider.fill},
    {"slider.highlight", highlight}};

row_symbols row{
    {"row.paint",
     paint(expr(none) | when(hovered, mix(surface, text, 0.05)), text)
         | when(selected, soft(primary))},
    {"row.contents",
     set(surface, row.paint.fill()) + set(text, row.paint.text())
         + set(
             icon.tint,
             row.paint.text() | alpha(0.4) | when(hovered, ink(primary)))}};

panel_symbols panel{
    {"panel.paint", paint(surface, text) | with_border(border)},
    {"panel.radius", shape.medium}};

link_symbols link{{"link.text", ink(primary) | interaction}};

} // namespace sm
