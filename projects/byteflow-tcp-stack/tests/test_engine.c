#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../src/engine.h"

int main(void) {
    printf("Running ByteFlow Unit Tests...\n");

    bf_engine_t engine;
    uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    uint32_t ip = 0x0A000001;

    byteflow_init_engine(&engine, ip, mac);

    // Check 1: Engine initialization parameters
    assert(engine.ip_address == ip);
    assert(engine.mac_address[0] == 0xAA);
    assert(engine.mac_address[5] == 0xFF);
    assert(engine.fault_config.drop_probability == 0);
    assert(engine.packet_counter == 0);

    // Check 2: Socket allocation
    int s1 = byteflow_socket(&engine);
    assert(s1 == 0);
    assert(engine.sockets[s1].active == true);
    assert(engine.sockets[s1].state == BF_CLOSED);
    assert(engine.sockets[s1].cwnd == 1024);
    assert(engine.sockets[s1].ssthresh == 65535);

    // Check 3: Socket binding
    int bind_ret = byteflow_bind(&engine, s1, ip, 5555);
    assert(bind_ret == 0);
    assert(engine.sockets[s1].local_port == 5555);
    assert(engine.sockets[s1].local_ip == ip);

    // Check 4: Checksum calculation
    uint8_t data_block[] = {0x45, 0x00, 0x00, 0x3c, 0x1c, 0x46, 0x40, 0x00, 0x40, 0x06};
    uint16_t checksum = byteflow_checksum(data_block, sizeof(data_block));
    assert(checksum != 0);

    // Check 5: Multiple socket allocation limit
    for (int i = 1; i < BYTEFLOW_MAX_CONNECTIONS; i++) {
        int sk = byteflow_socket(&engine);
        assert(sk == i);
    }
    int overflow_sock = byteflow_socket(&engine);
    assert(overflow_sock == -1);

    // Check 6: Fault config setting
    byteflow_set_fault_config(&engine, true, true, true, 10);
    assert(engine.fault_config.simulate_drops == true);
    assert(engine.fault_config.simulate_corruption == true);
    assert(engine.fault_config.simulate_reorder == true);
    assert(engine.fault_config.drop_probability == 10);

    // Check 7: Connect state initialization
    int s2 = 0;
    engine.sockets[s2].active = true;
    int conn_ret = byteflow_connect(&engine, s2, 0x0A000002, 80);
    assert(conn_ret == 0);
    assert(engine.sockets[s2].state == BF_SYN_SENT);
    assert(engine.sockets[s2].remote_port == 80);

    // Check 8: Send on non-established socket fails
    const char *msg = "test";
    int send_fail = byteflow_send(&engine, s2, (const uint8_t *)msg, 4);
    assert(send_fail == -1);

    // Check 9: Establish socket and test send/recv
    engine.sockets[s2].state = BF_ESTABLISHED;
    int send_success = byteflow_send(&engine, s2, (const uint8_t *)msg, 4);
    assert(send_success == 4);
    assert(engine.sockets[s2].tx_len == 4);

    // Check 10: Graceful close transition
    int close_ret = byteflow_close(&engine, s2);
    assert(close_ret == 0);
    assert(engine.sockets[s2].state == BF_FIN_WAIT_1);

    printf("All 10 ByteFlow Unit Tests passed successfully.\n");
    return 0;
}
