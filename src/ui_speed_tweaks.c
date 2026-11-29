#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "resolve.h"

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define THISCALL __attribute__((thiscall))

// Settings from RE6.UISpeedTweaks.ini next to BH6.exe (see load_settings); speeds are 1..max.
static float collections_speed __attribute__((used)) = 5.0f; // [Collection] TransitionSpeed
static int menu_speed = 4;                                   // [Menu] AnimationSpeed
static float frame_speed = 4.0f;                             // [Menu] TransitionFadeSpeed
static BOOL auto_confirm = TRUE;                             // [Dialog] AutoConfirmSingleOK
static BOOL skip_save_wait = TRUE;                           // [Save] SkipMessageWait
// Game addresses, found at load time (see resolve.c).
static Addresses game;
// Collections constants the game reads by absolute address, scaled from their originals.
static float collections_select_rate; // originally 5.0
static float collections_fade_time;   // originally 2.0
static float collections_spin_step;   // originally 0.3
typedef void (THISCALL *SchedulerPauseFn)(BYTE *, int);
typedef BYTE (THISCALL *FadeUpdateFn)(BYTE *);

static void THISCALL start_collections_animation(BYTE *scheduler, int paused)
{
    ((SchedulerPauseFn)game.scheduler_start)(scheduler, paused);
    *(float *)(scheduler + 0x4c) *= collections_speed;
}

static BYTE THISCALL update_collections_fade(BYTE *screen)
{
    const BYTE *main_system = *(BYTE **)game.main_system;
    float extra = *(const float *)(main_system + 0x10234) * (collections_speed - 1.0f);
    float *remaining = (float *)(screen + 0xc0);
    if (*remaining > 0.0f)
        *remaining = extra < *remaining ? *remaining - extra : 0.0f;
    return ((FadeUpdateFn)game.fade_update)(screen);
}

// Replace individual elapsed-time instructions without changing the engine clock.
static void __attribute__((naked, used)) load_collections_delta(void)
{
    __asm__("movss 0x10234(%eax), %xmm0; mulss _collections_speed, %xmm0; ret");
}

// xmm1 may be live at these sites; lea keeps EFLAGS as the original instruction did.
static void __attribute__((naked, used)) add_collections_delta(void)
{
    __asm__("lea -4(%esp), %esp; movss %xmm1, (%esp);"
            "movss 0x10234(%eax), %xmm1; mulss _collections_speed, %xmm1; addss %xmm1, %xmm0;"
            "movss (%esp), %xmm1; lea 4(%esp), %esp; ret");
}

static void __attribute__((naked, used)) subtract_collections_delta(void)
{
    __asm__("lea -4(%esp), %esp; movss %xmm1, (%esp);"
            "movss 0x10234(%eax), %xmm1; mulss _collections_speed, %xmm1; subss %xmm1, %xmm0;"
            "movss (%esp), %xmm1; lea 4(%esp), %esp; ret");
}

// Menu screens (title, main menu, options, pause, skills, extras) and their scheduler
// timelines step by a fixed amount per call, not by the frame delta, so they are sped up
// by running their per-frame function (vtable +0x20, no stack arguments) menu_speed times
// a frame. The extra calls see no new input, so a press acts once.
// Collections (uIdSpecial04-06), save, alert, loading and in-game HUD run once a frame.
typedef void (THISCALL *MoveFn)(BYTE *);

// Original per-frame functions, read from the vtables before they are replaced.
static uintptr_t menu_moves[MENU_CLASS_COUNT], scheduler_moves[SCHEDULER_CLASS_COUNT], fade_move;

// Pad button states: 16 pads x three 0x18-byte state arrays from +0x3b4 of the pad object.
// Mouse buttons, wheel and motion: +0x44..+0x5f of the mouse object; the cursor position stays.
#define PAD_STATE 0x3b4
#define PAD_STATE_SIZE 0x480
#define MOUSE_STATE 0x44
#define MOUSE_STATE_SIZE 0x1c

static BYTE saved_pad[PAD_STATE_SIZE], saved_mouse[MOUSE_STATE_SIZE];

