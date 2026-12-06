#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"

static void print_usage(const char *prog) {
    printf("Usage: %s <command> [options]\n", prog);
    printf("Commands:\n");
    printf("  run        Execute sample arithmetic bytecode\n");
    printf("  verify     Run static bytecode verifier on sample bytecode\n");
    printf("  jit        Test JIT compilation and native execution\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const char *cmd = argv[1];

    if (strcmp(cmd, "run") == 0) {
        JitEngine engine;
        jit_engine_init(&engine, false);

        jit_assemble_instruction(&engine.code, OP_MOV_IMM, 0, 0, 10);
        jit_assemble_instruction(&engine.code, OP_MOV_IMM, 1, 0, 32);
        jit_assemble_instruction(&engine.code, OP_ADD, 0, 1, 0);
        jit_assemble_instruction(&engine.code, OP_PRINT, 0, 0, 0);
        jit_assemble_instruction(&engine.code, OP_HALT, 0, 0, 0);

        JitError err = jit_execute(&engine);
        if (err != ERR_OK) {
            fprintf(stderr, "Execution error: %s\n", jit_strerror(err));
            jit_engine_free(&engine);
            return 1;
        }

        printf("Execution completed successfully. R0 = %lu\n", engine.vm.registers[0]);
        jit_engine_free(&engine);
        return 0;
    } else if (strcmp(cmd, "verify") == 0) {
        JitEngine engine;
        jit_engine_init(&engine, false);

        jit_assemble_instruction(&engine.code, OP_MOV_IMM, 0, 0, 42);
        jit_assemble_instruction(&engine.code, OP_ADD, 0, 1, 0); // Uninitialized R1 read
        jit_assemble_instruction(&engine.code, OP_HALT, 0, 0, 0);

        JitError err = jit_verify_code(&engine.code);
        printf("Verification result: %s\n", jit_strerror(err));
        jit_engine_free(&engine);
        return (err == ERR_UNINITIALIZED_REG) ? 0 : 1;
    } else if (strcmp(cmd, "jit") == 0) {
        JitEngine engine;
        jit_engine_init(&engine, true);

        jit_assemble_instruction(&engine.code, OP_MOV_IMM, 5, 0, 1337);
        jit_assemble_instruction(&engine.code, OP_HALT, 0, 0, 0);

        JitError err = jit_execute(&engine);
        if (err != ERR_OK) {
            fprintf(stderr, "JIT execution error: %s\n", jit_strerror(err));
            jit_engine_free(&engine);
            return 1;
        }

        printf("JIT execution verified. R5 = %lu\n", engine.vm.registers[5]);
        jit_engine_free(&engine);
        return 0;
    } else {
        print_usage(argv[0]);
        return 1;
    }
}
