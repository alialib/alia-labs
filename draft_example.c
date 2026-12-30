// A component, a named style and an override, declared by hand with the draft
// of the C ABI (see draft_abi.h). This is the example in "Components" in
// docs/design/style_model.md. It's compiled as C, to check that the
// declarations can be static data. Only `draw_spot_card` would run.

#include "draft_abi.h"

// what Alia would declare
extern alia_style_symbol const alia_style_surface;
extern alia_style_symbol const alia_style_text;
extern alia_style_symbol const alia_style_primary;
extern alia_style_symbol const alia_style_border;
extern alia_style_symbol const alia_style_border_strong;
extern alia_style_symbol const alia_style_shape_medium;
extern alia_style_symbol const alia_style_interaction;
extern alia_style_symbol const alia_style_soft;

// THE DECLARATIONS

static char const* const spot_card_state_names[] = {"pinned"};
enum
{
    SPOT_CARD_PINNED = ALIA_STYLE_OWN_STATE
};

// (The definition is below, since it lists the symbols.)
static alia_style_group const spot_card_group;

// paint(surface | interaction, text) | with_border(border)
//     | when(selected, soft(primary))
//     | when(pinned, with_border(border.strong))
// clang-format off
static alia_style_step const spot_card_paint_steps[] = {
    ALIA_STYLE_DO_3(WHEN,
        ALIA_STYLE_DO_3(WHEN,
            ALIA_STYLE_DO_2(WITH_BORDER,
                ALIA_STYLE_DO_2(PAINT,
                    ALIA_STYLE_CALL_1(alia_style_interaction,
                        ALIA_STYLE_S(alia_style_surface)),
                    ALIA_STYLE_S(alia_style_text)),
                ALIA_STYLE_S(alia_style_border)),
            ALIA_STYLE_IN_STATE(ALIA_STYLE_SELECTED),
            ALIA_STYLE_CALL_1(alia_style_soft,
                ALIA_STYLE_S(alia_style_primary))),
        ALIA_STYLE_IN_STATE(SPOT_CARD_PINNED),
        ALIA_STYLE_DO_2(WITH_BORDER,
            ALIA_STYLE_IT,
            ALIA_STYLE_S(alia_style_border_strong)))};
// clang-format on
static alia_style_symbol_slot spot_card_paint_slot;
static alia_style_symbol const spot_card_paint = {
    .slot = &spot_card_paint_slot,
    .group = &spot_card_group,
    .name = "paint",
    .type = ALIA_STYLE_PAINT,
    .definition = ALIA_STYLE_FORMULA_OF(spot_card_paint_steps),
};

static alia_style_step const spot_card_radius_steps[]
    = {ALIA_STYLE_S(alia_style_shape_medium)};
static alia_style_symbol_slot spot_card_radius_slot;
static alia_style_symbol const spot_card_radius = {
    .slot = &spot_card_radius_slot,
    .group = &spot_card_group,
    .name = "radius",
    .type = ALIA_STYLE_NUMBER,
    .definition = ALIA_STYLE_FORMULA_OF(spot_card_radius_steps),
};

// set(surface, paint.fill) + set(text, paint.text)
static alia_style_step const spot_card_contents_surface_steps[]
    = {ALIA_STYLE_S(spot_card_paint), ALIA_STYLE_PART_OF(FILL)};
static alia_style_step const spot_card_contents_text_steps[]
    = {ALIA_STYLE_S(spot_card_paint), ALIA_STYLE_PART_OF(TEXT)};
static alia_style_item const spot_card_contents_items[] = {
    {.symbol = &alia_style_surface,
     .definition = ALIA_STYLE_FORMULA_OF(spot_card_contents_surface_steps)},
    {.symbol = &alia_style_text,
     .definition = ALIA_STYLE_FORMULA_OF(spot_card_contents_text_steps)},
};
static alia_style const spot_card_contents_style
    = {.items = spot_card_contents_items, .item_count = 2};
static alia_style_symbol_slot spot_card_contents_slot;
static alia_style_symbol const spot_card_contents = {
    .slot = &spot_card_contents_slot,
    .group = &spot_card_group,
    .name = "contents",
    .type = ALIA_STYLE_NAMED,
    .definition
    = {.kind = ALIA_STYLE_NESTED,
       .data = {.style = &spot_card_contents_style}},
};

static alia_style_symbol const* const spot_card_symbols[]
    = {&spot_card_paint, &spot_card_radius, &spot_card_contents};
