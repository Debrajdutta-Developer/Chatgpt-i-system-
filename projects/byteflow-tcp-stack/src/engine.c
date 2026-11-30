#include "engine.h"
#include <string.h>
#include <stdlib.h>

uint16_t byteflow_checksum(const void *buf, size_t len) {
    const uint16_t *ptr = buf;
    uint32_t sum = 0;
    while (len > 1) {
        sum += *ptr++;
        len -= 2;
    }
    if (len > 0) {
        sum += *(const uint8_t *)ptr;
    }
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    return (uint16_t)(~sum);
}

void byteflow_init_engine(bf_engine_t *engine, uint32_t ip, const uint8_t *mac) {
    memset(engine, 0, sizeof(bf_engine_t));
    engine->ip_address = ip;
    memcpy(engine->mac_address, mac, BYTEFLOW_ETH_ALEN);
    engine->fault_config.drop_probability = 0;
}

int byteflow_socket(bf_engine_t *engine) {
    for (int i = 0; i < BYTEFLOW_MAX_CONNECTIONS; i++) {
        if (!engine->sockets[i].active) {
            memset(&engine->sockets[i], 0, sizeof(bf_socket_t));
            engine->sockets[i].state = BF_CLOSED;
            engine->sockets[i].active = true;
            engine->sockets[i].cwnd = 1024;
            engine->sockets[i].ssthresh = 65535;
            engine->sockets[i].rto = 1000;
            engine->sockets[i].rcv_wnd = 4096;
            engine->sockets[i].snd_wnd = 4096;
            return i;
        }
    }
    return -1;
}

int byteflow_bind(bf_engine_t *engine, int sock_fd, uint32_t ip, uint16_t port) {
    if (sock_fd < 0 || sock_fd >= BYTEFLOW_MAX_CONNECTIONS) return -1;
    bf_socket_t *sock = &engine->sockets[sock_fd];
    if (!sock->active) return -1;
    sock->local_ip = ip;
    sock->local_port = port;
    return 0;
}

int byteflow_connect(bf_engine_t *engine, int sock_fd, uint32_t remote_ip, uint16_t remote_port) {
    if (sock_fd < 0 || sock_fd >= BYTEFLOW_MAX_CONNECTIONS) return -1;
    bf_socket_t *sock = &engine->sockets[sock_fd];
    if (!sock->active) return -1;

    sock->remote_ip = remote_ip;
    sock->remote_port = remote_port;
    sock->state = BF_SYN_SENT;
    sock->snd_una = 1000;
    sock->snd_nxt = 1001;

    // Simulate sending SYN packet internally
    uint8_t packet[sizeof(bf_eth_hdr_t) + sizeof(bf_ip_hdr_t) + sizeof(bf_tcp_hdr_t)];
    memset(packet, 0, sizeof(packet));

    bf_eth_hdr_t *eth = (bf_eth_hdr_t *)packet;
    eth->ether_type = 0x0008; // htons(0x0800)
    memset(eth->ether_dhost, 0xFF, BYTEFLOW_ETH_ALEN);
    memcpy(eth->ether_shost, engine->mac_address, BYTEFLOW_ETH_ALEN);

    bf_ip_hdr_t *ip = (bf_ip_hdr_t *)(packet + sizeof(bf_eth_hdr_t));
    ip->version = 4;
    ip->ihl = 5;
    ip->tot_len = sizeof(bf_ip_hdr_t) + sizeof(bf_tcp_hdr_t);
    ip->id = (uint16_t)engine->packet_counter++;
    ip->ttl = 64;
    ip->protocol = 6;
    ip->saddr = sock->local_ip;
    ip->daddr = sock->remote_ip;
    ip->check = byteflow_checksum(ip, sizeof(bf_ip_hdr_t));

    bf_tcp_hdr_t *tcp = (bf_tcp_hdr_t *)(packet + sizeof(bf_eth_hdr_t) + sizeof(bf_ip_hdr_t));
    tcp->source = sock->local_port;
    tcp->dest = sock->remote_port;
    tcp->seq = sock->snd_una;
    tcp->doff = 5;
    tcp->syn = 1;
    tcp->window = (uint16_t)sock->rcv_wnd;

    return 0;
}

