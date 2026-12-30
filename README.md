# Embedding in a GLFW loop

This lab tests whether Alia can be embedded in a program that has its own window
and main loop. It uses GLFW for the window and Alia's OpenGL renderer.

The target is `alia_glfw_gl_embed`. It's only built where Alia's GLFW and OpenGL
drivers are (so not on the web).

## Findings

- It works, but it still needs internal headers from Alia's `core/src`.
- The plan is to rewrite it as a proper example in Alia's repo. This lab can be
  retired then.
