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
#ifndef BRAINFUCK_IR_H
#define BRAINFUCK_IR_H

#include <stddef.h>

#include <brainfuck.h>

/**
 * The opcodes of the brainfuck intermediate representation.
 */
typedef enum BrainfuckIROpcode {
	BRAINFUCK_IR_ADD,
	BRAINFUCK_IR_MOVE,
	BRAINFUCK_IR_OUT,
	BRAINFUCK_IR_IN,
	BRAINFUCK_IR_JZ,
	BRAINFUCK_IR_JNZ,
	BRAINFUCK_IR_BREAK,
	BRAINFUCK_IR_HALT,
	/**
	 * Sets the current cell to an absolute value (operand). Emitted by the
	 * 	optimizer in place of "clear loops" such as [-] and [+].
	 */
	BRAINFUCK_IR_SET,
	/**
	 * A no-op, left behind by the optimizer where an instruction was
	 * 	eliminated but the surrounding jump targets have not been
	 * 	recomputed yet.
	 */
	BRAINFUCK_IR_NOP,
	/**
	 * Multiplies the current cell by a constant factor (operand2) and adds
	 * 	the result to the cell at a fixed offset (operand) from the
	 * 	current pointer. Emitted by the optimizer in place of "multiply
	 * 	loops" such as [->+++<], collapsing an O(n) loop into O(1) work.
	 */
	BRAINFUCK_IR_MULADD,
	/**
	 * If the current cell is non-zero, sets the cell at a fixed offset
	 * 	(operand) from the current pointer to an absolute value
	 * 	(operand2). Emitted when recursively collapsing a multiply loop
	 * 	whose body itself contains an already-collapsed nested loop (a
	 * 	BRAINFUCK_IR_SET): since that inner write happens identically on
	 * 	every iteration of the outer loop, its net effect after N
	 * 	iterations is just "did it run at least once", which is exactly
	 * 	what the current cell (the outer loop's own counter, read before
	 * 	it is zeroed) tells us.
	 */
	BRAINFUCK_IR_CSET,
	/**
	 * Sentinel marking the number of opcodes. Not a real instruction;
	 * 	used to size per-opcode arrays (e.g. in the trace/profile code).
	 */
	BRAINFUCK_IR_OPCODE_COUNT
} BrainfuckIROpcode;

/**
 * A single instruction of the intermediate representation.
 */
typedef struct BrainfuckIRInstruction {
	/**
	 * The opcode of this instruction.
	 */
	BrainfuckIROpcode opcode;
	/**
	 * The operand of this instruction. For BRAINFUCK_IR_ADD and
	 * 	BRAINFUCK_IR_MOVE, the signed delta to apply. For
	 * 	BRAINFUCK_IR_OUT and BRAINFUCK_IR_IN, the repeat count.
	 * 	For BRAINFUCK_IR_JZ and BRAINFUCK_IR_JNZ, the index of the
	 * 	instruction to jump to. For BRAINFUCK_IR_MULADD, the offset
	 * 	(relative to the current pointer) of the cell to add to.
	 */
	long operand;
	/**
	 * Second operand. For BRAINFUCK_IR_MULADD, the constant factor to
	 * 	multiply the current cell by before adding it to the cell at
	 * 	operand. For BRAINFUCK_IR_CSET, the absolute value to write.
	 */
	long operand2;
} BrainfuckIRInstruction;

/**
 * A flat, linear intermediate representation of a brainfuck program with
 * 	resolved loop jump targets.
 */
typedef struct BrainfuckIR {
	/**
	 * The array of instructions.
	 */
	BrainfuckIRInstruction *instructions;
	/**
	 * The amount of instructions in the array.
	 */
	size_t size;
	/**
	 * The capacity of the instructions array.
	 */
	size_t capacity;
} BrainfuckIR;

/**
 * Compiles the given linked list of parsed instructions into a flat
 * 	intermediate representation.
 *
 * @param root The start of the linked list of instructions you want
 * 	to compile.
 * @return The compiled intermediate representation.
 */
BrainfuckIR * brainfuck_ir_compile(struct BrainfuckInstruction *root);

/**
 * Runs a series of peephole optimization passes over the given intermediate
 * 	representation in place, e.g. rewriting "clear loops" like [-] into a
 * 	single BRAINFUCK_IR_SET instruction, rewriting "multiply loops" like
 * 	[->+++<] into BRAINFUCK_IR_MULADD instructions, and eliminating dead
 * 	instructions.
 *
 * @param ir The intermediate representation to optimize.
 */
void brainfuck_ir_optimize(BrainfuckIR *ir);

/**
 * Executes the given intermediate representation.
 *
 * @param ir The intermediate representation you want to execute.
 * @param context The context of this execution that contains the tape and
 *	other execution related variables.
 */
void brainfuck_ir_execute(BrainfuckIR *ir, struct BrainfuckExecutionContext *context);

/**
 * Destroys the given intermediate representation.
 *
 * @param ir The intermediate representation to destroy.
 */
void brainfuck_ir_destroy(BrainfuckIR *ir);

#endif /* BRAINFUCK_IR_H */
