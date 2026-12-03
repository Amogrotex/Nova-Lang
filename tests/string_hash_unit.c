/* Run: cc -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude tests/string_hash_unit.c src/value.c src/core.c -lm -o /tmp/nova-hash-unit && /tmp/nova-hash-unit */
#include "value.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    ObjString *a = nova_take_string("WT8DibjKQt", 10);
    ObjString *b = nova_take_string("Rcd4SgHPDi", 10);
    ObjString *same = nova_take_string("WT8DibjKQt", 10);
    ObjString *empty = nova_take_string("", 0);
    assert(a->hash == 0xea7b3debu);
    assert(b->hash == 0xea7b3debu);
    assert(same->hash == a->hash);
    assert(empty->hash == 2166136261u);
    ObjDict *d = nova_new_dict();
    NovaVal result;
    assert(dict_set(d, a, nova_num(17)));
    assert(dict_set(d, b, nova_num(29)));
    assert(dict_set(d, empty, nova_num(5)));
    assert(dict_get(d, same, &result) && AS_NUM(result) == 17);
    assert(!dict_set(d, same, nova_num(42)));
    assert(dict_get(d, a, &result) && AS_NUM(result) == 42);
    assert(dict_get(d, b, &result) && AS_NUM(result) == 29);
    assert(dict_delete(d, same));
    assert(!dict_get(d, a, &result));
    assert(dict_get(d, b, &result) && AS_NUM(result) == 29);
    free(d->entries);
    free(d);
    free(a);
    free(b);
    free(same);
    free(empty);
    puts("string hash unit: ok");
    return 0;
}
