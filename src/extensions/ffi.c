/*
 * Copyright 2025 Brainfuck FFI Extension
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifdef BRAINFUCK_EXTENSION_FFI

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <brainfuck.h>

/**
 * Loads an external library.
 */
int brainfuck_load_library(BrainfuckExecutionContext *context, const char *library_name) {
    if (!context || !library_name) {
        return -1;
    }

    // Check if library is already loaded
    BrainfuckLibrary *lib = context->libraries;
    while (lib) {
        if (strcmp(lib->name, library_name) == 0) {
            return 0; // Already loaded
        }
        lib = lib->next;
    }

    // Create library path
    char lib_path[256];
    if (strstr(library_name, ".so")) {
        // Full path provided
        strcpy(lib_path, library_name);
    } else {
        // Standard library name, add lib prefix and .so suffix
        snprintf(lib_path, sizeof(lib_path), "lib%s.so", library_name);
    }

    // Load the library
    void *handle = dlopen(lib_path, RTLD_LAZY);
    if (!handle) {
        fprintf(stderr, "Failed to load library %s: %s\n", lib_path, dlerror());
        return -1;
    }

    // Create new library entry
    BrainfuckLibrary *new_lib = (BrainfuckLibrary*)malloc(sizeof(BrainfuckLibrary));
    if (!new_lib) {
        dlclose(handle);
        return -1;
    }

    new_lib->name = strdup(library_name);
    new_lib->handle = handle;
    new_lib->next = context->libraries;
    context->libraries = new_lib;

    printf("Successfully loaded library: %s\n", library_name);
    return 0;
}

/**
 * Registers an external function.
 */
int brainfuck_register_function(BrainfuckExecutionContext *context, 
                               const char *name, void *function_ptr, 
                               int param_count, int return_type) {
    if (!context || !name || !function_ptr) {
        return -1;
    }

    // Create new function entry
    BrainfuckExternFunction *new_func = (BrainfuckExternFunction*)malloc(sizeof(BrainfuckExternFunction));
    if (!new_func) {
        return -1;
    }

    new_func->name = strdup(name);
    new_func->function_ptr = function_ptr;
    new_func->param_count = param_count;
    new_func->return_type = return_type;
    new_func->next = context->extern_functions;
    context->extern_functions = new_func;

    printf("Registered function: %s (params=%d, return_type=%d)\n", name, param_count, return_type);
    return 0;
}

/**
 * Finds a function by name and loads it from available libraries if not registered.
 */
void* brainfuck_find_function(BrainfuckExecutionContext *context, const char *function_name) {
    // First check if function is already registered
    BrainfuckExternFunction *func = context->extern_functions;
    while (func) {
        if (strcmp(func->name, function_name) == 0) {
            return func->function_ptr;
        }
        func = func->next;
    }

    // Try to find function in loaded libraries
    BrainfuckLibrary *lib = context->libraries;
    while (lib) {
        void *func_ptr = dlsym(lib->handle, function_name);
        if (func_ptr) {
            // Just return the function pointer, don't auto-register
            return func_ptr;
        }
        lib = lib->next;
    }

    return NULL;
}

/**
 * Calls an external function by name.
 */
