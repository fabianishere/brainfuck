cmake_minimum_required(VERSION 3.10)
project(test_01_sdl_window)

# Find SDL2
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

# Create the SDL wrapper library
add_library(simple_sdl SHARED simple_sdl.c)

# Link SDL2 and required system libraries
target_link_libraries(simple_sdl 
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
target_include_directories(simple_sdl PRIVATE ${SDL2_INCLUDE_DIRS})

# Compiler flags for SDL2
target_compile_options(simple_sdl PRIVATE ${SDL2_CFLAGS_OTHER})

# Set library properties
set_target_properties(simple_sdl PROPERTIES
    VERSION 1.0
    SOVERSION 1
    PREFIX "lib"
)

# Install the library (optional)
install(TARGETS simple_sdl
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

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

# Custom target to run the Brainfuck test
add_custom_target(run_sdl_test
    COMMAND ${BRAINFUCK_EXECUTABLE} -l $<TARGET_FILE:simple_sdl> -f simple_create_window:0:1 ${CMAKE_CURRENT_SOURCE_DIR}/test_sdl_window.bf
    DEPENDS simple_sdl
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Running SDL window test with Brainfuck"
)
