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
#include <limits.h>

#include <brainfuck_ir.h>

#ifdef BRAINFUCK_EXTENSION_TRACE
#include <time.h>
#endif

#define BRAINFUCK_IR_INITIAL_CAPACITY 64

#ifdef BRAINFUCK_EXTENSION_TRACE
/**
 * Current loop nesting depth, used to indent compile trace output.
 */
static int brainfuck_ir_trace_compile_depth = 0;

/**
 * Returns a human-readable name for the given opcode. Defined further down;
 * 	forward declared here so the profiler (which appears earlier in the
 * 	file, next to the rest of the trace machinery) can use it.
 */
static const char * brainfuck_ir_opcode_name(BrainfuckIROpcode opcode);

/**
 * Per-instruction profiling data gathered while executing under
 * 	BRAINFUCK_EXTENSION_TRACE: how much wall-clock time was spent
 * 	dispatching a given instruction (by index into the IR array) and how
 * 	many times it was hit.
 */
typedef struct BrainfuckIRProfileEntry {
	double time;
	unsigned long hits;
} BrainfuckIRProfileEntry;

/**
 * Returns the current monotonic time in seconds.
 */
static double brainfuck_ir_trace_now(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double) ts.tv_sec + (double) ts.tv_nsec / 1e9;
}

/**
 * A single row used when sorting the profile by descending total time.
 */
typedef struct BrainfuckIRProfileRow {
	size_t ip;
	BrainfuckIRProfileEntry entry;
} BrainfuckIRProfileRow;

/**
 * Comparator sorting BrainfuckIRProfileRow entries by descending total time.
 */
static int brainfuck_ir_profile_row_cmp(const void *a, const void *b) {
	double ta = ((const BrainfuckIRProfileRow *) a)->entry.time;
	double tb = ((const BrainfuckIRProfileRow *) b)->entry.time;
	if (ta < tb) return 1;
	if (ta > tb) return -1;
	return 0;
}

/**
 * Maximum number of per-instruction rows printed by brainfuck_ir_dump_profile.
 * 	Keeps the trace output readable for programs whose IR has thousands of
 * 	distinct instructions; the omitted tail is summarized as a count
 * 	instead of being printed row by row.
 */
#define BRAINFUCK_IR_PROFILE_MAX_ROWS 20

/**
 * Prints a profile of where execution time was spent, broken down both
 * 	per-instruction (sorted by descending total time, so the hottest
 * 	loops surface first, capped at BRAINFUCK_IR_PROFILE_MAX_ROWS) and
 * 	aggregated per-opcode.
 *
 * @param ir The intermediate representation that was executed.
 * @param profile The per-instruction timing data, indexed by ip.
 * @param total_time The total wall-clock time spent in brainfuck_ir_execute.
 */
static void brainfuck_ir_dump_profile(BrainfuckIR *ir, BrainfuckIRProfileEntry *profile, double total_time) {
	BrainfuckIRProfileRow *rows = (BrainfuckIRProfileRow *) malloc(ir->size * sizeof(BrainfuckIRProfileRow));
	BrainfuckIRProfileEntry opcode_totals[BRAINFUCK_IR_NOP + 1];
	size_t i, executed = 0, printed = 0;

	for (i = 0; i < ir->size; i++) {
		rows[i].ip = i;
		rows[i].entry = profile[i];
		if (rows[i].entry.hits > 0)
			executed++;
	}
	qsort(rows, ir->size, sizeof(BrainfuckIRProfileRow), brainfuck_ir_profile_row_cmp);

	fprintf(stderr, "[trace:profile] total execution time: %.6fs, %zu/%zu instructions executed\n",
		total_time, executed, ir->size);
	fprintf(stderr, "[trace:profile] top %d hottest instructions:\n", BRAINFUCK_IR_PROFILE_MAX_ROWS);
	fprintf(stderr, "[trace:profile] %8s %-5s %10s %10s %8s %8s\n",
		"ip", "op", "operand", "hits", "time(s)", "% total");
	for (i = 0; i < ir->size && printed < BRAINFUCK_IR_PROFILE_MAX_ROWS; i++) {
		if (rows[i].entry.hits == 0)
			break;
		fprintf(stderr, "[trace:profile] %8zu %-5s %10ld %10lu %8.6f %7.2f%%\n",
			rows[i].ip, brainfuck_ir_opcode_name(ir->instructions[rows[i].ip].opcode),
			ir->instructions[rows[i].ip].operand, rows[i].entry.hits, rows[i].entry.time,
			total_time > 0 ? 100.0 * rows[i].entry.time / total_time : 0.0);
		printed++;
	}
	if (executed > printed)
		fprintf(stderr, "[trace:profile] ... %zu more executed instructions omitted\n", executed - printed);
	free(rows);

	for (i = 0; i <= BRAINFUCK_IR_NOP; i++) {
		opcode_totals[i].time = 0.0;
		opcode_totals[i].hits = 0;
	}
	for (i = 0; i < ir->size; i++) {
		BrainfuckIROpcode opcode = ir->instructions[i].opcode;
		opcode_totals[opcode].time += profile[i].time;
		opcode_totals[opcode].hits += profile[i].hits;
	}
	fprintf(stderr, "[trace:profile] --- per-opcode totals ---\n");
	for (i = 0; i <= BRAINFUCK_IR_NOP; i++) {
		if (opcode_totals[i].hits == 0)
			continue;
		fprintf(stderr, "[trace:profile] %-5s %10lu %8.6f %7.2f%%\n",
			brainfuck_ir_opcode_name((BrainfuckIROpcode) i), opcode_totals[i].hits, opcode_totals[i].time,
			total_time > 0 ? 100.0 * opcode_totals[i].time / total_time : 0.0);
	}
}
#endif

