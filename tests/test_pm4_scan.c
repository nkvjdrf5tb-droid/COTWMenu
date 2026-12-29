#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "pm4_scan.h"

#define TYPE3(op, count) (0xC0000000u | ((uint32_t)(count) << 16) | ((uint32_t)(op) << 8))

static int readable(const void *address, size_t bytes, void *userdata)
{
    (void)userdata;
    return address != 0 && bytes > 0 && bytes <= (64u * 1024u * 1024u);
}

static uint32_t make_target_packet(uint32_t *out, uint32_t start_reg,
                                   uint32_t base, uint32_t width,
                                   uint32_t height, uint32_t info)
{
    uint32_t pitch_tilemax = width / 8u - 1u;
    uint32_t slice_tilemax = (width * height) / 64u - 1u;
    out[0] = TYPE3(0x69, 6);
    out[1] = start_reg;
    out[2] = base;
    out[3] = pitch_tilemax;
    out[4] = slice_tilemax;
    out[5] = 0;
    out[6] = info;
    out[7] = 0;
    return 8;
}

static uint32_t make_draw_packet(uint32_t *out)
{
    out[0] = TYPE3(0x2D, 0);
    out[1] = 0;
    return 2;
}

int main(void)
{
    uint32_t dcb[32] = {0};
    uint32_t dcb_size;
    void *dcbs[1];
    uint32_t sizes[1];
    cotw_pm4_scan_result result;
    uint32_t cursor = 0;

    cursor += make_target_packet(&dcb[cursor], 0x318, 0x12345,
                                 1920, 1080,
                                 (1u << 13) | (1u << 14) |
                                 (3u << 26) | (1u << 28));
    cursor += make_draw_packet(&dcb[cursor]);

    /* A smaller MRT slot must not replace the largest scene target. */
    cursor += make_target_packet(&dcb[cursor], 0x327, 0x23456,
                                 1280, 720, 0);
    cursor += make_draw_packet(&dcb[cursor]);

    dcb_size = cursor * sizeof(uint32_t);
    dcbs[0] = dcb;
    sizes[0] = dcb_size;

    assert(cotw_pm4_scan(dcbs, sizes, 1, readable, 0, &result) == 1);
    assert(result.has_largest);
    assert(result.has_last_slot0);
    assert(result.largest.slot == 0);
    assert(result.largest.width == 1920);
    assert(result.largest.height == 1080);
    assert(result.largest.base_address == 0x1234500ull);
    assert(result.last_slot0.width == 1920);
    assert(result.draws == 2);
    assert(result.target_writes == 2);

    cotw_pm4_target_disable_compression(&result.largest);
    assert((result.largest.regs[4] &
            ((1u << 13) | (1u << 14) | (3u << 26) | (1u << 28))) == 0);

    /* Indirect-buffer chains are followed when the caller validates memory. */
    {
        uint32_t indirect[10] = {0};
        uint32_t top[4] = {0};
        uint32_t indirect_count = 0;
        uint64_t address;
        indirect_count += make_target_packet(&indirect[indirect_count],
                                             0x318, 0x34567, 1920, 1080, 0);
        indirect_count += make_draw_packet(&indirect[indirect_count]);
        address = (uint64_t)(uintptr_t)indirect;
        top[0] = TYPE3(0x3F, 2);
        top[1] = (uint32_t)(address & ~3ull);
        top[2] = (uint32_t)((address >> 32) & 0xFFFFu);
        top[3] = indirect_count;
        dcbs[0] = top;
        sizes[0] = sizeof(top);
        assert(cotw_pm4_scan(dcbs, sizes, 1, readable, 0, &result) == 1);
        assert(result.chains == 1);
        assert(result.last_slot0.base_address == 0x3456700ull);
    }

    /* Truncated packet streams fail closed. */
    {
        uint32_t broken[2] = { TYPE3(0x69, 6), 0x318 };
        dcbs[0] = broken;
        sizes[0] = sizeof(broken);
        assert(cotw_pm4_scan(dcbs, sizes, 1, readable, 0, &result) == 0);
    }

    assert(cotw_pm4_scan(dcbs, sizes, 0, readable, 0, &result) == 0);

    /* The retail GNM PrepareFlip packet is the final 64 dwords of the last DCB. */
    {
        uint32_t flip_dcb[65] = {0};
        uint32_t tail_offset = 0, tail_dwords = 0;
        flip_dcb[0] = 0x80000000u; /* Type-2 NOP before the packet */
        flip_dcb[1] = 0xC03E1000u; /* Validated 64-dword PrepareFlip header */
        flip_dcb[2] = 0x68750777u; /* Validated flip marker */
        assert(cotw_pm4_find_flip_tail(flip_dcb, 65,
                                      &tail_offset, &tail_dwords) == 1);
        assert(tail_offset == 1);
        assert(tail_dwords == 64);

        flip_dcb[2] = 0x68750700u; /* Unknown marker */
        assert(cotw_pm4_find_flip_tail(flip_dcb, 65,
                                      &tail_offset, &tail_dwords) == 0);
        flip_dcb[2] = 0x68750778u;
        flip_dcb[1] = 0xC01E1000u; /* Wrong packet size */
        assert(cotw_pm4_find_flip_tail(flip_dcb, 65,
                                      &tail_offset, &tail_dwords) == 0);
    }
    return 0;
}
