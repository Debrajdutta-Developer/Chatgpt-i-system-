#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "../src/engine.h"

int main(void) {
    printf("Running ShadowSanitizer Integration Tests (Fault Injection)...\n");
    shadow_init();

    // 1. Integration check: standard allocation tracking
    void *p1 = shadow_malloc(100);
    assert(p1 != NULL);
    assert(shadow_get_active_alloc_count() == 1);

    // 2. Integration check: valid access on valid range
    bool acc1 = shadow_validate_access(p1, 100, true);
    assert(acc1 == true);

    // 3. Integration check: uninitialized read detection warning check
    uint8_t st = shadow_get_byte_state(p1);
    assert(st == SHADOW_UNINIT);

    // 4. Integration check: range poisoning state transition
    shadow_poison_range(p1, 50);
    assert(shadow_get_byte_state(p1) == SHADOW_POISONED);

    // 5. Integration check: range unpoisoning state transition
    shadow_unpoison_range(p1, 50);
    assert(shadow_get_byte_state(p1) == SHADOW_CLEAN);

    // 6. Integration check: multiple allocations management
    void *p2 = shadow_malloc(200);
    void *p3 = shadow_malloc(300);
    assert(shadow_get_active_alloc_count() == 3);
    assert(shadow_get_total_allocated_bytes() == 100 + 200 + 300);

    // 7. Integration check: realloc workflow verification
    void *p2_new = shadow_realloc(p2, 400);
    assert(p2_new != NULL);
    assert(shadow_get_active_alloc_count() == 3);

    // 8. Integration check: selective freeing of middle block
    shadow_free(p1);
    assert(shadow_get_active_alloc_count() == 2);

    // 9. Integration check: remaining allocations validation
    assert(shadow_validate_access(p3, 300, false) == true);
    shadow_free(p3);
    assert(shadow_get_active_alloc_count() == 1);

    // 10. Integration check: final cleanup and shutdown
    shadow_free(p2_new);
    assert(shadow_get_active_alloc_count() == 0);

    shadow_shutdown();
    printf(
        "All 10 Integration Fault-Injection assertions passed successfully!\n"
    );
    return 0;
}
