/* Entry point: builds a fake NativeActivity and hands it to the game, whose own
 * native_app_glue then runs android_main() on a separate thread. */
#include "utils/init.h"
#include "utils/dialog.h"
#include "utils/logger.h"
#include "utils/utils.h"

#include <stdlib.h>

#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>

#include <falso_jni/FalsoJNI.h>
#include <falso_ndk/FalsoNDK.h>
#include <so_util/so_util.h>

int _newlib_heap_size_user = 256 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1 * 1024 * 1024;

#ifdef USE_SCELIBC_IO
int sceLibcHeapSize = 4 * 1024 * 1024;
#endif

so_module so_mod;

void fndk_log(int severity, const char *message) {
    // Debug messages include every single asset read, so leave those out
    if (severity >= FALSONDK_LOG_ERROR) l_error("[FalsoNDK] %s", message);
    else if (severity == FALSONDK_LOG_WARN) l_warn("[FalsoNDK] %s", message);
}

int main() {
    sceIoMkdir(DATA_PATH "saves", 0777);

    soloader_init_all();

    if (!file_exists(DATA_PATH "assets/DataAndroid/DataAndroid.pak") ||
        !file_exists(DATA_PATH "assets/DataAndroid/ExpansionFile.pak"))
        fatal_error("Missing game data in\n%s", DATA_PATH "assets/DataAndroid/");

    static ANativeActivityCallbacks callbacks;
    static ANativeActivity activity;
    activity.callbacks = &callbacks;
    activity.vm = &jvm;
    activity.env = &jni;
    activity.clazz = (void *)0x42424242;
    // The game appends file names to this one without adding a slash
    activity.internalDataPath = DATA_PATH "saves/";
    activity.externalDataPath = DATA_PATH "saves/";
    activity.obbPath = DATA_PATH "assets/DataAndroid";
    activity.sdkVersion = 23;
    activity.assetManager = AAssetManager_create();

    void (*onCreate)(ANativeActivity *, void *, size_t) =
        (void *)so_symbol(&so_mod, "ANativeActivity_onCreate");
    if (!onCreate) fatal_error("Error: ANativeActivity_onCreate not found in the game library.");

    onCreate(&activity, NULL, 0);
    l_success("Activity created.");

    callbacks.onStart(&activity);
    callbacks.onResume(&activity);
    callbacks.onInputQueueCreated(&activity, AInputQueue_create());
    callbacks.onNativeWindowCreated(&activity, ANativeWindow_create());
    callbacks.onWindowFocusChanged(&activity, 1);
    l_success("Activity started.");

    // The game runs on its own thread from here on
    sceKernelExitDeleteThread(0);
    return 0;
}