/**
 * Appends an instruction to the given intermediate representation, growing
 * 	the backing array if necessary.
 *
 * @param ir The intermediate representation to append to.
 * @param opcode The opcode of the instruction to append.
 * @param operand The operand of the instruction to append.
 * @return The index of the appended instruction.
 */
static size_t brainfuck_ir_push(BrainfuckIR *ir, BrainfuckIROpcode opcode, long operand) {
	if (ir->size == ir->capacity) {
		ir->capacity *= 2;
		ir->instructions = (BrainfuckIRInstruction *) realloc(ir->instructions,
			ir->capacity * sizeof(BrainfuckIRInstruction));
	}
	ir->instructions[ir->size].opcode = opcode;
	ir->instructions[ir->size].operand = operand;
	return ir->size++;
}

/**
 * Compiles a linked list of parsed instructions into the given intermediate
 * 	representation.
 *
 * @param ir The intermediate representation to append the compiled
 * 	instructions to.
 * @param instruction The start of the linked list of instructions to
 * 	compile.
 */
static void brainfuck_ir_compile_list(BrainfuckIR *ir, BrainfuckInstruction *instruction) {
	size_t jz_index;
	size_t jnz_index;

	while (instruction != NULL && instruction->type != BRAINFUCK_TOKEN_LOOP_END) {
		switch (instruction->type) {
		case BRAINFUCK_TOKEN_PLUS:
			brainfuck_ir_push(ir, BRAINFUCK_IR_ADD, instruction->difference);
			break;
		case BRAINFUCK_TOKEN_MINUS:
			brainfuck_ir_push(ir, BRAINFUCK_IR_ADD, -instruction->difference);
			break;
		case BRAINFUCK_TOKEN_NEXT:
			brainfuck_ir_push(ir, BRAINFUCK_IR_MOVE, instruction->difference);
			break;
		case BRAINFUCK_TOKEN_PREVIOUS:
			brainfuck_ir_push(ir, BRAINFUCK_IR_MOVE, -instruction->difference);
			break;
		case BRAINFUCK_TOKEN_OUTPUT:
			brainfuck_ir_push(ir, BRAINFUCK_IR_OUT, instruction->difference);
			break;
		case BRAINFUCK_TOKEN_INPUT:
			brainfuck_ir_push(ir, BRAINFUCK_IR_IN, instruction->difference);
			break;
		case BRAINFUCK_TOKEN_LOOP_START:
#ifdef BRAINFUCK_EXTENSION_TRACE
			fprintf(stderr, "[trace:compile] %*s'[' (loop start)\n",
				brainfuck_ir_trace_compile_depth * 2, "");
			brainfuck_ir_trace_compile_depth++;
#endif
			jz_index = brainfuck_ir_push(ir, BRAINFUCK_IR_JZ, 0);
			brainfuck_ir_compile_list(ir, instruction->loop);
			jnz_index = brainfuck_ir_push(ir, BRAINFUCK_IR_JNZ, (long) jz_index);
			ir->instructions[jz_index].operand = (long) jnz_index + 1;
#ifdef BRAINFUCK_EXTENSION_TRACE
			brainfuck_ir_trace_compile_depth--;
			fprintf(stderr, "[trace:compile] %*s']' (loop end)\n",
				brainfuck_ir_trace_compile_depth * 2, "");
#endif
			break;
		case BRAINFUCK_TOKEN_BREAK:
			brainfuck_ir_push(ir, BRAINFUCK_IR_BREAK, 0);
			break;
		default:
			break;
		}
		instruction = instruction->next;
	}
}