static void hold_input(BOOL hold)
{
    BYTE *pad = *(BYTE **)game.pad, *mouse = *(BYTE **)game.mouse;
    if (pad) {
        if (hold) {
            memcpy(saved_pad, pad + PAD_STATE, PAD_STATE_SIZE);
            memset(pad + PAD_STATE, 0, PAD_STATE_SIZE);
        } else {
            memcpy(pad + PAD_STATE, saved_pad, PAD_STATE_SIZE);
        }
    }
    if (mouse) {
        if (hold) {
            memcpy(saved_mouse, mouse + MOUSE_STATE, MOUSE_STATE_SIZE);
            memset(mouse + MOUSE_STATE, 0, MOUSE_STATE_SIZE);
        } else {
            memcpy(mouse + MOUSE_STATE, saved_mouse, MOUSE_STATE_SIZE);
        }
    }
}

static volatile DWORD menu_seen_tick;
// Per-thread nesting flag (TLS slot): unit move lines may run on worker threads, and a
// nested move must not repeat again. __thread would pull in libwinpthread-1.dll.
static DWORD repeating_slot = TLS_OUT_OF_INDEXES;

// Extra calls first, with input held back, then the frame's real call with input.
// Menu units and schedulers move on several worker threads. Holding input back is global,
// so one thread repeats at a time. Another thread waits for it briefly, so its own move
// reads real input; past ~2 ms it moves once instead, so two threads can never deadlock.
static CRITICAL_SECTION repeat_lock;

static BOOL take_repeat_lock(void)
{
    for (int i = 0; i < 200; ++i) {
        if (TryEnterCriticalSection(&repeat_lock))
            return TRUE;
        YieldProcessor();
        if (i % 20 == 19)
            SwitchToThread();
    }
    return FALSE;
}

static void move_repeated(BYTE *unit, uintptr_t move)
{
    if (menu_speed <= 1 || TlsGetValue(repeating_slot)) {
        ((MoveFn)move)(unit);
        return;
    }
    if (!take_repeat_lock()) {
        ((MoveFn)move)(unit);
        return;
    }
    TlsSetValue(repeating_slot, (void *)1);
    hold_input(TRUE);
    for (int i = 1; i < menu_speed; ++i)
        ((MoveFn)move)(unit);
    hold_input(FALSE);
    ((MoveFn)move)(unit);
    TlsSetValue(repeating_slot, NULL);
    LeaveCriticalSection(&repeat_lock);
}

// Repeat only around a transition: a confirm/cancel press starts the exit animation, and a
// menu unit that starts moving again after a pause starts its intro. Outside that window
// menus run once a frame, so looping backgrounds keep their speed and idle screens cost nothing.
#define TRANSITION_MS 300
#define REAPPEAR_MS 200
static volatile DWORD transition_until;

static void extend_transition(void)
{
    transition_until = GetTickCount() + TRANSITION_MS;
}

static BOOL in_transition(void)
{
    return (LONG)(transition_until - GetTickCount()) > 0;
}

// Presses are read from the devices, not the game's pad tables: XInput A/B/Start/Back,
// Enter/Space/Escape/Backspace and both mouse buttons, polled at most once a tick.
typedef struct { DWORD packet; WORD buttons; BYTE triggers[2]; SHORT thumbs[4]; } XInputState;
typedef DWORD (WINAPI *XInputGetStateFn)(DWORD, XInputState *);
static XInputGetStateFn xinput_get_state;
static const int confirm_keys[] = {VK_RETURN, VK_SPACE, VK_ESCAPE, VK_BACK, VK_LBUTTON, VK_RBUTTON};

