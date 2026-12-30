#ifndef ALIA_LABS_STYLE_MODEL_DRAFT_ABI_H
#define ALIA_LABS_STYLE_MODEL_DRAFT_ABI_H

// A draft of the style system's C ABI (see "The C ABI" in
// docs/design/style_model.md). None of the functions are implemented. This is
// here so that the draft compiles, so that declarations can be tried out by
// hand (see draft_example.c), and so that the lab's formulas can be put into
// this form and back (see steps.cpp).

#include <alia/abi/base/color.h>
#include <alia/abi/base/ids.h>
#include <alia/abi/base/introspection.h>
#include <alia/abi/kernel/substrate.h>
#include <alia/abi/kernel/timing.h>
#include <alia/abi/prelude.h>

ALIA_EXTERN_C_BEGIN

typedef struct alia_ui_context alia_ui_context;
typedef struct alia_ui_system alia_ui_system;

typedef struct alia_style_symbol alia_style_symbol;
typedef struct alia_style_group alia_style_group;
typedef struct alia_style alia_style;
typedef struct alia_style_scope alia_style_scope;

// VALUES

typedef uint8_t alia_style_type;

enum
{
    ALIA_STYLE_NUMBER,
    ALIA_STYLE_COLOR,
    // everything that's needed to draw a box and what's on it - A paint is
    // never a value by itself. Only its parts are.
    ALIA_STYLE_PAINT,
    // a list of definitions - A symbol of this type is a
    // named style.
    ALIA_STYLE_NAMED
};

// the part of a paint that's asked for (or `WHOLE` for a number or a color)
typedef uint8_t alia_style_part;

enum
{
    ALIA_STYLE_WHOLE,
    // the color that represents the fill (the average of a gradient)
    ALIA_STYLE_FILL,
    ALIA_STYLE_FILL_START,
    ALIA_STYLE_FILL_END,
    ALIA_STYLE_BORDER,
    ALIA_STYLE_BORDER_WIDTH,
    ALIA_STYLE_TEXT,
    ALIA_STYLE_ANGLE,
    ALIA_STYLE_GRADIENT
};

// a number or a color
typedef struct alia_style_value
{
    // whether it's a number or a color (as an `alia_style_type`)
    uint32_t type;
    // the number, or the opacity of the color
    float number;
    alia_oklab color;
} alia_style_value;

// STATES

// a combination of states - The low 16 bits are Alia's, and the rest belong to
// the component (see `alia_style_group`).
typedef uint32_t alia_style_states;

enum
{
    ALIA_STYLE_HOVERED = 1u << 0,
    ALIA_STYLE_PRESSED = 1u << 1,
    ALIA_STYLE_FOCUSED = 1u << 2,
    ALIA_STYLE_DISABLED = 1u << 3,
    ALIA_STYLE_SELECTED = 1u << 4,
    ALIA_STYLE_ERROR = 1u << 5,
    // It has the focus, and the focus should be shown (because the keyboard
    // was used last).
    ALIA_STYLE_FOCUS_VISIBLE = 1u << 6,
    ALIA_STYLE_DRAGGED = 1u << 7,
    // the first of the component's own states - These only count in the
    // formulas of the component's own group. Everywhere else, they're off.
    ALIA_STYLE_OWN_STATE = 1u << 16
};

// FORMULAS
//
// A formula is a tree that's written in postfix order, so each step comes
// right after its operands. Since each step says how many operands it has, the
// tree can always be recovered.

