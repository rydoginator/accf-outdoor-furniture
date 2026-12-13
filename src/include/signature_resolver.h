#ifndef ACCF_SIGNATURE_RESOLVER_H
#define ACCF_SIGNATURE_RESOLVER_H

/* Bounded PowerPC/DOL signature helpers. Callers must supply executable ranges. */
typedef unsigned char rf_u8;
typedef unsigned short rf_u16;
typedef unsigned int rf_u32;
typedef signed int rf_s32;

#define RF_DOL_TEXT_SECTIONS 7u
#define RF_CACHE_CAPACITY 32u
#define RF_SECTION_DOL 1u
#define RF_SECTION_REL 2u

typedef struct {
    rf_u32 value;
    rf_u32 mask;
} RFInstructionPattern;

typedef struct {
    const RFInstructionPattern *instructions;
    rf_u32 instruction_count;
    rf_s32 result_offset;
    rf_u32 minimum_score;
} RFSignatureAlternative;

typedef struct {
    rf_u32 id;
    const RFSignatureAlternative *alternatives;
    rf_u32 alternative_count;
    rf_u32 minimum_score;
} RFSignature;

typedef struct {
    const volatile rf_u8 *data;
    rf_u32 address;
    rf_u32 size;
    rf_u32 generation;
    rf_u32 kind;
} RFExecutableSection;

typedef struct {
    rf_u32 address;
    rf_u32 match_address;
    rf_u32 score;
    rf_u32 candidates;
} RFResolveResult;

typedef struct {
    rf_u32 signature_id;
    rf_u32 section_address;
    rf_u32 section_size;
    rf_u32 generation;
    rf_u32 kind;
    rf_u32 address;
    rf_u32 valid;
} RFResolvedCacheEntry;

typedef struct {
    RFResolvedCacheEntry entries[RF_CACHE_CAPACITY];
} RFResolvedCache;

static rf_u32 rf_read_be32(const volatile rf_u8 *p) {
    return ((rf_u32)p[0] << 24) | ((rf_u32)p[1] << 16) |
           ((rf_u32)p[2] << 8) | (rf_u32)p[3];
}

static int rf_range_valid(rf_u32 address, rf_u32 size) {
    return size != 0 && address <= 0xffffffffu - (size - 1u);
}

static int rf_section_valid(const RFExecutableSection *section) {
    return section && section->data && section->size >= 4u &&
           (section->address & 3u) == 0 && (section->size & 3u) == 0 &&
           rf_range_valid(section->address, section->size) &&
           (section->kind == RF_SECTION_DOL || section->kind == RF_SECTION_REL);
}

static int rf_popcount32(rf_u32 value) {
    int count = 0;
    while (value) {
        value &= value - 1u;
        ++count;
    }
    return count;
}

static int rf_instruction_matches(rf_u32 instruction,
                                  const RFInstructionPattern *pattern) {
    return pattern && (instruction & pattern->mask) ==
           (pattern->value & pattern->mask);
}

static int rf_match_at(const RFExecutableSection *section, rf_u32 offset,
                       const RFSignatureAlternative *alternative,
                       rf_u32 *score_out) {
    rf_u32 i, score = 0;
    if (!rf_section_valid(section) || !alternative ||
        !alternative->instructions || !alternative->instruction_count ||
        alternative->instruction_count > (section->size / 4u) ||
        offset > section->size - alternative->instruction_count * 4u ||
        ((section->address + offset) & 3u)) return 0;

    for (i = 0; i < alternative->instruction_count; ++i) {
        const RFInstructionPattern *pattern = &alternative->instructions[i];
        rf_u32 instruction = rf_read_be32(section->data + offset + i * 4u);
        if (!rf_instruction_matches(instruction, pattern)) return 0;
        score += (rf_u32)rf_popcount32(pattern->mask);
    }
    if (score < alternative->minimum_score) return 0;
    if (score_out) *score_out = score;
    return 1;
}