static void load_xinput(void)
{
    static const char *const dlls[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
    for (size_t i = 0; i < COUNT(dlls) && !xinput_get_state; ++i) {
        HMODULE dll = LoadLibraryA(dlls[i]);
        if (dll)
            xinput_get_state = (XInputGetStateFn)(void *)GetProcAddress(dll, "XInputGetState");
    }
}

static BOOL confirm_or_cancel_pressed(void)
{
    static volatile DWORD polled_tick, held;
    static volatile LONG xinput_loaded;
    if (!InterlockedExchange(&xinput_loaded, 1))
        load_xinput(); // on a game thread, not under the loader lock in DllMain
    DWORD now = GetTickCount();
    if (now == polled_tick)
        return FALSE;
    polled_tick = now;
    DWORD down = 0;
    XInputState pad;
    for (DWORD i = 0; xinput_get_state && i < 4; ++i)
        if (xinput_get_state(i, &pad) == 0)
            down |= pad.buttons & 0x3030; // A, B, Start, Back
    for (size_t i = 0; i < COUNT(confirm_keys); ++i)
        if (GetAsyncKeyState(confirm_keys[i]) & 0x8000)
            down |= 0x10000u << i;
    DWORD pressed = down & ~held;
    held = down;
    return pressed != 0;
}

// A menu unit that moves again after a pause of REAPPEAR_MS has just been shown.
static BOOL reappeared(const BYTE *unit)
{
    static struct { const BYTE *unit; DWORD tick; } seen[64];
    static LONG next;
    DWORD now = GetTickCount();
    for (size_t i = 0; i < COUNT(seen); ++i) {
        if (seen[i].unit != unit)
            continue;
        BOOL paused = now - seen[i].tick > REAPPEAR_MS;
        seen[i].tick = now;
        return paused;
    }
    LONG slot = InterlockedIncrement(&next) % (LONG)COUNT(seen); // ponytail: racy slot pick is harmless
    seen[slot].unit = unit;
    seen[slot].tick = now;
    return TRUE;
}

// Screen-to-screen fades (Campaign or Extra Content to their sub-menus) do not run on the
// units above, so around a transition the whole frame clock also runs frame_speed times
// faster, for a budget of game time: a fade-out after a press, then a fade-in when the next
// screen shows within FADE_PENDING_MS of that press. The budget is spent at the faster rate,
// so the speed-up ends by itself once that much game time has passed.
#define FADE_OUT_SECONDS 0.8f
#define FADE_IN_SECONDS 0.5f
#define FADE_PENDING_MS 3000
static volatile float fade_budget;
static volatile DWORD pressed_tick;

static void note_menu_activity(BYTE *screen)
{
    DWORD now = GetTickCount();
    menu_seen_tick = now;
    BOOL shown = reappeared(screen), pressed = confirm_or_cancel_pressed();
    if (shown || pressed)
        extend_transition();
    if (pressed) {
        pressed_tick = now;
        fade_budget = FADE_OUT_SECONDS;
    } else if (shown && now - pressed_tick < FADE_PENDING_MS) {
        fade_budget = FADE_IN_SECONDS;
        pressed_tick = now - FADE_PENDING_MS; // one fade-in per press
    }
}

// Called by the main loop's frame-time store; seconds = frames (+0x70) / fps (+0x40).
static void __attribute__((used)) scale_frame_time(BYTE *main_system, float *seconds)
{
    if (fade_budget <= 0.0f)
        return;
    *seconds *= frame_speed;
    *(float *)(main_system + 0x70) *= frame_speed;
    fade_budget -= *seconds;
}

// Replaces `movss [reg+0x10234], xmm0`. EFLAGS from the game's preceding cmp stay live
// across the store, and scale_frame_time is x87-only C, so only xmm0 needs saving.
#define FRAME_STORE(name, reg)                                                              \
    static void __attribute__((naked, used)) name(void)                                     \
    {                                                                                       \
        __asm__("pushfl; pushl %eax; pushl %ecx; pushl %edx; subl $4, %esp;"                \
                "movss %xmm0, (%esp); movl %esp, %eax; pushl %eax; pushl %" reg ";"         \
                "call _scale_frame_time; addl $8, %esp;"                                    \
                "movss (%esp), %xmm0; addl $4, %esp; popl %edx; popl %ecx; popl %eax; popfl;" \
                "movss %xmm0, 0x10234(%" reg "); ret");                                     \
    }
FRAME_STORE(store_frame_time_ecx, "ecx")
FRAME_STORE(store_frame_time_esi, "esi")

// Skill Settings and Continue lay out message text every move: each move takes nodes from the
// cGUIMessageAnalyzer pool, and repeating them ran it dry (a crash) and left the text blank.
// They still count as menu activity but move once.
static BOOL is_text_screen(uintptr_t vtable)
{
    return vtable == game.skill_set_vtable || vtable == game.continue_vtable;
}

static void THISCALL move_menu_fast(BYTE *screen)
{
    uintptr_t vtable = *(uintptr_t *)screen;
    for (size_t i = 0; i < MENU_CLASS_COUNT; ++i) {
        if (game.menu_vtables[i] != vtable)
            continue;
        note_menu_activity(screen);
        if (in_transition() && !is_text_screen(vtable))
            move_repeated(screen, menu_moves[i]);
        else
            ((MoveFn)menu_moves[i])(screen);
        return;
    }
}

#define MENU_ACTIVE_MS 200

static BOOL menu_active(void)
{
    return GetTickCount() - menu_seen_tick < MENU_ACTIVE_MS;
}

// uIdFade (the black screen fade sTransition starts between screens) counts down
// with its own unit delta at +0x20. Speed it up only while a menu screen is running,
// so gameplay and cutscene fades keep their timing.
static void THISCALL move_fade_fast(BYTE *fade)
{
    if (!menu_active()) {
        ((MoveFn)fade_move)(fade);
        return;
    }
    float *delta = (float *)(fade + 0x20);
    float saved = *delta;
    *delta = saved * menu_speed;
    ((MoveFn)fade_move)(fade);
    *delta = saved;
}

// Menu transitions (panel intros, camera moves) play on scheduler units; they repeat in the
// same transition window. Schedulers already sped up (Collections) are left alone.

#define INTRO_FRAMES 64
typedef int (THISCALL *LengthFn)(BYTE *);

// uScheduler's timeline length in frames, from its resource (0 when none is set).
static int scheduler_length(BYTE *scheduler)
{
    return ((LengthFn)game.scheduler_length)(scheduler);
}

static void THISCALL move_scheduler_fast(BYTE *scheduler)
{
    uintptr_t vtable = *(uintptr_t *)scheduler;
    for (size_t i = 0; i < SCHEDULER_CLASS_COUNT; ++i) {
        if (game.scheduler_vtables[i] != vtable)
            continue;
        // Panel intros are about 50 frames long; looping backgrounds (Continue, Chapter
        // Select) are hundreds, so only short timelines repeat.
        if (menu_active() && in_transition() && scheduler_length(scheduler) <= INTRO_FRAMES &&
            *(const float *)(scheduler + 0x4c) <= 1.0f)
            move_repeated(scheduler, scheduler_moves[i]);
        else
            ((MoveFn)scheduler_moves[i])(scheduler);
        return;
    }
}

static BOOL replace_move(uintptr_t vtable, const void *wrapper)
{
    uintptr_t *slot = (uintptr_t *)(vtable + 0x20);
    DWORD protection, previous;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &protection))
        return FALSE;
    *slot = (uintptr_t)wrapper;
    VirtualProtect(slot, sizeof *slot, protection, &previous);
    return TRUE;
}