// clang-format off
#define ALIA_STYLE_OPS(X)                                                     \
    X(NUMBER, "a constant number")                                            \
    X(COLOR, "a constant color")                                              \
    X(SYMBOL, "the value of a symbol")                                        \
    X(CALL, "a call to a recipe, whose operands are the arguments")           \
    X(PARAMETER, "a parameter of the recipe that this defines")               \
    X(PREVIOUS, "the definition that this one replaces")                      \
    X(WORKING, "what a `WHEN` is applied to, inside of its third operand")    \
    X(STATE, "1 if the component is in a state, and 0 if not")                \
    X(PART, "a part of a paint")                                              \
    X(WHEN, "(a, c, b): b if c holds, and a if not")                          \
    X(OUTER, "its operand, in the surrounding scope")                         \
    X(BASE, "its operand, in the base scope")                                 \
    X(THEME, "its operand, in the outermost scope")                           \
    X(DARK, "its operand, with the mode forced to dark")                      \
    X(LIGHT, "its operand, with the mode forced to light")                    \
    X(PAINT, "(fill) or (fill, text)")                                     \
    X(WITH_BORDER, "(paint, color)")                                          \
    X(WITH_BORDER_WIDTH, "(paint, width)")                                    \
    X(WITH_GRADIENT, "(paint, end, angle)")                                   \
    X(WITH_TEXT, "(paint, color)")                                         \
    X(ADD, "(a, b)")                                                          \
    X(SUBTRACT, "(a, b)")                                                     \
    X(MULTIPLY, "(a, b)")                                                     \
    X(DIVIDE, "(a, b)")                                                       \
    X(POWER, "(a, b)")                                                        \
    X(MIN, "(a, b)")                                                          \
    X(MAX, "(a, b)")                                                          \
    X(MIX, "(a, b, t)")                                                       \
    X(TINT, "(surface, accent, t)")                                           \
    X(OKLCH, "(lightness, chroma, hue)")                                      \
    X(CHROMA, "(color)")                                                      \
    X(HUE, "(color)")                                                         \
    X(LIGHTNESS, "(color)")                                                   \
    X(ON, "(color)")                                                          \
    X(LIGHTEN, "(color, amount)")                                             \
    X(DARKEN, "(color, amount)")                                              \
    X(SET_LIGHTNESS, "(color, lightness)")                                    \
    X(SHIFT, "(color, from, to, t)")                                          \
    X(CONTRAST, "(color, against, ratio)")                                    \
    X(AWAY, "(color, from, amount)")                                          \
    X(SEPARATE, "(color, from, distance)")                                    \
    X(ALPHA, "(color, opacity)")                                              \
    X(SCALE_CHROMA, "(color, factor)")
// clang-format on

typedef uint8_t alia_style_op;

enum
{
#define ALIA_STYLE_OP_X(NAME, description) ALIA_STYLE_OP_##NAME,
    ALIA_STYLE_OPS(ALIA_STYLE_OP_X)
#undef ALIA_STYLE_OP_X
        ALIA_STYLE_OP_COUNT
};

enum
{
    // The first operand was written before this, as in `c | lighten(0.1)`.
    // This is only for showing the formula the way that it was written.
    ALIA_STYLE_STEP_PIPED = 1u << 0
};

// `alia_style_step` is one step of a formula. Steps have no padding, and the
// fields that a step doesn't use are zero, so formulas can be compared byte
// for byte.
typedef struct alia_style_step
{
    alia_style_op op;
    // ALIA_STYLE_STEP_* flags
    uint8_t flags;
    // number of operands
    uint8_t operand_count;
    // the part that a `PART` reads
    alia_style_part part;
    union
    {
        // the value of a `NUMBER`
        float number;
        // the value of a `COLOR`
        alia_srgba8 color;
        // the state that a `STATE` tests
        alia_style_states state;
        // which parameter a `PARAMETER` is
        uint32_t index;
    } value;
    // what a `SYMBOL` or a `CALL` refers to
    alia_style_symbol const* symbol;
} alia_style_step;

// DEFINITIONS

typedef uint32_t alia_style_definition_kind;

enum
{
    // no definition (e.g., of a named style that's only there to be redefined)
    ALIA_STYLE_UNDEFINED,
    ALIA_STYLE_FORMULA,
    // a constant that's only known at run time
    ALIA_STYLE_CONSTANT,
    // a list of definitions, for a named style
    ALIA_STYLE_NESTED,
    // the definition that the theme has, whatever has replaced it since - Only
    // an item of a style can have this.
    ALIA_STYLE_RESET,
    // everything that the item's symbol, which is a named style, does where
    // the style is entered - Only an item of a style can have this.
    ALIA_STYLE_APPLY
};

typedef struct alia_style_definition
{
    alia_style_definition_kind kind;
    // number of steps, for a formula
    uint32_t step_count;
    union
    {
        alia_style_step const* steps;
        alia_style const* style;
    } data;
    alia_style_value constant;
} alia_style_definition;

enum
{
    // Popups that are declared inside of the style's scope keep the value that
    // this gives its symbol, which has to be a number or a color.
    ALIA_STYLE_ITEM_IS_CARRIED = 1u << 0
};

// an item of a style
typedef struct alia_style_item
{
    // the symbol that's redefined, or the named style that's applied
    alia_style_symbol const* symbol;
    // If there's no symbol, the item stands for everything in this group, and
    // its definition has to be a `RESET`. If this is null as well, it stands
    // for the previous definition of the named style that this defines.
    alia_style_group const* group;
    alia_style_definition definition;
    // ALIA_STYLE_ITEM_* flags
    uint32_t flags;
    // where this was written - This isn't compared.
    alia_substrate_site site;
} alia_style_item;

