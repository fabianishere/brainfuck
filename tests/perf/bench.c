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

/**
 * Standalone microbenchmark that compares the wall-clock time of
 * 	brainfuck_ir_execute() with and without the -O peephole optimizer
 * 	applied beforehand, on a given brainfuck program.
 *
 * Usage: bench <file.bf> [tape-size]
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <brainfuck.h>
#include <brainfuck_ir.h>

/**
 * Output handler that discards all output, so terminal I/O does not skew
 * 	the timing.
 */
static int discard_output(int chr) {
	(void) chr;
	return chr;
}

/**
 * Input handler that always yields EOF, so programs waiting on input
 * 	terminate immediately instead of blocking the benchmark.
 */
static char eof_input(void) {
	return (char) EOF;
}

/**
 * Returns the current monotonic time in seconds.
 */
static double now(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double) ts.tv_sec + (double) ts.tv_nsec / 1e9;
}

/**
 * Runs the given intermediate representation against a fresh tape and
 * 	returns the wall-clock time taken in seconds.
 */
static double time_execute(BrainfuckIR *ir, size_t tape_size) {
	BrainfuckExecutionContext *context = brainfuck_context((int) tape_size);
	double start, end;

	context->output_handler = discard_output;
	context->input_handler = eof_input;

	start = now();
	brainfuck_ir_execute(ir, context);
	end = now();

	brainfuck_destroy_context(context);
	return end - start;
}

int main(int argc, char *argv[]) {
	FILE *file;
	BrainfuckState *state;
	BrainfuckIR *baseline_ir, *optimized_ir;
	size_t tape_size = BRAINFUCK_TAPE_SIZE;
	double baseline_time, optimized_time;

	if (argc < 2) {
		fprintf(stderr, "usage: %s <file.bf> [tape-size]\n", argv[0]);
		return EXIT_FAILURE;
	}
	if (argc >= 3)
		tape_size = (size_t) atol(argv[2]);

	file = fopen(argv[1], "r");
	if (file == NULL) {
		fprintf(stderr, "error: failed to open %s\n", argv[1]);
		return EXIT_FAILURE;
	}

	state = brainfuck_state();
	brainfuck_add(state, brainfuck_parse_stream(file));
	fclose(file);

	baseline_ir = brainfuck_ir_compile(state->root);
	optimized_ir = brainfuck_ir_compile(state->root);
	brainfuck_ir_optimize(optimized_ir);

	printf("%-30s %8zu instructions -> %8zu instructions (%.1f%% fewer)\n",
		argv[1], baseline_ir->size, optimized_ir->size,
		100.0 * (1.0 - (double) optimized_ir->size / (double) baseline_ir->size));

	baseline_time = time_execute(baseline_ir, tape_size);
	optimized_time = time_execute(optimized_ir, tape_size);

	printf("%-30s baseline: %8.4fs   optimized: %8.4fs   speedup: ",
		argv[1], baseline_time, optimized_time);
	if (optimized_time > 0)
		printf("%.2fx\n", baseline_time / optimized_time);
	else
		printf("immeasurable (optimized run too fast to time)\n");

	brainfuck_ir_destroy(baseline_ir);
	brainfuck_ir_destroy(optimized_ir);
	brainfuck_destroy_state(state);

	return EXIT_SUCCESS;
}