static BOOL install_menu_moves(void)
{
    repeating_slot = TlsAlloc();
    if (repeating_slot == TLS_OUT_OF_INDEXES)
        return FALSE;
    InitializeCriticalSection(&repeat_lock);
    for (size_t i = 0; i < MENU_CLASS_COUNT; ++i)
        menu_moves[i] = *(const uintptr_t *)(game.menu_vtables[i] + 0x20);
    for (size_t i = 0; i < SCHEDULER_CLASS_COUNT; ++i)
        scheduler_moves[i] = *(const uintptr_t *)(game.scheduler_vtables[i] + 0x20);
    fade_move = *(const uintptr_t *)(game.fade_vtable + 0x20);
    for (size_t i = 0; i < MENU_CLASS_COUNT; ++i)
        if (!replace_move(game.menu_vtables[i], move_menu_fast))
            return FALSE;
    for (size_t i = 0; i < SCHEDULER_CLASS_COUNT; ++i)
        if (!replace_move(game.scheduler_vtables[i], move_scheduler_fast))
            return FALSE;
    return replace_move(game.fade_vtable, move_fade_fast);
}

// A code patch built at load time: `size` bytes at `address` become `bytes`.
typedef struct {
    uintptr_t address;
    SIZE_T size;
    BYTE bytes[8];
} Patch;

// `call target` padded with nops to `size` bytes (5 or 8).
static Patch call_patch(uintptr_t address, SIZE_T size, const void *target)
{
    Patch p = {address, size, {0xe8, 0, 0, 0, 0, 0x90, 0x90, 0x90}};
    uint32_t displacement = (uint32_t)(uintptr_t)target - (uint32_t)(address + 5);
    memcpy(p.bytes + 1, &displacement, sizeof displacement);
    return p;
}

// An 8-byte `op xmm, [abs]` whose operand now points at `value` (same 4 opcode bytes).
static Patch operand_patch(uintptr_t address, const float *value)
{
    Patch p = {address, 8, {0}};
    memcpy(p.bytes, (const void *)address, 4);
    uintptr_t operand = (uintptr_t)value;
    memcpy(p.bytes + 4, &operand, 4);
    return p;
}

