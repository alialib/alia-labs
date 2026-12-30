#pragma once

// A prototype of the style model in docs/design/style_model.md. Formulas are
// trees of operations, constants and references to symbols. Symbols are
// values, recipes or styles. Scopes are styles applied at a place in
// the UI, and resolution is on demand, with each result kept in the innermost
// scope that it depends on.
//
// This is a lab (vibe tier). It's meant to show the model working, not to be
// the implementation.

#include "color_math.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <source_location>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sm {

// KINDS, PARTS AND VALUES

enum class kind : std::uint8_t
{
    number,
    color,
    paint,
    style,
};

// the part of a paint that's asked for (or `whole` for a number or a color)
enum class part : std::uint8_t
{
    whole,
    // the color that represents the fill (the average of a gradient)
    fill,
    fill_start,
    fill_end,
    border,
    border_width,
    text,
    angle,
    gradient,
};

char const*
part_name(part p);

struct value
{
    kind k = kind::number;
    double n = 0;
    color c;
};

inline bool
operator==(value const& a, value const& b)
{
    return a.k == b.k && a.n == b.n && a.c == b.c;
}

// STATES

enum : std::uint32_t
{
    state_hovered = 1,
    state_pressed = 2,
    state_focused = 4,
    state_disabled = 8,
    state_selected = 16,
    state_error = 32,
    // the first of a component's own states - These only count in the formulas
    // of the component's own group.
    state_own = 1 << 16,
};

struct state_t
{
    std::uint32_t bit;
};
inline constexpr state_t hovered{state_hovered};
inline constexpr state_t pressed{state_pressed};
inline constexpr state_t focused{state_focused};
inline constexpr state_t disabled{state_disabled};
inline constexpr state_t selected{state_selected};
inline constexpr state_t error{state_error};

std::string
states_text(std::uint32_t states);

// NODES

enum class op : std::uint8_t
{
    number,
    color,
    ref,
    param,
    call,
    previous,
    state,
    outer,
    base,
    theme,
    in_dark,
    in_light,
    get,
    if_,
    paint,
    with_border,
    with_border_width,
    with_gradient,
    with_text,
    // a `when` that hasn't been applied to anything yet (only while building)
    when,
    add,
    sub,
    mul,
    div,
    mix,
    tint,
    oklch,
    chroma,
    hue,
    lightness,
    pow,
    min,
    max,
    on,
    lighten,
    darken,
    set_lightness,
    shift,
    contrast,
    away,
    separate,
    alpha,
    scale_chroma,
    count,
};
inline constexpr int op_limit = int(op::count);

struct symbol_base;
struct program;

// `symbol_mask` is a set of symbols. Each symbol is assigned one of a fixed
// number of bits, so symbols can share a bit. That's safe, because a mask is
// only used to rule out that a symbol is in a set. A shared bit can only cause
// a result to be shared less widely or computed again.
struct symbol_mask
{
    std::uint64_t bits[2] = {0, 0};

    void
    operator|=(symbol_mask const& m)
    {
        bits[0] |= m.bits[0];
        bits[1] |= m.bits[1];
    }
    bool
    intersects(symbol_mask const& m) const
    {
        return ((bits[0] & m.bits[0]) | (bits[1] & m.bits[1])) != 0;
    }
};

// These bits aren't shared with other symbols. They stand for the mode and for
// the surrounding base scope (which isn't a symbol, but a result can depend on
// which one it is).
inline constexpr symbol_mask mode_bit{{1, 0}};
inline constexpr symbol_mask base_bit{{2, 0}};

struct node
{
    op o = op::number;
    // Is this an operation that's missing its first operand (e.g., the
    // `lighten(0.1)` in `c | lighten(0.1)`)?
    bool partial = false;
    // Was the first operand written before this (as in `c | lighten(0.1)`)?
    // This is only for showing it the same way.
    bool piped = false;
    // the part that a `get` reads
    part get = part::whole;
    // the value of a constant, or the bit of a state
    value v;
    // the symbol that a reference or a call refers to
    symbol_base const* sym = nullptr;
    // the index of a parameter
    int index = 0;
    std::vector<node const*> args;
    // answers to questions about this formula that are only worked out once
    // (-1 if they haven't been) - See `escapes` and `mentions_previous`.
    mutable std::int8_t escapes[2] = {-1, -1};
    mutable std::int8_t mentions_previous = -1;
    // this formula as the fast evaluator prepared it, for each symbol that
    // it's a definition of
    mutable program const* fast = nullptr;
};

