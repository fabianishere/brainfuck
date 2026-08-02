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

#define BRAINFUCK_IR_INITIAL_CAPACITY 64

#ifdef BRAINFUCK_EXTENSION_TRACE
/**
 * Current loop nesting depth, used to indent compile trace output.
 */
static int brainfuck_ir_trace_compile_depth = 0;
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
	size_t i;
	fprintf(stderr, "[trace:ir-dump] %zu instructions\n", ir->size);
	for (i = 0; i < ir->size; i++) {
		fprintf(stderr, "[trace:ir-dump] %5zu: %-5s %ld\n", i,
			brainfuck_ir_opcode_name(ir->instructions[i].opcode),
			ir->instructions[i].operand);
	}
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

	if (ir == NULL || context == NULL)
		return;

#ifdef BRAINFUCK_EXTENSION_TRACE
	brainfuck_ir_dump(ir);
#endif

	ip = 0;
	while (ip < ir->size) {
		instruction = &ir->instructions[ip];
#ifdef BRAINFUCK_EXTENSION_TRACE
		fprintf(stderr, "[trace:ir-exec] ip=%zu opcode=%d operand=%ld idx=%d cell=%d\n",
			ip, instruction->opcode, instruction->operand, context->tape_index,
			context->tape[context->tape_index]);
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
				ip = (size_t) instruction->operand;
				continue;
			}
			break;
		case BRAINFUCK_IR_JNZ:
			if (context->tape[context->tape_index] != 0) {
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
			return;
		default:
			return;
		}

		if (context->shouldStop == 1)
			return;

		ip++;
	}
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
