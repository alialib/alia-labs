# Style model

This is a prototype of Alia's new style system, where styles are formulas that
refer to each other by name. It tests whether the design is pleasant to write in
C++, whether it handles the hard cases and whether it's fast enough.

The design is in `docs/design/style_model.md` in Alia's repo. The core's version
is being built now, and this lab is used to check it.

| Target                    | What it is                                       |
| ------------------------- | ------------------------------------------------ |
| `alia_style_model_lab`    | a sample UI that's drawn with the prototype      |
| `alia_style_model_check`  | a command-line program with the tests and timing |
| `alia_style_model_timing` | a web page that measures the speed on any device |

`draft_abi.h` is an early draft of the C ABI. The core's own headers have
replaced part of it, and some of the names here are out of date.

## Findings

These are under "Prototypes" in the design document. In short, the design held
up on the hard cases, and it's fast enough on an old phone.