// EXPRESSIONS

struct expr;

// `previous` is the definition that an override replaces.
struct previous_t
{
    expr
    fill() const;
    expr
    text() const;
    expr
    border() const;
};
inline constexpr previous_t previous{};

struct none_t
{
};
inline constexpr none_t none{};

// `expr` is a handle to a formula while it's being built.
struct expr
{
    node const* n = nullptr;

    expr() = default;
    expr(node const* n) : n(n)
    {
    }
    expr(double x);
    expr(color const& c);
    expr(state_t s);
    expr(previous_t);
    expr(none_t);

    expr
    fill() const;
    expr
    text() const;
    expr
    border() const;
    expr
    border_width() const;
};

expr
operator|(expr lhs, expr rhs);

expr
operator+(expr a, expr b);
expr
operator-(expr a, expr b);
expr
operator*(expr a, expr b);
expr
operator/(expr a, expr b);

expr
rgb(std::uint32_t hex);
expr
oklch(expr L, expr C, expr h);

// functions
expr
mix(expr a, expr b, expr t);
expr
tint(expr s, expr a, expr t);
expr
chroma(expr c);
expr
hue(expr c);
expr
lightness(expr c);
expr
pow(expr a, expr b);
expr
min(expr a, expr b);
expr
max(expr a, expr b);
expr
on(expr c);

// operations that follow `|` (and the same with the working color given)
expr
lighten(expr x);
expr
darken(expr x);
expr
set_lightness(expr x);
expr
shift(expr from, expr to, expr t);
expr
shift(expr c, expr from, expr to, expr t);
expr
contrast(expr against, expr ratio);
expr
contrast(expr c, expr against, expr ratio);
expr
away(expr from, expr d);
expr
separate(expr from, expr d);
expr
alpha(expr x);
expr
scale_chroma(expr k);

// `a | when(c, f(x))` is `f(a, x)` if `c` holds and `a` otherwise, and
// `a | when(c, b)` replaces `a` with `b`.
expr
when(expr condition, expr x);

// paints, in layers
expr
paint(expr fill);
expr
paint(expr fill, expr text);
expr
with_border(expr c);
expr
with_border_width(expr w);
expr
with_gradient(expr end, expr angle);
expr
with_text(expr c);

// `x` evaluated somewhere else, as a constant here
expr
outer(expr x);
expr
base(expr x);
expr
theme(expr x);
expr
light(expr x);

// SYMBOLS

struct style;

// `symbol_base` is everything that's declared with a name: values, recipes
// and named styles.
struct symbol_base
{
    char const* name = "";
    kind k = kind::number;
    // number of parameters, if this is a recipe
    int arity = 0;
    std::vector<kind> params;
    // the default definition, if this is a value or a recipe
    node const* body = nullptr;
    // the default definition, if this is a named style
    std::shared_ptr<style const> default_style;
    bool is_recipe = false;
    // where the default definition was written
    std::source_location written_at;
    // a small number that identifies this symbol
    std::uint32_t id = 0;
    // this symbol's bit in a `symbol_mask`
    symbol_mask bit;
    // the group that it belongs to (e.g., that of every `button` symbol) - 0
    // isn't a group.
    std::uint32_t group = 0;

    symbol_base(char const* name, kind k);
    symbol_base(symbol_base const&) = delete;
    symbol_base&
    operator=(symbol_base const&)
        = delete;
};

// every symbol that's been declared, in order
std::vector<symbol_base const*>&
all_symbols();

// a reference to `s`
expr
ref_expr(symbol_base const* s);

namespace k {
struct number;
struct color;
struct paint;
} // namespace k

template<class T>
constexpr kind kind_of = kind::number;
template<>
inline constexpr kind kind_of<k::color> = kind::color;
template<>
inline constexpr kind kind_of<k::paint> = kind::paint;

