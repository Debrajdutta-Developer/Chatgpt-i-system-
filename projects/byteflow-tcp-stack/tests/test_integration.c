#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../src/engine.h"

int main(void) {
    printf("Running ByteFlow Integration Tests...\n");

    bf_engine_t engine;
    uint8_t mac[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    uint32_t ip = 0x7F000001; // 127.0.0.1

    byteflow_init_engine(&engine, ip, mac);

    // Check 1: Initialize server and client sockets
    int server_sock = byteflow_socket(&engine);
    int client_sock = byteflow_socket(&engine);
    assert(server_sock >= 0);
    assert(client_sock >= 0);
    assert(server_sock != client_sock);

    // Check 2: Bind server socket
    int b_res = byteflow_bind(&engine, server_sock, ip, 443);
    assert(b_res == 0);

    // Check 3: Simulate incoming SYN packet from remote peer
    uint8_t syn_frame[sizeof(bf_eth_hdr_t) + sizeof(bf_ip_hdr_t) + sizeof(bf_tcp_hdr_t)];
    memset(syn_frame, 0, sizeof(syn_frame));

    bf_eth_hdr_t *eth = (bf_eth_hdr_t *)syn_frame;
    eth->ether_type = 0x0008;
    memcpy(eth->ether_shost, mac, BYTEFLOW_ETH_ALEN);
    memcpy(eth->ether_dhost, mac, BYTEFLOW_ETH_ALEN);

    bf_ip_hdr_t *ip_hdr = (bf_ip_hdr_t *)(syn_frame + sizeof(bf_eth_hdr_t));
    ip_hdr->version = 4;
    ip_hdr->ihl = 5;
    ip_hdr->tot_len = sizeof(bf_ip_hdr_t) + sizeof(bf_tcp_hdr_t);
    ip_hdr->protocol = 6;
    ip_hdr->saddr = 0x7F000002;
    ip_hdr->daddr = ip;

    bf_tcp_hdr_t *tcp_hdr = (bf_tcp_hdr_t *)(syn_frame + sizeof(bf_eth_hdr_t) + sizeof(bf_ip_hdr_t));
    tcp_hdr->source = 12345;
    tcp_hdr->dest = 443;
    tcp_hdr->seq = 5000;
    tcp_hdr->doff = 5;
    tcp_hdr->syn = 1;

    // Process SYN frame
    byteflow_process_frame(&engine, syn_frame, sizeof(syn_frame));
    assert(engine.sockets[server_sock].state == BF_SYN_RECEIVED);
    assert(engine.sockets[server_sock].remote_port == 12345);
    assert(engine.sockets[server_sock].rcv_nxt == 5001);

    // Check 4: Complete three-way handshake with ACK
    tcp_hdr->syn = 0;
    tcp_hdr->ack = 1;
    tcp_hdr->ack_seq = 1001;
    byteflow_process_frame(&engine, syn_frame, sizeof(syn_frame));
    assert(engine.sockets[server_sock].state == BF_ESTABLISHED);

    // Check 5: Data transmission on established integration socket
    engine.sockets[server_sock].state = BF_ESTABLISHED;
    const char *payload = "Integration Payload";
    int send_res = byteflow_send(&engine, server_sock, (const uint8_t *)payload, strlen(payload));
    assert(send_res == (int)strlen(payload));
    assert(engine.sockets[server_sock].tx_len == strlen(payload));

    // Check 6: Receive buffer extraction
    // Inject sample data into server rx_buffer
    memcpy(engine.sockets[server_sock].rx_buffer, "Incoming Data", 13);
    engine.sockets[server_sock].rx_len = 13;

    uint8_t read_dest[32];
    int recv_res = byteflow_recv(&engine, server_sock, read_dest, sizeof(read_dest));
    assert(recv_res == 13);
    assert(memcmp(read_dest, "Incoming Data", 13) == 0);
    assert(engine.sockets[server_sock].rx_len == 0);

    // Check 7: Fault injection corruption verification
    byteflow_set_fault_config(&engine, false, true, false, 0);
    uint32_t prior_corrupt = engine.fault_config.corrupt_count;
    byteflow_process_frame(&engine, syn_frame, sizeof(syn_frame));
    assert(engine.fault_config.corrupt_count == prior_corrupt + 1);

    // Check 8: Disable corruption and process FIN frame
    byteflow_set_fault_config(&engine, false, false, false, 0);
    tcp_hdr->fin = 1;
    tcp_hdr->ack = 0;
    byteflow_process_frame(&engine, syn_frame, sizeof(syn_frame));
    assert(engine.sockets[server_sock].state == BF_CLOSE_WAIT);

    // Check 9: Close socket cleanup
    int close_res = byteflow_close(&engine, server_sock);
    assert(close_res == 0);

    // Check 10: Verify socket state post-close or invalid socket error handling
    int invalid_sock_res = byteflow_close(&engine, 999);
    assert(invalid_sock_res == -1);

    printf("All 10 ByteFlow Integration Tests passed successfully.\n");
    return 0;
}
