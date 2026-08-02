#include <stdio.h>
#include <stdlib.h>
#include <brainfuck.h>
#include <brainfuck_ir.h>

/**
 * Smoke test running a simple "Hello World" brainfuck program.
 */
int main() {
    BrainfuckState *state = brainfuck_state();
    BrainfuckExecutionContext *context = brainfuck_context(BRAINFUCK_TAPE_SIZE);
    BrainfuckInstruction *instruction = brainfuck_parse_string("++++++++[>++++[>++>+++>+++>+<<<<-]>+>+>->>+[<]<-]>>.>---.+++++++..+++.>>.<-.<.++"
                                                               "+.------.--------.>>+.>++.");
    BrainfuckIR *ir;
    brainfuck_add(state, instruction);
    ir = brainfuck_ir_compile(state->root);
    brainfuck_ir_execute(ir, context);
    brainfuck_ir_destroy(ir);
    brainfuck_destroy_context(context);
    brainfuck_destroy_state(state);
    return EXIT_SUCCESS;
}