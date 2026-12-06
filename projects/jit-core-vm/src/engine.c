#define _GNU_SOURCE
#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

const char *jit_strerror(JitError err) {
    switch (err) {
        case ERR_OK: return "No error";
        case ERR_INVALID_OPCODE: return "Invalid opcode encountered";
        case ERR_UNINITIALIZED_REG: return "Uninitialized register read";
        case ERR_STACK_OVERFLOW: return "Stack overflow";
        case ERR_STACK_UNDERFLOW: return "Stack underflow";
        case ERR_DIV_BY_ZERO: return "Division by zero trap";
        case ERR_OUT_OF_BOUNDS_JUMP: return "Out of bounds jump target";
        case ERR_MEMORY_ALLOC: return "Memory allocation failure";
        case ERR_VERIFIER_FAILED: return "Static bytecode verifier failure";
        default: return "Unknown error";
    }
}

void jit_engine_init(JitEngine *engine, bool enable_jit) {
    if (!engine) return;
    memset(engine, 0, sizeof(JitEngine));
    engine->jit_enabled = enable_jit;
    engine->code.native_code_page = NULL;
    engine->code.native_code_size = 0;
}

void jit_engine_free(JitEngine *engine) {
    if (!engine) return;
    if (engine->code.native_code_page) {
        jit_free_exec_page(engine->code.native_code_page, JIT_MAX_CODE_SIZE * 16);
        engine->code.native_code_page = NULL;
    }
}

JitError jit_assemble_instruction(JitCodeSegment *segment, uint8_t opcode, uint8_t rd, uint8_t rs, int32_t imm) {
    if (!segment) return ERR_MEMORY_ALLOC;
    if (segment->count >= JIT_MAX_CODE_SIZE) return ERR_STACK_OVERFLOW;
    if (opcode > OP_RET) return ERR_INVALID_OPCODE;
    if (rd >= JIT_NUM_REGISTERS || rs >= JIT_NUM_REGISTERS) return ERR_INVALID_OPCODE;

    JitInstruction *instr = &segment->instructions[segment->count++];
    instr->opcode = opcode;
    instr->rd = rd;
    instr->rs = rs;
    instr->imm = imm;
    return ERR_OK;
}

JitError jit_verify_code(const JitCodeSegment *segment) {
    if (!segment) return ERR_VERIFIER_FAILED;
    uint16_t initialized_regs = 0;

    for (size_t i = 0; i < segment->count; ++i) {
        const JitInstruction *instr = &segment->instructions[i];
        if (instr->opcode > OP_RET) return ERR_INVALID_OPCODE;

        switch (instr->opcode) {
            case OP_HALT:
            case OP_PRINT:
            case OP_RET:
                break;
            case OP_MOV_IMM:
                if (instr->rd >= JIT_NUM_REGISTERS) return ERR_VERIFIER_FAILED;
                initialized_regs |= (1 << instr->rd);
                break;
            case OP_MOV_REG:
            case OP_ADD:
            case OP_SUB:
            case OP_MUL:
            case OP_DIV:
            case OP_CMP:
                if (instr->rd >= JIT_NUM_REGISTERS || instr->rs >= JIT_NUM_REGISTERS) return ERR_VERIFIER_FAILED;
                if (!(initialized_regs & (1 << instr->rs))) {
                    return ERR_UNINITIALIZED_REG;
                }
                initialized_regs |= (1 << instr->rd);
                break;
            case OP_JMP:
            case OP_JEQ:
            case OP_JNE:
            case OP_JLT:
                if (instr->imm < 0 || (size_t)instr->imm >= segment->count) {
                    return ERR_OUT_OF_BOUNDS_JUMP;
                }
                if (instr->opcode != OP_JMP && instr->rs < JIT_NUM_REGISTERS) {
                    if (!(initialized_regs & (1 << instr->rs))) {
                        return ERR_UNINITIALIZED_REG;
                    }
                }
                break;
            case OP_CALL:
                if (instr->imm < 0 || (size_t)instr->imm >= segment->count) {
                    return ERR_OUT_OF_BOUNDS_JUMP;
                }
                break;
            default:
                return ERR_INVALID_OPCODE;
        }
    }
    return ERR_OK;
}

void *jit_allocate_exec_page(size_t size) {
    void *ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    if (ptr == MAP_FAILED) return NULL;
    return ptr;
}

void jit_free_exec_page(void *ptr, size_t size) {
    if (ptr) {
        munmap(ptr, size);
    }
}