enum
{
    // Applying this makes a base scope.
    ALIA_STYLE_IS_BASE = 1u << 0
};

struct alia_style
{
    alia_style_item const* items;
    uint32_t item_count;
    // ALIA_STYLE_IS_* flags
    uint32_t flags;
};

// SYMBOLS

#define ALIA_STYLE_MAX_PARAMETERS 4

// Declarations are static. The core keeps pointers to groups, symbols and the
// formulas of their defaults, so a library that declares any has to stay
// loaded for as long as there's a UI.

// `alia_style_group` is a static declaration of the symbols that belong
// together. A component's declaration is the group of its fields, its variants
// and its own states.
struct alia_style_group
{
    alia_module const* module;
    // what comes before the dot in the names of its symbols
    char const* name;
    alia_style_symbol const* const* symbols;
    uint32_t symbol_count;
    // the named style that says what the component's contents get, or null if
    // it has no contents - Its numbers and colors are worked out in the
    // component's own scope, in its current states, and set as constants.
    // Anything else in it is set as it is.
    alia_style_symbol const* contents;
    uint32_t state_count;
    // the component's own states, starting with `ALIA_STYLE_OWN_STATE`
    char const* const* state_names;
};

// where the core keeps a symbol's index - This has to be zero-initialized, and
// only the core writes to it.
typedef struct alia_style_symbol_slot
{
    uint32_t index;
} alia_style_symbol_slot;

enum
{
    // This number affects the layout (see `alia_style_blend`).
    ALIA_STYLE_SYMBOL_AFFECTS_LAYOUT = 1u << 0
};

// `alia_style_symbol` is a static declaration of a value, a recipe or a
// named style.
struct alia_style_symbol
{
    alia_style_symbol_slot* slot;
    alia_style_group const* group;
    // the name within the group, or null for the symbol that's named after it
    char const* name;
    alia_style_type type;
    // ALIA_STYLE_SYMBOL_* flags
    uint8_t flags;
    // This isn't 0 if the symbol is a recipe.
    uint8_t parameter_count;
    alia_style_type parameter_types[ALIA_STYLE_MAX_PARAMETERS];
    // the default definition
    alia_style_definition definition;
    alia_substrate_site site;
};

// PLACES

#define ALIA_STYLE_MAX_PLACE_SCOPES 4

// `alia_style_place` is where a style is asked for: a scope, or a mix of them
// while something around it is fading. It's only valid for the pass that it
// came from, since the weights change on each frame.
typedef struct alia_style_place
{
    alia_style_scope const* scopes[ALIA_STYLE_MAX_PLACE_SCOPES];
    float weights[ALIA_STYLE_MAX_PLACE_SCOPES];
    uint32_t count;
} alia_style_place;

// Return the current place.
alia_style_place const*
alia_style_current(alia_ui_context* ctx);

// `alia_style_place_id` identifies everything that a style can depend on at a
// place: which scopes it's a mix of, but not their weights. It's what a
// memoized component compares. Scopes' numbers are never reused, and the ones
// that aren't needed are 0, so these can be compared byte for byte.
typedef struct alia_style_place_id
{
    uint64_t scopes[ALIA_STYLE_MAX_PLACE_SCOPES];
} alia_style_place_id;

// Return the ID of the current place.
alia_style_place_id
alia_style_current_id(alia_ui_context* ctx);

// Whichever scope is entered, plain text is always in the color that `text`
// has at the current place.
//
// Entering a scope takes two calls, as a style override does now:
// `alia_style_scope_use` gets a record from the substrate, and one of the
// pushes uses it. Only the former has to happen at a consistent point in the
// UI's data graph, so a push (along with its pop) can be conditional.

// what a place in the UI remembers about the scope that it entered: a copy of
// the style, the scope around it, and a reference to the scope itself
typedef struct alia_style_scope_record alia_style_scope_record;

// Get the record for a scope from the substrate.
alia_style_scope_record*
alia_style_scope_use(alia_ui_context* ctx);

// Apply `style` to what's emitted until the matching `alia_style_pop`. On a
// refresh, this compares the content of `style` with the record's copy, so it
// can be a temporary. Other passes don't look at it, so it can be null.
//
// If `key` isn't null, it's compared instead, so it has to change whenever the
// style does. This is for styles that take some work to make. (Development
// builds also check that the style hasn't changed without it.)
void
alia_style_push(
    alia_ui_context* ctx,
    alia_style_scope_record* record,
    alia_style const* style,
    alia_id_view key);