template<class K>
struct symbol : symbol_base
{
    symbol(
        char const* name,
        expr definition,
        std::source_location const& where = std::source_location::current())
        : symbol_base(name, kind_of<K>)
    {
        body = definition.n;
        written_at = where;
    }

    operator expr() const
    {
        return ref_expr(this);
    }

    expr
    fill() const
    {
        return ref_expr(this).fill();
    }
    expr
    text() const
    {
        return ref_expr(this).text();
    }
    expr
    border() const
    {
        return ref_expr(this).border();
    }
    expr
    border_width() const
    {
        return ref_expr(this).border_width();
    }
};

// `dark` is a number, and `dark(x)` is `x` evaluated with the mode forced.
struct mode_symbol : symbol<k::number>
{
    mode_symbol(
        char const* name,
        expr definition,
        std::source_location const& where = std::source_location::current());

    expr
    operator()(expr x) const;
};

expr
param_expr(int index);
expr
call_expr(symbol_base const* recipe, std::vector<expr> args, bool partial);

template<class Sig>
struct recipe;

// `recipe<k::paint(k::color)>` is a recipe that takes a color and returns a
// paint. Its body is built once, by calling `body` with its parameters.
template<class R, class... P>
struct recipe<R(P...)> : symbol_base
{
    template<class F>
    recipe(
        char const* name,
        F&& body_fn,
        std::source_location const& where = std::source_location::current())
        : symbol_base(name, kind_of<R>)
    {
        written_at = where;
        is_recipe = true;
        arity = int(sizeof...(P));
        params = {kind_of<P>...};
        body = build(body_fn, std::index_sequence_for<P...>{}).n;
    }

    // Call the recipe. With one argument fewer than it takes, the result
    // follows `|`, which supplies the first one.
    template<class... A>
    expr
    operator()(A const&... a) const
    {
        static_assert(
            sizeof...(A) == sizeof...(P) || sizeof...(A) + 1 == sizeof...(P),
            "wrong number of arguments for a recipe");
        return call_expr(this, {expr(a)...}, sizeof...(A) + 1 == sizeof...(P));
    }

    // `c | interaction` is `interaction(c)`.
    operator expr() const
    {
        static_assert(
            sizeof...(P) == 1,
            "only a one-parameter recipe can "
            "follow `|` without arguments");
        return call_expr(this, {}, true);
    }

    template<class F, std::size_t... I>
    static expr
    build(F& f, std::index_sequence<I...>)
    {
        return f(param_expr(int(I))...);
    }
};

// STYLES

struct named_style;

struct style_item
{
    // (null if this stands for the items of a named style)
    symbol_base const* sym = nullptr;
    // the definition of a value or a recipe
    node const* def = nullptr;
    // the definition of a named style
    std::shared_ptr<style const> nested;
    // Does this item stand for the named style's previous definition?
    bool is_previous = false;
    // Does this item go back to the theme's definition?
    bool is_reset = false;
    // Do popups that are declared inside of this keep its value?
    bool is_carried = false;
    // the named style whose items this stands for, if it's that kind of item
    named_style const* applies = nullptr;
    // nodes that only this item uses (e.g., a constant set at run time)
    std::shared_ptr<node const> owned;
    // where this was written
    std::source_location written_at;
};

struct style
{
    std::vector<style_item> items;
    // Does applying this style make a base scope?
    bool is_base = false;
};

style
operator+(style a, style const& b);
style
operator+(previous_t, style const& b);

style
set(symbol_base const& s,
    expr definition,
    std::source_location const& where = std::source_location::current());
style
set(symbol_base const& named,
    style definition,
    std::source_location const& where = std::source_location::current());
// a style with an exact value, whose node belongs to the style
style
set_value(
    symbol_base const& s,
    value v,
    std::source_location const& where = std::source_location::current());

// Redefine the recipe `r`, with a body that's built by calling `body_fn`.
template<class R, class... P, class F>
style
set(recipe<R(P...)> const& r,
    F&& body_fn,
    std::source_location const& where = std::source_location::current())
{
    expr const body
        = recipe<R(P...)>::build(body_fn, std::index_sequence_for<P...>{});
    return set(static_cast<symbol_base const&>(r), body, where);
}

