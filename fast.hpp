#pragma once

// A faster evaluator for the style model lab. It gives the same answers as the
// one in model.cpp, which stays as the reference for it (and which does all of
// the explaining). What's different is only how the work is done:
//
// - Formulas are arrays of steps that are 16 bytes each, as they would be in
//   the C ABI. They're evaluated as they are, and only where they're needed.
// - Everything that's kept for a theme is in one arena with one hash table.
// - The parts of a paint are worked out together.
// - Results that are trivial to work out again aren't kept.
//
// Anything that goes wrong in here throws `fast_failure`, and the caller asks
// the reference instead, which either knows the answer or has a better error.

#include "model.hpp"

namespace sm {

struct fast_failure
{
};

// Evaluate part `p` of `e`, as `evaluate` does, and add the states that it
// read to `states_read`.
value
fast_evaluate(
    expr e,
    part p,
    scope* s,
    std::uint32_t states,
    std::uint32_t& states_read);

// Evaluate `def`, which defines `sym` (a color or a number) at `site`, as if
// it was written for `group`.
value
fast_evaluate_definition(
    node const* def,
    symbol_base const* sym,
    def_site site,
    std::uint32_t group,
    scope* s,
    std::uint32_t states,
    std::uint32_t& states_read);

// Do what `pick` does.
look const&
fast_pick(scope* s, symbol_base const& field, std::uint32_t states);

} // namespace sm