/**
 * Compiles the given linked list of parsed instructions into a flat
 * 	intermediate representation.
 *
 * @param root The start of the linked list of instructions you want
 * 	to compile.
 * @return The compiled intermediate representation.
 */
BrainfuckIR * brainfuck_ir_compile(BrainfuckInstruction *root) {
	BrainfuckIR *ir = (BrainfuckIR *) malloc(sizeof(BrainfuckIR));
	ir->size = 0;
	ir->capacity = BRAINFUCK_IR_INITIAL_CAPACITY;
	ir->instructions = (BrainfuckIRInstruction *) malloc(
		ir->capacity * sizeof(BrainfuckIRInstruction));

	brainfuck_ir_compile_list(ir, root);
	brainfuck_ir_push(ir, BRAINFUCK_IR_HALT, 0);

	return ir;
}

#ifdef BRAINFUCK_EXTENSION_TRACE
/**
 * Returns a human-readable name for the given opcode.
 *
 * @param opcode The opcode to name.
 * @return The name of the opcode.
 */
static const char * brainfuck_ir_opcode_name(BrainfuckIROpcode opcode) {
	switch (opcode) {
	case BRAINFUCK_IR_ADD: return "ADD";
	case BRAINFUCK_IR_MOVE: return "MOVE";
	case BRAINFUCK_IR_OUT: return "OUT";
	case BRAINFUCK_IR_IN: return "IN";
	case BRAINFUCK_IR_JZ: return "JZ";
	case BRAINFUCK_IR_JNZ: return "JNZ";
	case BRAINFUCK_IR_BREAK: return "BREAK";
	case BRAINFUCK_IR_HALT: return "HALT";
	case BRAINFUCK_IR_SET: return "SET";
	case BRAINFUCK_IR_NOP: return "NOP";
	default: return "?";
	}
}

/**
 * Prints the entire intermediate representation to stderr.
 *
 * @param ir The intermediate representation to dump.
 */
static void brainfuck_ir_dump(BrainfuckIR *ir) {
	unsigned long counts[BRAINFUCK_IR_NOP + 1] = {0};
	size_t i;

	for (i = 0; i < ir->size; i++)
		counts[ir->instructions[i].opcode]++;

	fprintf(stderr, "[trace:ir-dump] %zu instructions:", ir->size);
	for (i = 0; i <= BRAINFUCK_IR_NOP; i++) {
		if (counts[i] == 0)
			continue;
		fprintf(stderr, " %s=%lu", brainfuck_ir_opcode_name((BrainfuckIROpcode) i), counts[i]);
	}
	fprintf(stderr, "\n");
}
#endif

/**
 * Rewrites "clear loops" - a loop of the form [-] or [+] that consists of a
 * 	single ADD with an odd operand - into a single BRAINFUCK_IR_SET 0
 * 	instruction, turning the JZ/JNZ pair into no-ops.
 *
 * An odd operand is required because only then is gcd(operand, 256) == 1,
 * 	guaranteeing the loop always terminates with the cell at zero
 * 	regardless of its starting value.
 *
 * @param ir The intermediate representation to rewrite in place.
 */
static void brainfuck_ir_optimize_clear_loops(BrainfuckIR *ir) {
	size_t i;
	for (i = 0; i + 2 < ir->size; i++) {
		BrainfuckIRInstruction *jz = &ir->instructions[i];
		BrainfuckIRInstruction *body = &ir->instructions[i + 1];
		BrainfuckIRInstruction *jnz = &ir->instructions[i + 2];

		if (jz->opcode != BRAINFUCK_IR_JZ || jnz->opcode != BRAINFUCK_IR_JNZ)
			continue;
		if (jz->operand != (long) (i + 3) || jnz->operand != (long) i)
			continue;
		if (body->opcode != BRAINFUCK_IR_ADD || (body->operand % 2) == 0)
			continue;

		jz->opcode = BRAINFUCK_IR_SET;
		jz->operand = 0;
		body->opcode = BRAINFUCK_IR_NOP;
		jnz->opcode = BRAINFUCK_IR_NOP;
	}
}

