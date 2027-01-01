/*
 * Logs what happens to taps and button presses on their way through the game:
 * the event itself, the state of the game's input manager afterwards, and the
 * menus and menu buttons that react to it. All of it runs on the game's own
 * thread.
 */
#include "reimpl/input_log.h"

#ifdef DEBUG_SOLOADER

#include <stdbool.h>
#include <stdint.h>

#include <kubridge.h>
#include <psp2/kernel/clib.h>
#include <so_util/so_util.h>

#include "utils/logger.h"

extern so_module so_mod;

#define MAX_LINES 400 // enough for a test run without filling the log
static int lines;

static so_hook push_menu_hook, gui_event_hook, menu_state_hook;
static char *gui_manager;

// libc++'s std::string (32-bit) inside GUI::CControl
static const char *control_name(const char *control) {
    if (!control) return "(none)";
    return (control[84] & 1) ? *(const char **)(control + 92) : control + 85;
}

static const char *top_menu(void) {
    if (!gui_manager) return "(unknown)";
    char **begin = *(char ***)(gui_manager + 228);
    char **end = *(char ***)(gui_manager + 232);
    return begin == end ? "(empty)" : control_name(end[-1]);
}

// Moves and stick events come in by the dozen, so leave those out
static bool worth_logging(const AInputEvent *event) {
    if (lines >= MAX_LINES) return false;
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) return true;
    return AInputEvent_getSource(event) == AINPUT_SOURCE_TOUCHSCREEN &&
           (AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK) != AMOTION_EVENT_ACTION_MOVE;
}

int32_t AInputQueue_getEvent_logged(AInputQueue *queue, AInputEvent **event) {
    int32_t ret = AInputQueue_getEvent(queue, event);
    if (ret >= 0 && worth_logging(*event)) {
        lines++;
        if (AInputEvent_getType(*event) == AINPUT_EVENT_TYPE_KEY)
            l_info("Input: key %i, action %i", (int)AKeyEvent_getKeyCode(*event),
                   (int)AKeyEvent_getAction(*event));
        else
            l_info("Input: touch action 0x%x at %i, %i", (int)AMotionEvent_getAction(*event),
                   (int)AMotionEvent_getX(*event, 0), (int)AMotionEvent_getY(*event, 0));
    }
    return ret;
}

void AInputQueue_finishEvent_logged(AInputQueue *queue, AInputEvent *event, int handled) {
    if (event && worth_logging(event)) {
        lines++;
        char **singleton = (char **)so_symbol(&so_mod, "_ZN13CInputManager12s_pSingletonE");
        char *im = singleton ? *singleton : NULL;
        if (im)
            l_info("  handled %i, cursor %i, %i, down %i, pressed %i, released %i, "
                   "blocked %i, mouse %i, pad mode %i, menu %s", handled,
                   (int)*(float *)(im + 12), (int)*(float *)(im + 16), im[20], im[23], im[26],
                   im[781], im[783], im[828], top_menu());
        else
            l_info("  handled %i, no input manager yet", handled);
    }
    AInputQueue_finishEvent(queue, event, handled);
}

// GUI::CGUIManager::PushMenu(CControl *, int, float, bool). The float is passed
// on as raw bits, because it arrives in a core register.
static void PushMenu(char *this, char *control, int a, uint32_t b, uint32_t c) {
    gui_manager = this;
    l_info("Menu opened: %s", control_name(control));
    SO_CONTINUE(int, push_menu_hook, this, control, a, b, c);
}

static void OnGUIEvent(char *this, int *event) {
    if (lines < MAX_LINES) {
        lines++;
        l_info("Main menu: event %i from %s in state %i", event[0],
               control_name((char *)event[1]), *(int *)(this + 68));
    }
    SO_CONTINUE(int, gui_event_hook, this, event);
}

static void SetMenuState(char *this, int state) {
    l_info("Main menu: state %i -> %i", *(int *)(this + 68), state);
    SO_CONTINUE(int, menu_state_hook, this, state);
}

static so_hook hook(const char *symbol, void *replacement) {
    uintptr_t addr = so_symbol(&so_mod, symbol);
    if (addr) return hook_addr(addr, (uintptr_t)replacement);
    l_warn("Input log: %s not found", symbol);
    return (so_hook){ 0 };
}

void input_log_hook(void) {
    push_menu_hook = hook("_ZN3GUI11CGUIManager8PushMenuEPNS_8CControlEifb", PushMenu);
    gui_event_hook = hook("_ZN13CMenuGameMode10OnGUIEventERKN3GUI9SGUIEventE", OnGUIEvent);
    menu_state_hook = hook("_ZN13CMenuGameMode12SetMenuStateENS_10EMenuStateE", SetMenuState);
}

#endif
