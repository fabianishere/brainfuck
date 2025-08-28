# How to Use FFI (Foreign Function Interface) with SDL in Brainfuck

This guide demonstrates how to create SDL applications using Brainfuck's Foreign Function Interface (FFI) extension. The FFI allows Brainfuck programs to call external C functions from shared libraries.

## Overview

The FFI system enables Brainfuck to:
- Load external shared libraries (`.so` files)
- Register C functions with parameter and return type specifications
- Call these functions using special Brainfuck operators
- Pass parameters and receive return values

## Basic FFI Operators

- `&` - Push current cell value onto parameter stack
- `@` - Call function by ID (stored in current cell)

## Creating a Simple SDL Application

### Step 1: Create the C Helper Library

Create a shared library with exported functions for SDL operations:

```c
#include <SDL2/SDL.h>
#include <stdio.h>

#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif

static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static SDL_Event g_event;
static Uint8 g_r=0, g_g=0, g_b=0;

EXPORT long create_window() {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return 0;
    g_window = SDL_CreateWindow("BF SDL", SDL_WINDOWPOS_CENTERED, 
                               SDL_WINDOWPOS_CENTERED, 800, 600, SDL_WINDOW_SHOWN);
    if (!g_window) return 0;
    g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED);
    return g_renderer ? 1 : 0;
}

EXPORT long set_background(long r, long g, long b) {
    if (!g_renderer) return 0;
    g_r = (Uint8)r; g_g = (Uint8)g; g_b = (Uint8)b;
    return 1;
}

EXPORT long draw_and_poll_events() {
    if (!g_renderer) return 0;
    SDL_SetRenderDrawColor(g_renderer, g_r, g_g, g_b, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderPresent(g_renderer);
    while (SDL_PollEvent(&g_event)) {
        if (g_event.type == SDL_QUIT) {
            SDL_DestroyRenderer(g_renderer); g_renderer = NULL;
            SDL_DestroyWindow(g_window); g_window = NULL;
            SDL_Quit();
            return 0;
        }
    }
    SDL_Delay(16);
    return 1;
}
```

### Step 2: Build the Shared Library

```bash
gcc -shared -fPIC -o libsdl_helpers.so sdl_helpers.c `pkg-config --cflags --libs sdl2`
```

### Step 3: Write the Brainfuck Program

Create a Brainfuck script that uses the FFI functions:

```bf
[-]+@

>
++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
>
++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
>
<<<

>>>&
<&
<&
<
[-]++@

[-]+++@
```

### Step 4: Run with FFI

Execute the Brainfuck interpreter with FFI flags:

```bash
brainfuck \
  -l libsdl_helpers.so \
  -f draw_and_poll_events:0:1 \
  -f set_background:3:1 \
  -f create_window:0:1 \
  simple_window.bf
```

## FFI Command Line Options

- `-l <library>` - Load shared library
- `-f <name:params:return>` - Register function with:
  - `name` - Function name in the library
  - `params` - Number of parameters (0-10 supported)
  - `return` - Return type (0=void, 1=long)

## Function Registration Order

**Important**: Functions are registered in reverse order from the command line. If you register:
```bash
-f create_window:0:1 -f set_background:3:1 -f draw_and_poll_events:0:1
```

The function IDs will be:
- ID 1 = `draw_and_poll_events` (last registered)
- ID 2 = `set_background` (middle)
- ID 3 = `create_window` (first registered)

To get the expected order (create_window=1, set_background=2, draw_and_poll_events=3), register in reverse:
```bash
-f draw_and_poll_events:0:1 -f set_background:3:1 -f create_window:0:1
```

## Brainfuck Script Breakdown

```bf
[-]+@                    # Call function ID 1 (create_window)

# Set R=255, G=255, B=0 (yellow)
> [64 '+' chars]         # Cell 1 = 255 (Red)
> [64 '+' chars]         # Cell 2 = 255 (Green)  
>                        # Cell 3 = 0 (Blue)
<<<                      # Return to cell 0

# Call set_background(R,G,B)
>>>&<&<&                 # Push B, G, R onto parameter stack
<[-]++@                  # Call function ID 2 (set_background)

# Start main loop
[-]+++@                  # Call function ID 3 (draw_and_poll_events)
```

## Parameter Passing

Parameters are passed using a stack mechanism:
1. Use `&` to push current cell value onto parameter stack
2. Parameters are pushed in reverse order (last parameter first)
3. Function pops parameters in correct order during execution

For `set_background(r, g, b)`:
```bf
>>>&    # Push B (cell 3)
<&      # Push G (cell 2)  
<&      # Push R (cell 1)
```

## Event Loop Patterns

### Single Call Pattern
```bf
[-]+++@    # Call draw_and_poll_events once - function handles its own loop
```

### Manual Loop Pattern
```bf
[-]+       # Set loop flag
[
    [-]+++@    # Call draw_and_poll_events, returns 1 to continue or 0 to exit
]
```

## Tips and Best Practices

1. **Function Registration**: Remember the reverse registration order for predictable IDs
2. **Parameter Order**: Push parameters in reverse order (rightmost first)
3. **Memory Management**: SDL functions should handle cleanup on quit events
4. **Error Handling**: Functions should return meaningful values (0=failure, 1=success)
5. **Event Loops**: Choose between single-call or manual loop patterns based on your needs

## Common Issues

- **Clear Background**: Ensure `set_background` is called before `draw_and_poll_events`
- **Function Not Found**: Check library path and function export visibility
- **Wrong Function Called**: Verify function registration order and IDs
- **Parameter Mismatch**: Ensure parameter count matches function signature

## Building with CMake

Example CMakeLists.txt for automated builds:

```cmake
# Find SDL2
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

# Create shared library
add_library(sdl_helpers SHARED sdl_helpers.c)
target_link_libraries(sdl_helpers ${SDL2_LIBRARIES})

# Custom target to run Brainfuck with FFI
add_custom_target(run_sdl_test
    COMMAND brainfuck
        -l $<TARGET_FILE:sdl_helpers>
        -f draw_and_poll_events:0:1
        -f set_background:3:1  
        -f create_window:0:1
        ${CMAKE_CURRENT_SOURCE_DIR}/simple_window.bf
    DEPENDS sdl_helpers
)
```

This creates a complete SDL application entirely controlled by Brainfuck code, demonstrating the power and flexibility of the FFI system.