/* Select one sufficiently specific best match; tied addresses are ambiguous. */
static int rf_resolve_section(const RFExecutableSection *section,
                              const RFSignature *signature,
                              RFResolveResult *result) {
    rf_u32 a, offset, best_score = 0, best_match = 0, best_address = 0;
    rf_u32 best_candidates = 0;
    if (!result) return 0;
    result->address = result->match_address = result->score = result->candidates = 0;
    if (!rf_section_valid(section) || !signature || !signature->id ||
        !signature->alternatives || !signature->alternative_count) return 0;

    for (a = 0; a < signature->alternative_count; ++a) {
        const RFSignatureAlternative *alternative = &signature->alternatives[a];
        if (!alternative->instructions || !alternative->instruction_count ||
            alternative->instruction_count > section->size / 4u) continue;
        for (offset = 0; offset <= section->size - alternative->instruction_count * 4u; offset += 4u) {
            rf_u32 score, match_address, address;
            if (!rf_match_at(section, offset, alternative, &score)) continue;
            match_address = section->address + offset;
            if (alternative->result_offset < 0) {
                rf_u32 back = (rf_u32)(-alternative->result_offset);
                if (back > match_address - section->address) continue;
                address = match_address - back;
            } else {
                rf_u32 forward = (rf_u32)alternative->result_offset;
                if (forward > section->size - offset - 4u) continue;
                address = match_address + forward;
            }
            if ((address & 3u) || address < section->address ||
                address > section->address + section->size - 4u) continue;

            if (score > best_score) {
                best_score = score;
                best_match = match_address;
                best_address = address;
                best_candidates = 1;
            } else if (score == best_score && address != best_address) {
                ++best_candidates;
            } else if (score == best_score && address == best_address &&
                       match_address < best_match) {
                best_match = match_address;
            }
        }
    }
    if (!best_candidates || best_score < signature->minimum_score) return 0;
    result->score = best_score;
    result->candidates = best_candidates;
    if (best_candidates != 1) return 0;
    result->address = best_address;
    result->match_address = best_match;
    return 1;
}

static int rf_branch_target(rf_u32 pc, rf_u32 instruction, rf_u32 *target_out) {
    rf_s32 displacement;
    rf_u32 target;
    if (!target_out || (instruction >> 26) != 18u) return 0;
    displacement = (rf_s32)(instruction & 0x03fffffcu);
    if (displacement & 0x02000000) displacement |= (rf_s32)0xfc000000u;
    if (instruction & 2u) {
        target = (rf_u32)displacement;
    } else if (displacement < 0) {
        rf_u32 magnitude = (rf_u32)(-(displacement + 1)) + 1u;
        if (pc < magnitude) return 0;
        target = pc - magnitude;
    } else {
        if (pc > 0xffffffffu - (rf_u32)displacement) return 0;
        target = pc + (rf_u32)displacement;
    }
    if (target & 3u) return 0;
    *target_out = target;
    return 1;
}

static int rf_address_in_sections(rf_u32 address,
                                  const RFExecutableSection *sections,
                                  rf_u32 section_count) {
    rf_u32 i;
    if (!sections || (address & 3u)) return 0;
    for (i = 0; i < section_count; ++i) {
        const RFExecutableSection *section = &sections[i];
        if (rf_section_valid(section) && address >= section->address &&
            address - section->address <= section->size - 4u) return 1;
    }
    return 0;
}

static int rf_resolve_branch(const RFExecutableSection *section,
                             const RFResolveResult *match, rf_u32 instruction_offset,
                             const RFExecutableSection *targets, rf_u32 target_count,
                             rf_u32 *target_out) {
    rf_u32 pc, instruction, target;
    if (!rf_section_valid(section) || !match || !target_out ||
        match->candidates != 1u || !match->address ||
        !rf_address_in_sections(match->address, section, 1u) ||
        match->match_address < section->address ||
        !rf_address_in_sections(match->match_address, section, 1u)) return 0;
    pc = match->match_address - section->address;
    if (instruction_offset > section->size - 4u || pc > section->size - 4u - instruction_offset) return 0;
    pc += section->address + instruction_offset;
    instruction = rf_read_be32(section->data + (pc - section->address));
    if (!rf_branch_target(pc, instruction, &target) ||
        !rf_address_in_sections(target, targets, target_count)) return 0;
    *target_out = target;
    return 1;
}

/* Decode lis+addi or lis+ori without confusing signed and unsigned lows. */
static int rf_reconstruct_lis_pair(rf_u32 first, rf_u32 second, rf_u32 *value_out) {
    rf_u32 high_rt, low_rt, low_ra, opcode, high, low, value;
    if (!value_out || (first >> 26) != 15u) return 0;
    high_rt = (first >> 21) & 31u;
    if (((first >> 16) & 31u) != 0u) return 0;
    opcode = second >> 26;
    if (opcode != 14u && opcode != 24u) return 0;
    low_rt = (second >> 21) & 31u;
    low_ra = (second >> 16) & 31u;
    if (low_rt != high_rt || low_ra != high_rt) return 0;
    high = first & 0xffffu;
    low = second & 0xffffu;
    if (opcode == 14u)
        value = (high << 16) + (rf_u32)(rf_s32)(short)low;
    else
        value = (high << 16) | low;
    *value_out = value;
    return 1;
}

static int rf_validate_global(rf_u32 address, rf_u32 lower, rf_u32 upper,
                              rf_u32 alignment) {
    return lower < upper && address >= lower && address < upper &&
           alignment && (alignment & (alignment - 1u)) == 0 &&
           (address & (alignment - 1u)) == 0;
}

