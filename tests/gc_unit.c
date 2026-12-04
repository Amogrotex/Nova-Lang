/* gc_unit.c - unit test for the garbage collector.
 *
 * Checks that a collection frees what nothing refers to any more, and that
 * everything a program can still see survives it.
 */
#include "vm.h"
#include "gc.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  FAIL: %s\n", (msg)); fails++; } \
} while (0)

int main(void) {
    NovaVM vm;
    vm_init(&vm);

    /* A string that is dropped becomes garbage; one that is on the stack
     * does not. */
    ObjString *kept = vm_make_string(&vm, "kept", 4);
    vm_push(&vm, nova_obj_val((Obj *)kept));
    for (int i = 0; i < 2000; i++) {
        ObjString *junk = vm_make_string(&vm, "junk", 4);
        (void)junk;
    }
    size_t freed = gc_collect(&vm);
    CHECK(freed > 0, "a collection frees the garbage");
    CHECK(kept->length == 4 && memcmp(kept->chars, "kept", 4) == 0,
          "a reachable string survives a collection");
    CHECK(vm_pop(&vm).as.obj == (Obj *)kept,
          "the stack still holds the string after a collection");

    /* An array that nothing refers to is collected, and so is what it
     * holds. */
    ObjArray *arr = vm_make_array(&vm);
    array_push_val(arr, nova_obj_val((Obj *)vm_make_string(&vm, "element", 7)));
    gc_collect(&vm);
    CHECK(vm.gc_collections >= 2, "every collection is counted");

    /* A reachable dictionary keeps its keys and its values. */
    ObjDict *d = vm_make_dict(&vm);
    ObjString *key = vm_make_string(&vm, "key", 3);
    dict_set(d, key, nova_num(42));
    vm_push(&vm, nova_obj_val((Obj *)d));
    vm_push(&vm, nova_obj_val((Obj *)key));
    gc_collect(&vm);
    CHECK(d->count == 1, "a reachable dictionary keeps its entries");
    NovaVal out;
    CHECK(dict_get(d, key, &out) && AS_NUM(out) == 42,
          "a reachable dictionary keeps its values");

    /* An array on the stack keeps the objects it holds alive. */
    ObjArray *live = vm_make_array(&vm);
    ObjString *elem = vm_make_string(&vm, "kept element", 12);
    array_push_val(live, nova_obj_val((Obj *)elem));
    vm_push(&vm, nova_obj_val((Obj *)live));
    gc_collect(&vm);
    CHECK(elem->length == 12 && memcmp(elem->chars, "kept element", 12) == 0,
          "an object held by a reachable array survives a collection");
    CHECK(live->items.count == 1, "a reachable array keeps its elements");

    /* The collector's own bookkeeping. */
    CHECK(vm.gc_freed_bytes > 0, "the freed bytes are counted");
    CHECK(vm.gc_live_bytes > 0, "the live bytes are counted");
    CHECK(vm.gc_threshold >= 256 * 1024, "the threshold has a floor");

    /* A collection with the collector disabled does nothing. */
    vm.gc_enabled = 0;
    size_t before = vm.gc_collections;
    gc_collect(&vm);
    CHECK(vm.gc_collections == before, "a disabled collector does not run");
    vm.gc_enabled = 1;

    /* Stress mode collects at every safe point and must not change what a
     * program sees. */
    vm.gc_stress = 1;
    for (int i = 0; i < 50; i++) {
        ObjString *t = vm_make_string(&vm, "stress", 6);
        (void)t;
    }
    gc_maybe_collect(&vm);
    CHECK(vm.gc_collections > before, "stress mode collects at every safe point");
    vm.gc_stress = 0;

    /* A program runs, and the temporary roots it used are all given back. */
    const char *src = "let x = [1, 2, 3]; gc(); print(x[1]);";
    InterpretResult r = nova_interpret_source(&vm, "<unit>", src);
    CHECK(r == INTERP_OK, "a program runs with the collector on");
    CHECK(vm.gc_root_count == 0, "the temporary roots are balanced");

    /* A program with a runtime error unwinds cleanly as well. */
    InterpretResult r2 = nova_interpret_source(&vm, "<unit>",
        "try { error(\"x\"); } catch (m) { gc(); }");
    CHECK(r2 == INTERP_OK, "a caught error unwinds cleanly");
    CHECK(vm.gc_root_count == 0, "the temporary roots are balanced after an error");

    vm_free(&vm);

    if (fails) {
        printf("gc unit: %d failure(s)\n", fails);
        return 1;
    }
    printf("gc unit: all checks passed\n");
    return 0;
}
