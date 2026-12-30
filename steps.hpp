#pragma once

// Conversion between the lab's formulas and the static form in the draft of
// the C ABI (see draft_abi.h). The point is to find out whether that form can
// hold everything that the lab's formulas say.

#include "draft_abi.h"
#include "model.hpp"

namespace sm {

// Return the steps for `n`.
std::vector<alia_style_step>
to_steps(node const* n);

// Return the formula that `steps` describes.
node const*
from_steps(std::vector<alia_style_step> const& steps);

// Replace every formula in `s` with one that's been through its steps.
style
through_steps(style const& s);

// Do the same for the default definition of every symbol.
void
put_defaults_through_steps();

// Print how large the default formulas are as steps, and how long it takes to
// recognize an inline style by its content.
void
measure_steps();

} // namespace sm
