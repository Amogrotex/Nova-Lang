/* builtin.h - Built-in functions for Nova */
#ifndef NOVA_BUILTIN_H
#define NOVA_BUILTIN_H

#include "nova.h"
#include "value.h"
#include "vm.h"

void nova_register_builtins(NovaVM *vm);

#endif /* NOVA_BUILTIN_H */