// Apply `named`.
void
alia_style_push_named(
    alia_ui_context* ctx,
    alia_style_scope_record* record,
    alia_style_symbol const* named);

// Apply `named` to what's in a popup that's declared here. It starts from
// the base scope, along with the values that were set since then by items that
// are carried.
void
alia_style_push_popup(
    alia_ui_context* ctx,
    alia_style_scope_record* record,
    alia_style_symbol const* named);

void
alia_style_pop(alia_ui_context* ctx);

// Replace the theme. Later styles take precedence. This is called between
// passes.
//
// The styles and their items are copied, but not what they point to (formulas,
// nested styles and symbols). Those have to live until the theme is replaced,
// and they're usually static.
//
// The outermost scope is the theme's, and the one just inside of it is the
// window's. The latter is a base scope that fixes the theme's `surface` and
// `text`, so that redefining what they're derived from (e.g., `primary`) in a
// part of the UI doesn't change what that part is on.
void
alia_ui_set_theme(
    alia_ui_system* ui, alia_style const* styles, uint32_t style_count);

// COMPONENTS

// what blends while a component fades between two states - Whatever doesn't
// jumps when the fade starts.
typedef uint32_t alia_style_blend;

enum
{
    ALIA_STYLE_BLEND_NOTHING,
    // everything except for the numbers that affect the layout
    ALIA_STYLE_BLEND_PAINT,
    // This needs a new layout on each frame of the fade.
    ALIA_STYLE_BLEND_ALL
};

// what a caller asks for, for one widget - Widgets take a pointer to this, and
// null means nothing in particular.
typedef struct alia_style_own
{
    // an override that only applies to the widget's own fields - To ask for
    // one of the component's variants, apply it in here.
    alia_style const* style;
    // a key for the style, or null to compare its content (see
    // `alia_style_push`)
    alia_id_view key;
} alia_style_own;

// what the substrate keeps for one component: references to the scopes that
// its own fields and its contents are in, and its states while they fade
typedef struct alia_style_instance alia_style_instance;

// Get the instance for a component from the substrate. This has to happen at a
// consistent point in the UI's data graph.
alia_style_instance*
alia_style_use(alia_ui_context* ctx);

// Update `instance` for what its caller asks for (which can be null) and for
// the component's current states. This is called on every pass, before
// anything is picked.
//
// On a refresh, this finds the scopes for the component's own fields and for
// its contents. If `states` changes on another pass, what happens depends on
// the component's `contents`. If they get the same in both states, the
// component changes right away. Otherwise, this asks for a refresh, and the
// component stays in its old states until then.
void
alia_style_update(
    alia_ui_context* ctx,
    alia_style_instance* instance,
    alia_style_group const* component,
    alia_style_own const* own,
    alia_style_states states,
    alia_nanosecond_count duration,
    alia_style_blend blend);

// what a paint looks like, ready to be drawn
typedef struct alia_style_look
{
    alia_srgba8 fill_start;
    alia_srgba8 fill_end;
    alia_srgba8 text;
    alia_srgba8 border;
    float border_width;
    float angle;
    bool is_gradient;
} alia_style_look;

// Return what `field` looks like now, including any fade that's going on. The
// first component to need an outcome resolves it.
alia_style_look
alia_style_pick(
    alia_ui_context* ctx,
    alia_style_instance const* instance,
    alia_style_symbol const* field);

alia_srgba8
alia_style_pick_color(
    alia_ui_context* ctx,
    alia_style_instance const* instance,
    alia_style_symbol const* field);

// (See `alia_style_blend` for what this is during a fade.)
float
alia_style_pick_number(
    alia_ui_context* ctx,
    alia_style_instance const* instance,
    alia_style_symbol const* field);

// Return what `field` looks like in `states`, whatever state the component is
// in. This is for components with parts that have states of their own.
alia_style_look
alia_style_pick_in_states(
    alia_ui_context* ctx,
    alia_style_instance const* instance,
    alia_style_symbol const* field,
    alia_style_states states);

// Return the look that a recipe gives for `arguments` in the current place.
// This is for colors that come from data. The result isn't kept, since there's
// no limit to how many colors there could be. A caller that needs it on every
// frame can keep it along with `alia_style_current_id`.
alia_style_look
alia_style_call(
    alia_ui_context* ctx,
    alia_style_symbol const* recipe,
    alia_style_value const* arguments,
    uint32_t argument_count,
    alia_style_states states);

// Enter the scope for a component's contents: the current one, with what the
// component's `contents` gives them at this point in the fade.
void
alia_style_push_contents(alia_ui_context* ctx, alia_style_instance* instance);

