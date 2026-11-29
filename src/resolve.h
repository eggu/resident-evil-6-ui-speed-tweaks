// Finds the game addresses the mod needs in a loaded BH6.exe image, so builds that differ
// in layout (regional releases, later compiles) work without a fixed address table.
// Classes are found by their MT Framework type name, code sites by byte signatures.
#ifndef RESOLVE_H
#define RESOLVE_H

#include <stddef.h>
#include <stdint.h>

typedef uint8_t BYTE8;

// A PE image laid out as in memory: va -> base + (va - image_base).
typedef struct {
    const BYTE8 *base;
    uint32_t image_base, size_of_image, timestamp, entry;
    uint32_t text_va, text_size, rdata_va, rdata_size;
} Image;

enum { SITE_NONE = 0 };

// Feature groups; each installs only when every address it needs resolved.
enum { GROUP_CONFIRM, GROUP_SAVE, GROUP_COLLECTIONS, GROUP_MENU, GROUP_FRAME, GROUP_COUNT };

#define MENU_CLASS_COUNT 75
#define SCHEDULER_CLASS_COUNT 4

typedef struct {
    // [Dialog] the 2-byte conditional jump in the type-2 alert arm.
    uint32_t confirm_jump;
    // [Save] five `movss xmm0, [timer constant]` loads.
    uint32_t save_loads[5];
    // [Collection] scheduler starts, fade update calls and frame-delta instructions.
    uint32_t coll_starts[8], fade_calls[2], select_load, fade_time_load, spin_add;
    uint32_t delta_loads[7], delta_add, delta_sub;
    uint32_t scheduler_start, fade_update;
    // Shared engine state.
    uint32_t main_system, pad, mouse, scheduler_length;
    // [Menu] class vtables.
    uint32_t menu_vtables[MENU_CLASS_COUNT], scheduler_vtables[SCHEDULER_CLASS_COUNT];
    uint32_t fade_vtable, skill_set_vtable, continue_vtable;
    // [Menu] TransitionFadeSpeed: the main loop's two frame-time stores.
    uint32_t frame_store_ecx, frame_store_esi;
    int ok[GROUP_COUNT];
} Addresses;

extern const char *const menu_class_names[MENU_CLASS_COUNT];
extern const char *const scheduler_class_names[SCHEDULER_CLASS_COUNT];

// Reads the PE headers of an image whose headers start at `base`. Returns 0 on failure.
int image_open(Image *img, const BYTE8 *base);

// Resolves every group; failures are described in `log` (one line each).
void resolve_all(const Image *img, Addresses *out, char *log, size_t log_size);

#endif
