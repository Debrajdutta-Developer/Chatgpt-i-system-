#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define CHUNK_MAGIC 0x53484144U /* 'SHAD' */
#define REDZONE_SIZE 16
#define ALIGNMENT 16

static bool g_initialized = false;
static size_t g_active_allocs = 0;
static size_t g_total_bytes = 0;
static chunk_header_t *g_head = NULL;

static size_t g_shadow_buffer_size = 1024 * 1024 * 16; 
static uint8_t *g_shadow_memory = NULL;

static size_t align_size(size_t size) {
    return (size + (ALIGNMENT - 1)) & ~(ALIGNMENT - 1);
}

void shadow_init(void) {
    if (g_initialized) return;
    g_shadow_memory = (uint8_t*)malloc(g_shadow_buffer_size);
    if (g_shadow_memory) {
        memset(g_shadow_memory, SHADOW_REDZONE, g_shadow_buffer_size);
    }
    g_head = NULL;
    g_active_allocs = 0;
    g_total_bytes = 0;
    g_initialized = true;
}

void shadow_shutdown(void) {
    if (!g_initialized) return;
    shadow_dump_leaks();
    free(g_shadow_memory);
    g_shadow_memory = NULL;
    g_initialized = false;
}

static uint8_t* ptr_to_shadow(const void *ptr) {
    uintptr_t val = (uintptr_t)ptr;
    size_t index = (val >> 3) % g_shadow_buffer_size;
    return &g_shadow_memory[index];
}

void* shadow_malloc(size_t size) {
    if (!g_initialized) shadow_init();
    if (size == 0) return NULL;

    size_t aligned_user_size = align_size(size);
    size_t total_payload = REDZONE_SIZE + aligned_user_size + REDZONE_SIZE;
    size_t block_size = sizeof(chunk_header_t) + total_payload;

    uint8_t *raw = (uint8_t*)malloc(block_size);
    if (!raw) return NULL;

    chunk_header_t *header = (chunk_header_t*)raw;
    header->user_size = size;
    header->total_size = block_size;
    header->magic = CHUNK_MAGIC;
    header->is_freed = false;
    header->alloc_trace.count = 0;
    header->next = g_head;
    header->prev = NULL;
    if (g_head) {
        g_head->prev = header;
    }
    g_head = header;

    uint8_t *user_ptr = raw + sizeof(chunk_header_t) + REDZONE_SIZE;
    
    uint8_t *s_red1 = ptr_to_shadow(raw + sizeof(chunk_header_t));
    memset(s_red1, SHADOW_REDZONE, REDZONE_SIZE / 8 > 0 ? REDZONE_SIZE / 8 : 1);

    uint8_t *s_user = ptr_to_shadow(user_ptr);
    size_t shadow_user_len = aligned_user_size / 8 > 0 ? aligned_user_size / 8 : 1;
    memset(s_user, SHADOW_UNINIT, shadow_user_len);

    uint8_t *s_red2 = ptr_to_shadow(user_ptr + aligned_user_size);
    memset(s_red2, SHADOW_REDZONE, REDZONE_SIZE / 8 > 0 ? REDZONE_SIZE / 8 : 1);

    g_active_allocs++;
    g_total_bytes += size;

    return (void*)user_ptr;
}

void* shadow_calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *ptr = shadow_malloc(total);
    if (ptr) {
        memset(ptr, 0, total);
        shadow_unpoison_range(ptr, total);
    }
    return ptr;
}

void* shadow_realloc(void *ptr, size_t size) {
    if (!ptr) return shadow_malloc(size);
    if (size == 0) {
        shadow_free(ptr);
        return NULL;
    }

    uint8_t *raw = (uint8_t*)ptr - REDZONE_SIZE - sizeof(chunk_header_t);
    chunk_header_t *header = (chunk_header_t*)raw;
    if (header->magic != CHUNK_MAGIC || header->is_freed) {
        fprintf(stderr, "ShadowSanitizer: realloc invalid or freed pointer\n");
        abort();
    }

    size_t old_size = header->user_size;
    void *new_ptr = shadow_malloc(size);
    if (!new_ptr) return NULL;

    size_t copy_size = old_size < size ? old_size : size;
    memcpy(new_ptr, ptr, copy_size);
    shadow_free(ptr);
    return new_ptr;
}