// TOOLS

// Return the symbol with the given name (e.g., "button.paint"), or null if
// there isn't one in any group that's been used. This is for theme files and
// other tools.
alia_style_symbol const*
alia_style_find_symbol(char const* name, size_t length);

// where a definition is: an item in a scope's style, or the default (if
// `scope` is null)
typedef struct alia_style_definition_site
{
    alia_style_scope const* scope;
    uint32_t item;
} alia_style_definition_site;

// the scope around `scope`, or null if it's the outermost one
alia_style_scope const*
alia_style_scope_parent(alia_style_scope const* scope);

// the named style that `scope` was entered for, or null if it was an inline
// one
alia_style_symbol const*
alia_style_scope_name(alia_style_scope const* scope);

// the style that `scope` was entered with
alia_style const*
alia_style_scope_style(alia_style_scope const* scope);

// Return the definition of `symbol` that `scope` sees.
alia_style_definition_site
alia_style_find(
    alia_style_scope const* scope, alia_style_symbol const* symbol);

// Return the definition that the one at `site` replaced. Return false if it's
// the default.
bool
alia_style_find_previous(
    alia_style_symbol const* symbol,
    alia_style_definition_site site,
    alia_style_definition_site* previous);

typedef struct alia_style_frame alia_style_frame;

// an argument that a recipe was called with - If it's a paint, this is the
// formula for it, along with what that's evaluated with.
typedef struct alia_style_argument
{
    alia_style_value value;
    // null if the argument is the value
    alia_style_step const* steps;
    uint32_t step_count;
    alia_style_frame const* frame;
} alia_style_argument;

// what a formula is evaluated with
struct alia_style_frame
{
    alia_style_scope* scope;
    alia_style_states states;
    // the definition that it's from, for `OUTER` and `PREVIOUS`
    alia_style_symbol const* symbol;
    alia_style_definition_site site;
    // the arguments, if that's a recipe
    alia_style_argument const* arguments;
    uint32_t argument_count;
};

// Evaluate a formula, or any part of one that's a formula itself (a step with
// its operands). Return false if it has an error.
bool
alia_style_evaluate(
    alia_style_frame const* frame,
    alia_style_step const* steps,
    uint32_t step_count,
    alia_style_part part,
    alia_style_value* value);

// WRITING FORMULAS IN C
//
// Each of these expands to the steps for its operands and then its own.

// clang-format off
#define ALIA_STYLE_N(x)                                                       \
    {.op = ALIA_STYLE_OP_NUMBER, .value = {.number = (x)}}
#define ALIA_STYLE_RGB(r_, g_, b_)                                            \
    {.op = ALIA_STYLE_OP_COLOR, .value = {.color = {(r_), (g_), (b_), 255}}}
#define ALIA_STYLE_S(name)                                                    \
    {.op = ALIA_STYLE_OP_SYMBOL, .symbol = &(name)}
#define ALIA_STYLE_P(i)                                                       \
    {.op = ALIA_STYLE_OP_PARAMETER, .value = {.index = (i)}}
#define ALIA_STYLE_IN_STATE(bit)                                              \
    {.op = ALIA_STYLE_OP_STATE, .value = {.state = (bit)}}
#define ALIA_STYLE_IT                                                         \
    {.op = ALIA_STYLE_OP_WORKING}
#define ALIA_STYLE_PART_OF(name)                                              \
    {.op = ALIA_STYLE_OP_PART, .operand_count = 1, .part = ALIA_STYLE_##name}
#define ALIA_STYLE_DO_1(name, a)                                              \
    a, {.op = ALIA_STYLE_OP_##name, .operand_count = 1}
#define ALIA_STYLE_DO_2(name, a, b)                                           \
    a, b, {.op = ALIA_STYLE_OP_##name, .operand_count = 2}
#define ALIA_STYLE_DO_3(name, a, b, c)                                        \
    a, b, c, {.op = ALIA_STYLE_OP_##name, .operand_count = 3}
#define ALIA_STYLE_CALL_1(name, a)                                            \
    a, {.op = ALIA_STYLE_OP_CALL, .operand_count = 1, .symbol = &(name)}
// clang-format on

#define ALIA_STYLE_FORMULA_OF(steps_)                                         \
    {                                                                         \
        .kind = ALIA_STYLE_FORMULA,                                           \
        .step_count = (uint32_t) (sizeof(steps_) / sizeof((steps_)[0])),      \
        .data                                                                 \
            = {.steps = (steps_) }                                            \
    }

ALIA_EXTERN_C_END

#endif
