#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "../src/engine.h"

int main(void) {
    printf("Running engine integration tests...\n");

    // Integration Test: Arithmetic loop and conditional branch
    JitEngine engine;
    jit_engine_init(&engine, true);

    // R0 = 0
    JitError e1 = jit_assemble_instruction(&engine.code, OP_MOV_IMM, 0, 0, 0);
    assert(e1 == ERR_OK);
    // R1 = 1
    JitError e2 = jit_assemble_instruction(&engine.code, OP_MOV_IMM, 1, 0, 1);
    assert(e2 == ERR_OK);
    // R2 = 3 (Loop limit)
    JitError e3 = jit_assemble_instruction(&engine.code, OP_MOV_IMM, 2, 0, 3);
    assert(e3 == ERR_OK);
    // Loop start (Index 3): ADD R0, R1
    size_t loop_start = engine.code.count;
    JitError e4 = jit_assemble_instruction(&engine.code, OP_ADD, 0, 1, 0);
    assert(e4 == ERR_OK);
    // CMP R0, R2
    JitError e5 = jit_assemble_instruction(&engine.code, OP_CMP, 0, 2, 0);
    assert(e5 == ERR_OK);
    // JNE loop_start (Index 3)
    JitError e6 = jit_assemble_instruction(&engine.code, OP_JNE, 0, 0, (int32_t)loop_start);
    assert(e6 == ERR_OK);
    // HALT
    JitError e7 = jit_assemble_instruction(&engine.code, OP_HALT, 0, 0, 0);
    assert(e7 == ERR_OK);

    // Assert total instructions assembled
    assert(engine.code.count == 7);

    // Execute program
    JitError run_err = jit_execute(&engine);
    assert(run_err == ERR_OK);

    // Assert final accumulator state R0 == 3
    assert(engine.vm.registers[0] == 3);

    // Assert execution count > 0
    assert(engine.vm.execution_count > 0);

    // Assert halted flag is true
    assert(engine.vm.halted == true);

    // Assert JIT code page was allocated
    assert(engine.code.native_code_page != NULL);

    // Assert hot-spot detection on loop start
    assert(engine.code.hot_counters[loop_start] > 0);

    jit_engine_free(&engine);

    printf("All engine integration tests passed successfully.\n");
    return 0;
}