static Patch bytes_patch(uintptr_t address, SIZE_T size, const char *bytes)
{
    Patch p = {address, size, {0}};
    memcpy(p.bytes, bytes, size);
    return p;
}

// ---- Settings ----

static char settings_path[MAX_PATH];

static const char default_settings[] =
    "; RE6 UI Speed Tweaks settings. Speeds are multipliers; 1 plays at the original speed.\r\n"
    "\r\n"
    "[Menu]\r\n"
    "; Menu screen entrance and exit animations (1-10).\r\n"
    "AnimationSpeed=4\r\n"
    "; Fades between menu screens, such as Campaign to Chapter Select (1-4).\r\n"
    "TransitionFadeSpeed=4\r\n"
    "\r\n"
    "[Collection]\r\n"
    "; Collections animations: entrance, tab changes and the figure viewer (1-10).\r\n"
    "TransitionSpeed=5\r\n"
    "\r\n"
    "[Dialog]\r\n"
    "; Confirm messages that have a single OK button (0 = off, 1 = on).\r\n"
    "AutoConfirmSingleOK=1\r\n"
    "\r\n"
    "[Save]\r\n"
    "; Skip the fixed wait of save and load messages (0 = off, 1 = on).\r\n"
    "SkipMessageWait=1\r\n";

static int read_setting(const char *section, const char *key, int fallback, int low, int high)
{
    int value = (int)GetPrivateProfileIntA(section, key, fallback, settings_path);
    return value < low ? low : value > high ? high : value;
}

// Reads RE6.UISpeedTweaks.ini next to BH6.exe, writing the defaults there when it is missing.
// Out-of-range values are clamped.
static void load_settings(void)
{
    DWORD length = GetModuleFileNameA(NULL, settings_path, MAX_PATH);
    char *slash = length && length < MAX_PATH ? strrchr(settings_path, '\\') : NULL;
    if (!slash)
        return; // keep the defaults
    strcpy(slash + 1, "RE6.UISpeedTweaks.ini");
    if (GetFileAttributesA(settings_path) == INVALID_FILE_ATTRIBUTES) {
        HANDLE file = CreateFileA(settings_path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written;
            WriteFile(file, default_settings, sizeof default_settings - 1, &written, NULL);
            CloseHandle(file);
        }
    }
    menu_speed = read_setting("Menu", "AnimationSpeed", 4, 1, 10);
    frame_speed = (float)read_setting("Menu", "TransitionFadeSpeed", 4, 1, 4);
    collections_speed = (float)read_setting("Collection", "TransitionSpeed", 5, 1, 10);
    auto_confirm = read_setting("Dialog", "AutoConfirmSingleOK", 1, 0, 1);
    skip_save_wait = read_setting("Save", "SkipMessageWait", 1, 0, 1);
}

// ---- Install ----

static BOOL apply(const Patch *patches, size_t count)
{
    BOOL ok = TRUE;
    for (size_t i = 0; i < count; ++i) {
        const Patch *patch = &patches[i];
        DWORD protection, previous;
        if (!VirtualProtect((void *)patch->address, patch->size, PAGE_EXECUTE_READWRITE, &protection)) {
            ok = FALSE;
            continue;
        }
        memcpy((void *)patch->address, patch->bytes, patch->size);
        if (!VirtualProtect((void *)patch->address, patch->size, protection, &previous))
            OutputDebugStringA("RE6 UI Speed Tweaks: page protection could not be restored.");
        FlushInstructionCache(GetCurrentProcess(), (void *)patch->address, patch->size);
    }
    return ok;
}

static BOOL install_confirm(void)
{
    // The type-2 arm of the alert dispatcher takes the game's OK path.
    Patch patch = bytes_patch(game.confirm_jump, 2, "\x90\x90");
    return apply(&patch, 1);
}

static BOOL install_save_wait(void)
{
    // Keep the storage completion checks and clear the independent UI timers.
    static const char zero_xmm0[] = "\x0f\x57\xc0\x90\x90\x90\x90\x90";
    Patch patches[5];
    for (size_t i = 0; i < 5; ++i)
        patches[i] = bytes_patch(game.save_loads[i], 8, zero_xmm0);
    return apply(patches, 5);
}

