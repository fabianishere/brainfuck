#include <SDL2/SDL.h>
#include <stdio.h>

static SDL_Window* window = NULL;
static SDL_Renderer* renderer = NULL;
static int sdl_initialized = 0;

// Simple function to create SDL window and run basic loop
int simple_create_window() {
    printf("simple_create_window called!\n");
    
    // Initialize SDL
    if (!sdl_initialized) {
        if (SDL_Init(SDL_INIT_VIDEO) < 0) {
            printf("SDL could not initialize! SDL_Error: %s\n", SDL_GetError());
            return -1;
        }
        sdl_initialized = 1;
        printf("SDL initialized successfully\n");
    }
    
    // Create window
    window = SDL_CreateWindow("Brainfuck SDL Window",
                              SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED,
                              800, 600,
                              SDL_WINDOW_SHOWN);
    
    if (window == NULL) {
        printf("Window could not be created! SDL_Error: %s\n", SDL_GetError());
        SDL_Quit();
        return -1;
    }
    
    printf("Window created successfully\n");
    
    // Create renderer
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (renderer == NULL) {
        printf("Renderer could not be created! SDL_Error: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }
    
    printf("Renderer created successfully\n");
    
    // Set render color and clear screen
    SDL_SetRenderDrawColor(renderer, 0, 128, 255, 255); // Blue background
    SDL_RenderClear(renderer);
    SDL_RenderPresent(renderer);
    
    printf("Window displayed with blue background\n");
    
    // Simple event loop - wait for a few seconds or until user closes
    SDL_Event e;
    int quit = 0;
    Uint32 start_time = SDL_GetTicks();
    
    while (!quit && (SDL_GetTicks() - start_time) < 5000) { // Run for 5 seconds
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                quit = 1;
            }
        }
        SDL_Delay(16); // ~60 FPS
    }
    
    printf("Event loop finished\n");
    
    // Cleanup
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    
    printf("SDL cleanup completed\n");
    return 0;
}

// Simple function that just prints and returns success
int simple_test() {
    printf("simple_test function called from Brainfuck!\n");
    return 42;
}
