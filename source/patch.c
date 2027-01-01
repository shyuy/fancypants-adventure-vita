/* Changes to the game library itself. */
#include <stdbool.h>

#include <SLES/OpenSLES.h>
#include <so_util/so_util.h>

#include "reimpl/input_log.h"
#include "utils/dialog.h"
#include "utils/logger.h"

extern so_module so_mod;

enum { AUDIO_PLAYING = 0, AUDIO_PAUSED = 1, AUDIO_STOPPED = 2 }; // Audio::EAudioState

// Audio::COGGPlayer::GetVoicesStateHW(). A track that reached its end is
// reported as paused. For looping tracks, the original then simply sets it to
// playing again, but the Vita's OpenSL ES has to be rewound first.
static int COGGPlayer_GetVoicesStateHW(char *this) {
    SLPlayItf play = *(SLPlayItf *)(this + 96);
    SLSeekItf seek = *(SLSeekItf *)(this + 104);
    int wanted = *(int *)(this + 24);

    SLuint32 state = SL_PLAYSTATE_STOPPED;
    if ((*play)->GetPlayState(play, &state) != SL_RESULT_SUCCESS) return AUDIO_STOPPED;
    if (state == SL_PLAYSTATE_PLAYING) return AUDIO_PLAYING;
    if (state != SL_PLAYSTATE_PAUSED) return AUDIO_STOPPED;
    if (wanted != AUDIO_PLAYING) return AUDIO_PAUSED;

    SLboolean loop = SL_BOOLEAN_FALSE;
    SLmillisecond start, end;
    (*seek)->GetLoop(seek, &loop, &start, &end);
    int next = loop ? AUDIO_PLAYING : AUDIO_STOPPED;
    if (loop) (*seek)->SetPosition(seek, 0, SL_SEEKMODE_FAST);

    void (*SetVoicesState)(void *, int) = (*(void (***)(void *, int))this)[48 / 4];
    SetVoicesState(this, next);
    return next;
}

static void hook(const char *symbol, void *replacement) {
    uintptr_t addr = so_symbol(&so_mod, symbol);
    if (!addr) fatal_error("Error: %s not found in the game library.", symbol);
    hook_addr(addr, (uintptr_t)replacement);
}

void so_patch(void) {
    hook("_ZN5Audio10COGGPlayer16GetVoicesStateHWEv", COGGPlayer_GetVoicesStateHW);
    input_log_hook();
}
