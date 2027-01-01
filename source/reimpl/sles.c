/*
 * The game streams its music by passing an asset's file descriptor to OpenSL ES.
 * The Vita's OpenSL ES can only open files by path, so remember which file each
 * descriptor belongs to and turn the descriptor back into a path.
 */
#include "reimpl/sles.h"

#include <SLES/OpenSLES_Android.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils/logger.h"

#define MAX_FDS 32
static struct { int fd; char path[256]; } open_fds[MAX_FDS];
static int next_slot;
static pthread_mutex_t fds_lock = PTHREAD_MUTEX_INITIALIZER;

int AAsset_openFileDescriptor_soloader(AAsset *asset, off_t *start, off_t *length) {
    int fd = AAsset_openFileDescriptor(asset, start, length);
    if (fd < 0) return fd;

    const char *path = *(char **)asset; // FalsoNDK's asset struct starts with it
    pthread_mutex_lock(&fds_lock);
    int slot = -1;
    for (int i = 0; i < MAX_FDS; i++)
        if (open_fds[i].path[0] && open_fds[i].fd == fd) slot = i; // number reused
    if (slot < 0) {
        slot = next_slot;
        next_slot = (next_slot + 1) % MAX_FDS;
    }
    open_fds[slot].fd = fd;
    snprintf(open_fds[slot].path, sizeof(open_fds[slot].path), "%s", path);
    pthread_mutex_unlock(&fds_lock);
    return fd;
}

static bool path_for_fd(int fd, char *out, size_t size) {
    bool found = false;
    pthread_mutex_lock(&fds_lock);
    for (int i = 0; i < MAX_FDS && !found; i++) {
        if (open_fds[i].path[0] && open_fds[i].fd == fd) {
            snprintf(out, size, "%s", open_fds[i].path);
            found = true;
        }
    }
    pthread_mutex_unlock(&fds_lock);
    return found;
}

// Interfaces are structs starting with a pointer to their function table, so a
// function is replaced by pointing them at a modified copy of that table.
static const struct SLEngineItf_ *real_engine;
static struct SLEngineItf_ my_engine;
static const struct SLObjectItf_ *real_object;
static struct SLObjectItf_ my_object;

static SLresult CreateAudioPlayer(SLEngineItf self, SLObjectItf *player,
                                  SLDataSource *source, SLDataSink *sink,
                                  SLuint32 numInterfaces, const SLInterfaceID *ids,
                                  const SLboolean *required) {
    SLDataLocator_AndroidFD *fd = source ? source->pLocator : NULL;
    if (!fd || fd->locatorType != SL_DATALOCATOR_ANDROIDFD)
        return real_engine->CreateAudioPlayer(self, player, source, sink, numInterfaces, ids, required);

    char path[256];
    if (!path_for_fd(fd->fd, path, sizeof(path))) {
        l_error("OpenSL ES: unknown file descriptor %i", (int)fd->fd);
        return SL_RESULT_CONTENT_NOT_FOUND;
    }

    // OpenSL ES makes its own copy of the locator and the path
    SLDataLocator_URI uri = { SL_DATALOCATOR_URI, (SLchar *)path };
    SLDataSource by_path = { &uri, source->pFormat };
    SLresult ret = real_engine->CreateAudioPlayer(self, player, &by_path, sink, numInterfaces, ids, required);
    if (ret == SL_RESULT_SUCCESS) l_debug("Music: %s", path);
    else l_error("Music: %s failed with 0x%x", path, (unsigned)ret);
    return ret;
}

static SLresult GetInterface(SLObjectItf self, const SLInterfaceID iid, void *itf) {
    SLresult ret = real_object->GetInterface(self, iid, itf);
    if (ret == SL_RESULT_SUCCESS && iid == SL_IID_ENGINE) {
        const struct SLEngineItf_ **table = *(const struct SLEngineItf_ ***)itf;
        if (*table != &my_engine) {
            real_engine = *table;
            my_engine = *real_engine;
            my_engine.CreateAudioPlayer = CreateAudioPlayer;
            *table = &my_engine;
        }
    }
    return ret;
}

SLresult slCreateEngine_soloader(SLObjectItf *engine, SLuint32 numOptions,
                                 const SLEngineOption *options, SLuint32 numInterfaces,
                                 const SLInterfaceID *ids, const SLboolean *required) {
    SLresult ret = slCreateEngine(engine, numOptions, options, numInterfaces, ids, required);
    l_info("slCreateEngine: 0x%x", (unsigned)ret);
    if (ret == SL_RESULT_SUCCESS) {
        const struct SLObjectItf_ **table = (const struct SLObjectItf_ **)*engine;
        real_object = *table;
        my_object = *real_object;
        my_object.GetInterface = GetInterface;
        *table = &my_object;
    }
    return ret;
}

// Offsets into this library build's CAudioPlayer and Track structs
#define PLAYER_TRACK 1076
#define PLAYER_GAINS 1080
#define TRACK_GAINS 16

