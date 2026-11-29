# ShadowSanitizer

ShadowSanitizer is a zero-dependency C11 runtime heap shadow memory tracking engine and custom memory allocator. Designed for systems programmers building high-reliability native C tools, it intercepts allocations, poisons redzone boundaries, tracks initialization states, and captures stack unwinding frames to instantly trap memory corruptions, out-of-bounds accesses, use-after-free bugs, and uninitialized reads without relying on heavy external instrumentation or binary translators.

## Architecture

ShadowSanitizer operates by managing a direct-mapped virtual shadow memory space alongside the standard heap. The architecture is split into four distinct layers:
1. **Memory Mapper & Allocator (`src/engine.c`)**: Manages custom heap chunks aligned to page boundaries using `mmap`/`munmap` (or fallback page allocation wrappers), padding allocations with configurable redzones and embedding precise size metadata.
2. **Shadow State Bitmap Engine (`src/engine.h`)**: Implements a 1:8 shadow memory scaling factor. Every 8 bytes of application heap memory correspond to 1 byte of shadow state flags (Clean, Poisoned, Redzone, Freed, Uninitialized).
3. **Validation & Check Engine**: Intercepts every read/write validation request (simulated or direct via pointer checks) to ensure shadow bits permit access. Traps faults immediately upon detecting invariant violations.
4. **Diagnostics & Reporting (`src/main.c`, `tests/`)**: Provides stack trace capture via builtin frame pointers, leak scanning at shutdown, and deterministic regression test suites.

## Algorithms and Data Structures

- **Shadow Mapping**: The shadow address space is computed via a deterministic bit shift and offset mask from the user pointer: `shadow_addr = (void*)(((uintptr_t)ptr >> 3) + SHADOW_OFFSET)`. This enables $O(1)$ constant time translation from any user pointer to its corresponding shadow status byte.
- **Redzone Padding**: Every allocation is framed by 16-byte pre- and post-allocation redzones. These redzones are marked with specific shadow bit patterns (`0xFA`) that trigger immediate fatal assertions when touched.
- **Metadata Header**: Each block stores an internal control header immediately preceding the user payload, containing block size, magic canary values, allocation stack traces, and status flags. The header itself is protected by adjacent shadow markers.
- **Leak Scanner**: Maintains an intrusive doubly-linked list of all active allocation chunks. At shutdown, it traverses the list to flag unfreed blocks and outputs diagnostic reports.

## Invariants

1. **Redzone Invariant**: Any access to an address marked as `SHADOW_REDZONE` (`0xFA`) or `SHADOW_FREED` (`0xFB`) must trigger an immediate assertion failure and dump diagnostics.
2. **Initialization Invariant**: Reading from an address marked as `SHADOW_UNINIT` (`0x55`) triggers an uninitialized read violation unless explicitly cleared by a write operation.
3. **Alignment Invariant**: All custom allocations maintain strict 16-byte alignment to guarantee SIMD safety and predictable bitwise shadow offsets.
4. **Size Integrity Invariant**: Chunk header size fields must match internal verification tags and never exceed allocated page boundaries, preventing metadata corruption.

## Build and Run

To build and run ShadowSanitizer along with its verification test suites, use standard C11 compiler flags (`-Wall -Wextra -Werror -pedantic -O2`):

```bash
# Compile the main engine binary
gcc -std=c11 -Wall -Wextra -Werror -pedantic src/main.c src/engine.c -o shadowsani

# Run the CLI tool
./shadowsani

# Compile and execute unit tests
gcc -std=c11 -Wall -Wextra -Werror -pedantic tests/test_engine.c src/engine.c -o test_engine
./test_engine

# Compile and execute integration fault-injection tests
gcc -std=c11 -Wall -Wextra -Werror -pedantic tests/test_integration.c src/engine.c -o test_integration
./test_integration
```

## Testing

ShadowSanitizer features two dedicated testing harnesses:
- **Unit Tests (`tests/test_engine.c`)**: Verifies core allocator mechanics, shadow map translations, allocation lifecycle transitions, state flags, and alignment guarantees. Contains over 10 explicit assertion checkpoints.
- **Integration Fault-Injection Tests (`tests/test_integration.c`)**: Simulates aggressive failure modes including out-of-bounds writes into redzones, use-after-free accesses, double-free attempts, uninitialized reads, and memory leak detection. Contains over 10 explicit assertion checkpoints ensuring correct error isolation.

## Security and Privacy

ShadowSanitizer executes entirely locally within the process address space. It does not perform any public network calls, write external logs containing sensitive user data, execute subshells, or invoke dynamic code generation. All memory operations are isolated to heap allocations managed directly through system primitives.

## Performance Characteristics

- **Time Complexity**: $O(1)$ for shadow address translation, $O(1)$ for allocation tracking, and $O(N)$ for leak scanning where $N$ is the number of active heap nodes.
- **Space Overhead**: Approximately 12.5% shadow memory overhead (1 byte per 8 payload bytes) plus fixed 32-byte chunk headers and 16-byte redzones per allocation.
- **Locality**: Shadow memory is tightly packed to maximize CPU cache utilization during validation checks.

## Limitations

- ShadowSanitizer relies on manual or instrumented pointer validation checks for unmanaged pointer arithmetic. Automatic instrumentation of arbitrary raw pointer dereferences requires compiler plugin integration, which is simulated here via explicit engine validation hooks (`shadow_validate_access`).
- Maximum heap size is bounded by the virtual memory layout offset configuration.
