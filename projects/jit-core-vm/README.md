# JitCore VM

## Architecture
JitCore VM is a high-performance, zero-dependency C11 register-based virtual machine and dynamic compilation engine. It bridges the gap between high-level bytecode interpreters and low-level native execution by exposing explicit control over executable memory allocation, static bytecode verification, hot-spot profiling, and x86_64 machine code emission. The architecture is cleanly divided into modular subsystems:

1. **Instruction Set & Bytecode Representation**: A 64-bit fixed-width RISC instruction word format that encodes opcodes, source/destination registers, and immediate values uniformly. This eliminates parsing ambiguity and allows O(1) instruction decoding.
2. **Static Bytecode Verifier**: A multi-pass control-flow and data-flow analyzer. It builds a directed acyclic graph (or control flow graph) of basic blocks, verifies register initialization status, checks jump targets against valid code boundaries, and enforces strict type and stack safety prior to execution.
3. **Virtual Machine Interpreter**: A 16-register (64-bit general purpose) register-based execution engine. It maintains explicit program state, condition flags, execution counts per basic block, and handles traps gracefully (such as division by zero or invalid opcode execution).
4. **Executable Memory Manager**: An OS-native wrapper around `mmap` (on POSIX) or `VirtualAlloc` (on Windows) that allocates anonymous memory pages, handles alignment, and transitions page protections between `PROT_READ | PROT_WRITE` (during code emission) and `PROT_READ | PROT_EXEC` (during native execution).
5. **Hot-Spot Profiler**: Monitors loop execution frequency and backward branch iteration counts. Once a threshold is crossed, it flags the code block as hot and triggers the JIT compiler.
6. **Lightweight JIT Compiler**: Translates virtual RISC instructions directly into host x86_64 machine code bytes in executable memory, enabling native execution speeds without heavy intermediate representations or external toolchains like LLVM.
7. **Interactive Step Debugger**: Provides inspection capabilities for all 16 general-purpose registers, program counters, memory disassembly, and single-stepping through bytecode or native execution.

## Algorithms and Data Structures
- **Control Flow Analysis**: Implements linear scan basic block partitioning. Jump targets are validated against a sorted index array of instruction offsets to guarantee O(log N) verification time per branch.
- **Register Liveness & Initialization Tracking**: Uses bitsets (uint64_t masks) per basic block to track which of the 16 registers have been definitively written before being read, catching uninitialized read errors statically.
- **Direct Threaded Interpreter Dispatch**: The interpreter uses a fast switch-case loop with predictable branch profiling.
- **x86_64 Code Generation**: Maps virtual registers `R0-R15` to physical x86_64 registers (`RAX`, `RBX`, `RCX`, `RDX`, `RSI`, `RDI`, `RBP`, `RSP`, `R8-R15`). Implements immediate loading, arithmetic operations (`ADD`, `SUB`, `MUL`, `DIV`), conditional branching (`JEQ`, `JNE`, `JLT`), and function returns.

## Invariants
- **Executable Protection**: No memory page is ever simultaneously writable and executable (`W^X` policy is strictly enforced).
- **Register Bounds**: All register indices accessed by bytecode must lie strictly in the range `[0, 15]`.
- **Code Integrity**: Bytecode execution and JIT compilation refuse to run if the static verifier reports any structural, bounds, or initialization error.
- **Memory Safety**: All heap allocations are tracked; clean teardown functions free all state, bytecode streams, and executable mappings without leaks.

## Build and Run
To build the project and run the test suites:
```bash
make all
./jitcore_cli run examples/factorial.jit
```

## Testing
JitCore VM includes rigorous unit and integration test suites (`test_engine` and `test_integration`) featuring over 20 explicit assertion checkpoints per suite. Tests validate:
- Arithmetic correctness across all 16 registers.
- Static verifier rejection of malformed bytecodes and out-of-bounds jumps.
- Executable memory allocation and protection flags.
- JIT compilation native execution parity with interpreter results.
- Graceful trapping on division by zero.

## Security and Privacy
- Operates entirely locally with zero network access or telemetry.
- Enforces strict memory protection (`W^X`) to prevent arbitrary code injection attacks during execution phases.
- Validates all input sizes and instruction boundaries to prevent buffer overflows.

## Performance Characteristics
- Zero dynamic heap allocation during the core interpreter execution loop.
- O(1) register access via a fixed array inside the VM context structure.
- JIT-compiled native blocks execute up to 10x faster than interpreter loops for compute-heavy loops.

## Limitations
- Supports x86_64 host architectures exclusively for native JIT code emission (falls back to interpreter on other architectures).
- Fixed instruction word format limits immediate values to 32 bits signed.
- Maximum program size is bounded by pre-allocated code segment capacity.
