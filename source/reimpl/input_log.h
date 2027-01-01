/* Logs what happens to taps and button presses on their way through the game. */
#pragma once

#include <falso_ndk/FalsoNDK.h>

int32_t AInputQueue_getEvent_logged(AInputQueue *queue, AInputEvent **event);
void AInputQueue_finishEvent_logged(AInputQueue *queue, AInputEvent *event, int handled);

void input_log_hook(void);
