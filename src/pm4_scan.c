#include "pm4_scan.h"

#include <string.h>

#define PM4_TYPE3 3u
#define PM4_OP_SET_CONTEXT_REG 0x69u
#define PM4_OP_INDIRECT_BUFFER 0x3Fu
#define PM4_OP_INDIRECT_BUFFER_CONST 0x33u
#define PM4_CONTEXT_BASE 0xA000u
#define PM4_CB_COLOR0_BASE 0xA318u
#define PM4_CB_COLOR0_DCC_BASE 0xA325u
#define PM4_CB_SLOT_STRIDE 0x0Fu
#define PM4_CB_REQUIRED_REGS 6u
#define PM4_MAX_CHAIN_DEPTH 64u
#define PM4_MAX_IB_DWORDS (16u * 1024u * 1024u)
#define PM4_SCAN_BUDGET (64ull * 1024ull * 1024ull)
#define PM4_NUM_HW_REGS (PM4_CB_COLOR0_DCC_BASE - PM4_CB_COLOR0_BASE + 1u)

typedef struct scan_state {
    uint32_t regs[COTW_PM4_MAX_TARGETS][COTW_PM4_TARGET_REGS];
    uint32_t written[COTW_PM4_MAX_TARGETS];
    uint64_t dwords_scanned;
    cotw_pm4_scan_result *out;
    cotw_pm4_readable_fn readable;
    void *userdata;
} scan_state;

static int is_draw_opcode(uint32_t opcode)
{
    switch (opcode) {
    case 0x24: case 0x27: case 0x29: case 0x2D:
    case 0x35: case 0x58: case 0x59:
        return 1;
    default:
        return 0;
    }
}

static int target_from_regs(const uint32_t *regs, uint32_t slot,
                            cotw_pm4_target *out)
{
    uint32_t pitch, slice, height;
    uint64_t base;

    base = (uint64_t)regs[0] << 8;
    pitch = ((regs[1] & 0x7FFu) + 1u) * 8u;
    slice = ((regs[2] & 0x3FFFFFu) + 1u) * 64u;

    if (!base || !pitch || !slice || slice % pitch)
        return 0;
    height = slice / pitch;
    if (!height || pitch > 16384u || height > 16384u)
        return 0;

    memset(out, 0, sizeof(*out));
    memcpy(out->regs, regs, PM4_NUM_HW_REGS * sizeof(uint32_t));
    out->base_address = base;
    out->width = pitch;
    out->height = height;
    out->slot = slot;
    out->area = (uint64_t)pitch * height;
    return 1;
}

static void evaluate_slots(scan_state *st, int from_draw)
{
    for (uint32_t slot = 0; slot < COTW_PM4_MAX_TARGETS; ++slot) {
        cotw_pm4_target candidate;
        if ((st->written[slot] & ((1u << PM4_CB_REQUIRED_REGS) - 1u)) !=
            ((1u << PM4_CB_REQUIRED_REGS) - 1u))
            continue;
        if (!target_from_regs(st->regs[slot], slot, &candidate)) {
            st->out->rejected_targets++;
            continue;
        }
        if (!st->out->has_largest ||
            candidate.area > st->out->largest.area) {
            st->out->largest = candidate;
            st->out->has_largest = 1;
        }
        if (from_draw && slot == 0) {
            st->out->last_slot0 = candidate;
            st->out->has_last_slot0 = 1;
        }
    }
}

static void scan_buffer(scan_state *st, const uint32_t *dw,
                        uint32_t num_dwords, uint32_t depth);

static void follow_indirect(scan_state *st, const uint32_t *body,
                            uint32_t depth)
{
    uint64_t base;
    uint32_t dwords;
    size_t bytes;

    if (depth >= PM4_MAX_CHAIN_DEPTH) return;
    base = (uint64_t)(body[0] & ~3u) |
           ((uint64_t)(body[1] & 0xFFFFu) << 32);
    dwords = body[2] & 0xFFFFFu;
    if (!base || !dwords || dwords > PM4_MAX_IB_DWORDS) return;
    bytes = (size_t)dwords * sizeof(uint32_t);
    if (!st->readable ||
        !st->readable((const void *)(uintptr_t)base, bytes, st->userdata))
        return;
    st->out->chains++;
    scan_buffer(st, (const uint32_t *)(uintptr_t)base, dwords, depth + 1);
}

static void apply_context_regs(scan_state *st, const uint32_t *body,
                               uint32_t packet_count)
{
    uint32_t start_reg = body[0] & 0xFFFFu;
    uint32_t num_data = packet_count;
    st->out->context_writes++;

    for (uint32_t slot = 0; slot < COTW_PM4_MAX_TARGETS; ++slot) {
        uint32_t slot_start = PM4_CB_COLOR0_BASE - PM4_CONTEXT_BASE +
                              slot * PM4_CB_SLOT_STRIDE;
        uint32_t slot_end = slot_start + PM4_NUM_HW_REGS;
        uint32_t from = start_reg > slot_start ? start_reg : slot_start;
        uint32_t end = start_reg + num_data;
        uint32_t to = end < slot_end ? end : slot_end;

        if (from >= to) continue;
        st->out->target_writes++;
        for (uint32_t reg = from; reg < to; ++reg) {
            uint32_t index = reg - slot_start;
            st->regs[slot][index] = body[1u + (reg - start_reg)];
            st->written[slot] |= 1u << index;
        }
    }
}

