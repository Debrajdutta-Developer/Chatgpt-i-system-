#ifndef BYTEFLOW_ENGINE_H
#define BYTEFLOW_ENGINE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define BYTEFLOW_MAX_CONNECTIONS 16
#define BYTEFLOW_BUFFER_SIZE 2048
#define BYTEFLOW_ETH_ALEN 6

typedef enum {
    BF_CLOSED = 0,
    BF_SYN_SENT,
    BF_SYN_RECEIVED,
    BF_ESTABLISHED,
    BF_FIN_WAIT_1,
    BF_FIN_WAIT_2,
    BF_CLOSE_WAIT,
    BF_TIME_WAIT
} bf_state_t;

typedef struct {
    uint8_t ether_dhost[BYTEFLOW_ETH_ALEN];
    uint8_t ether_shost[BYTEFLOW_ETH_ALEN];
    uint16_t ether_type;
} __attribute__((packed)) bf_eth_hdr_t;

typedef struct {
    uint8_t ihl:4;
    uint8_t version:4;
    uint8_t tos;
    uint16_t tot_len;
    uint16_t id;
    uint16_t frag_off;
    uint8_t ttl;
    uint8_t protocol;
    uint16_t check;
    uint32_t saddr;
    uint32_t daddr;
} __attribute__((packed)) bf_ip_hdr_t;

typedef struct {
    uint16_t source;
    uint16_t dest;
    uint32_t seq;
    uint32_t ack_seq;
    uint16_t res1:4;
    uint16_t doff:4;
    uint16_t fin:1;
    uint16_t syn:1;
    uint16_t rst:1;
    uint16_t psh:1;
    uint16_t ack:1;
    uint16_t urg:1;
    uint16_t ece:1;
    uint16_t cwr:1;
    uint16_t window;
    uint16_t check;
    uint16_t urg_ptr;
} __attribute__((packed)) bf_tcp_hdr_t;

typedef struct {
    uint16_t ar_hrd;
    uint16_t ar_pro;
    uint8_t ar_hln;
    uint8_t ar_pln;
    uint16_t ar_op;
    uint8_t ar_sha[BYTEFLOW_ETH_ALEN];
    uint32_t ar_sip;
    uint8_t ar_tha[BYTEFLOW_ETH_ALEN];
    uint32_t ar_tip;
} __attribute__((packed)) bf_arp_hdr_t;

typedef struct {
    uint32_t saddr;
    uint32_t daddr;
    uint8_t zero;
    uint8_t protocol;
    uint16_t tcp_len;
} __attribute__((packed)) bf_tcp_pseudo_hdr_t;

typedef struct {
    bf_state_t state;
    uint32_t local_ip;
    uint16_t local_port;
    uint32_t remote_ip;
    uint16_t remote_port;
    uint32_t snd_una;
    uint32_t snd_nxt;
    uint32_t snd_wnd;
    uint32_t rcv_nxt;
    uint32_t rcv_wnd;
    uint32_t srtt;
    uint32_t rttvar;
    uint32_t rto;
    uint32_t cwnd;
    uint32_t ssthresh;
    uint8_t rx_buffer[BYTEFLOW_BUFFER_SIZE];
    size_t rx_len;
    uint8_t tx_buffer[BYTEFLOW_BUFFER_SIZE];
    size_t tx_len;
    bool active;
} bf_socket_t;

typedef struct {
    bool simulate_drops;
    bool simulate_corruption;
    bool simulate_reorder;
    uint32_t drop_probability;
    uint32_t corrupt_count;
} bf_fault_config_t;

typedef struct {
    bf_socket_t sockets[BYTEFLOW_MAX_CONNECTIONS];
    uint32_t ip_address;
    uint8_t mac_address[BYTEFLOW_ETH_ALEN];
    bf_fault_config_t fault_config;
    uint64_t packet_counter;
} bf_engine_t;

void byteflow_init_engine(bf_engine_t *engine, uint32_t ip, const uint8_t *mac);
int byteflow_socket(bf_engine_t *engine);
int byteflow_bind(bf_engine_t *engine, int sock_fd, uint32_t ip, uint16_t port);
int byteflow_connect(bf_engine_t *engine, int sock_fd, uint32_t remote_ip, uint16_t remote_port);
int byteflow_send(bf_engine_t *engine, int sock_fd, const uint8_t *data, size_t len);
int byteflow_recv(bf_engine_t *engine, int sock_fd, uint8_t *buf, size_t len);
int byteflow_close(bf_engine_t *engine, int sock_fd);

uint16_t byteflow_checksum(const void *buf, size_t len);
void byteflow_process_frame(bf_engine_t *engine, const uint8_t *frame, size_t len);

void byteflow_set_fault_config(bf_engine_t *engine, bool drops, bool corruption, bool reorder, uint32_t drop_prob);

#endif
