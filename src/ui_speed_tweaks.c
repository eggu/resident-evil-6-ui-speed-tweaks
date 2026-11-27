#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

#define GAME_BASE 0x400000u
#define GAME_TIMESTAMP 1368785817u
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define THISCALL __attribute__((thiscall))

// Settings from RE6.UISpeedTweaks.ini next to BH6.exe (see load_settings); speeds are 1..max.
static float collections_speed __attribute__((used)) = 5.0f; // [Collection] TransitionSpeed
static int menu_speed = 4;                                   // [Menu] AnimationSpeed
static float frame_speed = 4.0f;                             // [Menu] TransitionFadeSpeed
static BOOL auto_confirm = TRUE;                             // [Dialog] AutoConfirmSingleOK
static BOOL skip_save_wait = TRUE;                           // [Save] SkipMessageWait
// Collections constants the game reads by absolute address, scaled from their originals.
static float collections_select_rate; // was [0x1504bac] 5.0
static float collections_fade_time;   // was [0x1507978] 2.0
static float collections_spin_step;   // was [0x1508334] 0.3
typedef void (THISCALL *SchedulerPauseFn)(BYTE *, int);
typedef BYTE (THISCALL *FadeUpdateFn)(BYTE *);

static void THISCALL start_collections_animation(BYTE *scheduler, int paused)
{
    ((SchedulerPauseFn)0xf2c350)(scheduler, paused);
    *(float *)(scheduler + 0x4c) *= collections_speed;
}