static alia_style_group const spot_card_group = {
    .name = "spot_card",
    .symbols = spot_card_symbols,
    .symbol_count = 3,
    .contents = &spot_card_contents,
    .state_names = spot_card_state_names,
    .state_count = 1,
};

// USING IT

typedef void
draw_card_function(
    alia_ui_context* ctx, alia_style_look const* look, float radius);
typedef void
content_function(alia_ui_context* ctx);

void
draw_spot_card(
    alia_ui_context* ctx,
    alia_style_states states,
    alia_style_own const* own,
    draw_card_function* draw,
    content_function* content);

void
draw_spot_card(
    alia_ui_context* ctx,
    alia_style_states states,
    alia_style_own const* own,
    draw_card_function* draw,
    content_function* content)
{
    alia_style_instance* const instance = alia_style_use(ctx);
    alia_style_update(
        ctx,
        instance,
        &spot_card_group,
        own,
        states,
        150000000,
        ALIA_STYLE_BLEND_PAINT);
    alia_style_look const look
        = alia_style_pick(ctx, instance, &spot_card_paint);
    draw(ctx, &look, alia_style_pick_number(ctx, instance, &spot_card_radius));
    alia_style_push_contents(ctx, instance);
    content(ctx);
    alia_style_pop(ctx);
}

// Emit a card whose radius is only known at run time.
void
draw_round_card(
    alia_ui_context* ctx,
    float radius,
    draw_card_function* draw,
    content_function* content);

void
draw_round_card(
    alia_ui_context* ctx,
    float radius,
    draw_card_function* draw,
    content_function* content)
{
    alia_style_item const item = {
        .symbol = &spot_card_radius,
        .definition
        = {.kind = ALIA_STYLE_CONSTANT, .constant = {.number = radius}},
        .site = ALIA_SITE(NULL),
    };
    alia_style const style = {.items = &item, .item_count = 1};
    alia_style_own const own = {.style = &style};
    draw_spot_card(ctx, 0, &own, draw, content);
}

// Emit `content` with the theme's own cards in it, if `is_plain` is set.
void
with_default_cards(
    alia_ui_context* ctx, bool is_plain, content_function* content);

static alia_style_item const default_cards_item = {
    .group = &spot_card_group,
    .definition = {.kind = ALIA_STYLE_RESET},
};
static alia_style const default_cards
    = {.items = &default_cards_item, .item_count = 1};

void
with_default_cards(
    alia_ui_context* ctx, bool is_plain, content_function* content)
{
    alia_style_scope_record* const record = alia_style_scope_use(ctx);
    if (is_plain)
        alia_style_push(ctx, record, &default_cards, alia_id_null());
    content(ctx);
    if (is_plain)
        alia_style_pop(ctx);
}

extern alia_style_symbol const brand_color;
extern alia_style_symbol const spot_card_quiet;

static alia_style_step const brand_steps[] = {ALIA_STYLE_S(brand_color)};

// Emit a quiet card with a radius of its own. (The override applies a variant
// and then adds to it.)
static alia_style_step const quiet_radius_steps[] = {ALIA_STYLE_N(2.f)};
static alia_style_item const quiet_items[] = {
    {.symbol = &spot_card_quiet, .definition = {.kind = ALIA_STYLE_APPLY}},
    {.symbol = &spot_card_radius,
     .definition = ALIA_STYLE_FORMULA_OF(quiet_radius_steps)},
};
static alia_style const quiet_style = {.items = quiet_items, .item_count = 2};

void
draw_quiet_card(
    alia_ui_context* ctx, draw_card_function* draw, content_function* content);

void
draw_quiet_card(
    alia_ui_context* ctx, draw_card_function* draw, content_function* content)
{
    alia_style_own const own = {.style = &quiet_style};
    draw_spot_card(ctx, 0, &own, draw, content);
}

// Emit `content` with the brand's color as the primary one. Popups that are
// declared inside of it keep the color.
static alia_style_item const brand_item = {
    .symbol = &alia_style_primary,
    .definition = ALIA_STYLE_FORMULA_OF(brand_steps),
    .flags = ALIA_STYLE_ITEM_IS_CARRIED,
};
static alia_style const brand_style = {.items = &brand_item, .item_count = 1};

void
with_brand(alia_ui_context* ctx, content_function* content);

void
with_brand(alia_ui_context* ctx, content_function* content)
{
    alia_style_push(
        ctx, alia_style_scope_use(ctx), &brand_style, alia_id_null());
    content(ctx);
    alia_style_pop(ctx);
}
