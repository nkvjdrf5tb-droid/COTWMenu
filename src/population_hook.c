#include "population_hook.h"

/* Deliberately disabled: no verified PS4 CUSA08661 02.11 population
 * deserializer RVA/prologue or live reserve layout is available yet.
 * Keep the pure, host-tested population transformer separate from the game
 * process until those offsets are confirmed against the exact EBOOT. */
int cotw_population_hook_install(void)
{
    return -1;
}

void cotw_population_hook_remove(void)
{
}

#endif /* COTW_ENABLE_UNVERIFIED_POPULATION_HOOK */