static void scan_buffer(scan_state *st, const uint32_t *dw,
                        uint32_t num_dwords, uint32_t depth)
{
    uint32_t idx = 0;
    if (!dw || !num_dwords) return;

    while (idx < num_dwords) {
        uint32_t header, type, opcode, count, packet_dwords;
        const uint32_t *body;

        if (st->dwords_scanned++ > PM4_SCAN_BUDGET) return;
        header = dw[idx];
        type = (header >> 30) & 3u;

        if (type == 0) {
            uint32_t skip = ((header >> 16) & 0x3FFFu) + 2u;
            if (skip > num_dwords - idx) break;
            idx += skip;
            continue;
        }
        if (type != PM4_TYPE3) {
            idx++;
            continue;
        }

        opcode = (header >> 8) & 0xFFu;
        count = (header >> 16) & 0x3FFFu;
        packet_dwords = count + 2u;
        if (packet_dwords > num_dwords - idx) break;

        st->out->packets++;
        body = &dw[idx + 1u];

        if (opcode == PM4_OP_SET_CONTEXT_REG && count >= 1u) {
            apply_context_regs(st, body, count);
        } else if ((opcode == PM4_OP_INDIRECT_BUFFER ||
                    opcode == PM4_OP_INDIRECT_BUFFER_CONST) && count >= 2u) {
            follow_indirect(st, body, depth);
        } else if (is_draw_opcode(opcode)) {
            st->out->draws++;
            evaluate_slots(st, 1);
        }
        idx += packet_dwords;
    }
}

int cotw_pm4_scan(void *const dcb_addresses[], const uint32_t dcb_sizes[],
                 uint32_t count, cotw_pm4_readable_fn readable,
                 void *userdata, cotw_pm4_scan_result *out)
{
    scan_state state;
    if (!dcb_addresses || !dcb_sizes || !out || count == 0 || count > 64)
        return 0;

    memset(out, 0, sizeof(*out));
    memset(&state, 0, sizeof(state));
    state.out = out;
    state.readable = readable;
    state.userdata = userdata;

    for (uint32_t i = 0; i < count; ++i) {
        size_t bytes = dcb_sizes[i];
        if (!dcb_addresses[i] || bytes < 8u || (bytes & 3u))
            continue;
        if (!readable || !readable(dcb_addresses[i], bytes, userdata))
            continue;
        scan_buffer(&state, (const uint32_t *)dcb_addresses[i],
                    (uint32_t)(bytes / sizeof(uint32_t)), 0);
    }

    /* A submit may bind a target without drawing in this particular DCB. */
    evaluate_slots(&state, 0);
    return out->has_largest != 0;
}

void cotw_pm4_target_disable_compression(cotw_pm4_target *target)
{
    if (!target) return;
    /* CB_COLORn_INFO: fast_clear[13], compression[14],
     * FMASK compression mode[27:26], DCC enable[28]. */
    target->regs[4] &= ~((1u << 13) | (1u << 14) |
                         (3u << 26) | (1u << 28));
}

int cotw_pm4_find_flip_tail(const uint32_t *dw, uint32_t nd,
                            uint32_t *tail_offset, uint32_t *tail_dwords)
{
    uint32_t pos = 0, last_offset = 0, last_length = 0;
    uint32_t last_opcode = 0, last_first_body = 0;

    if (!dw || !tail_offset || !tail_dwords || nd < 32u || nd > 65536u)
        return 0;

    while (pos < nd) {
        uint32_t header = dw[pos];
        uint32_t type = header >> 30;
        uint32_t count, opcode, length;

        if (type == 2u) {
            ++pos;
            continue;
        }
        if (type == 1u) return 0;

        count = (header >> 16) & 0x3FFFu;
        opcode = type == 3u ? ((header >> 8) & 0xFFu) : 0u;
        length = (type == 3u && opcode == 0x10u && count == 0x3FFFu)
            ? 1u : count + 2u;
        if (length > nd - pos) return 0;

        last_offset = pos;
        last_length = length;
        last_opcode = opcode;
        last_first_body = length >= 2u ? dw[pos + 1u] : 0u;
        pos += length;
    }

    if (pos == nd && last_opcode == 0x10u &&
        last_length >= 32u && last_length <= 128u &&
        (last_first_body >> 8) == 0x687507u &&
        last_offset + last_length == nd) {
        *tail_offset = last_offset;
        *tail_dwords = last_length;
        return 1;
    }
    return 0;
}