long brainfuck_call_function(BrainfuckExecutionContext *context, const char *function_name) {
    if (!context || !function_name) {
        return 0;
    }

    // Find the function
    BrainfuckExternFunction *func = context->extern_functions;
    while (func) {
        if (strcmp(func->name, function_name) == 0) {
            break;
        }
        func = func->next;
    }

    if (!func) {
        fprintf(stderr, "Function not found: %s\n", function_name);
        return 0;
    }

    // Get parameters from stack (in reverse order) - support unlimited parameters
    int param_count = func->param_count;
    long *params = malloc(param_count * sizeof(long));
    
    for (int i = param_count - 1; i >= 0; i--) {
        params[i] = brainfuck_pop_param(context);
    }

    // Call function using libffi or inline assembly for unlimited parameters
    // For now, we'll support up to 10 parameters with the switch, but this can be extended
    long result = 0;
    void *fptr = func->function_ptr;

    if (param_count <= 10) {
        // Use switch statement for common cases (up to 10 parameters)
        switch (param_count) {
        case 0: {
            if (func->return_type == 0) { // void
                ((void(*)())fptr)();
            } else { // assume int
                result = ((long(*)())fptr)();
            }
            break;
        }
        case 1: {
            if (func->return_type == 0) { // void
                ((void(*)(long))fptr)(params[0]);
            } else { // assume int
                result = ((long(*)(long))fptr)(params[0]);
            }
            break;
        }
        case 2: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long))fptr)(params[0], params[1]);
            } else { // assume int
                result = ((long(*)(long, long))fptr)(params[0], params[1]);
            }
            break;
        }
        case 3: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long))fptr)(params[0], params[1], params[2]);
            } else { // assume int
                result = ((long(*)(long, long, long))fptr)(params[0], params[1], params[2]);
            }
            break;
        }
        case 4: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long))fptr)(params[0], params[1], params[2], params[3]);
            } else { // assume int
                result = ((long(*)(long, long, long, long))fptr)(params[0], params[1], params[2], params[3]);
            }
            break;
        }
        case 5: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4]);
            } else { // assume int
                result = ((long(*)(long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4]);
            }
            break;
        }
        case 6: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5]);
            } else { // assume int
                result = ((long(*)(long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5]);
            }
            break;
        }
        case 7: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6]);
            } else { // assume int
                result = ((long(*)(long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6]);
            }
            break;
        }
        case 8: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6], params[7]);
            } else { // assume int
                result = ((long(*)(long, long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6], params[7]);
            }
            break;
        }
        case 9: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6], params[7], params[8]);
            } else { // assume int
                result = ((long(*)(long, long, long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6], params[7], params[8]);
            }
            break;
        }
        case 10: {
            if (func->return_type == 0) { // void
                ((void(*)(long, long, long, long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6], params[7], params[8], params[9]);
            } else { // assume int
                result = ((long(*)(long, long, long, long, long, long, long, long, long, long))fptr)(params[0], params[1], params[2], params[3], params[4], params[5], params[6], params[7], params[8], params[9]);
            }
            break;
        }
        default:
            fprintf(stderr, "Unsupported parameter count: %d (max 10 supported)\n", param_count);
            free(params);
            return 0;
        }
    } else {
        // For more than 10 parameters, we'd need libffi or inline assembly
        fprintf(stderr, "Parameter count %d > 10 not supported yet. Use libffi for unlimited parameters.\n", param_count);
        free(params);
        return 0;
    }

    // Clean up parameter array
    free(params);
    
    printf("Called %s, result: %ld\n", function_name, result);
    return result;
}

/**
 * Ensures parameter stack has enough capacity.
 */
void ensure_param_stack_capacity(BrainfuckExecutionContext *context) {
    if (context->stack_pointer >= context->stack_capacity) {
        context->stack_capacity = context->stack_capacity == 0 ? 10 : context->stack_capacity * 2;
        context->param_stack = realloc(context->param_stack, context->stack_capacity * sizeof(long));
    }
}

/**
 * Pushes a parameter onto the parameter stack.
 */
void brainfuck_push_param(BrainfuckExecutionContext *context, long value) {
    if (!context) {
        return;
    }
    ensure_param_stack_capacity(context);
    context->param_stack[context->stack_pointer++] = value;
}

/**
 * Pops a parameter from the parameter stack.
 */
long brainfuck_pop_param(BrainfuckExecutionContext *context) {
    if (!context || context->stack_pointer <= 0) {
        return 0;
    }
    return context->param_stack[--context->stack_pointer];
}

#endif /* BRAINFUCK_EXTENSION_FFI */
