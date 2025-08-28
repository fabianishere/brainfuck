# FFI Usage Guide - SDL Window Test

This test demonstrates how to use the Foreign Function Interface (FFI) extension in Brainfuck to create an SDL window.

## Overview

The FFI extension allows Brainfuck programs to call external C functions from shared libraries. This test shows how to:
- Load a custom SDL wrapper library
- Register C functions for use in Brainfuck
- Call external functions with parameters
- Create a graphical window using SDL2

## FFI Tokens

The FFI extension adds new tokens to Brainfuck:

| Token | Description |
|-------|-------------|
| `&`   | Push current cell value onto parameter stack |
| `@`   | Call function by ID stored in current cell |
| `{`   | Start function call by name |
| `}`   | End function call by name and execute |

## Command Line Usage

```bash
./brainfuck -l <library.so> -f <function_name>:<return_type>:<param_count> <script.bf>
```

### Parameters:
- `-l <library.so>` - Load shared library
- `-f <function_name>:<return_type>:<param_count>` - Register function
  - `function_name` - Name of C function to call
  - `return_type` - 0 for void, 1 for int/long
  - `param_count` - Number of parameters (0-6 supported)

## Example: SDL Window

### 1. C Library (simple_sdl.c)
```c
#include <SDL2/SDL.h>

int simple_create_window() {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        return -1;
    }
    
    SDL_Window* window = SDL_CreateWindow(
        "Brainfuck SDL Window",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        800, 600,
        SDL_WINDOW_SHOWN
    );
    
    if (!window) {
        SDL_Quit();
        return -1;
    }
    
    SDL_Delay(3000);  // Show window for 3 seconds
    
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
```

### 2. Brainfuck Script (test_sdl_window.bf)
```brainfuck
+     Set cell 0 to 1 (function ID)
@     Call function ID 1 (simple_create_window)
```

### 3. Running the Test
```bash
# Build the library
make

# Run the Brainfuck script
../../build/brainfuck -l ./libsimple_sdl.so -f simple_create_window:0:1 test_sdl_window.bf
```

## Function Registration

Functions are registered with IDs starting from 1:
- First `-f` parameter gets ID 1
- Second `-f` parameter gets ID 2
- And so on...

## Parameter Passing

For functions with parameters:

```brainfuck
+++       Set cell to 3 (parameter value)
&         Push 3 onto parameter stack
+++++     Set cell to 5 (parameter value)  
&         Push 5 onto parameter stack
++        Set cell to 2 (function ID)
@         Call function ID 2 with parameters 5, 3
```

Parameters are pushed in reverse order (last parameter first).

## Return Values

Function return values are stored in the current cell after the function call.

## Building

```bash
mkdir build
cd build
cmake ..
make
make run_sdl_test
```

## Troubleshooting

- Ensure SDL2 development libraries are installed
- Check that all required system libraries are linked
- Verify function IDs match between registration and Brainfuck script
- Use debug output to trace function calls if needed
