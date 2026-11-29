#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"

int main(void) {
    printf("Starting ShadowSanitizer engine demo...\n");
    shadow_init();

    char *buffer = (char*)shadow_malloc(64);
    if (!buffer) {
        fprintf(stderr, "Allocation failed\n");
        shadow_shutdown();
        return 1;
    }

    strcpy(buffer, "Hello ShadowSanitizer");
    printf("Allocated buffer content: %s\n", buffer);

    bool valid_read = shadow_validate_access(buffer, 64, false);
    printf("Buffer read validation: %s\n", valid_read ? "PASSED" : "FAILED");

    shadow_unpoison_range(buffer, 64);
    printf("Buffer byte state: 0x%02X\n", shadow_get_byte_state(buffer));

    printf("Active allocations: %zu, Total bytes: %zu\n",
           shadow_get_active_alloc_count(), shadow_get_total_allocated_bytes());

    char *resized = (char*)shadow_realloc(buffer, 128);
    if (resized) {
        buffer = resized;
        printf("Reallocated buffer successfully to 128 bytes\n");
    }

    shadow_free(buffer);
    printf("Freed buffer successfully\n");

    shadow_shutdown();
    printf("ShadowSanitizer demo completed cleanly.\n");
    return 0;
}