// Go back to the theme's definitions of everything in the group `group` (e.g.,
// "button"), whatever has been overridden in between. They're evaluated where
// they're used, as any definition is.
style
reset(
    char const* group,
    std::source_location const& where = std::source_location::current());

struct named_style : symbol_base
{
    named_style(char const* name, style definition);
};

// Stand for everything that `c` does, as it's defined where the style is
// entered.
style
apply(
    named_style const& c,
    std::source_location const& where = std::source_location::current());

// Let popups keep the values that `s` sets.
style
carry(style s);

// SCOPES

struct scope;

// where a definition is: an item in a scope's style, or the default (if
// `where` is null)
struct def_site
{
    scope* where = nullptr;
    int pos = -1;
};

inline bool
operator==(def_site a, def_site b)
{
    return a.where == b.where && a.pos == b.pos;
}

// what a kept result is the result of
struct memo_key
{
    symbol_base const* what = nullptr;
    part p = part::whole;
    // the values of the arguments, for a recipe
    std::uint8_t nargs = 0;
    value const* args = nullptr;
    std::uint64_t hash = 0;
};

// a result, kept in the innermost scope that it depends on
struct memo_entry
{
    memo_key key;
    // what was read to compute it
    symbol_mask deps;
    // the states that it read, and their values at the time
    std::uint32_t states_read = 0;
    std::uint32_t state_values = 0;
    // the next entry in the same bucket (or -1)
    std::int32_t next = -1;
    value v;
};

// `memo_table` is a hash table of results. (It can have several for one key,
// which differ in what they read.)
struct memo_table
{
    std::vector<memo_entry> entries;
    // the first entry in each bucket (or -1) - The size is a power of two.
    std::vector<std::int32_t> buckets;
    // the arguments that the keys refer to
    std::vector<std::unique_ptr<value[]>> args;

    std::int32_t
    first(std::uint64_t hash) const
    {
        return buckets.empty() ? -1 : buckets[hash & (buckets.size() - 1)];
    }
    void
    add(memo_entry e);
};

// a field of a component's style, resolved for one outcome of its states
//
// For a field that's a color, `fill` holds it, and for one that's a number,
// `number` does.
struct look
{
    // the states that the field read, and their values
    std::uint32_t states_read = 0;
    std::uint32_t state_values = 0;

    // `fill` is the average of a gradient.
    color fill, fill_start, fill_end, text, border;
    double border_width = 0;
    double angle = 0;
    double number = 0;
    bool gradient = false;

    // the colors that are drawn, converted ahead of time
    rgb8 fill_start_rgb{}, fill_end_rgb{}, text_rgb{}, border_rgb{};
};

// what the fast evaluator keeps for a theme (see fast.cpp)
struct fast_store;
struct fast_slot;
struct fast_store_deleter
{
    void
    operator()(fast_store* s) const;
};

struct scope
{
    scope* parent = nullptr;
    scope* base = nullptr;
    // the theme's scope, which is the outermost one
    scope* root = nullptr;
    // the window's scope, which is the one just inside of it (only for the
    // theme's scope)
    scope* window = nullptr;
    int depth = 0;
    // the symbols that this scope defines, along with `base_bit` if it's a
    // base scope
    symbol_mask defines;
    std::string label;
    std::vector<style_item> items;
    // the symbol of each item
    std::vector<symbol_base const*> item_symbols;
    memo_table memo;
    std::vector<std::unique_ptr<scope>> children;
    // the hash of each child's style
    std::vector<std::size_t> child_hashes;
    // the scopes of the named styles that have been entered here
    std::vector<std::pair<named_style const*, scope*>> entered;
    // the styles that apply named ones and that have been entered here
    struct applied_entry
    {
        std::size_t hash;
        bool is_base;
        std::vector<style_item> items;
        scope* result;
    };
    std::vector<applied_entry> applied;
    // the scopes for the contents of components whose own scope is this one
    struct contents_entry
    {
        named_style const* definition;
        scope const* surrounding;
        // the states that it depends on, and which of them were on
        std::uint32_t states_read;
        std::uint32_t state_values;
        scope* result;
    };
    std::vector<contents_entry> contents;
    // Is this a base scope?
    bool is_base = false;
    // the scopes for `dark(x)` and `light(x)`
    scope* forced[2] = {nullptr, nullptr};
    // the looks that have been resolved here, for each field (by the ID of
    // its symbol) - They're resolved as they're needed, so most fields only
    // have the one for the resting state.
    std::vector<std::vector<std::unique_ptr<look>>> looks;
    // resolved component styles, by the address of their declaration
    std::unordered_map<void const*, std::shared_ptr<void>> components;

