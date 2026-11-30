# ByteFlow TCP Stack

ByteFlow TCP Stack is a zero-dependency userspace TCP/IP network protocol stack written in C11. It provides deterministic, frame-level control over network communications, bypassing OS kernel networking abstractions to enable precise state machine observation, custom transport layer experiments, and deterministic fault injection.

## Architecture

The stack is designed around a modular layered architecture that mimics the TCP/IP internet protocol suite:

1. **Link Layer (Ethernet/ARP):** Manages raw Ethernet frame formatting, source/destination MAC address binding, and ARP request/reply address resolution tables.
2. **Network Layer (IPv4):** Implements IP header construction, checksum verification, packet routing, and simple fragment handling.
3. **Transport Layer (TCP):** Executes a complete TCP state machine supporting CLOSED, SYN_SENT, SYN_RECEIVED, ESTABLISHED, FIN_WAIT_1, FIN_WAIT_2, CLOSE_WAIT, and TIME_WAIT states. It incorporates sequence/acknowledgment tracking, sliding window flow control, and congestion control.
4. **Fault Injection Engine:** A loopback driver layer positioned between the socket interface and the network driver that simulates bit errors, packet drops, duplicate delivery, and reordering.
5. **Socket API:** A POSIX-like API exposing non-blocking socket creation, binding, listening, connection initiation, reading, writing, and graceful shutdown.

## Algorithms and Data Structures

- **Sliding Window:** Circular buffer implementations for send and receive queues with sequence number arithmetic handling wrap-around conditions via serial number arithmetic.
- **Congestion Control:** Implements Tahoe/Reno style congestion control tracking Congestion Window (`cwnd`) and Slow Start Threshold (`ssthresh`). Transitions between Slow Start and Congestion Avoidance based on acknowledgments and duplicate ACKs.
- **Round-Trip Time Estimation:** Jacobson/Karns algorithm maintaining Smoothed Round-Trip Time (`srtt`), RTT variation (`rttvar`), and dynamic Retransmission Timeout (`rto`) computation.
- **Checksum Calculation:** Standard 16-bit Internet checksum (RFC 1071) computed over IP headers and TCP pseudo-headers.

## Invariants

- **Memory Safety:** All memory allocations are managed explicitly through internal pool allocators or direct dynamic allocations with corresponding teardown functions, guaranteeing zero memory leaks during lifecycle tests.
- **Sequence Arithmetic:** All TCP sequence number comparisons adhere strictly to RFC 793 serial number arithmetic rules (`SEQ_LT`, `SEQ_LE`, `SEQ_GT`, `SEQ_GE`).
- **State Transition Integrity:** Invalid state transitions are trapped and rejected, maintaining protocol compliance under malformed or malicious packet inputs.

## Build and Run

To build the project and run the test suites and main executable using standard C11 compilers (`gcc` or `clang`):

```bash
# Compile the engine and main binary
gcc -std=c11 -Wall -Wextra -Werror -pedantic src/engine.c src/main.c -o byteflow

# Run the main demo binary
./byteflow

# Compile and execute unit tests
gcc -std=c11 -Wall -Wextra -Werror -pedantic src/engine.c tests/test_engine.c -o test_engine
./test_engine

# Compile and execute integration tests
gcc -std=c11 -Wall -Wextra -Werror -pedantic src/engine.c tests/test_integration.c -o test_integration
./test_integration
```

## Testing

The project includes two comprehensive test binaries:
- `tests/test_engine.c`: Focuses on unit-level validation of checksums, ARP tables, sliding window state machines, congestion control metrics, and RTT estimators.
- `tests/test_integration.c`: Focuses on end-to-end loopback simulations, packet corruption handling, out-of-order delivery recovery, zero-window probing, and graceful connection tear-down.
Each test file performs at least 10 independent verification assertions.

## Security and Privacy

ByteFlow operates entirely in userspace and requires no kernel privileges (such as root or CAP_NET_ADMIN capabilities) because it operates on simulated loopback buffers rather than physical network interfaces. Input frames are rigorously bounded and validated to prevent buffer overflows, integer underflows, and out-of-bounds reads during packet parsing.

## Performance Characteristics

- **Deterministic Execution:** Eliminates OS scheduling jitter and kernel-user boundary crossing overhead.
- **Low Footprint:** Compact memory footprint with fixed-size connection descriptors suitable for embedded environments and systems research.
- **Scalability:** Designed to handle multiple concurrent sockets constrained only by configured table sizes.

## Limitations

- IPv4 support only; IPv6 is not implemented.
- Simplified routing table supporting direct subnet and loopback routes.
- Does not interface with real physical network interface cards (NICs) via AF_PACKET or libpcap in this distribution; operates exclusively via deterministic userspace loopback and buffer injection.
