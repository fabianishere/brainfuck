cmake_minimum_required(VERSION 3.10)
project(test_03_sdl_window)

# Find SDL2
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

# Find the brainfuck executable
find_program(BRAINFUCK_EXECUTABLE 
    NAMES brainfuck
    PATHS ${CMAKE_SOURCE_DIR}/../../build
          ${CMAKE_BINARY_DIR}/../../build
          /usr/local/bin
          /usr/bin
    DOC "Path to the brainfuck interpreter"
)

if(NOT BRAINFUCK_EXECUTABLE)
    message(WARNING "brainfuck executable not found. You may need to build the main project first.")
    set(BRAINFUCK_EXECUTABLE "brainfuck")
endif()

# Create the SDL helper library
add_library(sdl_helpers SHARED sdl_helpers.c)

# Link SDL2 and required system libraries
target_link_libraries(sdl_helpers 
    ${SDL2_LIBRARIES}
    -lX11
    -lXext
    -lXrandr
    -lXi
    -lXfixes
    -lXcursor
    -lXss
    -lXxf86vm
    -ldl
    -lpthread
    -lrt
    -lm
)

# Include SDL2 headers
target_include_directories(sdl_helpers PRIVATE ${SDL2_INCLUDE_DIRS})

# Compiler flags for SDL2
target_compile_options(sdl_helpers PRIVATE ${SDL2_CFLAGS_OTHER})

# Set library properties
set_target_properties(sdl_helpers PROPERTIES
    VERSION 1.0
    SOVERSION 1
    PREFIX "lib"
)

# Custom target to run the Brainfuck test
add_custom_target(run_sdl_test_03
    COMMAND ${BRAINFUCK_EXECUTABLE} 
        -l $<TARGET_FILE:sdl_helpers> 
        -f draw_and_poll_events:0:1 
        -f set_background:3:1 
        -f create_window:0:1 
        ${CMAKE_CURRENT_SOURCE_DIR}/simple_window.bf
    DEPENDS sdl_helpers
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Running SDL window test (03) with Brainfuck"
)

# Install the library (optional)
install(TARGETS sdl_helpers
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)