/**
 * Folds a BRAINFUCK_IR_SET instruction that is immediately followed (modulo
 * 	NOPs) by an BRAINFUCK_IR_ADD on the same cell into a single SET,
 * 	eliminating the redundant ADD. This commonly triggers right after
 * 	clear-loop rewriting, e.g. "[-]+++" becomes "SET 3" instead of
 * 	"SET 0; ADD 3".
 *
 * @param ir The intermediate representation to rewrite in place.
 */
static void brainfuck_ir_optimize_fold_set_add(BrainfuckIR *ir) {
	size_t i, j;
	for (i = 0; i < ir->size; i++) {
		if (ir->instructions[i].opcode != BRAINFUCK_IR_SET)
			continue;
		j = i + 1;
		while (j < ir->size && ir->instructions[j].opcode == BRAINFUCK_IR_NOP)
			j++;
		if (j < ir->size && ir->instructions[j].opcode == BRAINFUCK_IR_ADD) {
			ir->instructions[i].operand += ir->instructions[j].operand;
			ir->instructions[j].opcode = BRAINFUCK_IR_NOP;
		}
	}
}

/**
 * Compacts the intermediate representation by removing all
 * 	BRAINFUCK_IR_NOP instructions, remapping the jump targets of the
 * 	remaining BRAINFUCK_IR_JZ/BRAINFUCK_IR_JNZ instructions accordingly.
 *
 * @param ir The intermediate representation to compact in place.
 */
static void brainfuck_ir_optimize_compact(BrainfuckIR *ir) {
	size_t *remap = (size_t *) malloc(ir->size * sizeof(size_t));
	size_t i, write = 0;

	for (i = 0; i < ir->size; i++) {
		remap[i] = write;
		if (ir->instructions[i].opcode != BRAINFUCK_IR_NOP)
			write++;
	}

	write = 0;
	for (i = 0; i < ir->size; i++) {
		if (ir->instructions[i].opcode == BRAINFUCK_IR_NOP)
			continue;
		ir->instructions[write] = ir->instructions[i];
		if (ir->instructions[write].opcode == BRAINFUCK_IR_JZ ||
				ir->instructions[write].opcode == BRAINFUCK_IR_JNZ)
			ir->instructions[write].operand = (long) remap[ir->instructions[write].operand];
		write++;
	}
	ir->size = write;

	free(remap);
}

/**
 * Runs a series of peephole optimization passes over the given intermediate
 * 	representation in place.
 *
 * @param ir The intermediate representation to optimize.
 */
void brainfuck_ir_optimize(BrainfuckIR *ir) {
	if (ir == NULL)
		return;
	brainfuck_ir_optimize_clear_loops(ir);
	brainfuck_ir_optimize_fold_set_add(ir);
	brainfuck_ir_optimize_compact(ir);
}

/**
 * Executes the given intermediate representation.
 *
 * @param ir The intermediate representation you want to execute.
 * @param context The context of this execution that contains the tape and
 *	other execution related variables.
 */
void brainfuck_ir_execute(BrainfuckIR *ir, BrainfuckExecutionContext *context) {
	size_t ip;
	long index;
	BrainfuckIRInstruction *instruction;
#ifdef BRAINFUCK_EXTENSION_TRACE
	BrainfuckIRProfileEntry *profile;
	double trace_exec_start;
	double trace_instr_start;
#define BRAINFUCK_IR_PROFILE_HIT() do { \
		profile[ip].time += brainfuck_ir_trace_now() - trace_instr_start; \
		profile[ip].hits++; \
	} while (0)
#define BRAINFUCK_IR_PROFILE_FINISH() do { \
		brainfuck_ir_dump_profile(ir, profile, brainfuck_ir_trace_now() - trace_exec_start); \
		free(profile); \
	} while (0)
#else
#define BRAINFUCK_IR_PROFILE_HIT() ((void) 0)
#define BRAINFUCK_IR_PROFILE_FINISH() ((void) 0)
#endif

	if (ir == NULL || context == NULL)
		return;