/*
 * The Vita's OpenSL ES adds sounds together as 16-bit numbers without limiting
 * them, so loud moments wrap around into harsh crackling. Have it mix at a
 * quarter of the volume, which leaves room for four sounds at full scale, and
 * make up for it in IOutputMixExt_FillBuffer below. Called with the player
 * locked.
 */
#define HEADROOM 4

static void apply_headroom(char *player) {
    float *gains = (float *)(player + PLAYER_GAINS);
    gains[0] /= HEADROOM;
    gains[1] /= HEADROOM;

    // The library itself hands the volume to its mixer only when the player has
    // run out of queued sound. Music is queued ahead and never runs out, so it
    // would keep the (silent) volume it started with.
    char *track = *(char **)(player + PLAYER_TRACK);
    if (track) memcpy(track + TRACK_GAINS, gains, 2 * sizeof(float));
}

// These replace the library's own functions; they're linked in with --wrap.
void __real_audioPlayerGainUpdate(char *player);
void __wrap_audioPlayerGainUpdate(char *player) {
    __real_audioPlayerGainUpdate(player);
    apply_headroom(player);
}

// Gives a new player its track, at full volume
SLresult __real_IOutputMixExt_checkAudioPlayerSourceSink(char *player);
SLresult __wrap_IOutputMixExt_checkAudioPlayerSourceSink(char *player) {
    SLresult ret = __real_IOutputMixExt_checkAudioPlayerSourceSink(player);
    if (ret == SL_RESULT_SUCCESS) apply_headroom(player);
    return ret;
}

/*
 * Moves music to a new position when the game asked for that. The library empties
 * the player's queue without telling its mixer, which may be halfway through a
 * buffer; it then aborts the game on finding the queue empty (assertion
 * "oldFront != rear"). So empty both first, while the mixer can't run. Only
 * called by the library's sync thread, the one that also refills the queue.
 */
#define PLAYER_SEEK 608 // position to go to, or -1
#define PLAYER_QUEUE_COUNT 364
#define PLAYER_QUEUE_FRONT 388
#define PLAYER_QUEUE_REAR 392
#define TRACK_BUFFER 8 // what's left of the buffer being played: pointer and size
#define TRACK_AVAIL 12

void object_lock_exclusive(void *object);
void object_unlock_exclusive(void *object);
void *CAudioPlayer_GetOutputMix(void *player);

void __real_audioPlayerTransportUpdate(char *player);
void __wrap_audioPlayerTransportUpdate(char *player) {
    void *mix = CAudioPlayer_GetOutputMix(player);
    object_lock_exclusive(mix); // held by the mixer while it mixes
    object_lock_exclusive(player);
    char *track = *(char **)(player + PLAYER_TRACK);
    if (track && *(SLuint32 *)(player + PLAYER_SEEK) != SL_TIME_UNKNOWN) {
        *(void **)(track + TRACK_BUFFER) = NULL;
        *(SLuint32 *)(track + TRACK_AVAIL) = 0;
        *(SLuint32 *)(player + PLAYER_QUEUE_COUNT) = 0;
        *(void **)(player + PLAYER_QUEUE_REAR) = *(void **)(player + PLAYER_QUEUE_FRONT);
    }
    object_unlock_exclusive(player);
    object_unlock_exclusive(mix);
    __real_audioPlayerTransportUpdate(player);
}

/*
 * Restores the volume, turning it down smoothly where the result would be too
 * loud. Sound is held back by one block (3 ms) so that the volume is already
 * down when a peak arrives. Only called by the library's output thread.
 */
#define BLOCK_SAMPLES 256 // 128 stereo frames, what the output thread asks for
#define LIMIT 32000.0f
#define RELEASE 0.015f // how much of the way back to full volume per block

static float gain_for(const short *block) {
    int peak = 0;
    for (int i = 0; i < BLOCK_SAMPLES; i++) {
        int level = abs(block[i]);
        if (level > peak) peak = level;
    }
    return peak * HEADROOM > LIMIT ? LIMIT / (peak * HEADROOM) : 1.0f;
}

void __real_IOutputMixExt_FillBuffer(void *mix, void *out, SLuint32 size);
void __wrap_IOutputMixExt_FillBuffer(void *mix, void *out, SLuint32 size) {
    static short held[BLOCK_SAMPLES];
    static float held_max = 1.0f, gain = 1.0f;

    __real_IOutputMixExt_FillBuffer(mix, out, size);
    if (size != sizeof(held)) { // doesn't happen in this library build
        memset(out, 0, size);
        return;
    }

    // Never above what either block allows, so the ramp can't be too loud
    short *block = out;
    float block_max = gain_for(block);
    float target = gain + (1.0f - gain) * RELEASE;
    if (target > held_max) target = held_max;
    if (target > block_max) target = block_max;

    float step = (target - gain) / (BLOCK_SAMPLES / 2);
    for (int i = 0; i < BLOCK_SAMPLES; i += 2) {
        gain += step;
        for (int c = 0; c < 2; c++) {
            short next = block[i + c];
            block[i + c] = (short)(held[i + c] * HEADROOM * gain);
            held[i + c] = next;
        }
    }
    gain = target;
    held_max = block_max;
}
