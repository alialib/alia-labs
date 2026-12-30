# Surfaces

This lab tests whether one source file can produce a UI that mixes native
elements with ones that Alia draws itself.

On the desktop, it runs in a window that's drawn on the GPU. On the web, most of
it is made of DOM elements, and one card is an embedded GPU surface (a canvas).
Its text and icons use the shell's stock fonts, so they should look the same on
both kinds of surface.

The target is `alia_surfaces_lab`.

## Findings

- It works on both, from the same source.
- On the web, the sliders inside the embedded GPU surface are much narrower than
  their rows. This isn't fixed yet. (It's in Alia's roadmap.)