    // the rest is for the fast evaluator

    // everything that it keeps (only for the theme's scope)
    std::unique_ptr<fast_store, fast_store_deleter> fast;
    // a number that identifies this scope
    std::uint32_t serial = 0;
    // the symbols that have results that are kept here, and how many there are
    symbol_mask has_results;
    std::uint32_t result_count = 0;
    // what's been found here for each symbol (by its ID)
    fast_slot* slots = nullptr;
    std::uint32_t slot_count = 0;
};

// Return the definition of `s` that `sc` sees.
def_site
lookup(symbol_base const* s, scope const* sc);

// Return the node that `d` defines `s` as.
node const*
definition(symbol_base const* s, def_site d);

// Return the definition that the one at `d` replaced.
def_site
previous_site(symbol_base const* s, def_site d);

// Return the scope inside of `cur` where the mode is forced to be dark or
// light.
scope*
forced_scope(scope* cur, int is_dark);

// Enter `s` inside `parent`. Scopes are interned, so entering the same style
// in the same place gives the same scope.
scope*
enter(scope* parent, style const& s, char const* label = "inline");
scope*
enter(scope* parent, named_style const& c);

// Enter the scope for the contents of a component that's in `surrounding`.
// `own` is the component's own scope, and `definition` is the named style that
// says what its contents get.
//
// The colors and numbers in `definition` are worked out in the component's own
// scope, in its current states, and set as constants. Anything else in it
// (e.g., a look) is set as it is. If the color for `surface` is transparent,
// it's composited over the surrounding one.
scope*
enter_contents(
    scope* surrounding,
    scope* own,
    named_style const& definition,
    std::uint32_t states,
    symbol_base const& surface);

// Enter the scope that a popup starts from when it's declared in `declared`.
// That's the base scope of `declared`, with the values that were marked with
// `carry` in between.
scope*
enter_popup_base(scope* declared);

// Return the window's scope for the theme that was made with `key`, or null if
// it isn't in the store.
scope*
find_root(std::string const& key);

// Make the scope for a theme, given as a list of styles (later ones win), and
// enter `window` inside of it. Return the latter.
scope*
make_root(
    std::vector<style> const& theme,
    style const& window,
    std::string const& key);

// Forget every scope.
void
clear_store();

int
count_scopes();

// Return how many results the fast evaluator keeps in `s`.
std::size_t
count_results_in(scope const* s);

// RESOLUTION

struct style_error : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

struct stats
{
    // values that were computed (misses)
    std::uint64_t computed = 0;
    // values that were found already computed
    std::uint64_t reused = 0;
    // operations that were run
    std::uint64_t ops = 0;
    // scopes that were made
    std::uint64_t scopes = 0;
    // times that the fast evaluator gave up, so that the reference was asked
    std::uint64_t fallbacks = 0;
    // looks that were resolved, the time that it took, in seconds, and the
    // slowest one (only while `time_looks` is on)
    std::uint64_t looks = 0;
    double look_seconds = 0;
    double slowest_look = 0;
    symbol_base const* slowest_field = nullptr;
    // Should looks be timed? Should operations? (Reading the clock costs about
    // as much as a cheap operation, so these are off unless the times are
    // wanted.)
    bool time_looks = false;
    bool time_ops = false;
    // how many times each operation was run and the time it took, in seconds
    // (only while `time_ops` is on)
    std::uint64_t op_count[op_limit] = {};
    double op_seconds[op_limit] = {};
};

// Return the name of `o`.
char const*
op_name(op o);

inline stats&
counters()
{
    extern stats the_counters;
    return the_counters;
}