static BOOL install_collections(void)
{
    collections_select_rate = 5.0f * collections_speed;
    collections_fade_time = 2.0f / collections_speed;
    collections_spin_step = 0.3f * collections_speed;
    Patch patches[24];
    size_t n = 0;
    // Collections schedulers for the room, camera (including tab moves), and figure viewer.
    for (size_t i = 0; i < 8; ++i)
        patches[n++] = call_patch(game.coll_starts[i], 5, start_collections_animation);
    // Selection interpolation and fade durations are independent of the schedulers.
    patches[n++] = operand_patch(game.select_load, &collections_select_rate);
    patches[n++] = operand_patch(game.fade_time_load, &collections_fade_time);
    patches[n++] = operand_patch(game.spin_add, &collections_spin_step);
    for (size_t i = 0; i < 2; ++i)
        patches[n++] = call_patch(game.fade_calls[i], 5, update_collections_fade);
    for (size_t i = 0; i < 7; ++i)
        patches[n++] = call_patch(game.delta_loads[i], 8, load_collections_delta);
    patches[n++] = call_patch(game.delta_add, 8, add_collections_delta);
    patches[n++] = call_patch(game.delta_sub, 8, subtract_collections_delta);
    return apply(patches, n);
}

static BOOL install_frame_time(void)
{
    // The main loop's two frame-time stores (fixed and variable step).
    Patch patches[2] = {call_patch(game.frame_store_ecx, 8, store_frame_time_ecx),
                        call_patch(game.frame_store_esi, 8, store_frame_time_esi)};
    return apply(patches, 2);
}

// Per-feature state for the log: "on", "off" (by setting) or "unavailable" (not found).
static const char *state[GROUP_COUNT];

static void install(char *details, size_t details_size)
{
    Image img;
    if (!image_open(&img, (const BYTE8 *)GetModuleHandleW(NULL))) {
        snprintf(details, details_size, "  BH6.exe headers could not be read\r\n");
        for (int g = 0; g < GROUP_COUNT; ++g)
            state[g] = "unavailable";
        return;
    }
    resolve_all(&img, &game, details, details_size);
    BOOL wanted[GROUP_COUNT] = {auto_confirm, skip_save_wait, collections_speed > 1.0f, TRUE,
                                frame_speed > 1.0f};
    BOOL (*const installers[GROUP_COUNT])(void) = {install_confirm, install_save_wait,
                                                   install_collections, install_menu_moves,
                                                   install_frame_time};
    for (int g = 0; g < GROUP_COUNT; ++g) {
        if (!game.ok[g])
            state[g] = "unavailable";
        else if (!wanted[g])
            state[g] = "off";
        else
            state[g] = installers[g]() ? "on" : "unavailable";
    }
}

// The log says which features are on and, for any that are unavailable, which signature
// or class was not found, so a report from another game build can be acted on.
static void write_log(const char *details)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS32 *pe = (const void *)((const BYTE *)dos + dos->e_lfanew);
    int on = 0, unavailable = 0;
    for (int g = 0; g < GROUP_COUNT; ++g) {
        on += !strcmp(state[g], "on");
        unavailable += !strcmp(state[g], "unavailable");
    }
    char text[4096 + 1024];
    snprintf(text, sizeof text,
             "RE6 UI Speed Tweaks: %s.\r\n"
             "Game: BH6.exe build %08lx, image size %08lx\r\n"
             "Settings: Menu AnimationSpeed=%d TransitionFadeSpeed=%d, Collection TransitionSpeed=%d, "
             "AutoConfirmSingleOK=%d, SkipMessageWait=%d\r\n"
             "Features: dialog %s, save %s, collection %s, menu %s, menu fades %s\r\n%s",
             unavailable == 0 ? "installed" : on ? "installed partly" : "unsupported game build",
             (unsigned long)pe->FileHeader.TimeDateStamp, (unsigned long)pe->OptionalHeader.SizeOfImage,
             menu_speed, (int)frame_speed, (int)collections_speed, auto_confirm, skip_save_wait,
             state[GROUP_CONFIRM], state[GROUP_SAVE], state[GROUP_COLLECTIONS], state[GROUP_MENU],
             state[GROUP_FRAME], details);
    OutputDebugStringA(text);
    HANDLE log = CreateFileA("RE6.UISpeedTweaks.log", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(log, text, (DWORD)strlen(text), &written, NULL);
        CloseHandle(log);
    }
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)module;
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    load_settings();
    static char details[4096];
    install(details, sizeof details);
    write_log(details);
    return TRUE;
}