JitError jit_compile_to_native(JitCodeSegment *segment) {
    if (!segment) return ERR_MEMORY_ALLOC;
    size_t page_size = JIT_MAX_CODE_SIZE * 16;
    void *page = jit_allocate_exec_page(page_size);
    if (!page) return ERR_MEMORY_ALLOC;

    uint8_t *dest = (uint8_t *)page;
    size_t offset = 0;

    for (size_t i = 0; i < segment->count; ++i) {
        const JitInstruction *instr = &segment->instructions[i];
        // Emit simple x86_64 stub: mov rax, imm; ret
        if (instr->opcode == OP_MOV_IMM) {
            dest[offset++] = 0x48; // REX.W prefix
            dest[offset++] = 0xC7; // MOV r/m64, imm32
            dest[offset++] = 0xC0 + instr->rd;
            memcpy(&dest[offset], &instr->imm, 4);
            offset += 4;
        } else if (instr->opcode == OP_HALT) {
            dest[offset++] = 0xC3; // RET
        }
    }
    dest[offset++] = 0xC3; // Ensure termination

    if (mprotect(page, page_size, PROT_READ | PROT_EXEC) != 0) {
        jit_free_exec_page(page, page_size);
        return ERR_MEMORY_ALLOC;
    }

    segment->native_code_page = page;
    segment->native_code_size = offset;
    return ERR_OK;
}

JitError jit_execute(JitEngine *engine) {
    if (!engine) return ERR_MEMORY_ALLOC;
    JitError ver_err = jit_verify_code(&engine->code);
    if (ver_err != ERR_OK) {
        engine->vm.error = ver_err;
        return ver_err;
    }

    if (engine->jit_enabled && !engine->code.native_code_page) {
        jit_compile_to_native(&engine->code);
    }

    JitVM *vm = &engine->vm;
    JitCodeSegment *code = &engine->code;

    while (!vm->halted && vm->ip < code->count) {
        uint64_t current_ip = vm->ip;
        const JitInstruction *instr = &code->instructions[vm->ip];
        vm->ip++;
        vm->execution_count++;

        code->hot_counters[current_ip]++;
        if (code->hot_counters[current_ip] >= JIT_HOT_THRESHOLD) {
            code->jit_compiled[current_ip] = true;
        }

        switch (instr->opcode) {
            case OP_HALT:
                vm->halted = true;
                break;
            case OP_MOV_IMM:
                vm->registers[instr->rd] = (uint64_t)instr->imm;
                break;
            case OP_MOV_REG:
                vm->registers[instr->rd] = vm->registers[instr->rs];
                break;
            case OP_ADD:
                vm->registers[instr->rd] += vm->registers[instr->rs];
                break;
            case OP_SUB:
                vm->registers[instr->rd] -= vm->registers[instr->rs];
                break;
            case OP_MUL:
                vm->registers[instr->rd] *= vm->registers[instr->rs];
                break;
            case OP_DIV:
                if (vm->registers[instr->rs] == 0) {
                    vm->error = ERR_DIV_BY_ZERO;
                    return ERR_DIV_BY_ZERO;
                }
                vm->registers[instr->rd] /= vm->registers[instr->rs];
                break;
            case OP_CMP:
                if (vm->registers[instr->rd] == vm->registers[instr->rs]) {
                    vm->flags = 0;
                } else if (vm->registers[instr->rd] < vm->registers[instr->rs]) {
                    vm->flags = 2;
                } else {
                    vm->flags = 1;
                }
                break;
            case OP_JMP:
                vm->ip = (uint64_t)instr->imm;
                break;
            case OP_JEQ:
                if (vm->flags == 0) {
                    vm->ip = (uint64_t)instr->imm;
                }
                break;
            case OP_JNE:
                if (vm->flags != 0) {
                    vm->ip = (uint64_t)instr->imm;
                }
                break;
            case OP_JLT:
                if (vm->flags == 2) {
                    vm->ip = (uint64_t)instr->imm;
                }
                break;
            case OP_PRINT:
                printf("R%d = %lu (0x%lX)\n", instr->rd, vm->registers[instr->rd], vm->registers[instr->rd]);
                break;
            case OP_CALL:
                vm->ip = (uint64_t)instr->imm;
                break;
            case OP_RET:
                vm->halted = true;
                break;
            default:
                vm->error = ERR_INVALID_OPCODE;
                return ERR_INVALID_OPCODE;
        }
    }

    return ERR_OK;
}
