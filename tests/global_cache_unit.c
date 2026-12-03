/* Validate global name caches across distinct VMs and hash collisions. */
#include "vm.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ObjString *owned_name(NovaVM *vm, const char *s) {
    return vm_make_string(vm, s, strlen(s));
}

int main(void) {
    NovaVM *a = calloc(1, sizeof(*a));
    NovaVM *b = calloc(1, sizeof(*b));
    assert(a && b);
    vm_init(a);
    vm_init(b);

    /* These distinct ten-byte strings have the same FNV-1a hash. */
    const char *x = "WT8DibjKQt";
    const char *y = "Rcd4SgHPDi";
    ObjString *query_x = nova_copy_string(x, strlen(x));
    ObjString *query_y = nova_copy_string(y, strlen(y));
    assert(query_x->hash == query_y->hash && query_x->global_slot == -1);

    /* A miss must not be remembered as a permanent absence. */
    assert(vm_find_global(a, query_x) == -1);
    int ax = vm_add_global(a, owned_name(a, x), nova_num(10));
    int ay = vm_add_global(a, owned_name(a, y), nova_num(20));
    int by = vm_add_global(b, owned_name(b, y), nova_num(30));
    int bx = vm_add_global(b, owned_name(b, x), nova_num(40));
    assert(ax == by && ay == bx && ax != ay);
    assert(vm_find_global(a, query_x) == ax);
    assert(vm_find_global(b, query_x) == bx); /* same cached slot, wrong collision */
    assert(vm_find_global(a, query_x) == ax);
    assert(vm_find_global(a, query_y) == ay);
    assert(vm_find_global(b, query_y) == by);
    assert(AS_NUM(vm_get_global(a, ax)) == 10);
    assert(AS_NUM(vm_get_global(b, bx)) == 40);

    /* Redefinition updates the same slot; cached reads see the new value. */
    assert(vm_add_global(a, owned_name(a, x), nova_num(55)) == ax);
    assert(AS_NUM(vm_get_global(a, vm_find_global(a, query_x))) == 55);
    vm_set_global(a, ax, nova_num(60));
    assert(AS_NUM(vm_get_global(a, vm_find_global(a, query_x))) == 60);

    /* Rehashing the index as globals grow must not invalidate slot hints. */
    for (int i = 0; i < 1000; i++) {
        char buf[32];
        snprintf(buf, sizeof(buf), "cache-test-%d", i);
        vm_add_global(a, owned_name(a, buf), nova_num(i));
    }
    assert(vm_find_global(a, query_x) == ax);
    assert(AS_NUM(vm_get_global(a, ax)) == 60);
    query_x->global_slot = GLOBALS_MAX + 1;
    assert(vm_find_global(a, query_x) == ax);
    query_x->global_slot = -99;
    assert(vm_find_global(a, query_x) == ax);

    /* A cached index that is outside another VM's range falls back safely. */
    ObjString *late = nova_copy_string("late-name", 9);
    int slot = vm_add_global(a, owned_name(a, "late-name"), nova_num(1));
    assert(vm_find_global(a, late) == slot);
    assert(vm_find_global(b, late) == -1);
    assert(late->global_slot == -1);
    int b_late = vm_add_global(b, owned_name(b, "late-name"), nova_num(2));
    assert(vm_find_global(b, late) == b_late);

    /* Reinitializing a VM cannot make an old hint return an unrelated name. */
    vm_free(b);
    vm_init(b);
    vm_add_global(b, owned_name(b, y), nova_num(70));
    assert(vm_find_global(b, query_x) == -1);
    assert(query_x->global_slot == -1);

    free(late);
    free(query_x);
    free(query_y);
    vm_free(a);
    vm_free(b);
    free(a);
    free(b);
    puts("global cache unit: ok");
    return 0;
}
