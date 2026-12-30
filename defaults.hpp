#pragma once

// Alia's default symbols, recipes and named styles, written in the C++ syntax
// for the style model. The formulas are the ones in "Default formulas" in
// docs/design/styling.md (with the rules for disabled from the mock-up).
//
// A name like `text.muted` is a member of an object. An object can be a symbol
// itself (as `text` is) or just a group of them (as `button` is). Either way,
// it's spelled the same here as it is in tools.

#include "model.hpp"

namespace sm {

// a color with variations that have names of their own
struct text_symbols : symbol<k::color>
{
    // for text that matters less
    symbol<k::color> muted;
};
struct border_symbols : symbol<k::color>
{
    // for borders that have to be seen (e.g., a checkbox's)
    symbol<k::color> strong;
};

struct shape_symbols
{
    symbol<k::number> small;
    symbol<k::number> medium;
};

// a treatment, which takes a color and returns a paint, and the recipe for the
// color of what goes on top of it
struct treatment : recipe<k::paint(k::color)>
{
    recipe<k::color(k::color)> text;
};
struct soft_treatment : treatment
{
    // how much of the color is in the fill
    symbol<k::number> strength;
};

// settings
extern mode_symbol dark;
extern symbol<k::number> elevation;
extern symbol<k::number> legibility;
extern symbol<k::number> roundness;

// roles
extern symbol<k::color> primary;
extern symbol<k::color> danger;
extern symbol<k::color> surface;
extern text_symbols text;
extern symbol<k::color> peak;
extern symbol<k::color> well;
extern border_symbols border;
extern symbol<k::color> neutral;
extern symbol<k::color> focus;
extern symbol<k::color> highlight;
extern symbol<k::color> disabled_text;
extern symbol<k::color> track;

extern shape_symbols shape;

// recipes that take a color and return a color
extern recipe<k::color(k::color, k::number)> strengthen;
extern recipe<k::color(k::color)> interaction;
extern recipe<k::color(k::color)> ink;
extern recipe<k::color(k::color, k::number, k::number)> lift;
extern recipe<k::color(k::color)> wash;
extern recipe<k::color(k::color)> halo;

// treatments
//
// `ghost` and `outline` are looks for something that's off (or that can't be
// on), so they also say what it looks like when it's selected. `solid` and
// `soft` are looks for something that's already on, so they don't.
extern treatment solid;
extern soft_treatment soft;
extern treatment ghost;
extern recipe<k::paint(k::color)> outline;

// Return the window's scope for the theme that `styles` define (later ones
// win).
//
// The window is a base scope that fixes the theme's `surface` and `text`.
// Their defaults are derived from `primary`, so without this, redefining that
// in a region would change what the region is on.
scope*
make_theme(std::vector<style> const& styles, std::string const& key);

// helpers that return styles
style
raise(double k);
style
rebase_dark();
style
rebase_light();
style
rebase_inverse();

// named styles
extern named_style raised;
extern named_style callout;
extern named_style inverse;
extern named_style sidebar;
extern named_style delete_button;
extern named_style popup;

// Enter the scope of a popup that's declared in `declared`. It starts from the
// base scope there, so it takes nothing from the panels and components that
// it's declared in, except for how high up they are and anything else that was
// set with `carry`.
scope*
enter_popup(scope* declared);

// the color of an icon that isn't part of the text
struct icon_symbols
{
    symbol<k::color> tint;
};
extern icon_symbols icon;

// components
//
// A component whose look is chosen where it's used has two symbols for it.
// `look` is what the call site chooses, and `paint` is what's drawn. `paint`
// is just `look` by default, so a theme that changes it with `previous` adds
// to whatever each call site chose.
//
// The standard variants of a component are named styles that only set its look
// (and not its accent), so a variant and an accent can be combined in either
// order.
struct button_symbols
{
    symbol<k::color> accent;
    symbol<k::paint> look;
    symbol<k::paint> paint;
    symbol<k::number> radius;

    // variants, from the strongest one to the weakest one
    named_style secondary;
    named_style outlined;
    named_style quiet;

    // what its contents get
    named_style contents;
};
extern button_symbols button;

struct badge_symbols
{
    symbol<k::color> accent;
    symbol<k::paint> look;
    symbol<k::paint> paint;

    named_style quiet;
};
extern badge_symbols badge;

struct checkbox_symbols
{
    symbol<k::paint> paint;
    symbol<k::color> highlight;
};
extern checkbox_symbols checkbox;

struct radio_symbols
{
    symbol<k::color> ring;
    symbol<k::color> dot;
    symbol<k::color> highlight;
};
extern radio_symbols radio;

struct toggle_symbols
{
    symbol<k::color> track;
    symbol<k::color> thumb;
    symbol<k::color> highlight;
};
extern toggle_symbols toggle;

struct slider_symbols
{
    symbol<k::color> track;
    symbol<k::color> fill;
    symbol<k::color> thumb;
    symbol<k::color> highlight;
};
extern slider_symbols slider;

struct row_symbols
{
    symbol<k::paint> paint;

    // what its contents get
    named_style contents;
};
extern row_symbols row;

struct panel_symbols
{
    symbol<k::paint> paint;
    symbol<k::number> radius;
};
extern panel_symbols panel;

struct link_symbols
{
    symbol<k::color> text;
};
extern link_symbols link;

} // namespace sm
