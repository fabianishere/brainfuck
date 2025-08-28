/*
 * Copyright 2016 Fabian Mastenbroek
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <ctype.h>

#ifdef BRAINFUCK_EDITLINE_LIB
	#include <editline/readline.h>
#endif

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32) && !defined(__CYGWIN__)
    #include <io.h>
	#define isatty _isatty
	#define STDIN_FILENO 0
#else
	#include <unistd.h>
#endif

#include <brainfuck.h>

#ifdef BRAINFUCK_EXTENSION_FFI
// Dynamic arrays for unlimited libraries and functions
static char **libraries_to_load = NULL;
static int library_capacity = 0;
static int library_count = 0;

static char **functions_to_register = NULL;
static int function_capacity = 0;
static int function_count = 0;

// Helper functions for dynamic arrays
void ensure_library_capacity() {
	if (library_count >= library_capacity) {
		library_capacity = library_capacity == 0 ? 10 : library_capacity * 2;
		libraries_to_load = realloc(libraries_to_load, library_capacity * sizeof(char*));
	}
}

void ensure_function_capacity() {
	if (function_count >= function_capacity) {
		function_capacity = function_capacity == 0 ? 10 : function_capacity * 2;
		functions_to_register = realloc(functions_to_register, function_capacity * sizeof(char*));
	}
}
#endif

/**
 * Print the usage message of this program.
 *
 * @param name The name of this program (given by argv[0]).
 */
void print_usage(char *name) {
	fprintf(stderr, "usage: %s [-evh] [file...]\n", name);
	fprintf(stderr, "\t-e --eval\t\trun code directly\n");
	fprintf(stderr, "\t-v --version\t\tshow version information\n");
	fprintf(stderr, "\t-h --help\t\tshow a help message\n");
#ifdef BRAINFUCK_EXTENSION_FFI
	fprintf(stderr, "\t-l --library\t\tload external library (.so file)\n");
	fprintf(stderr, "\t-f --function\t\tregister external function (name:params:return_type)\n");
#endif
}

/**
 * Print the version information.
 */
void print_version() {
	fprintf(stderr, "brainfuck %d.%d.%d (%s, %s)\n", BRAINFUCK_VERSION_MAJOR,
		BRAINFUCK_VERSION_MINOR, BRAINFUCK_VERSION_PATCH, __DATE__, __TIME__);
	fprintf(stderr, "Copyright (c) 2016 Fabian Mastenbroek.\n");
	fprintf(stderr, "Distributed under the Apache License Version 2.0.\n");
}

#ifdef BRAINFUCK_EDITLINE_LIB
/**
 * Readline initialization calls, in this case disabling autocompletion and
 * enabling user input history.
 */
void initialize_readline() {
	rl_bind_key ('\t', rl_insert); /* disable tab autocompletion */
	stifle_history(READLINE_HIST_SIZE); /* set history size */
}
#endif

#ifdef BRAINFUCK_EXTENSION_FFI
/**
 * Sets up FFI context with libraries and functions from command line.
 */
void setup_ffi_context(BrainfuckExecutionContext *context) {
	// Load libraries
	for (int i = 0; i < library_count; i++) {
		if (brainfuck_load_library(context, libraries_to_load[i]) != 0) {
			fprintf(stderr, "warning: failed to load library %s\n", libraries_to_load[i]);
		}
	}
	
	// Register functions (format: name:params:return_type)
	for (int i = 0; i < function_count; i++) {
		char *func_spec = strdup(functions_to_register[i]);
		if (!func_spec) {
			fprintf(stderr, "error: memory allocation failed for function spec\n");
			continue;
		}
		
		char *name = strtok(func_spec, ":");
		char *params_str = strtok(NULL, ":");
		char *return_str = strtok(NULL, ":");
		
		if (name && params_str && return_str) {
			int params = atoi(params_str);
			int return_type = atoi(return_str);
			
			// Try to find function in loaded libraries
			void *func_ptr = brainfuck_find_function(context, name);
			if (func_ptr) {
				brainfuck_register_function(context, name, func_ptr, params, return_type);
			} else {
				fprintf(stderr, "warning: function %s not found in loaded libraries\n", name);
			}
		} else {
			fprintf(stderr, "warning: invalid function specification: %s\n", functions_to_register[i]);
		}
		
		free(func_spec);
	}
}
#endif

/**
 * Run the given brainfuck file.
 *
 * @param file The brainfuck file to run.
 * @return EXIT_SUCCESS if no errors are encountered, otherwise EXIT_FAILURE.
 */
int run_file(FILE *file) {
	BrainfuckState *state = brainfuck_state();
	BrainfuckExecutionContext *context = brainfuck_context(BRAINFUCK_TAPE_SIZE);
	if (file == NULL) {
		brainfuck_destroy_context(context);
		brainfuck_destroy_state(state);
		return EXIT_FAILURE;
	}
#ifdef BRAINFUCK_EXTENSION_FFI
	setup_ffi_context(context);
#endif
	brainfuck_add(state, brainfuck_parse_stream(file));
	brainfuck_execute(state->root, context);
	brainfuck_destroy_context(context);
	brainfuck_destroy_state(state);
	fclose(file);
	return EXIT_SUCCESS;
}

