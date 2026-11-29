#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "../src/engine.h"

int main(void) {
    printf("Running ShadowSanitizer Unit Tests...\n");
    shadow_init();

    // 1. Check initial active allocation count
    assert(shadow_get_active_alloc_count() == 0);

    // 2. Perform allocation and verify count
    void *ptr1 = shadow_malloc(32);
    assert(ptr1 != NULL);
    assert(shadow_get_active_alloc_count() == 1);
    assert(shadow_get_total_allocated_bytes() == 32);

    // 3. Verify byte initialization state is uninitialized
    uint8_t state1 = shadow_get_byte_state(ptr1);
    assert(state1 == SHADOW_UNINIT);

    // 4. Unpoison range and verify state becomes clean
    shadow_unpoison_range(ptr1, 32);
    assert(shadow_get_byte_state(ptr1) == SHADOW_CLEAN);

    // 5. Poison range and verify state becomes poisoned
    shadow_poison_range(ptr1, 32);
    assert(shadow_get_byte_state(ptr1) == SHADOW_POISONED);

    // 6. Allocate second block with calloc and verify zeroing/state
    void *ptr2 = shadow_calloc(4, 16);
    assert(ptr2 != NULL);
    assert(shadow_get_active_alloc_count() == 2);
    assert(shadow_get_total_allocated_bytes() == 32 + 64);

    // 7. Validate access on active buffers
    assert(shadow_validate_access(ptr1, 32, false) == true);
    assert(shadow_validate_access(ptr2, 64, true) == true);

    // 8. Reallocate ptr1 and verify sizes
    void *ptr3 = shadow_realloc(ptr1, 128);
    assert(ptr3 != NULL);
    assert(shadow_get_active_alloc_count() == 2);
    assert(shadow_get_total_allocated_bytes() == 64 + 128);

    // 9. Free ptr2 and verify active count decreases
    shadow_free(ptr2);
    assert(shadow_get_active_alloc_count() == 1);

    // 10. Free ptr3 and verify active count reaches zero
    shadow_free(ptr3);
    assert(shadow_get_active_alloc_count() == 0);
    assert(shadow_get_total_allocated_bytes() == 0);

    shadow_shutdown();
    printf("All 10 Unit Tests passed successfully!\n");
    return 0;
}
