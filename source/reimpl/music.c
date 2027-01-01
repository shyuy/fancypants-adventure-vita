/*
 * The Vita's OpenSL ES only plays WAV files, and its mixer expects 44.1 kHz
 * stereo. The game's music is Ogg Vorbis, some of it in mono or 22 kHz. OpenSL
 * ES reads music through libsndfile, which does know Ogg, so these functions sit
 * between the two (linked in with --wrap) and make every file look like a
 * 44.1 kHz stereo WAV. They also loop the music: OpenSL ES remembers that it was
 * asked to, but doesn't do it.
 */
#include <math.h>
#include <sndfile.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/kernel/threadmgr.h>

#include "utils/logger.h"

#define OUT_RATE 44100
#define MAX_READ 1024 // source samples decoded at once

// Offsets into this library build's CAudioPlayer struct
#define PLAYER_SFINFO 1104 // the SF_INFO it passes to sf_open
#define PLAYER_LOOP 612    // ISeek's mLoopEnabled

#define PLAYER_PREFETCH_THIS 556   // IPrefetchStatus's pointer to its player
#define PLAYER_PREFETCH_STATUS 560 // and its state

// Stands in for the SNDFILE that OpenSL ES holds
typedef struct {
    SNDFILE *snd;
    char *data; // the whole file, so that playing never waits for storage
    sf_count_t size, pos;
    const int *loop;
    int channels, factor; // factor: output frames per source frame
    short last[2];        // previous source frame, to interpolate from
} Music;

SNDFILE *__real_sf_open(const char *path, int mode, SF_INFO *info);
int __real_sf_close(SNDFILE *file);
sf_count_t __real_sf_seek(SNDFILE *file, sf_count_t frames, int whence);

static sf_count_t mem_size(void *user) { return ((Music *)user)->size; }
static sf_count_t mem_tell(void *user) { return ((Music *)user)->pos; }
static sf_count_t mem_write(const void *ptr, sf_count_t count, void *user) { return 0; }

static sf_count_t mem_seek(sf_count_t offset, int whence, void *user) {
    Music *m = user;
    sf_count_t pos = offset + (whence == SEEK_CUR ? m->pos : whence == SEEK_END ? m->size : 0);
    if (pos < 0 || pos > m->size) return -1;
    return m->pos = pos;
}

static sf_count_t mem_read(void *ptr, sf_count_t count, void *user) {
    Music *m = user;
    if (count > m->size - m->pos) count = m->size - m->pos;
    memcpy(ptr, m->data + m->pos, count);
    m->pos += count;
    return count;
}

static bool load_file(Music *m, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size > 0) m->data = malloc(size);
    bool ok = m->data && fread(m->data, 1, size, f) == (size_t)size;
    m->size = size;
    fclose(f);
    return ok;
}

SNDFILE *__wrap_sf_open(const char *path, int mode, SF_INFO *info) {
    static SF_VIRTUAL_IO io = { mem_size, mem_seek, mem_read, mem_write, mem_tell };
    Music *m = calloc(1, sizeof(*m));
    if (!m) return NULL;
    if (!load_file(m, path)) {
        l_error("Music: can't read %s", path);
        goto fail;
    }
    m->snd = sf_open_virtual(&io, mode, info, m);
    if (!m->snd) {
        l_error("Music: can't open %s: %s", path, sf_strerror(NULL));
        goto fail;
    }
    if (info->channels < 1 || info->channels > 2 || info->samplerate <= 0 ||
        OUT_RATE % info->samplerate || OUT_RATE / info->samplerate > 4) {
        l_error("Music: %s has an unsupported format (%i Hz, %i channels)", path,
                info->samplerate, info->channels);
        __real_sf_close(m->snd);
        goto fail;
    }
    l_info("Music: opened %s (%i Hz, %i channels)", path, info->samplerate, info->channels);

    // Streaming updates the player's prefetch status, which OpenSL ES only sets
    // up when the game asks for that interface. It doesn't, and OpenSL ES would
    // crash on the missing pointer. The rest of the interface may stay zero.
    char *player = (char *)info - PLAYER_SFINFO;
    if (!*(char **)(player + PLAYER_PREFETCH_THIS)) {
        *(char **)(player + PLAYER_PREFETCH_THIS) = player;
        *(int *)(player + PLAYER_PREFETCH_STATUS) = 1; // SL_PREFETCHSTATUS_UNDERFLOW
    }

    m->channels = info->channels;
    m->factor = OUT_RATE / info->samplerate;
    m->loop = (const int *)(player + PLAYER_LOOP);
    info->frames *= m->factor;
    info->samplerate = OUT_RATE;
    info->channels = 2;
    info->format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;
    return (SNDFILE *)m;

fail:
    free(m->data);
    free(m);
    return NULL;
}

int __wrap_sf_close(SNDFILE *file) {
    Music *m = (Music *)file;
    int ret = __real_sf_close(m->snd);
    free(m->data);
    free(m);
    return ret;
}

sf_count_t __wrap_sf_seek(SNDFILE *file, sf_count_t frames, int whence) {
    Music *m = (Music *)file;
    sf_count_t ret = __real_sf_seek(m->snd, frames / m->factor, whence);
    return ret < 0 ? ret : ret * m->factor;
}

// Most of the music goes slightly past full scale in places. libsndfile's own
// conversion wraps those samples around to the opposite extreme: a loud click.
static short to_short(float x) {
    return x >= 1.0f ? 32767 : x <= -1.0f ? -32767 : (short)lrintf(x * 32767.0f);
}

sf_count_t __wrap_sf_read_short(SNDFILE *file, short *out, sf_count_t items) {
    Music *m = (Music *)file;

    // All music is decoded on one thread of OpenSL ES, which keeps only 12 ms
    // ready. Let it run before the game's threads or the music would stutter.
    static bool raised;
    if (!raised) {
        raised = true;
        sceKernelChangeThreadPriority(sceKernelGetThreadId(), 64);
    }

    float in[MAX_READ];
    sf_count_t done = 0;
    bool restarted = false;
    while (items - done >= 2 * m->factor) {
        sf_count_t want = (items - done) / 2 / m->factor * m->channels;
        if (want > MAX_READ) want = MAX_READ;
        sf_count_t got = sf_read_float(m->snd, in, want);
        if (got <= 0) { // the end
            if (!*m->loop || restarted || __real_sf_seek(m->snd, 0, SEEK_SET) < 0) break;
            restarted = true;
            continue;
        }
        restarted = false;
        for (sf_count_t i = 0; i + m->channels <= got; i += m->channels) {
            short now[2] = { to_short(in[i]), to_short(in[i + m->channels - 1]) };
            for (int step = 1; step <= m->factor; step++)
                for (int c = 0; c < 2; c++)
                    out[done++] = m->last[c] + (now[c] - m->last[c]) * step / m->factor;
            m->last[0] = now[0];
            m->last[1] = now[1];
        }
    }
    return done;
}
