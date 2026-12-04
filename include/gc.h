/* gc.h - Nova's garbage collector (a precise mark-and-sweep collector). */
#ifndef NOVA_GC_H
#define NOVA_GC_H

#include "nova.h"
#include "value.h"

/*
 * The collector is precise: an object is freed only when it cannot be
 * reached from an explicit root set, so a program can never see a value
 * that has been collected. The roots are the VM stack, the globals, the
 * one-character string cache, the VM's internal dictionaries, the call
 * frames, the exception handlers, the functions the compiler is still
 * building, and temporary roots for objects a C local still holds.
 *
 * Collection happens at safe points only (see gc_maybe_collect): places
 * where every live object is reachable from that root set. Allocating
 * never collects, so an object can not be freed between its creation and
 * the moment the program stores it somewhere reachable.
 */

/* Mark an object (and everything it references) as reachable. */
void gc_mark_obj(NovaVM *vm, Obj *o);

/* Run one full collection. Returns the number of bytes reclaimed. */
size_t gc_collect(NovaVM *vm);

/* Safe point: collect if enough memory has been allocated since the last
 * collection. Only call this where every live object is reachable from
 * the root set: the interpreter loop and the compiler's statement
 * boundary. */
void gc_maybe_collect(NovaVM *vm);

/* Temporary roots, for objects that are only reachable from a C local. */
void gc_root_push(NovaVM *vm, Obj *o);
void gc_root_pop(NovaVM *vm);

/* Release every object. Called when the VM shuts down. */
void gc_free_all(NovaVM *vm);

/* Bytes currently held by live objects (approximate, exact after a
 * collection). */
size_t gc_live_bytes(NovaVM *vm);

#endif /* NOVA_GC_H */
