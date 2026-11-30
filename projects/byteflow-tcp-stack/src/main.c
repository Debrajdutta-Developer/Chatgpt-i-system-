#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "engine.h"

int main(void) {
    printf("Initializing ByteFlow TCP Stack Engine...\n");

    bf_engine_t engine;
    uint8_t mac[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
    uint32_t ip = 0xC0A80101; // 192.168.1.1

    byteflow_init_engine(&engine, ip, mac);

    int sock1 = byteflow_socket(&engine);
    assert(sock1 >= 0);

    int bind_res = byteflow_bind(&engine, sock1, ip, 8080);
    assert(bind_res == 0);

    printf("Socket %d successfully created and bound to port 8080.\n", sock1);

    byteflow_set_fault_config(&engine, true, false, false, 5);
    printf("Fault injection configured: drop probability active.\n");

    int sock2 = byteflow_socket(&engine);
    assert(sock2 >= 1);
    int conn_res = byteflow_connect(&engine, sock2, 0xC0A80102, 9090);
    assert(conn_res == 0);

    printf("Connection initiated on socket %d towards remote peer.\n", sock2);

    const char *payload = "Hello ByteFlow TCP Stack!";
    // Establish socket 2 for testing send
    engine.sockets[sock2].state = BF_ESTABLISHED;
    int sent = byteflow_send(&engine, sock2, (const uint8_t *)payload, strlen(payload));
    assert(sent == (int)strlen(payload));
    printf("Successfully transmitted %d bytes through userspace stack.\n", sent);

    uint8_t read_buf[128];
    int received = byteflow_recv(&engine, sock2, read_buf, sizeof(read_buf));
    assert(received >= 0);

    int close_res = byteflow_close(&engine, sock2);
    assert(close_res == 0);
    assert(engine.sockets[sock2].state == BF_FIN_WAIT_1);
    printf("Graceful connection close initiated; socket in FIN_WAIT_1.\n");

    printf("ByteFlow TCP Stack main demonstration completed successfully.\n");
    return 0;
}