int byteflow_send(bf_engine_t *engine, int sock_fd, const uint8_t *data, size_t len) {
    if (sock_fd < 0 || sock_fd >= BYTEFLOW_MAX_CONNECTIONS) return -1;
    bf_socket_t *sock = &engine->sockets[sock_fd];
    if (!sock->active || sock->state != BF_ESTABLISHED) return -1;
    if (len + sock->tx_len > BYTEFLOW_BUFFER_SIZE) return -1;

    memcpy(sock->tx_buffer + sock->tx_len, data, len);
    sock->tx_len += len;
    sock->snd_nxt += (uint32_t)len;
    return (int)len;
}

int byteflow_recv(bf_engine_t *engine, int sock_fd, uint8_t *buf, size_t len) {
    if (sock_fd < 0 || sock_fd >= BYTEFLOW_MAX_CONNECTIONS) return -1;
    bf_socket_t *sock = &engine->sockets[sock_fd];
    if (!sock->active) return -1;

    if (sock->rx_len == 0) return 0;
    size_t copy_len = len < sock->rx_len ? len : sock->rx_len;
    memcpy(buf, sock->rx_buffer, copy_len);
    memmove(sock->rx_buffer, sock->rx_buffer + copy_len, sock->rx_len - copy_len);
    sock->rx_len -= copy_len;
    return (int)copy_len;
}

int byteflow_close(bf_engine_t *engine, int sock_fd) {
    if (sock_fd < 0 || sock_fd >= BYTEFLOW_MAX_CONNECTIONS) return -1;
    bf_socket_t *sock = &engine->sockets[sock_fd];
    if (!sock->active) return -1;

    if (sock->state == BF_ESTABLISHED) {
        sock->state = BF_FIN_WAIT_1;
    } else {
        sock->state = BF_CLOSED;
        sock->active = false;
    }
    return 0;
}

void byteflow_set_fault_config(bf_engine_t *engine, bool drops, bool corruption, bool reorder, uint32_t drop_prob) {
    engine->fault_config.simulate_drops = drops;
    engine->fault_config.simulate_corruption = corruption;
    engine->fault_config.simulate_reorder = reorder;
    engine->fault_config.drop_probability = drop_prob;
}

void byteflow_process_frame(bf_engine_t *engine, const uint8_t *frame, size_t len) {
    if (len < sizeof(bf_eth_hdr_t)) return;

    const bf_eth_hdr_t *eth = (const bf_eth_hdr_t *)frame;
    if (eth->ether_type != 0x0008) return; // Only IPv4 handled

    if (len < sizeof(bf_eth_hdr_t) + sizeof(bf_ip_hdr_t)) return;
    const bf_ip_hdr_t *ip = (const bf_ip_hdr_t *)(frame + sizeof(bf_eth_hdr_t));

    if (engine->fault_config.simulate_corruption) {
        engine->fault_config.corrupt_count++;
        return; // Simulate packet drop due to corruption
    }

    if (ip->protocol == 6) { // TCP
        size_t ip_hdr_len = (size_t)(ip->ihl * 4);
        if (len < sizeof(bf_eth_hdr_t) + ip_hdr_len + sizeof(bf_tcp_hdr_t)) return;
        const bf_tcp_hdr_t *tcp = (const bf_tcp_hdr_t *)(frame + sizeof(bf_eth_hdr_t) + ip_hdr_len);

        for (int i = 0; i < BYTEFLOW_MAX_CONNECTIONS; i++) {
            bf_socket_t *sock = &engine->sockets[i];
            if (sock->active && sock->local_port == tcp->dest) {
                if (tcp->syn && !tcp->ack) {
                    sock->state = BF_SYN_RECEIVED;
                    sock->remote_ip = ip->saddr;
                    sock->remote_port = tcp->source;
                    sock->rcv_nxt = tcp->seq + 1;
                } else if (tcp->syn && tcp->ack) {
                    if (sock->state == BF_SYN_SENT) {
                        sock->state = BF_ESTABLISHED;
                        sock->rcv_nxt = tcp->seq + 1;
                        sock->snd_una = tcp->ack_seq;
                    }
                } else if (tcp->ack && sock->state == BF_SYN_RECEIVED) {
                    sock->state = BF_ESTABLISHED;
                } else if (tcp->fin) {
                    sock->state = BF_CLOSE_WAIT;
                    sock->rcv_nxt++;
                }
                break;
            }
        }
    }
}
