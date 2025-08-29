# HOWTO: FFI + SDL (test_03)

This file documents the minimal steps and conventions used by the `tests/test_03_sdl_window` example.
The example demonstrates a Brainfuck program that acts as the "main" program and calls three C functions
in the `sdl_helpers` shared library:

- `create_window()` -> long (0/1)
- `set_background(long r,long g,long b)` -> long (0/1)
- `draw_and_poll_events()` -> long (0/1; returns 0 on quit)

Guiding principles for this test
- Only the Brainfuck script (`simple_window.bf`) and the test folder are changed. No core source is altered.
- The BF program performs the full program logic: create the window, initialize RGB values, change color each frame, and call the draw/poll helper.
- Function registration is done on the command line in the `CMakeLists.txt` target for this test. The test target is named `run_sdl_test_03`.

Important notes

1) Function registration order

The test registers functions on the command line using `-f name:params:return`. The interpreter assigns numeric IDs in the order the functions appear in its internal list; in this test we intentionally register in this order:

```
-f draw_and_poll_events:0:1 \
-f set_background:3:1 \
-f create_window:0:1
```

That results in IDs:
- ID 1 = `create_window`
- ID 2 = `set_background`
- ID 3 = `draw_and_poll_events`

(You can confirm registration ordering by running the test; the interpreter prints registration debug messages.)

2) BF FFI tokens used in this test
- `&` pushes the value of the current cell onto the FFI parameter stack.
- `@` calls the function whose numeric ID is stored in the current cell.

Parameter passing: push parameters in reverse (right-most parameter pushed first). For `set_background(r,g,b)` push B, then G, then R.

3) What this test's BF program does
- Call `create_window` once and store the result in a cell.
- Initialize three adjacent cells to R, G, B initial values (yellow start: R=255, G=255, B=0).
- Enter a loop that, each frame:
  - increments the red cell to produce a changing color
  - pushes B, G, R onto the parameter stack with `&`
  - calls `set_background` via `@`
  - calls `draw_and_poll_events` via `@`
  - the `draw_and_poll_events` function returns `0` on SDL_QUIT which causes the BF loop to exit and program to finish

4) Run the example

From the `tests/test_03_sdl_window` folder build and run the CMake custom target:

```bash
cmake --build build --target run_sdl_test_03
```

This target will build the `sdl_helpers` shared library and execute the `brainfuck` interpreter with `simple_window.bf` loaded.

5) Troubleshooting
- If the background is not applied, ensure `create_window()` returned success (the BF script calls it first). The helper prints `create_window: success` when the renderer is available.
- If you see `set_background: no renderer`, the BF script may have called `set_background` before `create_window` (check BF ordering).
- If you see tape underrun/overrun errors, the BF script should be adjusted so it never move the data pointer to negative positions or far beyond the small set of cells used for RGB and loop counters; test_03's BF is written to avoid left-of-zero moves.

6) Where to look in this test
- `simple_window.bf` — Brainfuck program (this test's main logic)
- `sdl_helpers.c` — Minimal SDL helper library in this test
- `CMakeLists.txt` — builds `sdl_helpers` and defines the `run_sdl_test_03` target

That's it — this HOWTO documents how the BF-only test works in `test_03`. If you want a variant that changes more channels or slows the update frequency, I can adjust `simple_window.bf` accordingly.
