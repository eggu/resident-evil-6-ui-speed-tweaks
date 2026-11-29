#include "resolve.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const menu_class_names[MENU_CLASS_COUNT] = {
    "uIdCustomize10", "uIdDogTagMenu", "uIdExtra", "uIdLeaderboard10", "uIdLeaderboard20",
    "uIdLeaderboard30", "uIdLeaderboard40", "uIdLeaderboard50", "uIdLeaderboard60",
    "uIdLeaderboard70", "uIdMenu", "uIdOption10", "uIdOption11", "uIdOption12", "uIdOption13",
    "uIdOption14", "uIdOption15", "uIdOption16", "uIdOption17", "uIdOption18", "uIdOption19",
    "uIdRecord00", "uIdSkillSet10", "uIdSpecial00", "uIdStartUp00", "uIdStartUp01",
    "uIdStartUp02", "uIdStartUp04", "uIdStartUp0c", "uIdStartUp0d", "uIdStartUp0e",
    "uIdStartUp0f", "uIdStartUp10", "uIdStartUp12", "uIdStartUp13", "uIdStartUp14",
    "uIdStartUp15", "uIdStartUp16", "uIdStartUp17", "uIdStartUp18", "uIdStartUp19",
    "uIdStartUp1a", "uIdStartUp1b", "uIdStartUp1c", "uIdStartUp1d", "uIdStartUp1e",
    "uIdStartUp20", "uIdStartUp28", "uIdStartUp29", "uIdStartUp30", "uIdStartUp31",
    "uIdStartUp32", "uIdStartUp33", "uIdStartUp34", "uIdStartUp36", "uIdStartUp37",
    "uIdStartUp38", "uIdStartUp40", "uIdStartUp43", "uIdStartUp44", "uIdStartUp46",
    "uIdStartUp47", "uIdStartUp48", "uIdStartUp50", "uIdStartUp53", "uIdStartUp54",
    "uIdStartUp57", "uIdStartUp58", "uIdStartUp60", "uIdStartUp63", "uIdStartUp68",
    "uIdStartUp70", "uIdStartUp73", "uIdStartUp78", "uIdTitle00",
};
const char *const scheduler_class_names[SCHEDULER_CLASS_COUNT] = {
    "uScheduler", "uCamScheduler", "uEffScheduler", "uScrScheduler",
};

// ---- Image access ----

