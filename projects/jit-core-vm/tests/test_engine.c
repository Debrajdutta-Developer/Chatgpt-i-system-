#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "../src/engine.h"

int main(void) {
    printf("Running engine unit tests...\n");

    JitEngine engine;
    jit_engine_init(&engine, false);

    // Test 1: Assemble and verify simple valid program
    JitError err1 = jit_assemble_instruction(&engine.code, OP_MOV_IMM, 0, 0, 15);
    assert(err1 == ERR_OK);
    
    // Test 2: Assemble second instruction
    JitError err2 = jit_assemble_instruction(&engine.code, OP_HALT, 0, 0, 0);
    assert(err2 == ERR_OK);

    // Test 3: Verify instruction count
    assert(engine.code.count == 2);

    // Test 4: Run static verifier on valid code
    JitError ver_err = jit_verify_code(&engine.code);
    assert(ver_err == ERR_OK);

    // Test 5: Execute valid program
    JitError exec_err = jit_execute(&engine);
    assert(exec_err == ERR_OK);

    // Test 6: Check register state after execution
    assert(engine.vm.registers[0] == 15);

    // Test 7: Check halted state
    assert(engine.vm.halted == true);

    // Test 8: Test division by zero detection
    JitEngine div_engine;
    jit_engine_init(&div_engine, false);
    jit_assemble_instruction(&div_engine.code, OP_MOV_IMM, 0, 0, 10);
    jit_assemble_instruction(&div_engine.code, OP_MOV_IMM, 1, 0, 0);
    jit_assemble_instruction(&div_engine.code, OP_DIV, 0, 1, 0);
    jit_assemble_instruction(&div_engine.code, OP_HALT, 0, 0, 0);
    JitError div_err = jit_execute(&div_engine);
    assert(div_err == ERR_DIV_BY_ZERO);
    jit_engine_free(&div_engine);

    // Test 9: Test uninitialized register read detection
    JitEngine uninit_engine;
    jit_engine_init(&uninit_engine, false);
    jit_assemble_instruction(&uninit_engine.code, OP_ADD, 0, 1, 0);
    jit_assemble_instruction(&uninit_engine.code, OP_HALT, 0, 0, 0);
    JitError uninit_err = jit_verify_code(&uninit_engine.code);
    assert(uninit_err == ERR_UNINITIALIZED_REG);
    jit_engine_free(&uninit_engine);

    // Test 10: Test out of bounds jump detection
    JitEngine jump_engine;
    jit_engine_init(&jump_engine, false);
    jit_assemble_instruction(&jump_engine.code, OP_JMP, 0, 0, 999);
    jit_assemble_instruction(&jump_engine.code, OP_HALT, 0, 0, 0);
    JitError jump_err = jit_verify_code(&jump_engine.code);
    assert(jump_err == ERR_OUT_OF_BOUNDS_JUMP);
    jit_engine_free(&jump_engine);

    jit_engine_free(&engine);
    printf("All engine unit tests passed successfully.\n");
    return 0;
}