// Should everything be resolved by the evaluator in model.cpp? It's slower
// than the one in fast.cpp, but it does exactly what the design says, so it's
// the reference for what the results should be.
extern bool use_reference;

value
evaluate(expr e, part p, scope* s, std::uint32_t states = 0);

// Return what `field` looks like in `s` in the given states. It's resolved the
// first time that it's needed, and it's shared by all of the states that make
// no difference to it.
look const&
pick(scope* s, symbol_base const& field, std::uint32_t states = 0);

// Evaluate part `p` of `e` in each of `count` combinations of states. This is
// cheaper than evaluating them separately, since a result is reused for the
// combinations that only differ in states that it didn't read.
void
evaluate_states(
    expr e,
    part p,
    scope* s,
    std::uint32_t const* states,
    int count,
    value* results);

color
eval_color(expr e, scope* s, std::uint32_t states = 0);

double
eval_number(expr e, scope* s, std::uint32_t states = 0);

color
eval_part(expr e, part p, scope* s, std::uint32_t states = 0);

// TRACING

// something that can be traced: the value of a symbol somewhere, or the result
// of a call to a recipe
struct question
{
    symbol_base const* sym = nullptr;
    part p = part::whole;
    // the arguments, if it's a call
    std::vector<value> args;
    // the arguments as they were written, for showing the recipe's formula in
    // terms of them - An argument is null here if it's neither a symbol nor a
    // constant. It's shown as its value then.
    std::vector<node const*> written;
    scope* where = nullptr;
    std::uint32_t states = 0;
    // the definition to use, if it isn't the one that `where` sees - This is
    // how `previous` is traced.
    def_site def;
    bool has_def = false;
};

// where a definition is
struct definition_site
{
    // the label of the scope that it's in, or "Alia" if it's the default
    std::string scope;
    // the source line that it was written on (or 0 if it wasn't written as
    // code, like the colors of a component's contents)
    std::string file;
    int line = 0;
};

// `trace_line` is a piece of a formula, with what it gives. A formula that
// uses `|` has a line for the value that it starts from and a line for each
// thing that the value goes through.
struct trace_line
{
    // what's written there (e.g., `primary` or `contrast(surface, 3)`) - A
    // recipe's parameters are replaced by what it was called with.
    std::string text;
    // the value, as of this line
    value v;
    // Does this follow `|`?
    bool is_stage = false;
    // Is this left out of the result (because a condition didn't hold, or
    // because what it gives was replaced)? If so, it has no value.
    bool is_unused = false;
    // Is the value the same as it was before this?
    bool is_unchanged = false;
    // what it was worked out from, if that's written in the formula itself
    std::vector<trace_line> parts;
    // Is this the answer to another question (the value of a symbol, or the
    // result of a call)? If so, `next` is that question.
    bool has_next = false;
    question next;
    // the recipe's formula, if this is a call that can't be asked about
    // separately (because its arguments are paints)
    std::vector<trace_line> inlined;
    definition_site inlined_site;
};

// a definition, as text
struct shown_definition
{
    definition_site site;
    std::string formula;
};

// how the answer to a question was worked out
struct trace
{
    value v;
    // where the definition that won is
    definition_site site;
    // its formula - The last line that's used has the answer.
    std::vector<trace_line> lines;
    // the definitions that were replaced, starting with the closest
    std::vector<shown_definition> replaced;
    // the states that the answer depends on
    std::uint32_t states_read = 0;
};

// Work out how the answer to `q` comes about. This only goes one formula deep.
// The questions in its lines can be explained in turn.
//
// If `q` is about one part of a paint, so are the lines. They leave out
// whatever only matters to the other parts.
trace
explain(question const& q);

// Return the parts of `field` that are worth tracing in the given states.
std::vector<question>
questions_about(
    symbol_base const& field, scope* where, std::uint32_t states = 0);

// Return the text for `q` (e.g., `button.paint.fill`).
std::string
show(question const& q);

// Return `v` as text.
std::string
show(value const& v);

// Return the labels of the scopes that `s` is inside of, outermost first.
std::vector<std::string>
scope_path(scope const* s);

// Return the formula `n` as it would be written.
std::string
show(node const* n);

} // namespace sm