/**
 * Run the given brainfuck string.
 *
 * @param code The brainfuck string to run.
 * @return EXIT_SUCCESS if no errors are encountered, otherwise EXIT_FAILURE.
 */
int run_string(char *code) {
	BrainfuckState *state = brainfuck_state();
	BrainfuckExecutionContext *context = brainfuck_context(BRAINFUCK_TAPE_SIZE);
#ifdef BRAINFUCK_EXTENSION_FFI
	setup_ffi_context(context);
#endif
	BrainfuckInstruction *instruction = brainfuck_parse_string(code);
	brainfuck_add(state, instruction);
	brainfuck_execute(state->root, context);
	brainfuck_destroy_context(context);
	brainfuck_destroy_state(state);
	return EXIT_SUCCESS;
}

/**
 * Run the brainfuck interpreter in interactive mode.
 */
void run_interactive_console() {
	printf("brainfuck %d.%d.%d (%s, %s)\n", BRAINFUCK_VERSION_MAJOR,
		BRAINFUCK_VERSION_MINOR, BRAINFUCK_VERSION_PATCH, __DATE__, __TIME__);
#ifdef BRAINFUCK_EXTENSION_DEBUG
	printf("Use # to inspect tape\n");
#endif
	BrainfuckState *state = brainfuck_state();
	BrainfuckExecutionContext *context = brainfuck_context(BRAINFUCK_TAPE_SIZE);
	BrainfuckInstruction *instruction;
#ifdef BRAINFUCK_EDITLINE_LIB
	char *line;

	initialize_readline();
	while(1) {
		line = readline(">> ");
		if (line) {
			/* Empty string crashes on some OSs/versions of editline */
			if (line[0] == '\0') {
				free(line);
				continue;
			}

			char* expansion;
			int result;

			result = history_expand(line, &expansion);
			if (result >= 0 && result != 2 ) { add_history(expansion); }
			free(expansion);
		} else {
			/* EOF */
			break;
		}
		instruction = brainfuck_parse_string(line);
		free(line);
		brainfuck_add(state, instruction);
		brainfuck_execute(instruction, context);
	}
#else
	printf(">> ");
	while(1) {
		fflush(stdout);
		instruction = brainfuck_parse_stream_until(stdin, '\n');
		if (feof(stdin)) { break; }
		fflush(stdin);
		brainfuck_add(state, instruction);
		brainfuck_execute(instruction, context);
		printf(">> ");
	}
#endif
}

/* Command line options */
static struct option long_options[] = {
	{"help", no_argument, 0, 'h'},
	{"eval", required_argument, 0, 'e'},
	{"version", no_argument, 0, 'v'},
#ifdef BRAINFUCK_EXTENSION_FFI
	{"library", required_argument, 0, 'l'},
	{"function", required_argument, 0, 'f'},
#endif
	{0, 0, 0, 0}
};

/**
 * Main entry point of the program.
 *
 * @param argc The amount of arguments given.
 * @param argv The array with arguments.
 */
int main(int argc, char *argv[]) {
	int c;
	int option_index = 0;

	while (1) {
		option_index = 0;
		c = getopt_long (argc, argv, "vhe:l:f:",
			long_options, &option_index);
		if (c == -1)
			break;

		switch (c) {
		case 0:
			if (long_options[option_index].flag != 0)
				break;
			break;
		case 'h':
			print_usage(argv[0]);
			return EXIT_SUCCESS;
		case 'v':
			print_version();
			return EXIT_SUCCESS;
		case 'e':
			return run_string((char *) optarg);
#ifdef BRAINFUCK_EXTENSION_FFI
		case 'l':
			ensure_library_capacity();
			libraries_to_load[library_count++] = optarg;
			break;
		case 'f':
			ensure_function_capacity();
			functions_to_register[function_count++] = optarg;
			break;
#endif
		case '?':
			print_usage(argv[0]);
			return EXIT_FAILURE;
		default:
			abort();
		}
	}
	
	if (optind < argc) {
		// Process remaining arguments as files
		while (optind < argc) {
			if (run_file(fopen(argv[optind], "r")) == EXIT_FAILURE)
				fprintf(stderr, "error: failed to read file %s\n", argv[optind]);
			optind++;
		}
	} else {
		/* Check if someone is piping code or just calling it the normal way */
		if (isatty(STDIN_FILENO)) {
			run_interactive_console();
		} else {
			if (run_file(stdin) == EXIT_FAILURE)
				fprintf(stderr, "error: failed to read from stdin\n");
		}
	}

#ifdef BRAINFUCK_EXTENSION_FFI
	// Cleanup dynamic arrays
	if (libraries_to_load) {
		free(libraries_to_load);
	}
	if (functions_to_register) {
		free(functions_to_register);
	}
#endif

	return EXIT_SUCCESS;
}
