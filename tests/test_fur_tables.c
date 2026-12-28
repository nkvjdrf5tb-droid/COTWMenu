#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "fur_tables.h"

int main(void)
{
    const char *variant = 0;
    uint32_t weight = 0, total = 0, seed = 0;

    assert(cotw_fur_draw(0xD15DFA04u, 1, 1u, &variant, &weight, &total));
    assert(strcmp(variant, "Grey") == 0);
    assert(weight == 49850u && total == 100001u);

    assert(cotw_fur_find_variant_seed(0xD15DFA04u, 1, "Melanistic",
                                      1u, 1000000u, &seed));
    assert(cotw_fur_draw(0xD15DFA04u, 1, seed, &variant, &weight, &total));
    assert(strcmp(variant, "Melanistic") == 0);

    assert(cotw_fur_find_rare_seed(0xD15DFA04u, 2, 1u,
                                   1000000u, &seed, &variant));
    assert(variant != 0);
    assert(cotw_fur_draw(0xD15DFA04u, 2, seed, &variant, &weight, &total));
    assert((uint64_t)weight * 100u <= total);

    assert(cotw_fur_draw_great_one(0xD15DFA04u, 1, 1u,
                                   &variant, &weight, &total));
    assert(weight == 25u && total == 225u);
    assert(cotw_fur_find_great_one_variant_seed(0xD15DFA04u, 1,
                                                "Frostbite", 1u,
                                                1000000u, &seed));
    assert(cotw_fur_draw_great_one(0xD15DFA04u, 1, seed,
                                   &variant, &weight, &total));
    assert(strcmp(variant, "Frostbite") == 0);

    assert(!cotw_fur_draw_great_one(0xFFFFFFFFu, 1, 1u,
                                    &variant, &weight, &total));
    assert(cotw_fur_make_rare_seed(0xD15DFA04u, 1, 42u, &seed, &variant));
    assert(cotw_fur_draw(0xD15DFA04u, 1, seed, &variant, &weight, &total));
    assert((uint64_t)weight * 100u <= total);

    assert(!cotw_fur_draw(0xFFFFFFFFu, 1, 1u, &variant, &weight, &total));
    return 0;
}
