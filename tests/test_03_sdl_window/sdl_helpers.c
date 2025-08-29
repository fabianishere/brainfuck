// Minimal three-function SDL helper for Brainfuck FFI
// Functions: create_window(), set_background(r,g,b), draw_and_poll_events()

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
static Uint8 g_r=0,g_g=0,g_b=0; // stored background color

EXPORT long create_window() {
    if (g_window && g_renderer) return 1; // already created
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("create_window: SDL_Init failed: %s\n", SDL_GetError());
        return 0;
    }
    g_window = SDL_CreateWindow("BF SDL", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 800, 600, SDL_WINDOW_SHOWN);
    if (!g_window) {
        printf("create_window: window failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }
    g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_renderer) {
        printf("create_window: renderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(g_window); g_window=NULL; SDL_Quit();
        return 0;
    }
    printf("create_window: success (800x600)\n");
    return 1;
}

EXPORT long set_background(long r,long g,long b) {
    if (!g_renderer) { printf("set_background: no renderer\n"); return 0; }
    if (r<0) r=0; if (r>255) r=255;
    if (g<0) g=0; if (g>255) g=255;
    if (b<0) b=0; if (b>255) b=255;
    g_r=(Uint8)r; g_g=(Uint8)g; g_b=(Uint8)b;
    /* Immediately apply the color so callers see the change */
    SDL_SetRenderDrawColor(g_renderer, g_r, g_g, g_b, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderPresent(g_renderer);
    return 1;
}

EXPORT long draw_and_poll_events() {
    if (!g_renderer) { printf("draw_and_poll_events: no renderer\n"); return 0; }
    SDL_SetRenderDrawColor(g_renderer,g_r,g_g,g_b,255);
    SDL_RenderClear(g_renderer);
    SDL_RenderPresent(g_renderer);
    while (SDL_PollEvent(&g_event)) {
        if (g_event.type == SDL_QUIT) {
            if (g_renderer) { SDL_DestroyRenderer(g_renderer); g_renderer=NULL; }
            if (g_window) { SDL_DestroyWindow(g_window); g_window=NULL; }
            SDL_Quit();
            printf("draw_and_poll_events: quit\n");
            return 0;
        }
    }
    SDL_Delay(16);
    return 1;
}