static uint32_t u32(const BYTE8 *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static const BYTE8 *at(const Image *img, uint32_t va)
{
    return img->base + (va - img->image_base);
}

static int in_range(uint32_t va, uint32_t start, uint32_t size, uint32_t len)
{
    return va >= start && va - start <= size && size - (va - start) >= len;
}

int image_open(Image *img, const BYTE8 *base)
{
    memset(img, 0, sizeof *img);
    if (base[0] != 'M' || base[1] != 'Z')
        return 0;
    const BYTE8 *pe = base + u32(base + 0x3c);
    if (memcmp(pe, "PE\0\0", 4) || (pe[4] | pe[5] << 8) != 0x14c)
        return 0;
    unsigned sections = pe[6] | pe[7] << 8, optional = pe[20] | pe[21] << 8;
    img->base = base;
    img->timestamp = u32(pe + 8);
    img->entry = u32(pe + 24 + 16);
    img->image_base = u32(pe + 24 + 28);
    img->size_of_image = u32(pe + 24 + 56);
    for (unsigned i = 0; i < sections; ++i) {
        const BYTE8 *s = pe + 24 + optional + 40 * i;
        uint32_t va = img->image_base + u32(s + 12), size = u32(s + 8);
        if (!memcmp(s, ".text", 6)) {
            img->text_va = va;
            img->text_size = size;
        } else if (!memcmp(s, ".rdata", 7)) {
            img->rdata_va = va;
            img->rdata_size = size;
        }
    }
    img->entry += img->image_base;
    return img->text_size && img->rdata_size;
}

// ---- Signatures ----

typedef struct {
    const char *name, *pattern;
    int offset; // site = match + offset
} Sig;

#define MAX_PATTERN 64

typedef struct {
    BYTE8 bytes[MAX_PATTERN], known[MAX_PATTERN];
    int length, run, run_length; // longest fixed run, searched first
} Pattern;

static void parse(const char *text, Pattern *p)
{
    p->length = 0;
    for (const char *c = text; *c && p->length < MAX_PATTERN;) {
        if (*c == ' ') {
            ++c;
            continue;
        }
        int known = c[0] != '?';
        p->known[p->length] = (BYTE8)known;
        p->bytes[p->length++] = known ? (BYTE8)strtoul((char[3]){c[0], c[1], 0}, NULL, 16) : 0;
        c += 2;
    }
    p->run = p->run_length = 0;
    for (int i = 0, n = 0; i < p->length; ++i) {
        n = p->known[i] ? n + 1 : 0;
        if (n > p->run_length) {
            p->run_length = n;
            p->run = i - n + 1;
        }
    }
}

// Counts every match inside .text; *first receives the first match's address.
static int scan(const Image *img, const Pattern *p, uint32_t *first)
{
    const BYTE8 *text = at(img, img->text_va), *end = text + img->text_size;
    const BYTE8 *run = p->bytes + p->run;
    int hits = 0;
    for (const BYTE8 *c = text + p->run; c + p->length - p->run <= end; ++c) {
        c = memchr(c, run[0], (size_t)(end - c));
        if (!c || c + p->length - p->run > end)
            break;
        if (memcmp(c, run, (size_t)p->run_length))
            continue;
        const BYTE8 *start = c - p->run;
        int match = 1;
        for (int i = 0; i < p->length && match; ++i)
            match = !p->known[i] || start[i] == p->bytes[i];
        if (match && hits++ == 0)
            *first = img->text_va + (uint32_t)(start - text);
    }
    return hits;
}

typedef struct {
    char *text;
    size_t size, used;
} Log;

static void logf_(Log *log, const char *format, const char *a, int b)
{
    if (log->used >= log->size)
        return;
    int n = snprintf(log->text + log->used, log->size - log->used, format, a, b);
    if (n > 0)
        log->used += (size_t)n < log->size - log->used ? (size_t)n : log->size - log->used - 1;
}

// Resolves one signature to a site; logs and returns 0 unless it matches exactly once.
static uint32_t find(const Image *img, const Sig *sig, Log *log)
{
    Pattern p;
    parse(sig->pattern, &p);
    uint32_t first = 0;
    int hits = scan(img, &p, &first);
    if (hits != 1) {
        logf_(log, "  signature %s: %d matches (need 1)\r\n", sig->name, hits);
        return SITE_NONE;
    }
    return first + (uint32_t)sig->offset;
}

static uint32_t call_target(const Image *img, uint32_t site)
{
    return *at(img, site) == 0xe8 ? site + 5 + u32(at(img, site + 1)) : 0;
}

// Compares a float in the image by its bits: on x86 builds a float literal such as 0.3f can
// be evaluated with excess precision and never compare equal to the stored float.
static int float_bits(const Image *img, uint32_t va, uint32_t bits)
{
    return u32(at(img, va)) == bits;
}

// ---- Class vtables by type name ----
// DTI registration `push name; mov ecx, DTI`, getter `mov eax, DTI; ret` at vtable+0x10.

typedef struct {
    const char *name;
    uint32_t dti, getter, vtable;
    int dtis, getters, vtables;
} ClassHit;

static int compare_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static void find_classes(const Image *img, ClassHit *hits, int count)
{
    const BYTE8 *text = at(img, img->text_va);
    for (uint32_t i = 0; i + 10 <= img->text_size; ++i) {
        if (text[i] != 0x68 || text[i + 5] != 0xb9)
            continue;
        uint32_t name = u32(text + i + 1);
        if (!in_range(name, img->rdata_va, img->rdata_size, 4) || *at(img, name) != 'u')
            continue;
        const char *s = (const char *)at(img, name);
        for (int k = 0; k < count; ++k) {
            size_t n = strlen(hits[k].name);
            if (!in_range(name, img->rdata_va, img->rdata_size, (uint32_t)n + 1) ||
                memcmp(s, hits[k].name, n + 1))
                continue;
            uint32_t dti = u32(text + i + 6);
            if (hits[k].dti != dti)
                ++hits[k].dtis;
            hits[k].dti = dti;
        }
    }
    for (uint32_t i = 0; i + 6 <= img->text_size; ++i) {
        if (text[i] != 0xb8 || text[i + 5] != 0xc3)
            continue;
        uint32_t dti = u32(text + i + 1);
        for (int k = 0; k < count; ++k)
            if (hits[k].dtis == 1 && hits[k].dti == dti) {
                ++hits[k].getters;
                hits[k].getter = img->text_va + i;
            }
    }
    uint32_t *getters = malloc(sizeof *getters * (size_t)count);
    int n = 0;
    for (int k = 0; k < count; ++k)
        if (hits[k].getters == 1)
            getters[n++] = hits[k].getter;
    qsort(getters, (size_t)n, sizeof *getters, compare_u32);
    const BYTE8 *rdata = at(img, img->rdata_va);
    for (uint32_t i = 0; n && i + 4 <= img->rdata_size; i += 4) {
        uint32_t value = u32(rdata + i);
        if (!bsearch(&value, getters, (size_t)n, sizeof *getters, compare_u32))
            continue;
        for (int k = 0; k < count; ++k)
            if (hits[k].getters == 1 && hits[k].getter == value) {
                ++hits[k].vtables;
                hits[k].vtable = img->rdata_va + i - 0x10;
            }
    }
    free(getters);
}

// ---- Groups ----

static const Sig confirm_sig = {"confirm",
    "6A 00 E8 ?? ?? ?? ?? 5B 5F C3 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C3 74 ??", 23};
static const Sig save_sigs[5] = {
    {"save1", "F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 86 8C 04 00 00 C6 86 85 04 00 00 16", 0},
    {"save2", "F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 86 8C 04 00 00 E9 ?? ?? ?? ??", 0},
    {"save3", "F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 86 8C 04 00 00 8B CE", 0},
    {"save4", "74 ?? C6 80 7D 01 00 00 01 F3 0F 10 05 ?? ?? ?? ??", 9},
    {"save5", "F3 0F 10 05 ?? ?? ?? ?? 00 5E 39 F3 0F 11 46 58", 0},
};
static const Sig coll_sigs[8] = {
    {"coll1", "8B CE E8 ?? ?? ?? ?? 83 7E 64 00 C6 46 51 01 74 ??", 2},
    {"coll2", "53 8B CE E8 ?? ?? ?? ?? 6A 00 8B CE E8 ?? ?? ?? ?? 83 7E 64 00 74 ??", 12},
    {"coll3", "89 B5 28 05 00 00 85 F6 74 ?? 81 4E 10 00 20 00 00 57 8B CE E8 ?? ?? ?? ?? "
              "6A 00 8B CE E8 ?? ?? ?? ??", 29},
    {"coll4", "89 B5 2C 05 00 00 85 F6 74 ?? 81 4E 10 00 20 00 00 57 8B CE E8 ?? ?? ?? ?? "
              "6A 00 8B CE E8 ?? ?? ?? ??", 29},
    {"coll5", "89 B5 38 05 00 00 85 F6 74 ?? 81 4E 10 00 20 00 00 57 8B CE E8 ?? ?? ?? ?? "
              "6A 00 8B CE C6 46 51 00 E8 ?? ?? ?? ??", 33},
    {"coll6", "89 B5 3C 05 00 00 85 F6 74 ?? 81 4E 10 00 20 00 00 57 8B CE E8 ?? ?? ?? ?? "
              "6A 00 8B CE C6 46 51 00 E8 ?? ?? ?? ??", 33},
    {"coll7", "74 ?? 81 4E 10 00 20 00 00 55 8B CE E8 ?? ?? ?? ?? 6A 00 8B CE E8 ?? ?? ?? ??", 21},
    {"coll8", "C7 87 34 05 00 00 00 00 00 00 81 4E 10 00 20 00 00 55 8B CE E8 ?? ?? ?? ?? "
              "6A 00 8B CE E8 ?? ?? ?? ??", 29},
};
static const Sig fade_sigs[2] = {
    {"fade1", "C7 86 E8 12 00 00 02 00 00 00 E9 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ??", 17},
    {"fade2", "E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 39 9E 3C 02 00 00 75 ??", 0},
};
static const Sig select_sig = {"select",
    "0F 57 C9 0F 2F C1 F3 0F 10 15 ?? ?? ?? ?? 76 ?? A1 ?? ?? ?? ??", 6};
static const Sig fade_time_sig = {"fade_time",
    "C6 46 38 50 E9 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 8B 11 F3 0F 10 05 ?? ?? ?? ??", 17};
static const Sig spin_sig = {"spin", "F3 0F 10 86 78 02 00 00 F3 0F 58 05 ?? ?? ?? ??", 8};
static const Sig delta_sigs[7] = {
    {"delta1", "F3 0F 10 80 34 02 01 00 F3 0F 58 86 D8 12 00 00", 0},
    {"delta2", "F3 0F 10 80 34 02 01 00 F3 0F 58 86 DC 12 00 00", 0},
    {"delta3", "F3 0F 10 80 34 02 01 00 F3 0F 58 86 E0 12 00 00", 0},
    {"delta4", "F3 0F 10 80 34 02 01 00 8B CE F3 0F 11 44 24 0C", 0},
    {"delta5", "F3 0F 10 80 34 02 01 00 F3 0F 58 86 A8 05 00 00", 0},
    {"delta6", "F3 0F 10 80 34 02 01 00 F3 0F 58 86 B0 05 00 00", 0},
    {"delta7", "F3 0F 10 80 34 02 01 00 F3 0F 58 86 B4 05 00 00", 0},
};
static const Sig delta_add_sig = {"delta_add", "F3 0F 58 80 34 02 01 00 F3 0F 11 86 AC 05 00 00", 0};
static const Sig delta_sub_sig = {"delta_sub", "F3 0F 5C 80 34 02 01 00 F3 0F 11 86 94 02 00 00", 0};
static const Sig fade_update_sig = {"fade_update",
    "A1 ?? ?? ?? ?? F3 0F 10 81 C0 00 00 00 F3 0F 5C 80 34 02 01 00", 0};
static const Sig globals_sig = {"main_system", "8B 0D ?? ?? ?? ?? 80 B9 50 02 01 00 00 8B 44 24 04 53", 2};
static const Sig pad_sig = {"pad", "8B 44 24 04 53 56 74 ?? 33 F6 EB ?? 8B 0D ?? ?? ?? ??", 14};
static const Sig pad_state_sig = {"pad_state",
    "8B 44 24 04 83 F8 10 72 ?? 33 C0 C2 04 00 8D 04 40 8B 84 C1 BC 03 00 00", 0};
static const Sig mouse_sig = {"mouse", "78 ?? 8B 15 ?? ?? ?? ?? 8A 42 50 24 01 5E 0A C3 5B", 4};
static const Sig sched_length_sig = {"scheduler_length", "83 79 64 00 75 ?? 33 C0 C3 8B 49 64 8B 01", 0};
static const Sig sched_advance_sig = {"scheduler_advance", "F3 0F 10 46 4C F3 0F 59 46 20 F3 0F 58 46 44", 0};
static const Sig frame_sigs[2] = {
    {"frame_ecx", "F3 0F 10 41 70 F3 0F 5E 41 40 F3 0F 11 81 34 02 01 00", 10},
    {"frame_esi", "F3 0F 10 46 70 F3 0F 5E 46 40 F3 0F 11 86 34 02 01 00", 10},
};

static int all_found(const uint32_t *sites, int count)
{
    for (int i = 0; i < count; ++i)
        if (!sites[i])
            return 0;
    return 1;
}

static int same_target(const Image *img, const uint32_t *calls, int count, uint32_t *target)
{
    *target = call_target(img, calls[0]);
    for (int i = 1; i < count; ++i)
        if (call_target(img, calls[i]) != *target)
            return 0;
    return *target != 0;
}

// The absolute operand of `movss/addss xmm, [abs]` (4 opcode bytes, then the address).
static uint32_t operand(const Image *img, uint32_t site)
{
    return u32(at(img, site + 4));
}

static void check(Log *log, int *ok, int condition, const char *what)
{
    if (!condition) {
        logf_(log, "  check failed: %s%.0d\r\n", what, 0);
        *ok = 0;
    }
}

void resolve_all(const Image *img, Addresses *a, char *log_text, size_t log_size)
{
    Log log = {log_text, log_size, 0};
    if (log_size)
        log_text[0] = 0;
    memset(a, 0, sizeof *a);

    // Shared state: main system, pad, mouse and scheduler length.
    uint32_t globals = find(img, &globals_sig, &log), pad = find(img, &pad_sig, &log);
    uint32_t mouse = find(img, &mouse_sig, &log);
    a->main_system = globals ? u32(at(img, globals)) : 0;
    a->pad = pad ? u32(at(img, pad)) : 0;
    a->mouse = mouse ? u32(at(img, mouse)) : 0;
    a->scheduler_length = find(img, &sched_length_sig, &log);
    int shared = a->main_system && a->pad && a->mouse && a->scheduler_length &&
                 find(img, &pad_state_sig, &log) && find(img, &sched_advance_sig, &log);

    a->confirm_jump = find(img, &confirm_sig, &log);
    a->ok[GROUP_CONFIRM] = a->confirm_jump && *at(img, a->confirm_jump) == 0x74;

    for (int i = 0; i < 5; ++i)
        a->save_loads[i] = find(img, &save_sigs[i], &log);
    int ok = all_found(a->save_loads, 5);
    if (ok) {
        uint32_t long_wait = operand(img, a->save_loads[0]), short_wait = operand(img, a->save_loads[1]);
        check(&log, &ok, operand(img, a->save_loads[2]) == long_wait, "save1/save3 constant");
        check(&log, &ok, operand(img, a->save_loads[3]) == short_wait &&
                         operand(img, a->save_loads[4]) == short_wait, "save2/4/5 constant");
    }
    a->ok[GROUP_SAVE] = ok;

    for (int i = 0; i < 8; ++i)
        a->coll_starts[i] = find(img, &coll_sigs[i], &log);
    for (int i = 0; i < 2; ++i)
        a->fade_calls[i] = find(img, &fade_sigs[i], &log);
    for (int i = 0; i < 7; ++i)
        a->delta_loads[i] = find(img, &delta_sigs[i], &log);
    a->select_load = find(img, &select_sig, &log);
    a->fade_time_load = find(img, &fade_time_sig, &log);
    a->spin_add = find(img, &spin_sig, &log);
    a->delta_add = find(img, &delta_add_sig, &log);
    a->delta_sub = find(img, &delta_sub_sig, &log);
    uint32_t fade_update = find(img, &fade_update_sig, &log);
    ok = all_found(a->coll_starts, 8) && all_found(a->fade_calls, 2) && all_found(a->delta_loads, 7) &&
         a->select_load && a->fade_time_load && a->spin_add && a->delta_add && a->delta_sub &&
         fade_update && a->main_system;
    if (ok) {
        check(&log, &ok, same_target(img, a->coll_starts, 8, &a->scheduler_start), "coll call target");
        check(&log, &ok, same_target(img, a->fade_calls, 2, &a->fade_update) &&
                         a->fade_update == fade_update, "fade update target");
        check(&log, &ok, u32(at(img, fade_update + 1)) == a->main_system, "fade update main system");
        check(&log, &ok, float_bits(img, operand(img, a->select_load), 0x40a00000), "select rate 5.0");
        check(&log, &ok, float_bits(img, operand(img, a->fade_time_load), 0x40000000), "fade time 2.0");
        check(&log, &ok, float_bits(img, operand(img, a->spin_add), 0x3e99999a), "spin step 0.3");
    }
    a->ok[GROUP_COLLECTIONS] = ok;

    enum { CLASSES = MENU_CLASS_COUNT + SCHEDULER_CLASS_COUNT + 1 };
    ClassHit hits[CLASSES];
    memset(hits, 0, sizeof hits);
    for (int i = 0; i < MENU_CLASS_COUNT; ++i)
        hits[i].name = menu_class_names[i];
    for (int i = 0; i < SCHEDULER_CLASS_COUNT; ++i)
        hits[MENU_CLASS_COUNT + i].name = scheduler_class_names[i];
    hits[CLASSES - 1].name = "uIdFade";
    find_classes(img, hits, CLASSES);
    ok = shared;
    for (int i = 0; i < CLASSES; ++i) {
        if (hits[i].dtis == 1 && hits[i].getters == 1 && hits[i].vtables == 1 &&
            in_range(hits[i].vtable, img->rdata_va, img->rdata_size, 0x24) &&
            in_range(u32(at(img, hits[i].vtable + 0x20)), img->text_va, img->text_size, 1))
            continue;
        logf_(&log, "  class %s: not found uniquely%.0d\r\n", hits[i].name, 0);
        ok = 0;
    }
    if (ok) {
        for (int i = 0; i < MENU_CLASS_COUNT; ++i) {
            a->menu_vtables[i] = hits[i].vtable;
            if (!strcmp(menu_class_names[i], "uIdSkillSet10"))
                a->skill_set_vtable = hits[i].vtable;
            if (!strcmp(menu_class_names[i], "uIdStartUp1c"))
                a->continue_vtable = hits[i].vtable;
        }
        for (int i = 0; i < SCHEDULER_CLASS_COUNT; ++i)
            a->scheduler_vtables[i] = hits[MENU_CLASS_COUNT + i].vtable;
        a->fade_vtable = hits[CLASSES - 1].vtable;
    }
    a->ok[GROUP_MENU] = ok;

    for (int i = 0; i < 2; ++i)
        (&a->frame_store_ecx)[i] = find(img, &frame_sigs[i], &log);
    a->ok[GROUP_FRAME] = a->frame_store_ecx && a->frame_store_esi && a->ok[GROUP_MENU];
}