static BYTE THISCALL update_collections_fade(BYTE *screen)
{
    const BYTE *main_system = *(BYTE **)0x18641b4;
    float extra = *(const float *)(main_system + 0x10234) * (collections_speed - 1.0f);
    float *remaining = (float *)(screen + 0xc0);
    if (*remaining > 0.0f)
        *remaining = extra < *remaining ? *remaining - extra : 0.0f;
    return ((FadeUpdateFn)0x971490)(screen);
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

// An SSE instruction whose memory operand is an absolute address: 4 opcode bytes + address.
static void absolute_operand(BYTE out[8], const char *opcode, const float *value)
{
    uintptr_t address = (uintptr_t)value;
    memcpy(out, opcode, 4);
    memcpy(out + 4, &address, 4);
}

// Menu screens (title, main menu, options, pause, skills, extras) and their scheduler
// timelines step by a fixed amount per call, not by the frame delta, so they are sped up
// by running their per-frame function (vtable +0x20, no stack arguments) menu_speed times
// a frame. The extra calls see no new input, so a press acts once.
// Collections (uIdSpecial04-06), save, alert, loading and in-game HUD run once a frame.
typedef void (THISCALL *MoveFn)(BYTE *);
typedef struct {
    uintptr_t vtable;
    uintptr_t move;
} MenuMove;

static const MenuMove menu_moves[] = {
    {0x158fcc8, 0x9846b0}, {0x1590130, 0x9889a0}, {0x1590320, 0x98dd30},
    {0x15916b8, 0x9abcd0}, {0x1591728, 0x9abcd0}, {0x1591798, 0x9abcd0},
    {0x1591808, 0x9abcd0}, {0x1591878, 0x9abcd0}, {0x15918e8, 0x9abcd0},
    {0x1591958, 0x9abcd0}, {0x1593698, 0x9c1fa0}, {0x15940c8, 0x9dae00},
    {0x1593e90, 0x9d9720}, {0x1593ee0, 0x9d9b30}, {0x1593f30, 0x9d9e90},
    {0x1594110, 0x9da170}, {0x1593f88, 0x9da660}, {0x1593fd8, 0x9d88a0},
    {0x1594028, 0x9d9020}, {0x1594078, 0x9db2c0}, {0x1594248, 0x9dc310},
    {0x1594770, 0x9e4a50}, {0x1594fc0, 0x9f1b00}, {0x1595460, 0x9f46a0},
    {0x159c3d0, 0xa01c30}, {0x159c1a8, 0xa00700}, {0x159c1f8, 0xa00b30},
    {0x159c248, 0xa00e80}, {0x159c340, 0xa01170}, {0x159c2b0, 0xa01910},
    {0x159c2f8, 0xa01a60}, {0x159c388, 0xa016c0}, {0x159c4b0, 0xa03b10},
    {0x159c500, 0xa03f60}, {0x159c550, 0xa042b0}, {0x159c5a0, 0xa06300},
    {0x159c5f0, 0xa068d0}, {0x159c640, 0xa04b40}, {0x159c690, 0xa05100},
    {0x159c8c8, 0xa06b90}, {0x159c910, 0xa055c0}, {0x159c6f0, 0xa05aa0},
    {0x159c790, 0xa076b0}, {0x159c7e0, 0xa06fa0}, {0x159c830, 0xa06050},
    {0x159c880, 0xa07b70}, {0x159ca60, 0xa095b0}, {0x159cab0, 0xa083a0},
    {0x159cb00, 0xa09bc0}, {0x159cbb0, 0xa0c290}, {0x159cc00, 0xa0ed00},
    {0x159cd98, 0xa0cab0}, {0x159cc58, 0xa0f350}, {0x159cde0, 0xa0fba0},
    {0x159ccb0, 0xa0e080}, {0x159cd00, 0xa0e500}, {0x159cd50, 0xa0e830},
    {0x159ceb0, 0xa11d70}, {0x159cf00, 0xa136c0}, {0x159d040, 0xa142a0},
    {0x159cf58, 0xa12b10}, {0x159cfa8, 0xa12f80}, {0x159cff8, 0xa132a0},
    {0x159d0f0, 0xa16470}, {0x159d140, 0xa175a0}, {0x159d230, 0xa18230},
    {0x159d198, 0xa17270}, {0x159d1e8, 0xa1a0e0}, {0x159d2d0, 0xa190d0},
    {0x159d320, 0xa194f0}, {0x159d370, 0xa1a0e0}, {0x159d3f0, 0xa19cc0},
    {0x159d440, 0xa1a520}, {0x159d490, 0xa1a0e0}, {0x159d650, 0xa1ccf0},
};

// Pad button states: 16 pads x three 0x18-byte state arrays from +0x3b4 of [0x17b7384].
// Mouse buttons, wheel and motion: +0x44..+0x5f of [0x1864974]; the cursor position stays.
#define PAD_GLOBAL 0x17b7384u
#define PAD_STATE 0x3b4
#define PAD_STATE_SIZE 0x480
#define MOUSE_GLOBAL 0x1864974u
#define MOUSE_STATE 0x44
#define MOUSE_STATE_SIZE 0x1c

static BYTE saved_pad[PAD_STATE_SIZE], saved_mouse[MOUSE_STATE_SIZE];

static void hold_input(BOOL hold)
{
    BYTE *pad = *(BYTE **)PAD_GLOBAL, *mouse = *(BYTE **)MOUSE_GLOBAL;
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

// Screens that lay out message text every move: each move takes nodes from the
// cGUIMessageAnalyzer pool, and repeating them ran it dry (crash at 0x10e2511) and left the
// text blank. They still count as menu activity but move once.
static const uintptr_t text_screens[] = {
    0x1594fc0, // Skill Settings
    0x159c7e0, // Continue (uIdStartUp1c)
};

static BOOL is_text_screen(uintptr_t vtable)
{
    for (size_t i = 0; i < COUNT(text_screens); ++i)
        if (text_screens[i] == vtable)
            return TRUE;
    return FALSE;
}

static void THISCALL move_menu_fast(BYTE *screen)
{
    uintptr_t vtable = *(uintptr_t *)screen;
    for (size_t i = 0; i < COUNT(menu_moves); ++i) {
        if (menu_moves[i].vtable != vtable)
            continue;
        note_menu_activity(screen);
        if (in_transition() && !is_text_screen(vtable))
            move_repeated(screen, menu_moves[i].move);
        else
            ((MoveFn)menu_moves[i].move)(screen);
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
#define FADE_VTABLE 0x15905a8u
#define FADE_MOVE 0x98e5d0u

static void THISCALL move_fade_fast(BYTE *fade)
{
    if (!menu_active()) {
        ((MoveFn)FADE_MOVE)(fade);
        return;
    }
    float *delta = (float *)(fade + 0x20);
    float saved = *delta;
    *delta = saved * menu_speed;
    ((MoveFn)FADE_MOVE)(fade);
    *delta = saved;
}

// Menu transitions (panel intros, camera moves) play on scheduler units; they repeat in the
// same transition window. Schedulers already sped up (Collections) are left alone.
static const MenuMove schedulers[] = {
    {0x16dbac0, 0xf2dca0}, // uScheduler
    {0x150ecd8, 0xf2dca0}, // uCamScheduler
    {0x150e228, 0xf2dca0}, // uEffScheduler
    {0x150e8d0, 0x5ec290}, // uScrScheduler
};

#define INTRO_FRAMES 64
typedef int (THISCALL *LengthFn)(BYTE *);

// uScheduler's timeline length in frames, from its resource (0 when none is set).
static int scheduler_length(BYTE *scheduler)
{
    return ((LengthFn)0xf2c690)(scheduler);
}

static void THISCALL move_scheduler_fast(BYTE *scheduler)
{
    uintptr_t vtable = *(uintptr_t *)scheduler;
    for (size_t i = 0; i < COUNT(schedulers); ++i) {
        if (schedulers[i].vtable != vtable)
            continue;
        // Panel intros are about 50 frames long; looping backgrounds (Continue, Chapter
        // Select) are hundreds, so only short timelines repeat.
        if (menu_active() && in_transition() && scheduler_length(scheduler) <= INTRO_FRAMES &&
            *(const float *)(scheduler + 0x4c) <= 1.0f)
            move_repeated(scheduler, schedulers[i].move);
        else
            ((MoveFn)schedulers[i].move)(scheduler);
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
    for (size_t i = 0; i < COUNT(menu_moves); ++i)
        if (!replace_move(menu_moves[i].vtable, move_menu_fast))
            return FALSE;
    for (size_t i = 0; i < COUNT(schedulers); ++i)
        if (!replace_move(schedulers[i].vtable, move_scheduler_fast))
            return FALSE;
    return replace_move(FADE_VTABLE, move_fade_fast);
}

typedef struct {
    uintptr_t address;
    const char *expected;
    const void *replacement;
    SIZE_T size;
    uintptr_t call_target;
} Patch;

#define PATCH(address, expected, replacement) \
    {address, expected, replacement, sizeof(expected) - 1, 0}
#define CALL_PATCH(address, expected, target) \
    {address, expected, NULL, sizeof(expected) - 1, (uintptr_t)(target)}
#define DELTA_PATCH(address) \
    CALL_PATCH(address, "\xf3\x0f\x10\x80\x34\x02\x01\x00", load_collections_delta)

static const char zero_xmm0[] = "\x0f\x57\xc0\x90\x90\x90\x90\x90";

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

typedef struct {
    const Patch *items;
    size_t count;
    BOOL enabled;
} PatchGroup;

static BOOL game_matches(void)
{
    if ((uintptr_t)GetModuleHandleW(NULL) != GAME_BASE)
        return FALSE;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)GAME_BASE;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        return FALSE;
    const IMAGE_NT_HEADERS32 *pe = (const void *)(GAME_BASE + dos->e_lfanew);
    return pe->Signature == IMAGE_NT_SIGNATURE && pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
           pe->FileHeader.TimeDateStamp == GAME_TIMESTAMP && pe->OptionalHeader.SizeOfImage == 0x14a1000;
}

static void write_patch(const Patch *patch)
{
    if (!patch->call_target) {
        memcpy((void *)patch->address, patch->replacement, patch->size);
        return;
    }
    BYTE call[] = {0xe8, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    uint32_t displacement = patch->call_target - (patch->address + 5);
    memcpy(call + 1, &displacement, sizeof displacement);
    memcpy((void *)patch->address, call, patch->size);
}

// Every enabled patch must match the original bytes before any is written.
static BOOL apply_groups(const PatchGroup *groups, size_t count)
{
    for (size_t g = 0; g < count; ++g)
        for (size_t i = 0; groups[g].enabled && i < groups[g].count; ++i)
            if (memcmp((void *)groups[g].items[i].address, groups[g].items[i].expected, groups[g].items[i].size))
                return FALSE;
    BOOL ok = TRUE;
    for (size_t g = 0; g < count; ++g) {
        for (size_t i = 0; groups[g].enabled && i < groups[g].count; ++i) {
            const Patch *patch = &groups[g].items[i];
            DWORD protection, previous;
            if (!VirtualProtect((void *)patch->address, patch->size, PAGE_EXECUTE_READWRITE, &protection)) {
                ok = FALSE;
                continue;
            }
            write_patch(patch);
            if (!VirtualProtect((void *)patch->address, patch->size, protection, &previous))
                OutputDebugStringA("RE6 UI Speed Tweaks: page protection could not be restored.");
            FlushInstructionCache(GetCurrentProcess(), (void *)patch->address, patch->size);
        }
    }
    return ok;
}

static BOOL install(void)
{
    if (!game_matches())
        return FALSE;

    collections_select_rate = 5.0f * collections_speed;
    collections_fade_time = 2.0f / collections_speed;
    collections_spin_step = 0.3f * collections_speed;
    static BYTE select_rate[8], fade_time[8], spin_step[8];
    absolute_operand(select_rate, "\xf3\x0f\x10\x15", &collections_select_rate);
    absolute_operand(fade_time, "\xf3\x0f\x10\x05", &collections_fade_time);
    absolute_operand(spin_step, "\xf3\x0f\x58\x05", &collections_spin_step);

    // The type-2 arm of the alert dispatcher takes the game's OK path.
    static const Patch confirm[] = {
        PATCH(0x969869, "\x74\x3c", "\x90\x90"),
    };
    // Keep the storage completion checks and clear the independent UI timers.
    static const Patch save_wait[] = {
        PATCH(0x540ff2, "\xf3\x0f\x10\x05\x6c\x7d\x50\x01", zero_xmm0),
        PATCH(0x54102b, "\xf3\x0f\x10\x05\x98\x73\x50\x01", zero_xmm0),
        PATCH(0x541235, "\xf3\x0f\x10\x05\x6c\x7d\x50\x01", zero_xmm0),
        PATCH(0x465957, "\xf3\x0f\x10\x05\x98\x73\x50\x01", zero_xmm0),
        PATCH(0x9e5263, "\xf3\x0f\x10\x05\x98\x73\x50\x01", zero_xmm0),
    };
    const Patch collections[] = {
        // Collections schedulers for the room, camera (including tab moves), and figure viewer.
        CALL_PATCH(0x9f70bc, "\xe8\x8f\x52\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f8606, "\xe8\x45\x3d\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f86a3, "\xe8\xa8\x3c\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f8728, "\xe8\x23\x3c\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f87b1, "\xe8\x9a\x3b\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f883a, "\xe8\x11\x3b\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f8924, "\xe8\x27\x3a\x53\x00", start_collections_animation),
        CALL_PATCH(0x9f8cac, "\xe8\x9f\x36\x53\x00", start_collections_animation),
        // Selection interpolation and fade durations are independent of the schedulers.
        {0x9f93dc, "\xf3\x0f\x10\x15\xac\x4b\x50\x01", select_rate, 8, 0},
        {0x9f95c6, "\xf3\x0f\x10\x05\x78\x79\x50\x01", fade_time, 8, 0},
        CALL_PATCH(0x9f95a8, "\xe8\xe3\x7e\xf7\xff", update_collections_fade),
        CALL_PATCH(0x9fb8db, "\xe8\xb0\x5b\xf7\xff", update_collections_fade),
        DELTA_PATCH(0x9f9690),
        DELTA_PATCH(0x9f96a8),
        DELTA_PATCH(0x9f96c0),
        DELTA_PATCH(0x9fb64e),
        DELTA_PATCH(0x9fbe85),
        CALL_PATCH(0x9fbea5, "\xf3\x0f\x58\x80\x34\x02\x01\x00", add_collections_delta),
        DELTA_PATCH(0x9fbeb5),
        DELTA_PATCH(0x9fbecd),
        {0x9f8561, "\xf3\x0f\x58\x05\x34\x83\x50\x01", spin_step, 8, 0},
        CALL_PATCH(0x9f7177, "\xf3\x0f\x5c\x80\x34\x02\x01\x00", subtract_collections_delta),
    };
    // The main loop's two frame-time stores (fixed and variable step).
    static const Patch frame_time[] = {
        CALL_PATCH(0x510774, "\xf3\x0f\x11\x81\x34\x02\x01\x00", store_frame_time_ecx),
        CALL_PATCH(0x511294, "\xf3\x0f\x11\x86\x34\x02\x01\x00", store_frame_time_esi),
    };
    const PatchGroup groups[] = {
        {confirm, COUNT(confirm), auto_confirm},
        {save_wait, COUNT(save_wait), skip_save_wait},
        {collections, COUNT(collections), collections_speed > 1.0f},
        {frame_time, COUNT(frame_time), frame_speed > 1.0f},
    };
    if (memcmp((void *)0x96985c, "\x8b\x0d\x84\x73\x7b\x01\xe8\xf9\xbd\xae\xff\x85\xc3", 13) ||
        memcmp((void *)0x9698b4, "\x5c\x98\x96\x00", 4) ||
        memcmp((void *)0x9f99eb, "\xc7\x87\x60\x02\x00\x00\x1e\x00\x00\x00", 10) ||
        memcmp((void *)0xf2dce6, "\xf3\x0f\x10\x46\x4c\xf3\x0f\x59\x46\x20", 10))
        return FALSE;
    for (size_t i = 0; i < COUNT(menu_moves); ++i)
        if (*(const uintptr_t *)(menu_moves[i].vtable + 0x20) != menu_moves[i].move)
            return FALSE;
    for (size_t i = 0; i < COUNT(schedulers); ++i)
        if (*(const uintptr_t *)(schedulers[i].vtable + 0x20) != schedulers[i].move)
            return FALSE;
    if (*(const uintptr_t *)(FADE_VTABLE + 0x20) != FADE_MOVE)
        return FALSE;
    return apply_groups(groups, COUNT(groups)) && install_menu_moves();
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)module;
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    load_settings();
    char status[256];
    wsprintfA(status,
              "RE6 UI Speed Tweaks: %s.\r\n"
              "Menu AnimationSpeed=%d TransitionFadeSpeed=%d, Collection TransitionSpeed=%d, "
              "AutoConfirmSingleOK=%d, SkipMessageWait=%d\r\n",
              install() ? "installed" : "unsupported game build or patch conflict", menu_speed,
              (int)frame_speed, (int)collections_speed, auto_confirm, skip_save_wait);
    OutputDebugStringA(status);
    HANDLE log = CreateFileA("RE6.UISpeedTweaks.log", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(log, status, (DWORD)strlen(status), &written, NULL);
        CloseHandle(log);
    }
    return TRUE;
}
