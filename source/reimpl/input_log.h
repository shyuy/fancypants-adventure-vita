/* Logs what happens to taps and button presses on their way through the game. */
#pragma once

#include <falso_ndk/FalsoNDK.h>

#ifdef DEBUG_SOLOADER
int32_t AInputQueue_getEvent_logged(AInputQueue *queue, AInputEvent **event);
void AInputQueue_finishEvent_logged(AInputQueue *queue, AInputEvent *event, int handled);

void input_log_hook(void);
#else // release builds use the originals and leave the game's functions alone
#define AInputQueue_getEvent_logged AInputQueue_getEvent
#define AInputQueue_finishEvent_logged AInputQueue_finishEvent
#define input_log_hook() ((void)0)
#endif