#ifdef BRAINFUCK_EXTENSION_TRACE
	brainfuck_ir_dump(ir);
	profile = (BrainfuckIRProfileEntry *) calloc(ir->size, sizeof(BrainfuckIRProfileEntry));
	trace_exec_start = brainfuck_ir_trace_now();
#endif

	ip = 0;
	while (ip < ir->size) {
		instruction = &ir->instructions[ip];
#ifdef BRAINFUCK_EXTENSION_TRACE
		trace_instr_start = brainfuck_ir_trace_now();
#endif
		switch (instruction->opcode) {
		case BRAINFUCK_IR_ADD:
			context->tape[context->tape_index] += instruction->operand;
			break;
		case BRAINFUCK_IR_MOVE:
			if (instruction->operand >= 0) {
				if (instruction->operand >= INT_MAX - (long) context->tape_size ||
						(long) context->tape_index + instruction->operand >= (long) context->tape_size) {
					fprintf(stderr, "error: tape memory out of bounds (overrun)\nexceeded the tape size of %zd cells\n", context->tape_size);
					exit(EXIT_FAILURE);
				}
			} else {
				if (-instruction->operand >= INT_MAX - (long) context->tape_size ||
						(long) context->tape_index + instruction->operand < 0) {
					fprintf(stderr, "error: tape memory out of bounds (underrun)\nundershot the tape size of %zd cells\n", context->tape_size);
					exit(EXIT_FAILURE);
				}
			}
			context->tape_index += instruction->operand;
			break;
		case BRAINFUCK_IR_OUT:
			for (index = 0; index < instruction->operand; index++)
				context->output_handler(context->tape[context->tape_index]);
			break;
		case BRAINFUCK_IR_IN:
			for (index = 0; index < instruction->operand; index++) {
				char input = context->input_handler();
				if (input == EOF) {
					if (BRAINFUCK_EOF_BEHAVIOR != 1)
						context->tape[context->tape_index] = BRAINFUCK_EOF_BEHAVIOR;
				} else {
					context->tape[context->tape_index] = input;
				}
			}
			break;
		case BRAINFUCK_IR_JZ:
			if (context->tape[context->tape_index] == 0) {
				BRAINFUCK_IR_PROFILE_HIT();
				ip = (size_t) instruction->operand;
				continue;
			}
			break;
		case BRAINFUCK_IR_JNZ:
			if (context->tape[context->tape_index] != 0) {
				BRAINFUCK_IR_PROFILE_HIT();
				ip = (size_t) instruction->operand;
				continue;
			}
			break;
		case BRAINFUCK_IR_BREAK: {
			long low = context->tape_index - 10;
			long high;
			if (low < 0) low = 0;
			high = low + 21;
			if (high >= (long) context->tape_size)
				high = context->tape_size - 1;
			for (index = low; index < high; index++)
				printf("%li\t", index);
			printf("\n");
			for (index = low; index < high; index++)
				printf("%d\t", context->tape[index]);
			printf("\n");
			for (index = low; index < high; index++)
				if (index == context->tape_index)
					printf("^\t");
				else
					printf(" \t");
			printf("\n");
			break;
		}
		case BRAINFUCK_IR_SET:
			context->tape[context->tape_index] = instruction->operand;
			break;
		case BRAINFUCK_IR_NOP:
			break;
		case BRAINFUCK_IR_HALT:
			BRAINFUCK_IR_PROFILE_HIT();
			BRAINFUCK_IR_PROFILE_FINISH();
			return;
		default:
			BRAINFUCK_IR_PROFILE_HIT();
			BRAINFUCK_IR_PROFILE_FINISH();
			return;
		}

		BRAINFUCK_IR_PROFILE_HIT();

		if (context->shouldStop == 1) {
			BRAINFUCK_IR_PROFILE_FINISH();
			return;
		}

		ip++;
	}
	BRAINFUCK_IR_PROFILE_FINISH();
#undef BRAINFUCK_IR_PROFILE_HIT
#undef BRAINFUCK_IR_PROFILE_FINISH
}

/**
 * Destroys the given intermediate representation.
 *
 * @param ir The intermediate representation to destroy.
 */
void brainfuck_ir_destroy(BrainfuckIR *ir) {
	if (ir == NULL)
		return;
	free(ir->instructions);
	free(ir);
}