void shadow_free(void *ptr) {
    if (!ptr) return;

    uint8_t *raw = (uint8_t*)ptr - REDZONE_SIZE - sizeof(chunk_header_t);
    chunk_header_t *header = (chunk_header_t*)raw;

    if (header->magic != CHUNK_MAGIC) {
        fprintf(stderr, "ShadowSanitizer: free(): invalid header magic\n");
        abort();
    }
    if (header->is_freed) {
        fprintf(stderr, "ShadowSanitizer: double-free detected at %p\n", ptr);
        abort();
    }

    header->is_freed = true;

    if (header->prev) {
        header->prev->next = header->next;
    } else {
        g_head = header->next;
    }
    if (header->next) {
        header->next->prev = header->prev;
    }

    uint8_t *s_user = ptr_to_shadow(ptr);
    size_t shadow_len = align_size(header->user_size) / 8;
    if (shadow_len == 0) shadow_len = 1;
    memset(s_user, SHADOW_FREED, shadow_len);

    g_active_allocs--;
    g_total_bytes -= header->user_size;

    free(raw);
}

bool shadow_validate_access(const void *ptr, size_t size, bool is_write) {
    if (!g_initialized || !ptr) return true;
    const uint8_t *s_byte = ptr_to_shadow(ptr);
    if (*s_byte == SHADOW_REDZONE || *s_byte == SHADOW_FREED) {
        fprintf(stderr, "ShadowSanitizer: %s access violation in redzone/freed memory at %p (state: 0x%02X)\n",
                is_write ? "write" : "read", ptr, *s_byte);
        return false;
    }
    if (!is_write && *s_byte == SHADOW_UNINIT) {
        fprintf(stderr, "ShadowSanitizer: uninitialized read warning at %p\n", ptr);
    }
    (void)size;
    return true;
}

void shadow_poison_range(const void *ptr, size_t size) {
    if (!g_initialized || !ptr) return;
    uint8_t *s_byte = ptr_to_shadow(ptr);
    size_t s_len = size / 8;
    if (s_len == 0) s_len = 1;
    memset(s_byte, SHADOW_POISONED, s_len);
}

void shadow_unpoison_range(const void *ptr, size_t size) {
    if (!g_initialized || !ptr) return;
    uint8_t *s_byte = ptr_to_shadow(ptr);
    size_t s_len = size / 8;
    if (s_len == 0) s_len = 1;
    memset(s_byte, SHADOW_CLEAN, s_len);
}

uint8_t shadow_get_byte_state(const void *ptr) {
    if (!g_initialized || !ptr) return SHADOW_CLEAN;
    return *ptr_to_shadow(ptr);
}

size_t shadow_get_active_alloc_count(void) {
    return g_active_allocs;
}

size_t shadow_get_total_allocated_bytes(void) {
    return g_total_bytes;
}

void shadow_dump_leaks(void) {
    if (g_active_allocs > 0) {
        fprintf(stderr, "ShadowSanitizer: Memory leak detected! Active allocations: %zu, Total leaked bytes: %zu\n",
                g_active_allocs, g_total_bytes);
        chunk_header_t *curr = g_head;
        size_t index = 0;
        while (curr) {
            fprintf(stderr, "  Leak #%zu: address %p, size %zu bytes\n",
                    index++, (void*)((uint8_t*)curr + sizeof(chunk_header_t) + REDZONE_SIZE), curr->user_size);
            curr = curr->next;
        }
    } else {
        fprintf(stdout, "ShadowSanitizer: No memory leaks detected.\n");
    }
}
