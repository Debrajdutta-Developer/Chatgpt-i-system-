#ifndef JITCORE_ENGINE_H
#define JITCORE_ENGINE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define JIT_NUM_REGISTERS 16
#define JIT_MAX_CODE_SIZE 4096
#define JIT_HOT_THRESHOLD 5

typedef enum {
    OP_HALT = 0,
    OP_MOV_IMM,
    OP_MOV_REG,
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_CMP,
    OP_JMP,
    OP_JEQ,
    OP_JNE,
    OP_JLT,
    OP_PRINT,
    OP_CALL,
    OP_RET
} JitOpcode;

typedef struct {
    uint8_t opcode;
    uint8_t rd;
    uint8_t rs;
    int32_t imm;
} JitInstruction;

typedef enum {
    ERR_OK = 0,
    ERR_INVALID_OPCODE,
    ERR_UNINITIALIZED_REG,
    ERR_STACK_OVERFLOW,
    ERR_STACK_UNDERFLOW,
    ERR_DIV_BY_ZERO,
    ERR_OUT_OF_BOUNDS_JUMP,
    ERR_MEMORY_ALLOC,
    ERR_VERIFIER_FAILED
} JitError;

typedef struct {
    uint64_t registers[JIT_NUM_REGISTERS];
    uint64_t ip;
    uint64_t flags;
    uint32_t execution_count;
    bool halted;
    JitError error;
} JitVM;

typedef struct {
    JitInstruction instructions[JIT_MAX_CODE_SIZE];
    size_t count;
    uint32_t hot_counters[JIT_MAX_CODE_SIZE];
    bool jit_compiled[JIT_MAX_CODE_SIZE];
    void *native_code_page;
    size_t native_code_size;
} JitCodeSegment;

typedef struct {
    JitVM vm;
    JitCodeSegment code;
    bool jit_enabled;
} JitEngine;

void jit_engine_init(JitEngine *engine, bool enable_jit);
void jit_engine_free(JitEngine *engine);

JitError jit_assemble_instruction(JitCodeSegment *segment, uint8_t opcode, uint8_t rd, uint8_t rs, int32_t imm);
JitError jit_verify_code(const JitCodeSegment *segment);
JitError jit_execute(JitEngine *engine);

void *jit_allocate_exec_page(size_t size);
void jit_free_exec_page(void *ptr, size_t size);
JitError jit_compile_to_native(JitCodeSegment *segment);

const char *jit_strerror(JitError err);

#endif
