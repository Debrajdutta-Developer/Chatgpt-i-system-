#ifndef ENGINE_H
#define ENGINE_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define SHADOW_CLEAN     0x00
#define SHADOW_UNINIT    0x55
#define SHADOW_POISONED  0xAA
#define SHADOW_REDZONE   0xFA
#define SHADOW_FREED     0xFB

#define MAX_STACK_FRAMES 16

typedef struct {
    void *frames[MAX_STACK_FRAMES];
    size_t count;
} shadow_stack_trace_t;

typedef struct chunk_header {
    size_t user_size;
    size_t total_size;
    uint32_t magic;
    bool is_freed;
    shadow_stack_trace_t alloc_trace;
    struct chunk_header *next;
    struct chunk_header *prev;
} chunk_header_t;

void shadow_init(void);
void shadow_shutdown(void);

void* shadow_malloc(size_t size);
void* shadow_calloc(size_t nmemb, size_t size);
void* shadow_realloc(void *ptr, size_t size);
void shadow_free(void *ptr);

bool shadow_validate_access(const void *ptr, size_t size, bool is_write);
void shadow_poison_range(const void *ptr, size_t size);
void shadow_unpoison_range(const void *ptr, size_t size);

uint8_t shadow_get_byte_state(const void *ptr);
size_t shadow_get_active_alloc_count(void);
size_t shadow_get_total_allocated_bytes(void);

void shadow_dump_leaks(void);

#endif