static int rf_dol_text_sections(const rf_u8 *file, rf_u32 file_size,
                                RFExecutableSection out[RF_DOL_TEXT_SECTIONS],
                                rf_u32 *count_out) {
    rf_u32 i, count = 0;
    if (!file || !out || !count_out || file_size < 0x100u) return 0;
    for (i = 0; i < RF_DOL_TEXT_SECTIONS; ++i) {
        rf_u32 offset = rf_read_be32(file + i * 4u);
        rf_u32 address = rf_read_be32(file + 0x48u + i * 4u);
        rf_u32 size = rf_read_be32(file + 0x90u + i * 4u);
        if (!size) {
            if (offset || address) return 0;
            continue;
        }
        if (!offset || offset > file_size || size > file_size - offset ||
            (offset & 3u) || (address & 3u) || (size & 3u) ||
            !rf_range_valid(address, size)) return 0;
        out[count].data = file + offset;
        out[count].address = address;
        out[count].size = size;
        out[count].generation = 0;
        out[count].kind = RF_SECTION_DOL;
        ++count;
    }
    if (!count) return 0;
    *count_out = count;
    return 1;
}

static int rf_cache_get(const RFResolvedCache *cache, rf_u32 signature_id,
                        const RFExecutableSection *section, rf_u32 *address_out) {
    rf_u32 i;
    if (!cache || !section || !address_out) return 0;
    for (i = 0; i < RF_CACHE_CAPACITY; ++i) {
        const RFResolvedCacheEntry *entry = &cache->entries[i];
        if (entry->valid && entry->signature_id == signature_id &&
            entry->section_address == section->address &&
            entry->section_size == section->size &&
            entry->kind == section->kind &&
            entry->generation == section->generation) {
            *address_out = entry->address;
            return 1;
        }
    }
    return 0;
}

static void rf_cache_put(RFResolvedCache *cache, rf_u32 signature_id,
                         const RFExecutableSection *section, rf_u32 address) {
    rf_u32 i, slot = signature_id % RF_CACHE_CAPACITY;
    if (!cache || !section || !signature_id) return;
    for (i = 0; i < RF_CACHE_CAPACITY; ++i) {
        rf_u32 candidate = (slot + i) % RF_CACHE_CAPACITY;
        RFResolvedCacheEntry *entry = &cache->entries[candidate];
        if (!entry->valid || (entry->signature_id == signature_id &&
            entry->section_address == section->address)) { slot = candidate; break; }
    }
    cache->entries[slot].signature_id = signature_id;
    cache->entries[slot].section_address = section->address;
    cache->entries[slot].section_size = section->size;
    cache->entries[slot].generation = section->generation;
    cache->entries[slot].kind = section->kind;
    cache->entries[slot].address = address;
    cache->entries[slot].valid = 1;
}

static void rf_cache_invalidate(RFResolvedCache *cache, rf_u32 section_address,
                                rf_u32 current_generation) {
    rf_u32 i;
    if (!cache) return;
    for (i = 0; i < RF_CACHE_CAPACITY; ++i) {
        RFResolvedCacheEntry *entry = &cache->entries[i];
        if (entry->valid && entry->section_address == section_address &&
            entry->generation != current_generation) entry->valid = 0;
    }
}

/* DOL signatures from RUUE01_00 and RUUP01_00; immediates hold scene data. */
static const RFInstructionPattern rf_scene_param_a_instructions[] = {
    {0x28030044u,0xffffffffu}, {0x40800028u,0xffff0003u},
    {0x3c800000u,0xffff0000u}, {0x38000020u,0xffffffffu},
    {0x38840000u,0xffff0000u}, {0x7c6418aeu,0xffffffffu},
    {0x28030040u,0xffffffffu}, {0x41810008u,0xffffffffu},
    {0x7c601b78u,0xffffffffu}, {0x7c030378u,0xffffffffu},
    {0x4e800020u,0xffffffffu}
};
static const RFInstructionPattern rf_conv_ftr_func_instructions[] = {
    {0x28030041u,0xffffffffu}, {0x40800018u,0xffff0003u},
    {0x3c800000u,0xffff0000u}, {0x5460083cu,0xffffffffu},
    {0x38840000u,0xffff0000u}, {0x7c64022eu,0xffffffffu},
    {0x4e800020u,0xffffffffu}, {0x38600021u,0xffffffffu},
    {0x4e800020u,0xffffffffu}
};
static const RFSignatureAlternative rf_scene_param_a_alternatives[] = {
    {rf_scene_param_a_instructions,11u,0,300u}
};
static const RFSignatureAlternative rf_conv_ftr_func_alternatives[] = {
    {rf_conv_ftr_func_instructions,9u,0,240u}
};
static const RFSignature rf_signature_scene_param_a = {
    1u,rf_scene_param_a_alternatives,1u,300u
};
static const RFSignature rf_signature_conv_ftr_func = {
    2u,rf_conv_ftr_func_alternatives,1u,240u
};

#endif
