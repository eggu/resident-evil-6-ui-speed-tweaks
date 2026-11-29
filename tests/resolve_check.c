// Host check for src/resolve.c: lays out BH6.exe files as in memory and resolves them.
// The international Steam BH6.exe (1.0.6.165) must give exactly the addresses of
// RE6 UI Speed Tweaks 1.0.0; any other build must resolve every group or say why not.
//   cc -O2 -Isrc tests/resolve_check.c src/resolve.c -o build/resolve_check
//   build/resolve_check BH6.exe [more BH6.exe ...]
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "resolve.h"

static BYTE8 *load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    BYTE8 *file = malloc((size_t)n);
    if (fread(file, 1, (size_t)n, f) != (size_t)n) return NULL;
    fclose(f);
    const BYTE8 *pe = file + *(uint32_t *)(file + 0x3c);
    uint32_t size = *(uint32_t *)(pe + 24 + 56), headers = *(uint32_t *)(pe + 24 + 60);
    unsigned sections = *(uint16_t *)(pe + 6), optional = *(uint16_t *)(pe + 20);
    BYTE8 *image = calloc(1, size);
    memcpy(image, file, headers);
    for (unsigned i = 0; i < sections; ++i) {
        const BYTE8 *s = pe + 24 + optional + 40 * i;
        uint32_t va = *(uint32_t *)(s + 12), raw = *(uint32_t *)(s + 16), at = *(uint32_t *)(s + 20);
        memcpy(image + va, file + at, raw);
    }
    free(file);
    return image;
}

static const uint32_t expected_menu[MENU_CLASS_COUNT] = { 0x158fcc8, 0x1590130, 0x1590320, 0x15916b8, 0x1591728, 0x1591798, 0x1591808, 0x1591878, 0x15918e8, 0x1591958, 0x1593698, 0x15940c8, 0x1593e90, 0x1593ee0, 0x1593f30, 0x1594110, 0x1593f88, 0x1593fd8, 0x1594028, 0x1594078, 0x1594248, 0x1594770, 0x1594fc0, 0x1595460, 0x159c3d0, 0x159c1a8, 0x159c1f8, 0x159c248, 0x159c340, 0x159c2b0, 0x159c2f8, 0x159c388, 0x159c4b0, 0x159c500, 0x159c550, 0x159c5a0, 0x159c5f0, 0x159c640, 0x159c690, 0x159c8c8, 0x159c910, 0x159c6f0, 0x159c790, 0x159c7e0, 0x159c830, 0x159c880, 0x159ca60, 0x159cab0, 0x159cb00, 0x159cbb0, 0x159cc00, 0x159cd98, 0x159cc58, 0x159cde0, 0x159ccb0, 0x159cd00, 0x159cd50, 0x159ceb0, 0x159cf00, 0x159d040, 0x159cf58, 0x159cfa8, 0x159cff8, 0x159d0f0, 0x159d140, 0x159d230, 0x159d198, 0x159d1e8, 0x159d2d0, 0x159d320, 0x159d370, 0x159d3f0, 0x159d440, 0x159d490, 0x159d650 };

static void expect_international(const Addresses *a)
{
    static const uint32_t save[5] = {0x540ff2, 0x54102b, 0x541235, 0x465957, 0x9e5263};
    static const uint32_t coll[8] = {0x9f70bc, 0x9f8606, 0x9f86a3, 0x9f8728, 0x9f87b1, 0x9f883a, 0x9f8924, 0x9f8cac};
    static const uint32_t delta[7] = {0x9f9690, 0x9f96a8, 0x9f96c0, 0x9fb64e, 0x9fbe85, 0x9fbeb5, 0x9fbecd};
    static const uint32_t sched[4] = {0x16dbac0, 0x150ecd8, 0x150e228, 0x150e8d0};
    assert(a->confirm_jump == 0x969869);
    assert(!memcmp(a->save_loads, save, sizeof save));
    assert(!memcmp(a->coll_starts, coll, sizeof coll));
    assert(a->fade_calls[0] == 0x9f95a8 && a->fade_calls[1] == 0x9fb8db);
    assert(a->select_load == 0x9f93dc && a->fade_time_load == 0x9f95c6 && a->spin_add == 0x9f8561);
    assert(!memcmp(a->delta_loads, delta, sizeof delta));
    assert(a->delta_add == 0x9fbea5 && a->delta_sub == 0x9f7177);
    assert(a->scheduler_start == 0xf2c350 && a->fade_update == 0x971490);
    assert(a->main_system == 0x18641b4 && a->pad == 0x17b7384 && a->mouse == 0x1864974);
    assert(a->scheduler_length == 0xf2c690);
    assert(!memcmp(a->menu_vtables, expected_menu, sizeof expected_menu));
    assert(!memcmp(a->scheduler_vtables, sched, sizeof sched));
    assert(a->fade_vtable == 0x15905a8 && a->skill_set_vtable == 0x1594fc0 && a->continue_vtable == 0x159c7e0);
    assert(a->frame_store_ecx == 0x510774 && a->frame_store_esi == 0x511294);
}

int main(int argc, char **argv)
{
    int failed = 0;
    for (int i = 1; i < argc; ++i) {
        BYTE8 *image = load(argv[i]);
        Image img;
        if (!image || !image_open(&img, image)) {
            printf("%s: not a PE image\n", argv[i]);
            failed = 1;
            continue;
        }
        Addresses a;
        char log[4096];
        resolve_all(&img, &a, log, sizeof log);
        printf("%s: timestamp %u, groups confirm %d save %d collections %d menu %d frame %d\n%s",
               argv[i], img.timestamp, a.ok[0], a.ok[1], a.ok[2], a.ok[3], a.ok[4], log);
        for (int g = 0; g < GROUP_COUNT; ++g)
            failed |= !a.ok[g];
        if (img.timestamp == 1368785817u)
            expect_international(&a);
        free(image);
    }
    return failed;
}
